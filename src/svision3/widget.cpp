// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Diego Iastrubni <diegoiast@gmail.com>

#include "svision3/widget.hpp"
#include "svision3/platform.hpp"
#include "svision3/theme.hpp"
#include "svision3/window.hpp"
#include <nlohmann/json.hpp>
#include <spdlog/spdlog.h>

namespace svision3 {

bool Widget::debug_show_frames = false;
bool Widget::debug_show_inspector = false;

void Widget::invalidate_layout() {
    state.layout_dirty = true;
    spdlog::trace("Widget layout invalidated: {}",
                  state.tooltip.empty() ? "anonymous" : state.tooltip);
    if (parent_) {
        parent_->invalidate_layout();
    }
    if (window_) {
        window_->request_redraw("layout");
    }
}

Widget &Widget::set_layout_dirty(bool dirty) {
    state.layout_dirty = dirty;
    return *this;
}

Widget &Widget::set_focusable(bool f) {
    state.focusable = f;
    return *this;
}

bool Widget::is_effectively_visible() const {
    if (!is_visible()) {
        return false;
    }
    if (parent_) {
        return parent_->is_effectively_visible();
    }
    return true;
}

void Widget::on_theme_changed() { invalidate_layout(); }

Widget &Widget::set_enabled(bool e) {
    if (state.enabled == e) {
        return *this;
    }
    state.enabled = e;
    if (window_) {
        window_->request_redraw("property change (enabled)");
    }
    return *this;
}

Widget &Widget::set_focused(bool focused) {
    if (focused == state.focused) {
        return *this;
    }
    state.focused = focused;
    if (window_) {
        window_->request_redraw("proper change (focused)");
    }
    return *this;
}

Widget &Widget::set_visible(bool v) {
    if (is_visible() == v) {
        return *this;
    }
    state.visible = v;
    invalidate_layout();
    return *this;
}

Widget &Widget::set_tooltip(std::string text) {
    if (state.tooltip == text) {
        return *this;
    }
    state.tooltip = std::move(text);
    if (window_ && is_effectively_visible()) {
        window_->request_redraw("property change (tooltip)");
    }
    return *this;
}

void Widget::set_markdown_tooltip(std::string markdown) {
    state.tooltip = std::move(markdown);
    state.tooltip_markdown = true;
}

Widget &Widget::set_on_top(bool v) {
    state.on_top = v;
    return *this;
}

Widget &Widget::set_background_color(std::optional<Color> c) {
    background_color_ = c;
    if (window_) {
        window_->request_redraw("background color");
    }
    return *this;
}

Widget &Widget::set_frame(bool enabled, bool sunken) {
    has_frame_ = enabled;
    frame_sunken_ = sunken;
    return *this;
}

float Widget::content_inset() const {
    return has_frame_ ? Theme::current().style.frame_inset() : 0.0f;
}

void Widget::paint_background(Painter &painter) {
    if (has_frame_) {
        auto const &pal = Theme::current().palette;
        auto local = Rect{0, 0, rect_.width, rect_.height};
        auto border = state.focused ? pal.accent : pal.border;
        painter.draw_filled_frame(local, pal.base, border, pal, frame_sunken_);
    } else if (background_color_) {
        painter.fill_rect({0, 0, rect_.width, rect_.height}, *background_color_);
    }
}

auto Widget::dispatch_mouse_event(Widget *w, MouseEvent const &event) -> bool {
    auto local_ev = event;
    local_ev.position.x -= w->rect().x;
    local_ev.position.y -= w->rect().y;
    return w->handle_mouse(local_ev);
}

auto Widget::map_to_window(Point p) const -> Point {
    auto r = Point{p.x + rect_.x, p.y + rect_.y};
    if (parent_) {
        return parent_->map_to_window(r);
    }
    return r;
}

auto Widget::map_from_window(Point p) const -> Point {
    auto r = p;
    if (parent_) {
        r = parent_->map_from_window(p);
    }
    return {r.x - rect_.x, r.y - rect_.y};
}

void Widget::draw(Painter &painter) {
    if (!is_visible()) {
        return;
    }
    painter.push_clip(rect_);
    painter.push_translation({rect_.x, rect_.y});

    paint_background(painter);

    auto fi = content_inset();
    auto cr = 0.0f;
    if (has_frame_) {
        auto max_r = std::min(rect_.width - 2.0f * fi, rect_.height - 2.0f * fi) / 2.0f;
        cr = std::max(0.0f, std::min(Theme::current().style.corner_radius, max_r) - fi);
    }
    auto has_inner_clip = (fi > 0.0f || cr > 0.0f);
    if (has_inner_clip) {
        painter.push_clip({fi, fi, rect_.width - 2.0f * fi, rect_.height - 2.0f * fi}, cr);
    }

    paint(painter);

    if (has_inner_clip) {
        painter.pop_clip();
    }
    painter.pop_translation();
    painter.pop_clip();
}

bool Widget::dispatch_own_command(KeyEvent const &event) {
    for (auto const &cmd : commands_) {
        if (cmd->matches_key_event(event)) {
            cmd->execute();
            return true;
        }
    }
    return false;
}

bool Widget::dispatch_key_event(KeyEvent const &event) {
    for (auto const &cmd : commands_) {
        if (cmd->matches_key_event(event)) {
            cmd->execute();
            return true;
        }
    }

    if (state.focused || state.non_focus_input) {
        return handle_key(event);
    }

    return false;
}

Size Widget::measure_text(std::string_view text, float font_size, FontFamily font, bool bold,
                          bool italic) const {
    // FIXME: use the painter or something? I don't like accsing the rasterizer from platform
    if (auto *p = detail::current_platform()) {
        return p->measure_text(text, font_size, font, bold, italic);
    }
    return {};
}

Painter::FontMetrics Widget::font_metrics(float font_size, FontFamily font) const {
    // FIXME: use the painter or something? I don't like accsing the rasterizer from platform
    if (auto *p = detail::current_platform()) {
        return p->font_metrics(font_size, font);
    }
    return {};
}

nlohmann::json Widget::to_json() const {
    nlohmann::json j;
    j["type"] = class_name();
    j["rect"] = {rect_.x, rect_.y, rect_.width, rect_.height};
    j["visible"] = state.visible;
    j["enabled"] = state.enabled;
    j["focused"] = state.focused;
    j["focusable"] = state.focusable;
    j["on_top"] = state.on_top;
    return j;
}

void Widget::from_json(nlohmann::json const &j) {
    if (j.contains("rect")) {
        auto r = j["rect"];
        set_rect({r[0], r[1], r[2], r[3]});
    }
    if (j.contains("visible")) {
        set_visible(j["visible"]);
    }
    if (j.contains("enabled")) {
        set_enabled(j["enabled"]);
    }
    if (j.contains("focusable")) {
        set_focusable(j["focusable"]);
    }
    if (j.contains("focused")) {
        set_focused(j["focused"]);
    }
    if (j.contains("on_top")) {
        set_on_top(j["on_top"]);
    }
}

} // namespace svision3
