// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Diego Iastrubni <diegoiast@gmail.com>

#include "svision3/xdg_image_loader.hpp"
#include "svision3/desktop.hpp"
#include "svision3/platform.hpp"
#include <algorithm>
#include <fstream>
#include <set>
#include <spdlog/fmt/fmt.h>
#include <spdlog/spdlog.h>
#include <sstream>

namespace svision3 {

XdgImageLoader::XdgImageLoader() {
    auto xdg_str = std::getenv("XDG_DATA_DIRS");
    if (xdg_str) {
        std::string_view sv(xdg_str);
        while (!sv.empty()) {
            auto pos = sv.find(':');
            if (pos == std::string_view::npos) {
                xdg_dirs.emplace_back(sv);
                break;
            } else {
                xdg_dirs.emplace_back(sv.substr(0, pos));
                sv = sv.substr(pos + 1);
            }
        }
    }
    if (xdg_dirs.empty()) {
        xdg_dirs.emplace_back("/usr/share");
        xdg_dirs.emplace_back("/usr/local/share");
    }
}

XdgImageLoader::XdgImageLoader(std::string_view theme_name) : XdgImageLoader() {
    set_theme(theme_name);
}

auto XdgImageLoader::set_theme(std::string_view theme_name) -> void {
    current_theme = theme_name;
    auto t = load_theme(current_theme);
    if (t) {
        theme = std::make_unique<IconTheme>(std::move(*t));
    } else {
        theme.reset();
    }
    build_fallback_chain();
}

auto XdgImageLoader::add_search_path(std::filesystem::path const &dir) -> void {
    extra_search_paths.push_back(dir);
    build_fallback_chain();
}

auto XdgImageLoader::search_paths() const -> std::vector<std::filesystem::path> {
    auto paths = extra_search_paths;
    if (auto const *data_home = std::getenv("XDG_DATA_HOME"); data_home && *data_home) {
        paths.push_back(std::filesystem::path(data_home) / "icons");
    } else {
        paths.push_back(Desktop::home_dir() / ".local" / "share" / "icons");
    }
    paths.push_back(Desktop::home_dir() / ".icons");
    for (auto const &dir : xdg_dirs) {
        paths.push_back(dir / "icons");
    }
    paths.push_back("themes");
    return paths;
}

auto XdgImageLoader::installed_themes() const -> std::vector<std::string> {
    auto names = std::set<std::string>{};
    for (auto const &base : search_paths()) {
        auto ec = std::error_code{};
        for (auto it = std::filesystem::directory_iterator(base, ec);
             !ec && it != std::filesystem::directory_iterator{}; it.increment(ec)) {
            auto name = it->path().filename().string();
            if (name == "hicolor" || names.contains(name)) {
                continue;
            }
            auto index = it->path() / "index.theme";
            if (!std::filesystem::exists(index, ec)) {
                continue;
            }
            auto parsed = parse_index_theme(index.string());
            if (parsed && !parsed->directories.empty()) {
                names.insert(name);
            }
        }
    }
    return {names.begin(), names.end()};
}

auto XdgImageLoader::icon_path(std::string_view icon_name, int size, std::string_view context)
    -> std::optional<std::filesystem::path> {
    auto path = find_icon_path(icon_name, size, context);
    if (!path) {
        return std::nullopt;
    }
    return std::filesystem::path(*path);
}

auto XdgImageLoader::build_fallback_chain() -> void {
    fallback_chain.clear();
    if (!theme) {
        return;
    }
    auto visited = std::set<std::string>{current_theme};
    auto pending = theme->inherits;
    // Breadth first, so a theme's own parents are searched before their parents.
    for (auto i = size_t{0}; i < pending.size(); i++) {
        auto name = pending[i];
        if (!visited.insert(name).second) {
            continue;
        }
        if (auto inherited = load_theme(name)) {
            pending.insert(pending.end(), inherited->inherits.begin(), inherited->inherits.end());
            fallback_chain.push_back(std::move(*inherited));
        }
    }
    if (!visited.contains("hicolor")) {
        if (auto hicolor = load_theme("hicolor")) {
            fallback_chain.push_back(std::move(*hicolor));
        }
    }
}

auto XdgImageLoader::set_theme_path(std::filesystem::path const &dir) -> void {
    auto index_path = dir / "index.theme";
    auto t = parse_index_theme(index_path.string());
    if (t) {
        t->name = dir.filename().string();
        t->base_dir = dir;
        current_theme = t->name;
        theme = std::make_unique<IconTheme>(std::move(*t));
        spdlog::info("XdgImageLoader: loading theme '{}' from {}", current_theme,
                     std::filesystem::absolute(index_path).string());
    } else {
        current_theme.clear();
        theme.reset();
        spdlog::warn("XdgImageLoader: could not load theme from {}",
                     std::filesystem::absolute(index_path).string());
    }
    build_fallback_chain();
}

auto XdgImageLoader::theme_name() const -> std::string_view { return current_theme; }

auto XdgImageLoader::load_theme(std::string_view theme_name) -> std::optional<IconTheme> {
    for (auto const &base : search_paths()) {
        auto theme_dir = base / std::filesystem::path(theme_name);
        auto theme_path = theme_dir / "index.theme";
        auto ec = std::error_code{};
        if (!std::filesystem::exists(theme_path, ec)) {
            continue;
        }
        auto t = parse_index_theme(theme_path.string());
        if (t) {
            spdlog::info("XdgImageLoader: loading theme '{}' from {}", theme_name,
                         std::filesystem::absolute(theme_path).string());
            t->name = theme_name;
            t->base_dir = theme_dir;
            return t;
        }
    }
    return std::nullopt;
}

auto XdgImageLoader::parse_index_theme(std::string_view path) -> std::optional<IconTheme> {
    std::ifstream file(std::string(path), std::ios::binary);
    if (!file.is_open()) {
        return std::nullopt;
    }

    std::stringstream buffer;
    buffer << file.rdbuf();
    std::string text = buffer.str();

    IconTheme t;
    t.name = std::string(path);

    auto lines = std::string_view(text);
    bool in_icon_theme = false;
    IconDirectory current_dir;

    while (!lines.empty()) {
        auto pos = lines.find('\n');
        auto line = (pos == std::string_view::npos) ? lines : lines.substr(0, pos);
        if (pos != std::string_view::npos) {
            lines = lines.substr(pos + 1);
        } else {
            lines = {};
        }

        while (!line.empty() && (line.front() == ' ' || line.front() == '\t')) {
            line = line.substr(1);
        }
        if (line.empty() || line.front() == '#') {
            continue;
        }

        if (line == "[Icon Theme]") {
            in_icon_theme = true;
            continue;
        }

        if (line.front() == '[' && line.back() == ']') {
            in_icon_theme = false;
            if (!current_dir.path.empty() && current_dir.size > 0) {
                t.directories.push_back(current_dir);
            }
            current_dir = {};
            current_dir.path = std::string(line.substr(1, line.size() - 2));
            continue;
        }

        auto eq_pos = line.find('=');
        if (eq_pos == std::string_view::npos) {
            continue;
        }

        auto key = line.substr(0, eq_pos);
        auto value = line.substr(eq_pos + 1);

        while (!key.empty() && (key.back() == ' ' || key.back() == '\t')) {
            key = key.substr(0, key.size() - 1);
        }
        while (!value.empty() && (value.front() == ' ' || value.front() == '\t')) {
            value = value.substr(1);
        }

        if (in_icon_theme) {
            if (key == "Name") {
                t.name = value;
            } else if (key == "Inherits") {
                std::string_view v(value);
                while (!v.empty()) {
                    auto comma = v.find(',');
                    if (comma == std::string_view::npos) {
                        if (!v.empty()) {
                            t.inherits.push_back(std::string(v));
                        }
                        break;
                    } else {
                        t.inherits.push_back(std::string(v.substr(0, comma)));
                        v = v.substr(comma + 1);
                        while (!v.empty() && v.front() == ' ') {
                            v = v.substr(1);
                        }
                    }
                }
            }
        } else {
            if (key == "Size") {
                current_dir.size = std::stoi(std::string(value));
            } else if (key == "Context") {
                current_dir.context = value;
            } else if (key == "Type") {
                current_dir.type = value;
            } else if (key == "MinSize") {
                current_dir.min_size = std::stoi(std::string(value));
            } else if (key == "MaxSize") {
                current_dir.max_size = std::stoi(std::string(value));
            }
        }
    }

    if (!current_dir.path.empty() && current_dir.size > 0) {
        t.directories.push_back(current_dir);
    }

    return t;
}

auto XdgImageLoader::find_icon_path(std::string_view icon_name, int size, std::string_view context)
    -> std::optional<std::string> {
    if (!theme) {
        return std::nullopt;
    }

    auto search_theme = [&](const IconTheme &t,
                            std::string_view name) -> std::optional<std::string> {
        std::string best_path;
        int best_score = std::numeric_limits<int>::max();

        auto context_lower = std::string(context);
        std::transform(context_lower.begin(), context_lower.end(), context_lower.begin(),
                       [](unsigned char c) { return std::tolower(c); });

        for (const auto &dir : t.directories) {
            auto dir_context_lower = dir.context;
            std::transform(dir_context_lower.begin(), dir_context_lower.end(),
                           dir_context_lower.begin(),
                           [](unsigned char c) { return std::tolower(c); });

            if (!context.empty() && dir_context_lower != context_lower) {
                continue;
            }

            int score = std::numeric_limits<int>::max();
            std::string ext = ".png";

            if (dir.type == "scalable") {
                if (size >= dir.min_size && size <= dir.max_size) {
                    score = 0;
                    ext = ".svg";
                } else {
                    continue;
                }
            } else {
                if (dir.size == size) {
                    score = 0;
                } else if (dir.size > size) {
                    // Prefer smallest larger icon (downscaling)
                    score = dir.size - size;
                } else {
                    // Upscaling is much less preferred
                    score = 1000 + (size - dir.size);
                }
            }

            if (score < best_score ||
                (score == best_score && dir.type != "scalable" && !best_path.empty())) {
                auto base = t.base_dir / dir.path;
                static const std::vector<std::string> extensions = {".svg", ".png"};

                std::string current_path;
                for (const auto &ext : extensions) {
                    auto icon_path = base / (std::string(name) + ext);
                    if (std::filesystem::exists(icon_path)) {
                        current_path = icon_path.string();
                        break;
                    }
                }

                if (!current_path.empty()) {
                    best_score = score;
                    best_path = current_path;
                }

                if (best_score == 0 && dir.type != "scalable" && !best_path.empty()) {
                    break;
                }
            }
        }
        return best_path.empty() ? std::nullopt : std::make_optional(best_path);
    };

    // Try `name` across this theme and its fallbacks (inherited themes, hicolor).
    auto search_name = [&](std::string_view name) -> std::optional<std::string> {
        if (auto result = search_theme(*theme, name)) {
            return result;
        }
        for (auto const &fallback : fallback_chain) {
            if (auto result = search_theme(fallback, name)) {
                return result;
            }
        }
        return std::nullopt;
    };

    if (auto result = search_name(icon_name)) {
        return result;
    }

    // Many modern themes (e.g. Adwaita) only ship "-symbolic" variants of
    // action/status icons, dropping the plain full-color name entirely.
    if (!icon_name.ends_with("-symbolic")) {
        if (auto result = search_name(std::string(icon_name) + "-symbolic")) {
            return result;
        }
    }

    return std::nullopt;
}

auto XdgImageLoader::load(std::string_view icon_name, int size, std::string_view context,
                          PixelFormat format) -> Icon {
    auto path_opt = find_icon_path(icon_name, size, context);
    if (!path_opt) {
        return nullptr;
    }

    std::string path = *path_opt;
    // SVG is XML-based. Use the SVG loader for all SVG files.
    if (path.ends_with(".svg")) {
        return detail::current_platform()->get_svg_loader()->load_svg(path, size, size, format);
    }
    // Fallback to raster loader (STB) for everything else (PNG, etc.)
    auto loader = detail::current_platform()->get_image_loader();
    return loader->load(path, format);
}

} // namespace svision3
