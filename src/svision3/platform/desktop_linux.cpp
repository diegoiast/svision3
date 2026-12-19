// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Diego Iastrubni <diegoiast@gmail.com>

#include "mounts.hpp"
#include "svision3/desktop.hpp"

#include <cctype>
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <dbus/dbus.h>
#include <fcntl.h>
#include <pwd.h>
#include <spdlog/spdlog.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

namespace svision3::Desktop {

namespace fs = std::filesystem;

namespace {

auto failure(std::string error) -> Result { return {.ok = false, .error = std::move(error)}; }

auto success() -> Result { return {.ok = true, .error = {}}; }

auto find_in_path(std::string_view program) -> bool {
    if (program.find('/') != std::string_view::npos) {
        return access(std::string(program).c_str(), X_OK) == 0;
    }
    auto const *path_env = std::getenv("PATH");
    if (!path_env) {
        return false;
    }
    auto paths = std::string_view{path_env};
    while (!paths.empty()) {
        auto colon = paths.find(':');
        auto dir = paths.substr(0, colon);
        if (!dir.empty()) {
            auto candidate = fs::path(dir) / program;
            if (access(candidate.c_str(), X_OK) == 0) {
                return true;
            }
        }
        if (colon == std::string_view::npos) {
            break;
        }
        paths.remove_prefix(colon + 1);
    }
    return false;
}

// Double fork, so the launched program is re-parented to init and never
// becomes a zombie of ours, and setsid() so closing our terminal doesn't
// take it down. No shell is involved: arguments reach the program verbatim.
auto spawn_detached(std::vector<std::string> const &args) -> Result {
    if (args.empty() || !find_in_path(args.front())) {
        return failure(args.empty() ? "nothing to run" : args.front() + " was not found");
    }
    auto argv = std::vector<char *>{};
    for (auto const &arg : args) {
        argv.push_back(const_cast<char *>(arg.c_str()));
    }
    argv.push_back(nullptr);

    auto pid = fork();
    if (pid < 0) {
        return failure(std::strerror(errno));
    }
    if (pid == 0) {
        setsid();
        auto grandchild = fork();
        if (grandchild == 0) {
            execvp(argv[0], argv.data());
            _exit(127);
        }
        _exit(grandchild < 0 ? 1 : 0);
    }
    auto status = 0;
    if (waitpid(pid, &status, 0) < 0 || !WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        return failure("could not start " + args.front());
    }
    return success();
}

auto percent_encode_path(std::string_view path) -> std::string {
    static constexpr auto hex = std::string_view{"0123456789ABCDEF"};
    auto out = std::string{};
    for (auto c : path) {
        auto u = static_cast<unsigned char>(c);
        auto plain = std::isalnum(u) || c == '/' || c == '-' || c == '_' || c == '.' || c == '~';
        if (plain) {
            out += c;
        } else {
            out += '%';
            out += hex[u >> 4];
            out += hex[u & 0x0F];
        }
    }
    return out;
}

auto file_uri(fs::path const &path) -> std::string {
    return "file://" + percent_encode_path(fs::absolute(path).lexically_normal().string());
}

auto device_of(fs::path const &path) -> std::optional<dev_t> {
    struct stat st{};
    if (lstat(path.c_str(), &st) != 0) {
        return std::nullopt;
    }
    return st.st_dev;
}

// The device of `path`, or of its nearest existing ancestor -- the home trash
// may not have been created yet.
auto device_of_existing(fs::path path) -> std::optional<dev_t> {
    while (!path.empty()) {
        if (auto dev = device_of(path)) {
            return dev;
        }
        if (path == path.parent_path()) {
            break;
        }
        path = path.parent_path();
    }
    return std::nullopt;
}

// The mount point holding `path`: the last ancestor still on the same device.
auto mount_top(fs::path path) -> fs::path {
    auto dev = device_of(path);
    while (path != path.parent_path()) {
        auto parent = path.parent_path();
        if (device_of(parent) != dev) {
            break;
        }
        path = parent;
    }
    return path;
}

auto home_trash() -> fs::path {
    if (auto const *data_home = std::getenv("XDG_DATA_HOME"); data_home && *data_home) {
        return fs::path(data_home) / "Trash";
    }
    auto const *home = std::getenv("HOME");
    return fs::path(home ? home : "/") / ".local/share/Trash";
}

auto deletion_date() -> std::string {
    auto now = std::time(nullptr);
    auto local = std::tm{};
    localtime_r(&now, &local);
    char buffer[32];
    std::strftime(buffer, sizeof(buffer), "%Y-%m-%dT%H:%M:%S", &local);
    return buffer;
}

struct TrashLocation {
    fs::path dir;
    // What goes into Path= in the .trashinfo: absolute for the home trash,
    // relative to the volume's top directory for a per-volume trash.
    fs::path info_path;
};

// Picks the trash directory as the freedesktop.org trash spec describes:
// the home trash for files on the home volume, otherwise $topdir/.Trash/$uid
// (when an admin created a sticky, non-symlink .Trash) or $topdir/.Trash-$uid.
auto locate_trash(fs::path const &absolute) -> TrashLocation {
    auto home = home_trash();
    if (device_of(absolute) == device_of_existing(home)) {
        return {.dir = home, .info_path = absolute};
    }
    auto top = mount_top(absolute);
    auto uid = std::to_string(getuid());
    auto relative = absolute.lexically_relative(top);

    auto admin = top / ".Trash";
    struct stat st{};
    if (lstat(admin.c_str(), &st) == 0 && S_ISDIR(st.st_mode) && (st.st_mode & S_ISVTX)) {
        return {.dir = admin / uid, .info_path = relative};
    }
    return {.dir = top / (".Trash-" + uid), .info_path = relative};
}

auto make_private_dirs(fs::path const &dir) -> bool {
    auto ec = std::error_code{};
    fs::create_directories(dir, ec);
    if (ec) {
        return false;
    }
    chmod(dir.c_str(), 0700);
    return true;
}

auto write_all(int fd, std::string_view text) -> bool {
    while (!text.empty()) {
        auto written = write(fd, text.data(), text.size());
        if (written < 0) {
            if (errno == EINTR) {
                continue;
            }
            return false;
        }
        text.remove_prefix(static_cast<size_t>(written));
    }
    return true;
}

auto show_items_over_dbus(std::string const &uri) -> bool {
    auto error = DBusError{};
    dbus_error_init(&error);
    // A private connection: the shared one would make libdbus call exit() if
    // the bus ever went away.
    auto *connection = dbus_bus_get_private(DBUS_BUS_SESSION, &error);
    if (!connection) {
        dbus_error_free(&error);
        return false;
    }
    dbus_connection_set_exit_on_disconnect(connection, false);

    auto *message = dbus_message_new_method_call("org.freedesktop.FileManager1",
                                                 "/org/freedesktop/FileManager1",
                                                 "org.freedesktop.FileManager1", "ShowItems");
    auto ok = false;
    if (message) {
        auto args = DBusMessageIter{};
        auto array = DBusMessageIter{};
        dbus_message_iter_init_append(message, &args);
        dbus_message_iter_open_container(&args, DBUS_TYPE_ARRAY, DBUS_TYPE_STRING_AS_STRING,
                                         &array);
        auto const *uri_str = uri.c_str();
        dbus_message_iter_append_basic(&array, DBUS_TYPE_STRING, &uri_str);
        dbus_message_iter_close_container(&args, &array);
        auto const *startup_id = "";
        dbus_message_iter_append_basic(&args, DBUS_TYPE_STRING, &startup_id);

        auto *reply = dbus_connection_send_with_reply_and_block(connection, message, 2000, &error);
        ok = reply != nullptr;
        if (reply) {
            dbus_message_unref(reply);
        }
        dbus_message_unref(message);
    }
    if (dbus_error_is_set(&error)) {
        spdlog::debug("Desktop::reveal: FileManager1.ShowItems failed: {}", error.message);
        dbus_error_free(&error);
    }
    dbus_connection_close(connection);
    dbus_connection_unref(connection);
    return ok;
}

} // namespace

auto open(fs::path const &path) -> Result { return spawn_detached({"xdg-open", path.string()}); }

auto open_url(std::string_view url) -> Result {
    return spawn_detached({"xdg-open", std::string(url)});
}

auto edit(fs::path const &path) -> Result { return open(path); }

auto launch(std::vector<std::string> const &args) -> Result { return spawn_detached(args); }

auto reveal(fs::path const &path) -> Result {
    if (show_items_over_dbus(file_uri(path))) {
        return success();
    }
    return open(fs::absolute(path).parent_path());
}

auto move_to_trash(fs::path const &path) -> Result {
    auto absolute = fs::absolute(path).lexically_normal();
    if (absolute.has_relative_path() && !absolute.has_filename()) {
        absolute = absolute.parent_path();
    }
    if (!device_of(absolute)) {
        return failure(absolute.string() + ": " + std::strerror(errno));
    }

    auto location = locate_trash(absolute);
    auto files_dir = location.dir / "files";
    auto info_dir = location.dir / "info";
    if (!make_private_dirs(files_dir) || !make_private_dirs(info_dir)) {
        return failure("no usable trash directory for " + absolute.string());
    }

    // Reserve a name by creating its .trashinfo exclusively, as the spec
    // requires, so two processes trashing "a.txt" at once can't collide.
    auto base = absolute.filename().string();
    auto name = std::string{};
    auto info_file = fs::path{};
    auto fd = -1;
    for (auto attempt = 1; attempt < 10000 && fd < 0; attempt++) {
        name = attempt == 1 ? base : base + "." + std::to_string(attempt);
        info_file = info_dir / (name + ".trashinfo");
        if (device_of(files_dir / name)) {
            continue;
        }
        fd = ::open(info_file.c_str(), O_CREAT | O_EXCL | O_WRONLY | O_CLOEXEC, 0600);
        if (fd < 0 && errno != EEXIST) {
            return failure(info_file.string() + ": " + std::strerror(errno));
        }
    }
    if (fd < 0) {
        return failure("no free name in the trash for " + base);
    }

    auto info = "[Trash Info]\nPath=" + percent_encode_path(location.info_path.string()) +
                "\nDeletionDate=" + deletion_date() + "\n";
    auto written = write_all(fd, info);
    close(fd);
    if (!written) {
        unlink(info_file.c_str());
        return failure(info_file.string() + ": " + std::strerror(errno));
    }

    if (rename(absolute.c_str(), (files_dir / name).c_str()) != 0) {
        auto error = std::string(std::strerror(errno));
        unlink(info_file.c_str());
        return failure(absolute.string() + ": " + error);
    }
    return success();
}

auto home_dir() -> fs::path {
    if (auto const *home = std::getenv("HOME"); home && *home) {
        return home;
    }
    if (auto const *entry = getpwuid(getuid()); entry && entry->pw_dir) {
        return entry->pw_dir;
    }
    return "/";
}

auto config_dir() -> fs::path {
    if (auto const *config = std::getenv("XDG_CONFIG_HOME"); config && *config) {
        return config;
    }
    return home_dir() / ".config";
}

auto is_hidden(fs::path const &path) -> bool {
    auto name = path.filename().string();
    return name.size() > 1 && name.front() == '.' && name != "..";
}

auto volumes() -> std::vector<Volume> {
    auto result = std::vector<Volume>{};
    for (auto const &point : mount_points()) {
        auto path = fs::path(point);
        auto label = point == "/" ? point : path.filename().string();
        auto removable = point.starts_with("/media/") || point.starts_with("/run/media/");
        result.push_back({.path = point, .label = label, .removable = removable});
    }
    return result;
}

} // namespace svision3::Desktop
