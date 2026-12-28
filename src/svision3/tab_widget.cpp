// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Diego Iastrubni <diegoiast@gmail.com>

#include "svision3/tab_widget.hpp"
#include "svision3/button.hpp"
#include "svision3/layout.hpp"
#include "svision3/theme.hpp"
#include "svision3/widget_loader.hpp"
#include "svision3/window.hpp"
#include <algorithm>
#include <nlohmann/json.hpp>
#include <spdlog/spdlog.h>

namespace svision3 {

nlohmann::json TabWidget::to_json() const {
    auto j = Widget::to_json();
    j["current"] = current_;
    j["orientation"] = static_cast<int>(orientation_);
    j["tabs_closable"] = tabs_closable_;
    j["tabs_movable"] = tabs_movable_;
    j["min_tab_width"] = min_tab_width_;
    j["tab_bar_auto_hide"] = tab_bar_auto_hide_;
    nlohmann::json tabs = nlohmann::json::array();
    auto const &items = content_layout_->items();
    for (auto i = 0; i < static_cast<int>(tabs_.size()); i++) {
        nlohmann::json t;
        t["title"] = tabs_[i].title;
        t["closable"] = tabs_[i].closable;
        if (i < static_cast<int>(items.size())) {
            t["content"] = items[i]->to_json();
        }
        tabs.push_back(t);
    }
    j["tabs"] = tabs;
    if (leading_widget_) {
        j["leading_widget"] = leading_widget_->to_json();
    }
    if (trailing_widget_) {
        j["trailing_widget"] = trailing_widget_->to_json();
    }
    return j;
}

void TabWidget::from_json(nlohmann::json const &j) {
    Widget::from_json(j);
    if (j.contains("orientation")) {
        auto o = j["orientation"];
        if (o.is_number()) {
            set_orientation(static_cast<TabOrientation>(o.get<int>()));
        } else {
            spdlog::error("TabWidget: orientation expected number, got: {}", o.dump());
        }
    }
    if (j.contains("tabs_closable")) {
        set_tabs_closable(j["tabs_closable"]);
    }
    if (j.contains("tabs_movable")) {
        set_tabs_movable(j["tabs_movable"]);
    }
    if (j.contains("min_tab_width")) {
        set_min_tab_width(j["min_tab_width"]);
    }
    if (j.contains("tab_bar_auto_hide")) {
        set_tab_bar_auto_hide(j["tab_bar_auto_hide"]);
    }
    if (j.contains("current")) {
        set_current(j["current"]);
    }
    if (j.contains("leading_widget")) {
        auto w = WidgetLoader::instance().create_widget(j["leading_widget"]);
        if (w) {
            set_leading_widget(std::move(w));
        }
    }
    if (j.contains("trailing_widget")) {
        auto w = WidgetLoader::instance().create_widget(j["trailing_widget"]);
        if (w) {
            set_trailing_widget(std::move(w));
        }
    }
}

TabWidget::TabWidget() {
    state.focusable = false;
    state.non_focus_input = true;

    content_layout_ = std::make_unique<StackedLayout>();
    content_layout_->set_parent(this);

    prev_button_ = std::make_unique<Button>("<");
    prev_button_->set_flat(true);
    prev_button_->on_click = [this]() { scroll_by(-100); };
    prev_button_->set_parent(this);

    next_button_ = std::make_unique<Button>(">");
    next_button_->set_flat(true);
    next_button_->on_click = [this]() { scroll_by(100); };
    next_button_->set_parent(this);
}

std::weak_ptr<Widget> TabWidget::add_tab(std::string title, std::shared_ptr<Widget> content,
                                         bool closable) {
    return insert_tab(static_cast<int>(tabs_.size()), std::move(title), std::move(content),
                      closable);
}

std::weak_ptr<Widget> TabWidget::insert_tab(int index, std::string title,
                                            std::shared_ptr<Widget> content, bool closable) {
    if (!content) {
        return {};
    }
    index = std::clamp(index, 0, static_cast<int>(tabs_.size()));
    auto was_hidden = is_tab_bar_hidden();
    auto had_tabs = !tabs_.empty();
    auto ref = content_layout_->insert_widget(index, std::move(content));
    tabs_.insert(tabs_.begin() + index, {.title = std::move(title), .closable = closable});

    // The current tab keeps being current: inserting before it only renumbers it.
    auto current_shifted = had_tabs && index <= current_;
    if (current_shifted) {
        current_++;
    }
    if (rect_.width > 0 || rect_.height > 0) {
        layout_content();
    }
    update_tab_bar_visibility(was_hidden);
    if (window_) {
        window_->request_redraw("tab inserted");
    }
    if (current_shifted) {
        notify_current_changed(current_);
    }
    return ref;
}

void TabWidget::swap_adjacent_tabs(int a, int b) {
    std::swap(tabs_[a], tabs_[b]);
    content_layout_->swap_widgets(a, b);
    if (current_ == a) {
        current_ = b;
    } else if (current_ == b) {
        current_ = a;
    }
}

TabWidget &TabWidget::move_tab(int from, int to) {
    auto count = static_cast<int>(tabs_.size());
    if (from < 0 || from >= count) {
        return *this;
    }
    to = std::clamp(to, 0, count - 1);
    if (from == to) {
        return *this;
    }
    auto old_current = current_;
    auto step = from < to ? 1 : -1;
    for (auto i = from; i != to; i += step) {
        swap_adjacent_tabs(i, i + step);
    }
    layout_content();
    scroll_to_tab(current_);
    if (window_) {
        window_->request_redraw("tab moved");
    }
    tab_moved_.emit(from, to);
    if (current_ != old_current) {
        notify_current_changed(current_);
    }
    return *this;
}

Subscription TabWidget::on_tab_moved(std::function<void(int from, int to)> callback) {
    return tab_moved_.connect(std::move(callback));
}

void TabWidget::update_tab_bar_visibility(bool was_hidden) {
    // Showing or hiding the bar changes size_hint(), so ancestors must re-measure.
    if (was_hidden != is_tab_bar_hidden()) {
        invalidate_layout();
    }
}

TabWidget &TabWidget::set_tab_bar_auto_hide(bool auto_hide) {
    if (tab_bar_auto_hide_ == auto_hide) {
        return *this;
    }
    auto was_hidden = is_tab_bar_hidden();
    tab_bar_auto_hide_ = auto_hide;
    update_tab_bar_visibility(was_hidden);
    return *this;
}

Subscription TabWidget::on_current_changed(std::function<void(int index)> callback) {
    return current_changed_.connect(std::move(callback));
}

void TabWidget::notify_current_changed(int index) { current_changed_.emit(index); }

TabWidget &TabWidget::remove_tab(int index) {
    if (index < 0 || index >= static_cast<int>(tabs_.size())) {
        return *this;
    }
    // The window keeps raw pointers into this tab's content, which is about to be
    // destroyed. Drop them before it goes.
    if (window_) {
        window_->forget_widget(get_widget(index));
    }
    auto was_hidden = is_tab_bar_hidden();
    tabs_.erase(tabs_.begin() + index);
    content_layout_->remove_widget(index);
    current_ = content_layout_->current();

    layout_content();
    update_tab_bar_visibility(was_hidden);
    focus_content();
    if (window_) {
        window_->request_redraw("tab removed");
    }
    // Unconditionally, not just when the index moved: removing the tab at the
    // current index leaves the number alone but puts a different widget behind it,
    // which is exactly what the listeners care about.
    notify_current_changed(current_);
    return *this;
}

std::string TabWidget::get_tab_title(int index) const {
    if (index < 0 || index >= static_cast<int>(tabs_.size())) {
        return {};
    }
    return tabs_[index].title;
}

TabWidget &TabWidget::set_tab_title(int index, std::string title) {
    if (index < 0 || index >= static_cast<int>(tabs_.size()) || tabs_[index].title == title) {
        return *this;
    }
    tabs_[index].title = std::move(title);
    // A tab's width follows its title, and in a vertical strip the strip's
    // thickness is the widest title -- so ancestors may need to re-measure.
    invalidate_layout();
    return *this;
}

Widget *TabWidget::get_widget(int index) const {
    auto const &items = content_layout_->items();
    if (index < 0 || index >= static_cast<int>(items.size())) {
        return nullptr;
    }
    return items[index].get();
}

TabWidget &TabWidget::set_tab_tooltip(int index, std::string tooltip) {
    if (index < 0 || index >= static_cast<int>(tabs_.size())) {
        return *this;
    }
    tabs_[index].tooltip = std::move(tooltip);
    return *this;
}

TabWidget &TabWidget::set_tabs_closable(bool closable) {
    if (tabs_closable_ != closable) {
        tabs_closable_ = closable;
        // Close buttons widen every tab, and in a vertical strip the strip's
        // thickness is the widest tab -- so this reaches size_hint() and ancestors
        // have to re-measure, not just repaint. invalidate_layout() marks them and
        // schedules the redraw; paint() re-runs layout_content() off the same flag.
        invalidate_layout();
    }
    return *this;
}

TabWidget &TabWidget::set_min_tab_width(float width) {
    if (min_tab_width_ != width) {
        min_tab_width_ = width;
        invalidate_layout();
    }
    return *this;
}

TabWidget &TabWidget::set_current(int index) {
    if (index >= 0 && index < static_cast<int>(tabs_.size())) {
        auto changed = current_ != index;
        current_ = index;
        content_layout_->set_current(index);
        scroll_to_tab(index);
        layout_content();
        focus_content();
        if (changed) {
            notify_current_changed(current_);
        }
    }
    return *this;
}

void TabWidget::focus_content() {
    // No window yet means we are still being assembled, and there is no focus to
    // move. A collapsed tab widget has nothing on screen to move it to.
    if (!focus_content_on_change_ || !window_ || collapsed_) {
        return;
    }
    auto *content = get_current_widget();
    if (!content) {
        return;
    }

    // The content is usually a layout rather than something focusable itself, so
    // take the first focusable thing inside it -- the same order Tab navigation
    // would visit.
    auto focusables = std::vector<Widget *>{};
    content->collect_focusables(focusables);
    if (focusables.empty()) {
        return;
    }
    window_->set_focused_widget(focusables.front());
}

void TabWidget::scroll_by(float delta) {
    scroll_offset_ += delta;
    update_scroll_bounds();
}

void TabWidget::scroll_to_tab(int index) {
    auto vertical = (orientation_ == TabOrientation::East || orientation_ == TabOrientation::West ||
                     orientation_ == TabOrientation::EastVertical ||
                     orientation_ == TabOrientation::WestVertical);
    auto available = vertical ? rect_.height : rect_.width;
    auto tab_start = 0.0f;
    auto tab_end = 0.0f;

    if (index < 0 || index >= static_cast<int>(tabs_.size())) {
        return;
    }

    if (leading_widget_) {
        auto sz = leading_widget_->size_hint();
        available -= vertical ? sz.height : sz.width;
    }
    if (trailing_widget_) {
        auto sz = trailing_widget_->size_hint();
        available -= vertical ? sz.height : sz.width;
    }

    if (show_scroll_buttons_) {
        auto sz_prev = prev_button_->size_hint();
        auto sz_next = next_button_->size_hint();
        auto btn_size_prev = vertical ? sz_prev.height : sz_prev.width;
        auto btn_size_next = vertical ? sz_next.height : sz_next.width;
        if (prev_button_->is_visible()) {
            available -= btn_size_prev;
        }
        if (next_button_->is_visible()) {
            available -= btn_size_next;
        }
    }

    if (available <= 0) {
        return;
    }

    for (auto i = 0; i < index; i++) {
        tab_start += tab_size(i);
    }
    tab_end = tab_start + tab_size(index);

    if (tab_start < scroll_offset_) {
        scroll_offset_ = tab_start;
    } else if (tab_end > scroll_offset_ + available) {
        scroll_offset_ = tab_end - available;
    }
    update_scroll_bounds();
}

void TabWidget::update_scroll_bounds() {
    auto vertical = (orientation_ == TabOrientation::East || orientation_ == TabOrientation::West ||
                     orientation_ == TabOrientation::EastVertical ||
                     orientation_ == TabOrientation::WestVertical);
    auto lead_off = leading_widget_ ? (vertical ? leading_widget_->size_hint().height
                                                : leading_widget_->size_hint().width)
                                    : 0.0f;
    auto trail_off = trailing_widget_ ? (vertical ? trailing_widget_->size_hint().height
                                                  : trailing_widget_->size_hint().width)
                                      : 0.0f;
    auto bar_dim = vertical ? rect_.height : rect_.width;
    auto base_available = bar_dim - lead_off - trail_off;
    auto total_tabs = 0.0f;

    for (auto i = 0; i < static_cast<int>(tabs_.size()); i++) {
        total_tabs += tab_size(i);
    }

    if (total_tabs <= base_available) {
        show_scroll_buttons_ = false;
        scroll_offset_ = 0;
        prev_button_->set_visible(false);
        next_button_->set_visible(false);
        if (window_) {
            window_->request_redraw("tab change");
        }
        return;
    }

    show_scroll_buttons_ = true;
    auto sz_prev = prev_button_->size_hint();
    auto sz_next = next_button_->size_hint();
    auto btn_size_prev = vertical ? sz_prev.height : sz_prev.width;
    auto btn_size_next = vertical ? sz_next.height : sz_next.width;
    auto was_prev = prev_button_->is_visible();
    auto now_prev = scroll_offset_ > 0;

    if (now_prev != was_prev) {
        if (now_prev) {
            scroll_offset_ += btn_size_prev;
        } else {
            scroll_offset_ -= btn_size_prev;
        }
    }

    auto available = base_available - (now_prev ? btn_size_prev : 0);
    // Hide next_button when remaining content fits in the area that its absence frees:
    // scroll_offset_ >= total_tabs - available means all remaining tabs are visible.
    auto max_scroll_no_next = std::max(0.0f, total_tabs - available);
    auto now_next = scroll_offset_ < max_scroll_no_next;

    if (now_next) {
        available -= btn_size_next;
    }
    auto max_scroll = std::max(0.0f, total_tabs - available);

    scroll_offset_ = std::clamp(scroll_offset_, 0.0f, max_scroll);

    now_prev = scroll_offset_ > 0;
    // Recompute max_scroll_no_next with the post-clamp now_prev to handle edge cases.
    auto avail_no_next = base_available - (now_prev ? btn_size_prev : 0.0f);
    now_next = scroll_offset_ < std::max(0.0f, total_tabs - avail_no_next);

    prev_button_->set_visible(now_prev);
    next_button_->set_visible(now_next);

    if (window_) {
        window_->request_redraw("tab change");
    }
}

TabWidget &TabWidget::set_orientation(TabOrientation o) {
    if (orientation_ == o) {
        return *this;
    }
    orientation_ = o;

    // FIXME: those buttons are too large, we need to make them small.
    if (orientation_ == TabOrientation::North || orientation_ == TabOrientation::South) {
        prev_button_->set_text("<");
        next_button_->set_text(">");
    } else {
        prev_button_->set_text("^");
        next_button_->set_text("v");
    }
    // Orientation moves the tab strip between the top edge and a side, which
    // changes tab_bar_thickness() and with it size_hint(). layout_content() alone
    // laid out this widget's own children and nothing else: no ancestor was told
    // to re-measure and no repaint was requested, so the flip only appeared once
    // some unrelated event happened to redraw the window.
    invalidate_layout();
    return *this;
}

std::weak_ptr<Widget> TabWidget::set_leading_widget(std::shared_ptr<Widget> widget) {
    if (widget) {
        widget->set_parent(this);
    }
    leading_widget_ = std::move(widget);
    if (leading_widget_ && window_) {
        leading_widget_->set_window(window_);
    }
    layout_content();
    return leading_widget_;
}

std::weak_ptr<Widget> TabWidget::set_trailing_widget(std::shared_ptr<Widget> widget) {
    if (widget) {
        widget->set_parent(this);
    }
    trailing_widget_ = std::move(widget);
    if (trailing_widget_ && window_) {
        trailing_widget_->set_window(window_);
    }
    layout_content();
    return trailing_widget_;
}

float TabWidget::tab_bar_size() const { return tab_bar_thickness(); }

TabWidget &TabWidget::set_collapsed(bool c) {
    if (collapsed_ == c) {
        return *this;
    }
    collapsed_ = c;
    // Set directly rather than leaving it to layout_content(): whether the content
    // is on screen is observable before the next paint -- focus traversal walks it
    // -- while its geometry is not.
    content_layout_->set_visible(!collapsed_);
    // Collapsing drops the content out of size_hint() altogether, so of the four
    // this is the one that most needs ancestors to re-measure.
    invalidate_layout();
    if (on_collapsed) {
        on_collapsed(collapsed_);
    }
    return *this;
}

auto TabWidget::tab_bar_thickness() const -> float {
    if (is_tab_bar_hidden()) {
        return 0.0f;
    }
    auto const &theme = Theme::current();

    if (orientation_ == TabOrientation::WestVertical ||
        orientation_ == TabOrientation::EastVertical) {
        float max_thickness = min_tab_width_;
        for (auto const &tab : tabs_) {
            float t = theme.measure_tab(tab.title, tab_font_size_).width;
            if (tabs_closable_ && tab.closable) {
                t += close_btn_size_ + close_btn_gap_;
            }
            max_thickness = std::max(max_thickness, t);
        }

        if (trailing_widget_) {
            max_thickness = std::max(max_thickness, trailing_widget_->size_hint().width);
        }
        if (leading_widget_) {
            max_thickness = std::max(max_thickness, leading_widget_->size_hint().width);
        }

        return max_thickness;
    }

    return theme.measure_tab("", tab_font_size_).height;
}

auto TabWidget::tab_size(int i) const -> float {
    auto const &theme = Theme::current();
    auto const &style = theme.style.tabWidget;

    if (orientation_ == TabOrientation::WestVertical ||
        orientation_ == TabOrientation::EastVertical) {
        return theme.measure_tab(tabs_[i].title, tab_font_size_).height;
    }

    float size = theme.measure_tab(tabs_[i].title, tab_font_size_).width;
    if (tabs_closable_ && tabs_[i].closable) {
        size += close_btn_size_ + close_btn_gap_;
    }
    return size;
}

void TabWidget::layout_content() {
    auto thickness = tab_bar_thickness();
    auto vertical = (orientation_ == TabOrientation::East || orientation_ == TabOrientation::West ||
                     orientation_ == TabOrientation::EastVertical ||
                     orientation_ == TabOrientation::WestVertical);

    auto bar_rect = Rect{0, 0, rect_.width, rect_.height};
    auto content_rect = Rect{0, 0, rect_.width, rect_.height};
    auto total_tabs = 0.0f;
    auto available = vertical ? rect_.height : rect_.width;

    if (is_tab_bar_hidden()) {
        show_scroll_buttons_ = false;
        scroll_offset_ = 0;
        prev_button_->set_visible(false);
        next_button_->set_visible(false);
        content_layout_->set_visible(!collapsed_);
        if (!collapsed_) {
            content_layout_->set_rect(content_rect);
        }
        return;
    }

    if (vertical) {
        bar_rect.width = thickness;
        if (orientation_ == TabOrientation::East || orientation_ == TabOrientation::EastVertical) {
            bar_rect.x = rect_.width - thickness;
            content_rect.width -= thickness;
        } else {
            content_rect.x += thickness;
            content_rect.width -= thickness;
        }
    } else {
        bar_rect.height = thickness;
        if (orientation_ == TabOrientation::South) {
            bar_rect.y = rect_.height - thickness;
            content_rect.height -= thickness;
        } else {
            content_rect.y += thickness;
            content_rect.height -= thickness;
        }
    }

    if (leading_widget_) {
        auto sz = leading_widget_->size_hint();
        if (vertical) {
            leading_widget_->set_rect({bar_rect.x, bar_rect.y, thickness, sz.height});
        } else {
            leading_widget_->set_rect({bar_rect.x, bar_rect.y, sz.width, thickness});
        }
    }

    if (trailing_widget_) {
        auto sz = trailing_widget_->size_hint();
        if (vertical) {
            trailing_widget_->set_rect(
                {bar_rect.x, bar_rect.y + bar_rect.height - sz.height, thickness, sz.height});
        } else {
            trailing_widget_->set_rect(
                {bar_rect.x + bar_rect.width - sz.width, bar_rect.y, sz.width, thickness});
        }
    }

    if (leading_widget_) {
        auto sz = leading_widget_->size_hint();
        available -= vertical ? sz.height : sz.width;
    }
    if (trailing_widget_) {
        auto sz = trailing_widget_->size_hint();
        available -= vertical ? sz.height : sz.width;
    }

    for (auto i = 0; i < static_cast<int>(tabs_.size()); i++) {
        total_tabs += tab_size(i);
    }

    if (total_tabs > available) {
        show_scroll_buttons_ = true;
        auto sz_prev = prev_button_->size_hint();
        auto sz_next = next_button_->size_hint();
        auto btn_size = vertical ? std::max(sz_prev.height, sz_next.height)
                                 : std::max(sz_prev.width, sz_next.width);
        auto lead_off = leading_widget_ ? (vertical ? leading_widget_->size_hint().height
                                                    : leading_widget_->size_hint().width)
                                        : 0.0f;
        auto trail_off = trailing_widget_ ? (vertical ? trailing_widget_->size_hint().height
                                                      : trailing_widget_->size_hint().width)
                                          : 0.0f;

        if (vertical) {
            prev_button_->set_rect({bar_rect.x, bar_rect.y + lead_off, thickness, btn_size});
            next_button_->set_rect({bar_rect.x, bar_rect.y + bar_rect.height - trail_off - btn_size,
                                    thickness, btn_size});
        } else {
            prev_button_->set_rect({bar_rect.x + lead_off, bar_rect.y, btn_size, thickness});
            next_button_->set_rect({bar_rect.x + bar_rect.width - trail_off - btn_size, bar_rect.y,
                                    btn_size, thickness});
        }
    } else {
        show_scroll_buttons_ = false;
        prev_button_->set_visible(false);
        next_button_->set_visible(false);
    }

    update_scroll_bounds();

    if (collapsed_) {
        content_layout_->set_visible(false);
    } else {
        content_layout_->set_visible(true);
        content_layout_->set_rect(content_rect);
    }
}

auto TabWidget::hit_test_tab(Point p) const -> HitResult {
    auto const &theme = Theme::current();
    auto const &palette = theme.palette;
    auto const &style = theme.style.tabWidget;
    auto thickness = tab_bar_thickness();
    auto vertical = (orientation_ == TabOrientation::East || orientation_ == TabOrientation::West ||
                     orientation_ == TabOrientation::EastVertical ||
                     orientation_ == TabOrientation::WestVertical);
    auto x = 0.0f;
    auto y = 0.0f;

    if (orientation_ == TabOrientation::South) {
        y = rect_.height - thickness;
    }
    if (orientation_ == TabOrientation::East || orientation_ == TabOrientation::EastVertical) {
        x = rect_.width - thickness;
    }

    auto start_pos = 0.0f;
    if (leading_widget_) {
        auto sz = leading_widget_->size_hint();
        start_pos += vertical ? sz.height : sz.width;
    }

    auto bar_start = start_pos;
    auto bar_end = vertical ? rect_.height : rect_.width;
    if (trailing_widget_) {
        auto sz = trailing_widget_->size_hint();
        bar_end -= vertical ? sz.height : sz.width;
    }

    if (show_scroll_buttons_) {
        auto sz_prev = prev_button_->size_hint();
        auto sz_next = next_button_->size_hint();
        auto btn_size_prev = vertical ? sz_prev.height : sz_prev.width;
        auto btn_size_next = vertical ? sz_next.height : sz_next.width;

        if (prev_button_->is_visible()) {
            bar_start += btn_size_prev;
        }
        if (next_button_->is_visible()) {
            bar_end -= btn_size_next;
        }
    }

    if (vertical) {
        if (p.x < x || p.x >= x + thickness) {
            return {};
        }
        // Check if within the scrollable area, but not restricted by the absolute bar_end if
        // scrolled
        if (p.y < bar_start) {
            return {};
        }

        auto draw_y = bar_start - scroll_offset_;
        for (auto i = 0; i < static_cast<int>(tabs_.size()); i++) {
            auto h = tab_size(i);
            if (p.y >= draw_y && p.y < draw_y + h) {
                auto is_vertical_text =
                    (orientation_ == TabOrientation::West || orientation_ == TabOrientation::East);
                auto close_cx = x + thickness / 2.0f;
                auto close_cy = 0.0f;

                if (is_vertical_text) {
                    // Place close button at the top/bottom end of the tab
                    auto padding = style.tab_padding_v;
                    if (orientation_ == TabOrientation::West) {
                        close_cy = draw_y + padding + close_btn_size_ / 2.0f;
                    } else {
                        close_cy = draw_y + h - padding - close_btn_size_ / 2.0f;
                    }
                } else {
                    // Standard WestVertical/EastVertical (Horizontal Text)
                    if (orientation_ == TabOrientation::WestVertical) {
                        close_cx = x + thickness - style.tab_padding_h - close_btn_size_ / 2.0f;
                    } else {
                        close_cx = x + style.tab_padding_h + close_btn_size_ / 2.0f;
                    }
                    close_cy = draw_y + h / 2.0f;
                }
                auto hr = close_btn_size_ / 2.0f + 2.0f;
                auto on_close = tabs_closable_ && tabs_[i].closable &&
                                (p.x >= close_cx - hr && p.x <= close_cx + hr &&
                                 p.y >= close_cy - hr && p.y <= close_cy + hr);
                return {i, on_close};
            }
            draw_y += h;
        }
    } else {
        if (p.y < y || p.y >= y + thickness) {
            return {};
        }
        if (p.x < bar_start || p.x >= bar_end) {
            return {};
        }
        auto draw_x = bar_start - scroll_offset_;
        for (auto i = 0; i < static_cast<int>(tabs_.size()); i++) {
            auto w = tab_size(i);
            if (p.x >= draw_x && p.x < draw_x + w) {
                auto text_w = measure_text(tabs_[i].title, palette.fonts.size).width;
                auto close_x = draw_x + style.tab_padding_h + text_w + close_btn_gap_;
                auto close_cy = y + thickness / 2.0f;
                auto hr = close_btn_size_ / 2.0f + 2.0f;
                auto on_close = tabs_closable_ && tabs_[i].closable &&
                                (p.x >= close_x - 2.0f && p.x <= close_x + close_btn_size_ + 2.0f &&
                                 p.y >= close_cy - hr && p.y <= close_cy + hr);
                return {i, on_close};
            }
            draw_x += w;
        }
    }
    return {};
}

void TabWidget::set_rect(Rect const &rect) {
    rect_ = rect;
    layout_content();
}

void TabWidget::set_window(Window *w) {
    window_ = w;
    content_layout_->set_window(w);
    if (leading_widget_) {
        leading_widget_->set_window(w);
    }
    if (trailing_widget_) {
        trailing_widget_->set_window(w);
    }
    prev_button_->set_window(w);
    next_button_->set_window(w);
}

void TabWidget::paint(Painter &painter) {
    if (tabs_.empty()) {
        return;
    }

    if (state.layout_dirty) {
        layout_content();
        state.layout_dirty = false;
    }

    if (is_tab_bar_hidden()) {
        if (!collapsed_) {
            Theme::current().draw_tab_content_background(painter, content_layout_->rect());
            content_layout_->draw(painter);
        }
        return;
    }

    auto const &theme = Theme::current();
    auto const &palette = theme.palette;
    auto const &style = theme.style.tabWidget;
    auto fm = font_metrics(palette.fonts.size);
    auto thickness = tab_bar_thickness();
    auto vertical = (orientation_ == TabOrientation::East || orientation_ == TabOrientation::West ||
                     orientation_ == TabOrientation::EastVertical ||
                     orientation_ == TabOrientation::WestVertical);
    auto bar_x = 0.0f;
    auto bar_y = 0.0f;
    auto bar_w = rect_.width;
    auto bar_h = rect_.height;

    if (vertical) {
        bar_w = thickness;
        if (orientation_ == TabOrientation::East || orientation_ == TabOrientation::EastVertical) {
            bar_x = rect_.width - thickness;
        }
    } else {
        bar_h = thickness;
        if (orientation_ == TabOrientation::South) {
            bar_y = rect_.height - thickness;
        }
    }

    auto wstate = WidgetState{
        .interaction = ButtonState::Normal,
        .focused = false,
        .enabled = true,
        .window_active = window_ ? window_->is_active() : true,
    };
    Theme::current().draw_tab_bar_background(painter, {bar_x, bar_y, bar_w, bar_h}, wstate);

    auto paint_tab = [&](int i, float draw_x, float draw_y) {
        auto size = tab_size(i);
        auto tab_rect =
            vertical ? Rect{bar_x, draw_y, thickness, size} : Rect{draw_x, bar_y, size, thickness};
        auto active = (i == current_);
        auto hovered = (i == hovered_tab_);
        auto hovered_close = (i == hovered_close_);

        auto tab_state = WidgetState{
            .interaction = hovered ? ButtonState::Hovered : ButtonState::Normal,
            .focused = false,
            .enabled = true,
            .window_active = window_ ? window_->is_active() : true,
        };
        Theme::current().draw_tab(painter, tab_rect, tabs_[i].title, active, tab_state,
                                  orientation_, tabs_closable_ && tabs_[i].closable, hovered_close,
                                  tab_font_size_);
    };

    auto start_pos = 0.0f;
    if (leading_widget_) {
        auto sz = leading_widget_->size_hint();
        start_pos += vertical ? sz.height : sz.width;
        leading_widget_->draw(painter);
    }

    auto bar_start = start_pos;
    auto bar_end = vertical ? rect_.height : rect_.width;
    if (trailing_widget_) {
        auto sz = trailing_widget_->size_hint();
        bar_end -= vertical ? sz.height : sz.width;
        trailing_widget_->draw(painter);
    }

    if (show_scroll_buttons_) {
        auto sz_prev = prev_button_->size_hint();
        auto sz_next = next_button_->size_hint();
        auto btn_size_prev = vertical ? sz_prev.height : sz_prev.width;
        auto btn_size_next = vertical ? sz_next.height : sz_next.width;

        if (prev_button_->is_visible()) {
            prev_button_->draw(painter);
            bar_start += btn_size_prev;
        }
        if (next_button_->is_visible()) {
            next_button_->draw(painter);
            bar_end -= btn_size_next;
        }
    }

    if (Theme::current().style.border_width > 0) {
        if (orientation_ == TabOrientation::North) {
            painter.draw_line({0, thickness}, {rect_.width, thickness}, palette.border,
                              Theme::current().style.border_width);
        } else if (orientation_ == TabOrientation::South) {
            painter.draw_line({0, rect_.height - thickness},
                              {rect_.width, rect_.height - thickness}, palette.border,
                              Theme::current().style.border_width);
        } else if (orientation_ == TabOrientation::West ||
                   orientation_ == TabOrientation::WestVertical) {
            painter.draw_line({thickness, 0}, {thickness, rect_.height}, palette.border,
                              Theme::current().style.border_width);
        } else if (orientation_ == TabOrientation::East ||
                   orientation_ == TabOrientation::EastVertical) {
            painter.draw_line({rect_.width - thickness, 0}, {rect_.width - thickness, rect_.height},
                              palette.border, Theme::current().style.border_width);
        }
    }

    auto scrollable_rect = vertical ? Rect{bar_x, bar_start, thickness, bar_end - bar_start}
                                    : Rect{bar_start, bar_y, bar_end - bar_start, thickness};

    auto bw = Theme::current().style.border_width;
    if (orientation_ == TabOrientation::North) {
        scrollable_rect.height += bw;
    } else if (orientation_ == TabOrientation::South) {
        scrollable_rect.y -= bw;
        scrollable_rect.height += bw;
    } else if (orientation_ == TabOrientation::West ||
               orientation_ == TabOrientation::WestVertical) {
        scrollable_rect.width += bw;
    } else if (orientation_ == TabOrientation::East ||
               orientation_ == TabOrientation::EastVertical) {
        scrollable_rect.x -= bw;
        scrollable_rect.width += bw;
    }

    painter.push_clip(scrollable_rect);

    auto cur_x = vertical ? bar_x : bar_start - scroll_offset_;
    auto cur_y = vertical ? bar_start - scroll_offset_ : bar_y;
    auto drag_draw_x = 0.0f;
    auto drag_draw_y = 0.0f;
    for (auto i = 0; i < static_cast<int>(tabs_.size()); i++) {
        auto size = tab_size(i);
        if (dragging_ && i == drag_tab_) {
            if (vertical) {
                drag_draw_x = bar_x;
                drag_draw_y = cur_y + drag_offset_x_;
            } else {
                drag_draw_x = cur_x + drag_offset_x_;
                drag_draw_y = bar_y;
            }
        } else {
            auto visible = vertical ? (cur_y + size > bar_start && cur_y < bar_end)
                                    : (cur_x + size > bar_start && cur_x < bar_end);
            if (visible) {
                paint_tab(i, cur_x, cur_y);
            }
        }
        if (vertical) {
            cur_y += size;
        } else {
            cur_x += size;
        }
    }
    if (dragging_ && drag_tab_ >= 0) {
        paint_tab(drag_tab_, drag_draw_x, drag_draw_y);
    }

    painter.pop_clip();

    if (!collapsed_ && current_ >= 0 && current_ < static_cast<int>(tabs_.size())) {
        Theme::current().draw_tab_content_background(painter, content_layout_->rect());
        content_layout_->draw(painter);
    }
}

auto TabWidget::handle_tab_drag(MouseEvent const &event) -> bool {
    auto vertical = (orientation_ == TabOrientation::East || orientation_ == TabOrientation::West ||
                     orientation_ == TabOrientation::EastVertical ||
                     orientation_ == TabOrientation::WestVertical);

    if (event.type == MouseEvent::Type::Drag) {
        auto mouse_pos = vertical ? event.position.y : event.position.x;
        auto raw_offset = mouse_pos - drag_start_x_;

        // Hold the tab in place until the pointer clears drag_threshold, so a
        // slightly shaky click doesn't start moving it. Until then the press is
        // still a press: the pending collapse survives the jitter.
        if (!drag_active_) {
            if (raw_offset * raw_offset < drag_threshold * drag_threshold) {
                return true;
            }
            drag_active_ = true;
            pending_collapse_tab_ = -1;
            // Move the origin to where the threshold was crossed: the tab then
            // follows the pointer 1:1 instead of jumping the whole threshold.
            drag_start_x_ += raw_offset > 0 ? drag_threshold : -drag_threshold;
            raw_offset = mouse_pos - drag_start_x_;
        }
        drag_offset_x_ = raw_offset;

        auto start_pos = 0.0f;
        if (leading_widget_) {
            auto sz = leading_widget_->size_hint();
            start_pos += vertical ? sz.height : sz.width;
        }

        auto bar_start = start_pos;
        auto bar_end = vertical ? rect_.height : rect_.width;
        if (trailing_widget_) {
            auto sz = trailing_widget_->size_hint();
            bar_end -= vertical ? sz.height : sz.width;
        }
        if (show_scroll_buttons_) {
            auto sz_prev = prev_button_->size_hint();
            auto sz_next = next_button_->size_hint();
            auto btn_size_prev = vertical ? sz_prev.height : sz_prev.width;
            auto btn_size_next = vertical ? sz_next.height : sz_next.width;
            bar_start += btn_size_prev;
            bar_end -= btn_size_next;
        }

        auto scroll_speed = 0.0f;
        if (mouse_pos < bar_start + 20) {
            scroll_speed = -5;
        } else if (mouse_pos > bar_end - 20) {
            scroll_speed = 5;
        }

        if (scroll_speed != 0) {
            auto old_offset = scroll_offset_;
            scroll_offset_ += scroll_speed;
            update_scroll_bounds();
            drag_start_x_ -= (scroll_offset_ - old_offset);
            drag_offset_x_ = mouse_pos - drag_start_x_;
        }

        auto swapped = false;
        do {
            swapped = false;
            auto pos = bar_start - scroll_offset_;
            for (auto i = 0; i < drag_tab_; i++) {
                pos += tab_size(i);
            }
            auto dragged_center = pos + tab_size(drag_tab_) / 2.0f + drag_offset_x_;
            if (drag_tab_ > 0) {
                auto prev_size = tab_size(drag_tab_ - 1);
                auto prev_mid = pos - prev_size / 2.0f;
                if (dragged_center < prev_mid) {
                    swap_adjacent_tabs(drag_tab_, drag_tab_ - 1);
                    tab_moved_.emit(drag_tab_, drag_tab_ - 1);
                    drag_tab_--;
                    drag_start_x_ -= prev_size;
                    drag_offset_x_ = mouse_pos - drag_start_x_;
                    swapped = true;
                }
            }
            if (!swapped && drag_tab_ < static_cast<int>(tabs_.size()) - 1) {
                auto cur_size = tab_size(drag_tab_);
                auto next_size = tab_size(drag_tab_ + 1);
                auto next_mid = pos + cur_size + next_size / 2.0f;
                if (dragged_center > next_mid) {
                    swap_adjacent_tabs(drag_tab_, drag_tab_ + 1);
                    tab_moved_.emit(drag_tab_, drag_tab_ + 1);
                    drag_tab_++;
                    drag_start_x_ += next_size;
                    drag_offset_x_ = mouse_pos - drag_start_x_;
                    swapped = true;
                }
            }
        } while (swapped);

        if (window_) {
            window_->request_redraw("tab change");
        }
        return true;
    }

    if (event.type == MouseEvent::Type::Release) {
        int collapse_tab = pending_collapse_tab_;
        pending_collapse_tab_ = -1;
        dragging_ = false;
        drag_active_ = false;
        drag_offset_x_ = 0;
        drag_tab_ = -1;
        if (window_) {
            window_->request_redraw("tab change");
        }
        if (collapse_tab >= 0) {
            // Within the threshold this was still a click, not a drag: collapse only
            // if it ended over the same tab it started on, the same rule the
            // non-dragging release path applies.
            auto hr = hit_test_tab(event.position);
            auto is_collapsible_orientation =
                (orientation_ == TabOrientation::West || orientation_ == TabOrientation::East ||
                 orientation_ == TabOrientation::WestVertical ||
                 orientation_ == TabOrientation::EastVertical ||
                 orientation_ == TabOrientation::South);
            if (hr.tab == collapse_tab && collapsible_ && is_collapsible_orientation) {
                set_collapsed(!collapsed_);
            }
        }
        return true;
    }

    return true;
}

auto TabWidget::handle_mouse(MouseEvent const &event) -> bool {
    if (dragging_) {
        return handle_tab_drag(event);
    }

    if (is_tab_bar_hidden()) {
        if (!collapsed_ && content_layout_->rect().contains(event.position)) {
            return Widget::dispatch_mouse_event(content_layout_.get(), event);
        }
        return event.type != MouseEvent::Type::Move;
    }

    if (leading_widget_ && Widget::dispatch_mouse_event(leading_widget_.get(), event)) {
        return true;
    }
    if (trailing_widget_ && Widget::dispatch_mouse_event(trailing_widget_.get(), event)) {
        return true;
    }

    if (show_scroll_buttons_) {
        if (prev_button_->is_visible() && Widget::dispatch_mouse_event(prev_button_.get(), event)) {
            return true;
        }
        if (next_button_->is_visible() && Widget::dispatch_mouse_event(next_button_.get(), event)) {
            return true;
        }
    }

    // Always hit-test the tabs, regardless of orientation
    HitResult hr = hit_test_tab(event.position);
    bool in_bar = (hr.tab != -1);

    if (event.type == MouseEvent::Type::Move) {
        if (in_bar) {
            if (hovered_tab_ != hr.tab) {
                hovered_tab_ = hr.tab;
                state.tooltip = tabs_[hr.tab].tooltip;
            }
            hovered_close_ = hr.on_close ? hr.tab : -1;
            if (window_) {
                window_->request_redraw("tab hover");
            }
            return true;
        }
        if (hovered_tab_ != -1 || hovered_close_ != -1) {
            hovered_tab_ = -1;
            hovered_close_ = -1;
            state.tooltip.clear();
            if (window_) {
                window_->request_redraw("tab hover");
            }
        }
        if (!collapsed_ && content_layout_->rect().contains(event.position)) {
            return Widget::dispatch_mouse_event(content_layout_.get(), event);
        }
        return false;
    }

    if (event.type == MouseEvent::Type::Leave) {
        pending_collapse_tab_ = -1;
        if (hovered_tab_ != -1 || hovered_close_ != -1) {
            hovered_tab_ = -1;
            hovered_close_ = -1;
            state.tooltip.clear();
            if (window_) {
                window_->request_redraw("tab leave");
            }
        }
        return true;
    }

    if (event.type == MouseEvent::Type::Scroll) {
        // Only scroll if we are over the bar area
        if (in_bar) {
            auto vertical =
                (orientation_ == TabOrientation::East || orientation_ == TabOrientation::West ||
                 orientation_ == TabOrientation::EastVertical ||
                 orientation_ == TabOrientation::WestVertical);
            auto delta = vertical ? event.scroll_dy : (event.scroll_dx + event.scroll_dy);
            scroll_offset_ -= delta * 20.0f;
            update_scroll_bounds();
            return true;
        }
    }

    if (event.type == MouseEvent::Type::Release && pending_collapse_tab_ >= 0) {
        int tab = pending_collapse_tab_;
        pending_collapse_tab_ = -1;
        if (in_bar && hr.tab == tab) {
            auto is_collapsible_orientation =
                (orientation_ == TabOrientation::West || orientation_ == TabOrientation::East ||
                 orientation_ == TabOrientation::WestVertical ||
                 orientation_ == TabOrientation::EastVertical ||
                 orientation_ == TabOrientation::South);
            if (collapsible_ && is_collapsible_orientation) {
                set_collapsed(!collapsed_);
            }
        }
        return true;
    }

    if (event.type == MouseEvent::Type::Press && in_bar) {
        if (window_ && focus_on_tab_click_) {
            window_->set_focused_widget(this);
        }
        // A middle click on a closable tab closes it, like its close button.
        if (event.button == MouseButton::Middle && hr.tab >= 0 && tabs_closable_ &&
            tabs_[hr.tab].closable) {
            if (on_tab_close) {
                on_tab_close(hr.tab, tabs_[hr.tab].title);
            }
            return true;
        }
        if (hr.on_close) {
            spdlog::info("Tab close requested: [{}] \"{}\"", hr.tab, tabs_[hr.tab].title);
            if (on_tab_close) {
                on_tab_close(hr.tab, tabs_[hr.tab].title);
            }
            return true;
        }
        if (hr.tab >= 0) {
            auto is_collapsible_orientation =
                (orientation_ == TabOrientation::West || orientation_ == TabOrientation::East ||
                 orientation_ == TabOrientation::WestVertical ||
                 orientation_ == TabOrientation::EastVertical ||
                 orientation_ == TabOrientation::South);
            if (collapsible_ && is_collapsible_orientation && hr.tab == current_) {
                pending_collapse_tab_ = hr.tab;
                if (tabs_movable_) {
                    dragging_ = true;
                    drag_active_ = false;
                    drag_tab_ = hr.tab;
                    auto v = (orientation_ == TabOrientation::East ||
                              orientation_ == TabOrientation::West ||
                              orientation_ == TabOrientation::EastVertical ||
                              orientation_ == TabOrientation::WestVertical);
                    drag_start_x_ = v ? event.position.y : event.position.x;
                    drag_offset_x_ = 0;
                }
                return true;
            }
            pending_collapse_tab_ = -1;
            if (hr.tab != current_) {
                if (collapsed_) {
                    set_collapsed(false);
                }
                set_current(hr.tab);
            }
            if (tabs_movable_) {
                dragging_ = true;
                drag_active_ = false;
                drag_tab_ = hr.tab;
                auto vertical =
                    (orientation_ == TabOrientation::East || orientation_ == TabOrientation::West ||
                     orientation_ == TabOrientation::EastVertical ||
                     orientation_ == TabOrientation::WestVertical);
                drag_start_x_ = vertical ? event.position.y : event.position.x;
                drag_offset_x_ = 0;
            }
            return true;
        }
        return true;
    }

    // Not on the bar: only forward into the content area if the point is actually
    // inside it. Without this check, a click on the tab widget's own dead space
    // (e.g. bar background below the last tab) would be forwarded blindly and
    // could be misinterpreted by an unrelated descendant deep in content_layout_.
    if (!collapsed_ && content_layout_->rect().contains(event.position)) {
        return Widget::dispatch_mouse_event(content_layout_.get(), event);
    }
    return true;
}

auto TabWidget::handle_key(KeyEvent const &event) -> bool {
    if (event.type == KeyEvent::Type::Press && event.ctrl) {
        if (event.key == Key::PageUp) {
            if (event.shift) {
                move_tab(current_, current_ - 1);
            } else {
                auto next = (current_ - 1 + static_cast<int>(tabs_.size())) %
                            static_cast<int>(tabs_.size());
                set_current(next);
            }
            return true;
        } else if (event.key == Key::PageDown) {
            if (event.shift) {
                move_tab(current_, current_ + 1);
            } else {
                auto next = (current_ + 1) % static_cast<int>(tabs_.size());
                set_current(next);
            }
            return true;
        }
    }

    auto idx = content_layout_->current();
    if (idx >= 0 && idx < content_layout_->count()) {
        return content_layout_->items()[idx]->dispatch_key_event(event);
    }
    return false;
}

auto TabWidget::size_hint() const -> Size {
    auto thickness = tab_bar_thickness();
    auto max_w = 0.0f;
    auto max_h = 0.0f;
    auto vertical = (orientation_ == TabOrientation::East || orientation_ == TabOrientation::West ||
                     orientation_ == TabOrientation::EastVertical ||
                     orientation_ == TabOrientation::WestVertical);
    auto lead_size = 0.0f;
    auto trail_size = 0.0f;

    for (auto const &item : content_layout_->items()) {
        auto hint = item->size_hint();
        max_w = std::max(max_w, hint.width);
        max_h = std::max(max_h, hint.height);
    }

    if (leading_widget_) {
        auto sz = leading_widget_->size_hint();
        lead_size = vertical ? sz.height : sz.width;
    }
    if (trailing_widget_) {
        auto sz = trailing_widget_->size_hint();
        trail_size = vertical ? sz.height : sz.width;
    }

    // The tab bar scrolls, so its minimum only needs to fit the lead/trail
    // widgets and the scroll buttons — not the sum of all tabs.
    auto bar_min = is_tab_bar_hidden() ? 0.0f : lead_size + trail_size;
    if (!tabs_.empty() && !is_tab_bar_hidden()) {
        auto sz_prev = prev_button_->size_hint();
        auto sz_next = next_button_->size_hint();
        bar_min += vertical ? (sz_prev.height + sz_next.height) : (sz_prev.width + sz_next.width);
    }

    if (orientation_ == TabOrientation::North || orientation_ == TabOrientation::South) {
        if (collapsed_) {
            return {std::max(max_w, bar_min), thickness};
        }
        return {std::max(max_w, bar_min), max_h + thickness};
    } else {
        if (collapsed_) {
            return {thickness, std::max(max_h, bar_min)};
        }
        return {max_w + thickness, std::max(max_h, bar_min)};
    }
}

auto TabWidget::find_focusable_at(Point p) -> Widget * {
    if (!is_visible() || !hit_test(p)) {
        return nullptr;
    }
    auto bar_shown = !is_tab_bar_hidden();
    if (bar_shown && leading_widget_) {
        auto local_p = p;
        local_p.x -= leading_widget_->rect().x;
        local_p.y -= leading_widget_->rect().y;
        if (auto *w = leading_widget_->find_focusable_at(local_p)) {
            return w;
        }
    }
    if (bar_shown && trailing_widget_) {
        auto local_p = p;
        local_p.x -= trailing_widget_->rect().x;
        local_p.y -= trailing_widget_->rect().y;

        if (auto *w = trailing_widget_->find_focusable_at(local_p)) {
            return w;
        }
    }
    if (show_scroll_buttons_) {
        auto p_local = p;
        auto n_local = p;
        p_local.x -= prev_button_->rect().x;
        p_local.y -= prev_button_->rect().y;
        if (auto *w = prev_button_->find_focusable_at(p_local)) {
            return w;
        }
        n_local.x -= next_button_->rect().x;
        n_local.y -= next_button_->rect().y;
        if (auto *w = next_button_->find_focusable_at(n_local)) {
            return w;
        }
    }
    if (collapsed_) {
        return nullptr;
    }
    auto local_p = p;
    local_p.x -= content_layout_->rect().x;
    local_p.y -= content_layout_->rect().y;
    return content_layout_->find_focusable_at(local_p);
}

auto TabWidget::widget_at(Point p) -> Widget * {
    if (!is_visible() || !hit_test(p)) {
        return nullptr;
    }
    auto bar_shown = !is_tab_bar_hidden();
    if (bar_shown && leading_widget_) {
        auto local_p = p;
        local_p.x -= leading_widget_->rect().x;
        local_p.y -= leading_widget_->rect().y;
        if (auto *w = leading_widget_->widget_at(local_p)) {
            return w;
        }
    }
    if (bar_shown && trailing_widget_) {
        auto local_p = p;
        local_p.x -= trailing_widget_->rect().x;
        local_p.y -= trailing_widget_->rect().y;
        if (auto *w = trailing_widget_->widget_at(local_p)) {
            return w;
        }
    }
    if (show_scroll_buttons_) {
        auto p_local = p;
        auto n_local = p;
        p_local.x -= prev_button_->rect().x;
        p_local.y -= prev_button_->rect().y;
        if (auto *w = prev_button_->widget_at(p_local)) {
            return w;
        }
        n_local.x -= next_button_->rect().x;
        n_local.y -= next_button_->rect().y;
        if (auto *w = next_button_->widget_at(n_local)) {
            return w;
        }
    }
    if (!collapsed_) {
        auto local_p = p;
        local_p.x -= content_layout_->rect().x;
        local_p.y -= content_layout_->rect().y;
        if (auto *w = content_layout_->widget_at(local_p)) {
            return w;
        }
    }
    return this;
}

void TabWidget::collect_focusables(std::vector<Widget *> &out) {
    if (is_focusable() && is_enabled() && is_visible()) {
        out.push_back(this);
    }
    auto bar_shown = !is_tab_bar_hidden();
    if (bar_shown && leading_widget_) {
        leading_widget_->collect_focusables(out);
    }
    if (bar_shown && trailing_widget_) {
        trailing_widget_->collect_focusables(out);
    }
    if (show_scroll_buttons_) {
        prev_button_->collect_focusables(out);
        next_button_->collect_focusables(out);
    }
    content_layout_->collect_focusables(out);
}

void TabWidget::collect_mnemonics(std::vector<Widget *> &out) {
    auto bar_shown = !is_tab_bar_hidden();
    if (bar_shown && leading_widget_) {
        leading_widget_->collect_mnemonics(out);
    }
    if (bar_shown && trailing_widget_) {
        trailing_widget_->collect_mnemonics(out);
    }
    if (show_scroll_buttons_) {
        prev_button_->collect_mnemonics(out);
        next_button_->collect_mnemonics(out);
    }
    content_layout_->collect_mnemonics(out);
}

void TabWidget::on_theme_changed() {
    Widget::on_theme_changed();
    // Notify ALL tab contents — not just the visible one — so hidden tabs
    // don't render stale colours when the user switches to them.
    auto recurse = [](Widget *w, auto &self) -> void {
        w->on_theme_changed();
        w->for_each_child([&self](Widget *child) { self(child, self); });
    };
    for (auto const &item : content_layout_->items()) {
        recurse(item.get(), recurse);
    }
}

void TabWidget::for_each_child(std::function<void(Widget *)> const &callback) {
    if (leading_widget_) {
        callback(leading_widget_.get());
    }
    if (trailing_widget_) {
        callback(trailing_widget_.get());
    }
    if (show_scroll_buttons_) {
        callback(prev_button_.get());
        callback(next_button_.get());
    }
    callback(content_layout_.get());
}

} // namespace svision3
