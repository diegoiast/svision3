// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Diego Iastrubni <diegoiast@gmail.com>

#pragma once

#include "svision3/image.hpp"
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace svision3 {

// One [subdir] section of an index.theme, per the freedesktop icon theme spec.
struct IconDirectory {
    std::string path;
    int size = 0;
    // HiDPI directories ("16x16@2") have Scale=2: their files are Size*Scale
    // pixels, meant for Size logical pixels on a 2x screen.
    int scale = 1;
    std::string context;
    // "fixed", "scalable" or "threshold", lowercased while parsing.
    std::string type = "threshold";
    // Spec defaults: MinSize and MaxSize default to Size, Threshold to 2.
    int min_size = 0;
    int max_size = 0;
    int threshold = 2;
};

struct IconTheme {
    std::string name;
    std::vector<std::string> inherits;
    std::vector<IconDirectory> directories;
    // Directory containing this theme's index.theme (and its icon
    // subdirectories) -- e.g. /usr/share/icons/Adwaita or themes/Faenza.
    // Icon files are resolved relative to this, not assumed to live under a
    // fixed "themes/<name>" path.
    std::filesystem::path base_dir;
};

class XdgImageLoader : public IconProvider {
  public:
    explicit XdgImageLoader();
    explicit XdgImageLoader(std::string_view theme_name);

    // Defaults repeated from the interface (see image.hpp) since virtual default arguments bind
    // to the static type of the call, so calls through a concrete XdgImageLoader need it here
    // too.
    auto load(std::string_view icon_name, int size, std::string_view context = "",
              PixelFormat format = detail::default_pixel_format()) -> Icon override;
    // Loads icons, resolving names like the freedesktop icon theme spec:
    //  - the current theme, then its Inherits= chain (recursively), then the
    //    fallback themes (add_fallback_theme), then hicolor;
    //  - in each theme, a directory matching the size exactly first, else the
    //    closest size (a larger icon is preferred to a smaller one);
    //  - if no theme has the name, "-symbolic" variants and then shorter names
    //    ("text-x-python" -> "text-x" -> "text") are tried, and then the
    //    whole lookup again with no context restriction.
    // A raster icon found at another size is scaled to `size`, so callers can
    // rely on getting size x size pixels.

    // Load a theme by name from the search paths (see search_paths()).
    auto set_theme(std::string_view theme_name) -> void;
    // Load a theme directly from `dir` (must contain index.theme), bypassing
    // name-based search entirely -- for a specific theme directory given as
    // an absolute path, or one resolved relative to the app/executable.
    auto set_theme_path(std::filesystem::path const &dir) -> void;
    auto theme_name() const -> std::string_view;

    // Themes searched after the current theme's own Inherits= chain and
    // before hicolor, so icons it lacks still come from a complete theme (a
    // bundled Breeze, say) instead of not at all. Found by name in the search
    // paths; their own Inherits= are followed too. When the current theme
    // fails to load, the fallbacks still answer.
    auto add_fallback_theme(std::string_view theme_name) -> void;
    auto clear_fallback_themes() -> void;

    // The dark counterpart of a theme in the search paths, by the usual naming
    // ("breeze" -> "breeze-dark", "Papirus" -> "Papirus-Dark", "FooDark"), or
    // nullopt when there is none.
    auto dark_variant(std::string_view theme_name) const -> std::optional<std::string>;

    // Adds a directory holding themes (one subdirectory with an index.theme
    // per theme), searched before the user and system ones. An application
    // bundling themes adds its resources directory here, so a bundled theme's
    // Inherits= resolves to other bundled themes on every platform.
    auto add_search_path(std::filesystem::path const &dir) -> void;
    // In lookup order: added paths, $XDG_DATA_HOME/icons, ~/.icons,
    // $XDG_DATA_DIRS/icons, then ./themes (kept for the demos).
    auto search_paths() const -> std::vector<std::filesystem::path>;

    // Names of the themes found in the search paths, sorted, without
    // cursor-only themes (no Directories=) and without hicolor, which is a
    // fallback rather than a theme to pick.
    auto installed_themes() const -> std::vector<std::string>;

    // The file an icon resolves to in the current theme and its fallbacks,
    // without loading it.
    auto icon_path(std::string_view icon_name, int size, std::string_view context = "")
        -> std::optional<std::filesystem::path>;
    // True once set_theme()/the constructor found and parsed an index.theme for
    // the current theme name. False means lookups will fail (no icons load).
    auto theme_loaded() const -> bool { return theme != nullptr; }

  private:
    auto find_icon_path(std::string_view icon_name, int size, std::string_view context)
        -> std::optional<std::string>;
    auto lookup_in_chain(std::string_view icon_name, int size, std::string_view context) const
        -> std::optional<std::string>;
    auto load_theme(std::string_view theme_name) -> std::optional<IconTheme>;
    static auto parse_index_theme(std::string_view path) -> std::optional<IconTheme>;
    auto build_fallback_chain() -> void;

    std::string current_theme;
    std::unique_ptr<IconTheme> theme;
    std::vector<std::filesystem::path> xdg_dirs;
    std::vector<std::filesystem::path> extra_search_paths;
    std::vector<std::string> fallback_theme_names;
    // Inherited themes breadth first, the fallback themes, then hicolor. Built
    // once per change instead of re-reading index.theme files on each miss.
    std::vector<IconTheme> fallback_chain;
};

} // namespace svision3
