// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Diego Iastrubni <diegoiast@gmail.com>

#include "scoped_application.hpp"
#include "svision3/application.hpp"
#include "svision3/platform.hpp"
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

namespace {

// Writes an index.theme with arbitrary sections, for the spec-rule tests.
auto write_theme(fs::path const &base, std::string const &name, std::string const &index)
    -> fs::path {
    auto dir = base / name;
    fs::create_directories(dir);
    std::ofstream(dir / "index.theme") << index;
    return dir;
}

auto touch(fs::path const &path) -> void {
    fs::create_directories(path.parent_path());
    std::ofstream(path) << "";
}

struct Scratch {
    fs::path path;
    explicit Scratch(std::string const &name) : path(fs::current_path() / name) {
        fs::remove_all(path);
        fs::create_directories(path);
    }
    ~Scratch() {
        auto ec = std::error_code{};
        fs::remove_all(path, ec);
    }
};

auto relative_hit(XdgImageLoader &loader, fs::path const &base, std::string const &icon, int size,
                  std::string const &context = "") -> std::string {
    auto path = loader.icon_path(icon, size, context);
    return path ? fs::relative(*path, base).generic_string() : "";
}

} // namespace

TEST_CASE("XdgImageLoader applies the icon theme spec's directory rules", "[xdg]") {
    auto scratch = Scratch("xdg-spec-test");
    auto dir = write_theme(scratch.path, "spec",
                           "[Icon Theme]\nName=Spec\n"
                           "Directories=16/apps,22/apps,32/apps,15/apps,scalable/apps\n"
                           "ScaledDirectories=16@2/apps\n\n"
                           "[16/apps]\nSize=16\nType=Fixed\nContext=Applications\n"
                           "[22/apps]\nSize=22\nContext=Applications\n" // Threshold, the default
                           "[32/apps]\nSize=32\nType=Fixed\nContext=Applications\n"
                           "[15/apps]\nSize=15\nType=Fixed\nContext=Applications\n"
                           "[scalable/apps]\nSize=64\nType=Scalable\nMinSize=40\nMaxSize=512\n"
                           "Context=Applications\n"
                           "[16@2/apps]\nSize=16\nScale=2\nType=Fixed\nContext=Applications\n"
                           "[unlisted/apps]\nSize=16\nType=Fixed\nContext=Applications\n");
    touch(dir / "unlisted/apps/hidden.png");
    touch(dir / "16@2/apps/hidpi.png");
    touch(dir / "16/apps/hidpi.png");
    touch(dir / "22/apps/threshold.png");
    touch(dir / "15/apps/near.png");
    touch(dir / "32/apps/near.png");
    touch(dir / "scalable/apps/vector.svg");
    touch(dir / "16/apps/vector.png");
    touch(dir / "16/apps/folder.png");

    auto loader = XdgImageLoader{};
    loader.add_search_path(scratch.path);
    loader.set_theme("spec");
    REQUIRE(loader.theme_loaded());
    auto hit = [&](std::string const &icon, int size, std::string const &context = "") {
        return relative_hit(loader, scratch.path, icon, size, context);
    };

    // Sections missing from Directories= are not part of the theme.
    REQUIRE(hit("hidden", 16) == "");
    // A Scale=1 request prefers the Scale=1 directory over the @2 one.
    REQUIRE(hit("hidpi", 16) == "spec/16/apps/hidpi.png");
    // Threshold directories match Size +- 2.
    REQUIRE(hit("threshold", 24) == "spec/22/apps/threshold.png");
    // "Type=Scalable" is matched case-insensitively, by MinSize..MaxSize.
    REQUIRE(hit("vector", 48) == "spec/scalable/apps/vector.svg");
    REQUIRE(hit("vector", 16) == "spec/16/apps/vector.png");
    // No exact size: the larger icon wins over the closer smaller one.
    REQUIRE(hit("near", 16) == "spec/32/apps/near.png");
    // Shorter names per the spec: folder-documents -> folder.
    REQUIRE(hit("folder-documents", 16) == "spec/16/apps/folder.png");
    // A context only narrows the first pass.
    REQUIRE(hit("folder", 16, "actions") == "spec/16/apps/folder.png");
}

TEST_CASE("XdgImageLoader fallback themes and dark variants", "[xdg]") {
    auto scratch = Scratch("xdg-fallback-test");
    auto const index =
        std::string{"[Icon Theme]\nName=T\nDirectories=16\n\n[16]\nSize=16\nType=Fixed\n"};
    write_theme(scratch.path, "main", index);
    write_theme(scratch.path, "backup", index);
    write_theme(scratch.path, "backup-dark", index);
    touch(scratch.path / "main/16/only-main.png");
    touch(scratch.path / "backup/16/only-backup.png");

    auto loader = XdgImageLoader{};
    loader.add_search_path(scratch.path);
    loader.set_theme("main");
    REQUIRE_FALSE(loader.icon_path("only-backup", 16));

    loader.add_fallback_theme("backup");
    REQUIRE(loader.icon_path("only-main", 16));
    REQUIRE(loader.icon_path("only-backup", 16));

    // A theme that fails to load still gets the fallbacks.
    loader.set_theme("does-not-exist");
    REQUIRE_FALSE(loader.theme_loaded());
    REQUIRE(loader.icon_path("only-backup", 16));
    loader.clear_fallback_themes();
    REQUIRE_FALSE(loader.icon_path("only-backup", 16));

    REQUIRE(loader.dark_variant("backup") == std::optional<std::string>{"backup-dark"});
    REQUIRE_FALSE(loader.dark_variant("main"));
}

#if !defined(_WIN32)
TEST_CASE("XdgImageLoader scales a raster icon of another size to the request", "[xdg]") {
    auto scratch = Scratch("xdg-resample-test");
    auto dir = write_theme(scratch.path, "big",
                           "[Icon Theme]\nName=Big\nDirectories=32\n\n[32]\nSize=32\nType=Fixed\n");
    auto image = ImageData{};
    image.width = 32;
    image.height = 32;
    image.format = PixelFormat::BGRA;
    image.pixels.assign(32 * 32 * 4, 0);
    for (auto i = size_t{0}; i < image.pixels.size(); i += 4) {
        image.pixels[i + 2] = 0xff; // opaque red, B,G,R,A
        image.pixels[i + 3] = 0xff;
    }
    fs::create_directories(dir / "32");
    REQUIRE(
        detail::current_platform()->get_image_loader()->save(image, (dir / "32/red.png").string()));

    auto loader = XdgImageLoader{};
    loader.add_search_path(scratch.path);
    loader.set_theme("big");
    auto icon = loader.load("red", 16, "", PixelFormat::BGRA);
    REQUIRE(icon);
    REQUIRE(icon->width == 16);
    REQUIRE(icon->height == 16);
    REQUIRE(icon->pixels[2] == 0xff);
    REQUIRE(icon->pixels[3] == 0xff);
}
#endif
