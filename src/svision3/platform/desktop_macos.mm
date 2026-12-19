// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Diego Iastrubni <diegoiast@gmail.com>

#include "mounts.hpp"
#include "svision3/desktop.hpp"

#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <pwd.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#import <AppKit/AppKit.h>
#import <Foundation/Foundation.h>

namespace svision3::Desktop {

namespace fs = std::filesystem;

namespace {

auto failure(std::string error) -> Result { return {.ok = false, .error = std::move(error)}; }

auto success() -> Result { return {.ok = true, .error = {}}; }

auto file_url(fs::path const &path) -> NSURL * {
    auto absolute = fs::absolute(path).string();
    return [NSURL fileURLWithPath:[NSString stringWithUTF8String:absolute.c_str()]];
}

// The grandchild's exec failure can't be reported back, so check up front.
auto find_in_path(std::string const &program) -> bool {
    if (program.find('/') != std::string::npos) {
        return access(program.c_str(), X_OK) == 0;
    }
    auto const *path_env = std::getenv("PATH");
    if (!path_env) {
        return false;
    }
    auto paths = std::string_view{path_env};
    while (!paths.empty()) {
        auto colon = paths.find(':');
        auto dir = paths.substr(0, colon);
        if (!dir.empty() && access((fs::path(dir) / program).c_str(), X_OK) == 0) {
            return true;
        }
        if (colon == std::string_view::npos) {
            break;
        }
        paths.remove_prefix(colon + 1);
    }
    return false;
}

auto error_text(NSError *error) -> std::string {
    if (!error) {
        return "unknown error";
    }
    return [[error localizedDescription] UTF8String];
}

} // namespace

auto open(fs::path const &path) -> Result {
    if ([[NSWorkspace sharedWorkspace] openURL:file_url(path)]) {
        return success();
    }
    return failure("no application can open " + path.string());
}

auto open_url(std::string_view url) -> Result {
    auto text = std::string(url);
    auto *ns_url = [NSURL URLWithString:[NSString stringWithUTF8String:text.c_str()]];
    if (ns_url && [[NSWorkspace sharedWorkspace] openURL:ns_url]) {
        return success();
    }
    return failure("cannot open " + text);
}

auto edit(fs::path const &path) -> Result { return open(path); }

auto launch(std::vector<std::string> const &args) -> Result {
    if (args.empty()) {
        return failure("nothing to run");
    }
    if (!find_in_path(args.front())) {
        return failure(args.front() + " was not found");
    }
    auto argv = std::vector<char *>{};
    for (auto const &arg : args) {
        argv.push_back(const_cast<char *>(arg.c_str()));
    }
    argv.push_back(nullptr);

    // Double fork, so the program is re-parented to launchd and never becomes
    // a zombie of ours.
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

auto reveal(fs::path const &path) -> Result {
    [[NSWorkspace sharedWorkspace] activateFileViewerSelectingURLs:@[ file_url(path) ]];
    return success();
}

auto move_to_trash(fs::path const &path) -> Result {
    NSError *error = nil;
    if ([[NSFileManager defaultManager] trashItemAtURL:file_url(path)
                                      resultingItemURL:nil
                                                 error:&error]) {
        return success();
    }
    return failure(error_text(error));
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

auto config_dir() -> fs::path { return home_dir() / "Library" / "Application Support"; }

auto is_hidden(fs::path const &path) -> bool {
    auto name = path.filename().string();
    if (name.size() > 1 && name.front() == '.' && name != "..") {
        return true;
    }
    // Finder also hides items flagged UF_HIDDEN (chflags hidden), e.g. ~/Library.
    struct stat st{};
    return lstat(path.c_str(), &st) == 0 && (st.st_flags & UF_HIDDEN);
}

auto volumes() -> std::vector<Volume> {
    auto result = std::vector<Volume>{};
    for (auto const &point : mount_points()) {
        auto label = point == "/" ? point : fs::path(point).filename().string();
        auto removable = false;
        auto *url = [NSURL fileURLWithPath:[NSString stringWithUTF8String:point.c_str()]];
        NSNumber *value = nil;
        if ([url getResourceValue:&value forKey:NSURLVolumeIsRemovableKey error:nil]) {
            removable = [value boolValue];
        }
        NSString *name = nil;
        if ([url getResourceValue:&name forKey:NSURLVolumeLocalizedNameKey error:nil] && name) {
            label = [name UTF8String];
        }
        result.push_back({.path = point, .label = label, .removable = removable});
    }
    return result;
}

} // namespace svision3::Desktop
