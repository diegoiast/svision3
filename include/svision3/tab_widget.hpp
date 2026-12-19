// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Diego Iastrubni <diegoiast@gmail.com>

#pragma once

#include "svision3/subscription.hpp"
#include "svision3/widget.hpp"
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace svision3 {

class TabWidget : public Widget, public Fluent<TabWidget> {
    DECLARE_WIDGET(TabWidget)
  public:
    using Subscription = svision3::Subscription;

    TabWidget();
    nlohmann::json to_json() const override;
    void from_json(nlohmann::json const &j) override;

    // Returns a weak_ptr to the content widget just added.
    std::weak_ptr<Widget> add_tab(std::string title, std::shared_ptr<Widget> content,
                                  bool closable = true);
    // Inserts at index, clamped to [0, get_tab_count()]. The current tab stays
    // current; when its index shifts, on_current_changed fires with the new one.
    std::weak_ptr<Widget> insert_tab(int index, std::string title, std::shared_ptr<Widget> content,
                                     bool closable = true);
    TabWidget &remove_tab(int index);
    // Moves the tab at `from` so it ends up at `to` (both clamped). The current tab
    // stays current. Fires on_tab_moved, and on_current_changed if its index changed.
    TabWidget &move_tab(int from, int to);

    int get_current_index() const { return current_; }
    TabWidget &set_current(int index);

    size_t get_tab_count() const { return tabs_.size(); }
    std::string get_tab_title(int index) const;
    TabWidget &set_tab_title(int index, std::string title);
    TabWidget &set_tab_tooltip(int index, std::string tooltip);

    Widget *get_widget(int index) const;
    Widget *get_current_widget() const { return get_widget(current_); }

    TabWidget &set_tabs_closable(bool closable);
    bool tabs_closable() const { return tabs_closable_; }

    TabWidget &set_min_tab_width(float width);
    float min_tab_width() const { return min_tab_width_; }

    // 0 (the default) means "use the theme's default font size".
    TabWidget &set_tab_font_size(float size) {
        tab_font_size_ = size;
        return *this;
    }
    float tab_font_size() const { return tab_font_size_; }

    TabWidget &set_tabs_movable(bool movable) {
        tabs_movable_ = movable;
        return *this;
    }
    bool tabs_movable() const { return tabs_movable_; }

    // When false, clicking a tab header switches the tab but does not move
    // keyboard focus to this TabWidget. Useful for dock panels where the
    // center content should remain focused.
    TabWidget &set_focus_on_tab_click(bool f) {
        focus_on_tab_click_ = f;
        return *this;
    }
    bool focus_on_tab_click() const { return focus_on_tab_click_; }

    // When the active tab changes, move focus to the first focusable widget inside
    // the new tab. Keeps the focused widget pointing at the document the user is
    // actually looking at, which is what everything following focus -- contextual
    // commands, most of all -- depends on. Switch it off for a tab widget whose
    // content should not take focus on its own.
    TabWidget &set_focus_content_on_change(bool f) {
        focus_content_on_change_ = f;
        return *this;
    }
    bool focus_content_on_change() const { return focus_content_on_change_; }

    // Puts focus on the first focusable widget inside the active tab. Called
    // automatically when the active tab changes; call it directly to hand the tab
    // widget initial focus once the window is up, which a window otherwise starts
    // without.
    void focus_content();

    // Collapsed tab widget, show only the tab headers. They are used mainly
    // in dock areas.
    // When true, clicking the currently-active tab collapses the content area,
    // leaving only the tab bar visible. Clicking the same tab again expands it.
    TabWidget &set_collapsible(bool c) {
        collapsible_ = c;
        return *this;
    }

    bool is_collapsible() const { return collapsible_; }
    TabWidget &set_collapsed(bool c);
    bool is_collapsed() const { return collapsed_; }

    // Function to be called when set_collapsed is called
    std::function<void(bool collapsed)> on_collapsed;

    // Returns the pixel thickness of the tab bar strip (width for side bars,
    // height for top/bottom bars). Useful for computing collapse ratios.
    float tab_bar_size() const;

    // When true, the tab bar (with its leading/trailing widgets) is hidden while
    // there is at most one tab, and the content takes the whole widget.
    TabWidget &set_tab_bar_auto_hide(bool auto_hide);
    bool tab_bar_auto_hide() const { return tab_bar_auto_hide_; }
    bool is_tab_bar_hidden() const { return tab_bar_auto_hide_ && tabs_.size() <= 1; }

    TabWidget &set_orientation(TabOrientation o);
    TabOrientation orientation() const { return orientation_; }

    std::weak_ptr<Widget> set_leading_widget(std::shared_ptr<Widget> widget);
    std::weak_ptr<Widget> set_trailing_widget(std::shared_ptr<Widget> widget);

    std::function<void(int index, std::string const &title)> on_tab_close;

    // Fires whenever the active tab changes, whether via a click, keyboard
    // navigation, set_current(), or a tab close. Any number of listeners may
    // register -- a toolbar and each menu tracking the active tab is already
    // three -- so this hands back a Subscription rather than overwriting a single
    // callback slot. The returned handle must be kept alive for as long as the
    // callback should keep firing.
    [[nodiscard]] Subscription on_current_changed(std::function<void(int index)> callback);

    // Fires whenever a tab changes position -- dragged by the user, moved with
    // Ctrl+Shift+PageUp/PageDown, or via move_tab(). A drag past several tabs fires
    // once per tab it passes, each time with adjacent indices. Anything keeping
    // per-tab state in parallel to the tabs needs this to stay in sync.
    [[nodiscard]] Subscription on_tab_moved(std::function<void(int from, int to)> callback);

    void scroll_to_tab(int index);
    void scroll_by(float delta);

    void paint(Painter &painter) override;
    bool handle_mouse(MouseEvent const &event) override;
    bool handle_key(KeyEvent const &event) override;
    Size size_hint() const override;
    void set_rect(Rect const &rect) override;
    void set_window(Window *w) override;
    Widget *find_focusable_at(Point p) override;
    Widget *widget_at(Point p) override;
    void collect_focusables(std::vector<Widget *> &out) override;
    void collect_mnemonics(std::vector<Widget *> &out) override;
    void for_each_child(std::function<void(Widget *)> const &callback) override;
    void on_theme_changed() override;

  private:
    struct Tab {
        std::string title;
        std::string tooltip;
        bool closable = true;
    };

    void notify_current_changed(int index);
    void swap_adjacent_tabs(int a, int b);
    void update_tab_bar_visibility(bool was_hidden);

    static constexpr float close_btn_size_ = 14.0f;
    static constexpr float close_btn_gap_ = 6.0f;

    float tab_bar_thickness() const;
    float tab_size(int i) const;
    void layout_content();
    void update_scroll_bounds();
    bool handle_tab_drag(MouseEvent const &event);

    struct HitResult {
        int tab = -1;
        bool on_close = false;
    };
    HitResult hit_test_tab(Point p) const;

    Signal<int> current_changed_;
    Signal<int, int> tab_moved_;
    std::unique_ptr<class StackedLayout> content_layout_;
    std::vector<Tab> tabs_;
    TabOrientation orientation_ = TabOrientation::North;
    int current_ = 0;
    int hovered_tab_ = -1;
    int hovered_close_ = -1;

    std::shared_ptr<Widget> leading_widget_;
    std::shared_ptr<Widget> trailing_widget_;

    std::unique_ptr<class Button> prev_button_;
    std::unique_ptr<class Button> next_button_;

    bool show_scroll_buttons_ = false;
    float scroll_offset_ = 0;
    bool tabs_closable_ = true;
    float min_tab_width_ = 0.0f;
    float tab_font_size_ = 0.0f;
    bool tabs_movable_ = true;
    bool focus_on_tab_click_ = true;
    bool focus_content_on_change_ = true;
    bool tab_bar_auto_hide_ = false;
    bool collapsible_ = false;
    bool collapsed_ = false;

    bool dragging_ = false;
    bool drag_active_ = false; // past drag_threshold; the tab actually follows the pointer
    int drag_tab_ = -1;
    float drag_start_x_ = 0;
    float drag_offset_x_ = 0;
    int pending_collapse_tab_ = -1; // tab pressed down for collapse; collapse fires on release
};

} // namespace svision3
