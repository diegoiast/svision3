// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Diego Iastrubni <diegoiast@gmail.com>

#include "scoped_application.hpp"
#include "svision3/application.hpp"
#include "svision3/desktop.hpp"
#include <catch2/catch_test_macros.hpp>
#include <cstdlib>
#include <fstream>
#include <sstream>

using namespace svision3;
namespace fs = std::filesystem;

namespace {

// A scratch directory under the build tree (not /tmp), so it sits on the same
// volume as the redirected home trash below and the home-trash path is taken.
struct ScratchDir {
    fs::path path;

    explicit ScratchDir(std::string const &name)
        : path(fs::current_path() / ("desktop-test-" + name)) {
        fs::remove_all(path);
        fs::create_directories(path);
    }
    ~ScratchDir() {
        auto ec = std::error_code{};
        fs::remove_all(path, ec);
    }
};

auto read_file(fs::path const &path) -> std::string {
    auto in = std::ifstream(path);
    auto text = std::stringstream{};
    text << in.rdbuf();
    return text.str();
}

auto write_file(fs::path const &path, std::string const &text) -> void {
    auto out = std::ofstream(path);
    out << text;
}

} // namespace

TEST_CASE("Desktop::volume_space reports the volume of a path", "[desktop]") {
    auto space = Desktop::volume_space(fs::current_path());
    REQUIRE(space.has_value());
    REQUIRE(space->capacity > 0);
    REQUIRE(space->available <= space->capacity);

    REQUIRE_FALSE(Desktop::volume_space("/this/path/does/not/exist/at/all").has_value());
}

TEST_CASE("Desktop::volumes lists the root first", "[desktop]") {
    auto volumes = Desktop::volumes();
    REQUIRE_FALSE(volumes.empty());
    REQUIRE_FALSE(volumes.front().path.empty());
    REQUIRE_FALSE(volumes.front().label.empty());
#if !defined(_WIN32)
    REQUIRE(volumes.front().path == "/");
#endif
}

TEST_CASE("Application::executable_path points at the test binary", "[desktop]") {
    auto exe = Application::executable_path();
    REQUIRE_FALSE(exe.empty());
    REQUIRE(fs::exists(exe));
}

#if defined(__linux__)
TEST_CASE("Desktop::move_to_trash follows the freedesktop trash spec", "[desktop]") {
    auto scratch = ScratchDir("trash");
    auto data_home = scratch.path / "data";
    auto const *old_data_home = std::getenv("XDG_DATA_HOME");
    auto saved = std::string(old_data_home ? old_data_home : "");
    setenv("XDG_DATA_HOME", data_home.c_str(), 1);

    auto trash = data_home / "Trash";
    auto victim = scratch.path / "some file.txt";
    write_file(victim, "hello");

    auto result = Desktop::move_to_trash(victim);
    INFO(result.error);
    REQUIRE(result);
    REQUIRE_FALSE(fs::exists(victim));
    REQUIRE(read_file(trash / "files" / "some file.txt") == "hello");

    auto info = read_file(trash / "info" / "some file.txt.trashinfo");
    REQUIRE(info.starts_with("[Trash Info]\n"));
    REQUIRE(info.find("Path=" + fs::absolute(scratch.path).string() + "/some%20file.txt\n") !=
            std::string::npos);
    REQUIRE(info.find("DeletionDate=") != std::string::npos);

    SECTION("a second item with the same name gets a new one") {
        write_file(victim, "again");
        REQUIRE(Desktop::move_to_trash(victim));
        REQUIRE(read_file(trash / "files" / "some file.txt.2") == "again");
        REQUIRE(fs::exists(trash / "info" / "some file.txt.2.trashinfo"));
    }

    SECTION("directories are trashed whole") {
        auto dir = scratch.path / "folder";
        fs::create_directories(dir / "inner");
        write_file(dir / "inner" / "f", "x");
        REQUIRE(Desktop::move_to_trash(dir));
        REQUIRE(read_file(trash / "files" / "folder" / "inner" / "f") == "x");
    }

    SECTION("a missing file fails without leaving an info file") {
        auto missing = Desktop::move_to_trash(scratch.path / "missing");
        REQUIRE_FALSE(missing);
        REQUIRE_FALSE(missing.error.empty());
        REQUIRE_FALSE(fs::exists(trash / "info" / "missing.trashinfo"));
    }

    if (old_data_home) {
        setenv("XDG_DATA_HOME", saved.c_str(), 1);
    } else {
        unsetenv("XDG_DATA_HOME");
    }
}
#endif

#if !defined(_WIN32)
TEST_CASE("Desktop::launch starts programs and reports missing ones", "[desktop]") {
    REQUIRE(Desktop::launch({"true"}));
    auto missing = Desktop::launch({"svision3-no-such-program-xyz"});
    REQUIRE_FALSE(missing);
    REQUIRE_FALSE(missing.error.empty());
    REQUIRE_FALSE(Desktop::launch({}));
}
#endif

TEST_CASE("Desktop::home_dir and config_dir", "[desktop]") {
    REQUIRE(fs::is_directory(Desktop::home_dir()));
    REQUIRE_FALSE(Desktop::config_dir().empty());
#if defined(__linux__)
    auto const *old_config = std::getenv("XDG_CONFIG_HOME");
    auto saved = std::string(old_config ? old_config : "");
    setenv("XDG_CONFIG_HOME", "/somewhere/config", 1);
    REQUIRE(Desktop::config_dir() == fs::path("/somewhere/config"));
    unsetenv("XDG_CONFIG_HOME");
    REQUIRE(Desktop::config_dir() == Desktop::home_dir() / ".config");
    if (old_config) {
        setenv("XDG_CONFIG_HOME", saved.c_str(), 1);
    }
#endif
}

TEST_CASE("Application::config_dir appends the application name", "[desktop]") {
    auto scoped = ScopedApplication{};
    auto &app = Application::instance();
    REQUIRE(app.config_dir() == Desktop::config_dir() / std::string(app.application_name()));
}

#if !defined(_WIN32)
TEST_CASE("Desktop::is_hidden uses the leading dot", "[desktop]") {
    REQUIRE(Desktop::is_hidden("/home/user/.bashrc"));
    REQUIRE(Desktop::is_hidden(".config"));
    REQUIRE_FALSE(Desktop::is_hidden("/home/user/file.txt"));
    REQUIRE_FALSE(Desktop::is_hidden("."));
    REQUIRE_FALSE(Desktop::is_hidden(".."));
}
#endif
