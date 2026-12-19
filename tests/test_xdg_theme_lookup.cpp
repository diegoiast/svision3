// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Diego Iastrubni <diegoiast@gmail.com>

#include "scoped_application.hpp"
#include "svision3/application.hpp"
#include "svision3/xdg_image_loader.hpp"
#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <fstream>

using namespace svision3;
namespace fs = std::filesystem;

namespace {

// Builds a fake icon theme: one 16x16 "apps" directory holding empty PNGs.
// find_icon_path() only checks that files exist, so empty files are enough.
auto make_theme(fs::path const &base, std::string const &name, std::string const &inherits,
                std::vector<std::string> const &icons) -> void {
    auto dir = base / name;
    fs::create_directories(dir / "16x16" / "apps");
    auto index = std::ofstream(dir / "index.theme");
    index << "[Icon Theme]\nName=" << name << "\n";
    if (!inherits.empty()) {
        index << "Inherits=" << inherits << "\n";
    }
    index << "Directories=16x16/apps\n\n[16x16/apps]\nSize=16\nContext=Applications\nType=Fixed\n";
    for (auto const &icon : icons) {
        std::ofstream(dir / "16x16" / "apps" / (icon + ".png"));
    }
}

struct ThemeDir {
    fs::path path = fs::current_path() / "xdg-theme-lookup-test";
    ThemeDir() {
        fs::remove_all(path);
        make_theme(path, "child", "parent", {"child-only"});
        make_theme(path, "parent", "grandparent", {"parent-only"});
        make_theme(path, "grandparent", "child", {"grandparent-only"}); // a cycle
        make_theme(path, "hicolor", "", {"hicolor-only"});
        fs::create_directories(path / "cursor-only");
        std::ofstream(path / "cursor-only" / "index.theme") << "[Icon Theme]\nName=Cursors\n";
    }
    ~ThemeDir() {
        auto ec = std::error_code{};
        fs::remove_all(path, ec);
    }
};

} // namespace

TEST_CASE("XdgImageLoader follows Inherits= recursively and ends at hicolor", "[xdg]") {
    auto themes = ThemeDir{};
    auto loader = XdgImageLoader{};
    loader.add_search_path(themes.path);
    loader.set_theme("child");
    REQUIRE(loader.theme_loaded());

    auto found = [&](std::string const &icon) -> std::string {
        auto path = loader.icon_path(icon, 16);
        return path ? path->parent_path().parent_path().parent_path().filename().string() : "";
    };
    REQUIRE(found("child-only") == "child");
    REQUIRE(found("parent-only") == "parent");
    REQUIRE(found("grandparent-only") == "grandparent");
    REQUIRE(found("hicolor-only") == "hicolor");
    REQUIRE(found("nowhere") == "");
}

TEST_CASE("XdgImageLoader::installed_themes lists pickable themes", "[xdg]") {
    auto themes = ThemeDir{};
    auto loader = XdgImageLoader{};
    loader.add_search_path(themes.path);
    auto names = loader.installed_themes();
    auto has = [&](std::string const &name) {
        return std::find(names.begin(), names.end(), name) != names.end();
    };
    REQUIRE(has("child"));
    REQUIRE(has("parent"));
    REQUIRE_FALSE(has("hicolor"));
    REQUIRE_FALSE(has("cursor-only"));
    REQUIRE(std::is_sorted(names.begin(), names.end()));
}

TEST_CASE("Application::set_icon_provider notifies and bumps the generation", "[xdg]") {
    auto scoped = ScopedApplication{};
    auto &app = Application::instance();
    auto calls = 0;
    auto subscription = app.on_icon_provider_changed([&] { calls++; });
    auto before = app.icon_generation();
    app.set_icon_provider(nullptr);
    REQUIRE(calls == 1);
    REQUIRE(app.icon_generation() == before + 1);
}

TEST_CASE("Application::load_icon returns null for a missing icon, also when cached", "[xdg]") {
    auto scoped = ScopedApplication{};
    auto &app = Application::instance();
    REQUIRE_FALSE(app.load_icon("svision3-no-such-icon", 16));
    REQUIRE_FALSE(app.load_icon("svision3-no-such-icon", 16));
}
