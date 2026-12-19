// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Diego Iastrubni <diegoiast@gmail.com>

#include "svision3/xdg_image_loader.hpp"
#include "svision3/desktop.hpp"
#include "svision3/platform.hpp"
#include <algorithm>
#include <array>
#include <charconv>
#include <fstream>
#include <limits>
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

auto XdgImageLoader::add_fallback_theme(std::string_view theme_name) -> void {
    fallback_theme_names.emplace_back(theme_name);
    build_fallback_chain();
}

auto XdgImageLoader::clear_fallback_themes() -> void {
    fallback_theme_names.clear();
    build_fallback_chain();
}

auto XdgImageLoader::dark_variant(std::string_view theme_name) const -> std::optional<std::string> {
    auto base = std::string(theme_name);
    for (auto const &candidate : {base + "-dark", base + "-Dark", base + "Dark"}) {
        for (auto const &dir : search_paths()) {
            auto ec = std::error_code{};
            if (std::filesystem::exists(dir / candidate / "index.theme", ec)) {
                return candidate;
            }
        }
    }
    return std::nullopt;
}

auto XdgImageLoader::build_fallback_chain() -> void {
    fallback_chain.clear();
    if (!theme && fallback_theme_names.empty()) {
        return;
    }
    auto visited = std::set<std::string>{};
    if (theme) {
        visited.insert(current_theme);
    }
    // Breadth first, so a theme's own parents are searched before their
    // parents; the fallback themes (and their parents) come after the whole
    // inherited chain.
    auto expand = [&](std::vector<std::string> pending) {
        for (auto i = size_t{0}; i < pending.size(); i++) {
            auto name = pending[i];
            if (name == "hicolor" || !visited.insert(name).second) {
                continue;
            }
            if (auto loaded = load_theme(name)) {
                pending.insert(pending.end(), loaded->inherits.begin(), loaded->inherits.end());
                fallback_chain.push_back(std::move(*loaded));
            }
        }
    };
    if (theme) {
        expand(theme->inherits);
    }
    expand(fallback_theme_names);
    // hicolor is always last, as the spec requires, even when a theme lists it.
    if (current_theme != "hicolor") {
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

namespace {

auto lowercase(std::string_view text) -> std::string {
    auto out = std::string(text);
    std::transform(out.begin(), out.end(), out.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return out;
}

auto trim(std::string_view text) -> std::string_view {
    while (!text.empty() && (text.front() == ' ' || text.front() == '\t' || text.front() == '\r')) {
        text.remove_prefix(1);
    }
    while (!text.empty() && (text.back() == ' ' || text.back() == '\t' || text.back() == '\r')) {
        text.remove_suffix(1);
    }
    return text;
}

auto split_list(std::string_view value) -> std::vector<std::string> {
    auto items = std::vector<std::string>{};
    while (!value.empty()) {
        auto comma = value.find(',');
        auto item = trim(value.substr(0, comma));
        if (!item.empty()) {
            items.emplace_back(item);
        }
        if (comma == std::string_view::npos) {
            break;
        }
        value.remove_prefix(comma + 1);
    }
    return items;
}

// A malformed number makes the key count as absent instead of throwing.
auto parse_int(std::string_view value, int fallback) -> int {
    auto result = 0;
    auto const [ptr, ec] = std::from_chars(value.data(), value.data() + value.size(), result);
    return ec == std::errc{} ? result : fallback;
}

// DirectoryMatchesSize from the spec.
auto matches_size(IconDirectory const &dir, int size, int scale) -> bool {
    if (dir.scale != scale) {
        return false;
    }
    if (dir.type == "fixed") {
        return dir.size == size;
    }
    if (dir.type == "scalable") {
        return dir.min_size <= size && size <= dir.max_size;
    }
    return dir.size - dir.threshold <= size && size <= dir.size + dir.threshold;
}

// DirectorySizeDistance from the spec, in device pixels, except that a
// directory with icons too small costs extra: scaling up blurs, scaling down
// doesn't, so a 32px icon beats a 15px one for a 16px request.
auto size_distance(IconDirectory const &dir, int size, int scale) -> int {
    auto wanted = size * scale;
    auto low = dir.size * dir.scale;
    auto high = low;
    if (dir.type == "scalable") {
        low = dir.min_size * dir.scale;
        high = dir.max_size * dir.scale;
    } else if (dir.type == "threshold") {
        low = (dir.size - dir.threshold) * dir.scale;
        high = (dir.size + dir.threshold) * dir.scale;
    }
    if (wanted < low) {
        return low - wanted;
    }
    if (wanted > high) {
        return 1000 + (wanted - high);
    }
    return 0;
}

// LookupIcon from the spec, for one theme: an exact size match wins, else the
// closest. Fixed-size directories try PNG first (drawn for that size),
// scalable ones SVG first.
auto lookup_in_theme(IconTheme const &theme, std::string_view name, int size,
                     std::string_view context) -> std::optional<std::string> {
    auto context_lower = lowercase(context);
    auto best_path = std::string{};
    auto best_distance = std::numeric_limits<int>::max();
    for (auto const &dir : theme.directories) {
        if (!context.empty() && lowercase(dir.context) != context_lower) {
            continue;
        }
        auto exact = matches_size(dir, size, 1);
        auto distance = exact ? 0 : size_distance(dir, size, 1);
        if (!exact && distance >= best_distance) {
            continue;
        }
        auto extensions =
            dir.type == "scalable" ? std::array{".svg", ".png"} : std::array{".png", ".svg"};
        for (auto const *extension : extensions) {
            auto path = theme.base_dir / dir.path / (std::string(name) + extension);
            auto ec = std::error_code{};
            if (std::filesystem::exists(path, ec)) {
                if (exact) {
                    return path.string();
                }
                best_distance = distance;
                best_path = path.string();
                break;
            }
        }
    }
    return best_path.empty() ? std::nullopt : std::make_optional(best_path);
}

// The names tried for one request, in order: the name itself, its -symbolic
// variant (modern themes like Adwaita ship many icons only that way), then
// each shorter name the spec's fallback allows ("a-b-c" -> "a-b" -> "a").
// A -symbolic request only falls back to other -symbolic names.
auto candidate_names(std::string_view icon_name) -> std::vector<std::string> {
    constexpr auto suffix = std::string_view{"-symbolic"};
    auto symbolic = icon_name.ends_with(suffix);
    auto base = symbolic ? icon_name.substr(0, icon_name.size() - suffix.size()) : icon_name;
    auto names = std::vector<std::string>{};
    while (!base.empty()) {
        if (symbolic) {
            names.push_back(std::string(base) + std::string(suffix));
        } else {
            names.emplace_back(base);
            names.push_back(std::string(base) + std::string(suffix));
        }
        auto dash = base.rfind('-');
        if (dash == std::string_view::npos) {
            break;
        }
        base = base.substr(0, dash);
    }
    return names;
}

// Straight-alpha RGBA/BGRA resampling to `width` x `height`, averaging in
// premultiplied space so transparent pixels don't darken the edges. Each
// destination pixel averages the source pixels its footprint covers (a box
// filter, good for the usual downscale); upscaling degrades to nearest.
auto resample(ImageData const &source, int width, int height) -> std::shared_ptr<ImageData> {
    auto out = std::make_shared<ImageData>();
    out->width = width;
    out->height = height;
    out->channels = 4;
    out->format = source.format;
    out->pixels.resize(static_cast<size_t>(width) * static_cast<size_t>(height) * 4);
    auto x_ratio = static_cast<double>(source.width) / width;
    auto y_ratio = static_cast<double>(source.height) / height;
    for (auto y = 0; y < height; y++) {
        auto sy0 = static_cast<int>(y * y_ratio);
        auto sy1 = std::max(sy0 + 1, static_cast<int>((y + 1) * y_ratio));
        sy1 = std::min(sy1, source.height);
        for (auto x = 0; x < width; x++) {
            auto sx0 = static_cast<int>(x * x_ratio);
            auto sx1 = std::max(sx0 + 1, static_cast<int>((x + 1) * x_ratio));
            sx1 = std::min(sx1, source.width);
            auto sum = std::array<double, 4>{};
            auto count = 0;
            for (auto sy = sy0; sy < sy1; sy++) {
                for (auto sx = sx0; sx < sx1; sx++) {
                    auto const *p =
                        &source.pixels[(static_cast<size_t>(sy) * source.width + sx) * 4];
                    auto alpha = p[3] / 255.0;
                    sum[0] += p[0] * alpha;
                    sum[1] += p[1] * alpha;
                    sum[2] += p[2] * alpha;
                    sum[3] += p[3];
                    count++;
                }
            }
            auto *q = &out->pixels[(static_cast<size_t>(y) * width + x) * 4];
            auto alpha_sum = sum[3] / 255.0;
            for (auto c = 0; c < 3; c++) {
                q[c] = alpha_sum > 0
                           ? static_cast<uint8_t>(std::clamp(sum[c] / alpha_sum, 0.0, 255.0) + 0.5)
                           : 0;
            }
            q[3] = static_cast<uint8_t>(sum[3] / count + 0.5);
        }
    }
    return out;
}

} // namespace

auto XdgImageLoader::parse_index_theme(std::string_view path) -> std::optional<IconTheme> {
    auto file = std::ifstream(std::string(path), std::ios::binary);
    if (!file.is_open()) {
        return std::nullopt;
    }
    auto buffer = std::stringstream{};
    buffer << file.rdbuf();
    auto text = buffer.str();

    auto t = IconTheme{};
    t.name = std::string(path);

    struct Section {
        IconDirectory dir;
        bool has_min = false;
        bool has_max = false;
    };
    auto sections = std::vector<Section>{};
    auto listed = std::vector<std::string>{};
    auto has_directories_key = false;
    auto in_icon_theme = false;
    Section *current = nullptr;

    auto lines = std::string_view(text);
    while (!lines.empty()) {
        auto pos = lines.find('\n');
        auto line = trim(lines.substr(0, pos));
        lines = pos == std::string_view::npos ? std::string_view{} : lines.substr(pos + 1);
        if (line.empty() || line.front() == '#') {
            continue;
        }
        if (line.front() == '[' && line.back() == ']') {
            auto name = line.substr(1, line.size() - 2);
            in_icon_theme = name == "Icon Theme";
            current = nullptr;
            if (!in_icon_theme) {
                sections.push_back({});
                current = &sections.back();
                current->dir.path = std::string(name);
            }
            continue;
        }
        auto eq = line.find('=');
        if (eq == std::string_view::npos) {
            continue;
        }
        auto key = trim(line.substr(0, eq));
        auto value = trim(line.substr(eq + 1));

        if (in_icon_theme) {
            if (key == "Name") {
                t.name = value;
            } else if (key == "Inherits") {
                t.inherits = split_list(value);
            } else if (key == "Directories" || key == "ScaledDirectories") {
                has_directories_key = true;
                auto more = split_list(value);
                listed.insert(listed.end(), more.begin(), more.end());
            }
        } else if (current) {
            auto &dir = current->dir;
            if (key == "Size") {
                dir.size = parse_int(value, 0);
            } else if (key == "Scale") {
                dir.scale = std::max(1, parse_int(value, 1));
            } else if (key == "Context") {
                dir.context = value;
            } else if (key == "Type") {
                dir.type = lowercase(value);
            } else if (key == "MinSize") {
                dir.min_size = parse_int(value, 0);
                current->has_min = true;
            } else if (key == "MaxSize") {
                dir.max_size = parse_int(value, 0);
                current->has_max = true;
            } else if (key == "Threshold") {
                dir.threshold = parse_int(value, 2);
            }
        }
    }

    // Only the directories Directories= / ScaledDirectories= list are part of
    // the theme. A theme without the key (seen in hand-made ones) gets every
    // section that has a Size.
    auto is_listed = [&](std::string const &name) {
        return !has_directories_key ||
               std::find(listed.begin(), listed.end(), name) != listed.end();
    };
    for (auto &section : sections) {
        auto &dir = section.dir;
        if (dir.size <= 0 || !is_listed(dir.path)) {
            continue;
        }
        if (dir.type != "fixed" && dir.type != "scalable") {
            dir.type = "threshold";
        }
        if (!section.has_min) {
            dir.min_size = dir.size;
        }
        if (!section.has_max) {
            dir.max_size = dir.size;
        }
        t.directories.push_back(dir);
    }
    return t;
}

auto XdgImageLoader::lookup_in_chain(std::string_view icon_name, int size,
                                     std::string_view context) const -> std::optional<std::string> {
    if (theme) {
        if (auto found = lookup_in_theme(*theme, icon_name, size, context)) {
            return found;
        }
    }
    for (auto const &fallback : fallback_chain) {
        if (auto found = lookup_in_theme(fallback, icon_name, size, context)) {
            return found;
        }
    }
    return std::nullopt;
}

auto XdgImageLoader::find_icon_path(std::string_view icon_name, int size, std::string_view context)
    -> std::optional<std::string> {
    if (!theme && fallback_chain.empty()) {
        return std::nullopt;
    }
    // The spec searches the whole chain for one name before trying the next.
    // Contexts are not part of the spec; themes disagree on some (Adwaita
    // keeps inode-directory in mimetypes, Yaru in places), so a context only
    // narrows the first pass.
    auto names = candidate_names(icon_name);
    for (auto const &name : names) {
        if (auto found = lookup_in_chain(name, size, context)) {
            return found;
        }
    }
    if (!context.empty()) {
        for (auto const &name : names) {
            if (auto found = lookup_in_chain(name, size, "")) {
                return found;
            }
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

    auto const &path = *path_opt;
    // SVG is XML-based. Use the SVG loader for all SVG files.
    if (path.ends_with(".svg")) {
        return detail::current_platform()->get_svg_loader()->load_svg(path, size, size, format);
    }
    // Fallback to raster loader (STB) for everything else (PNG, etc.)
    auto icon = detail::current_platform()->get_image_loader()->load(path, format);
    // The closest directory may hold another size (or an @2x file): scale it,
    // keeping the aspect ratio, so a 16px request draws 16px wide.
    if (icon && icon->channels == 4 && size > 0 && icon->width > 0 && icon->height > 0 &&
        std::max(icon->width, icon->height) != size) {
        auto longest = std::max(icon->width, icon->height);
        auto width = std::max(1, icon->width * size / longest);
        auto height = std::max(1, icon->height * size / longest);
        icon = resample(*icon, width, height);
    }
    return icon;
}

} // namespace svision3
