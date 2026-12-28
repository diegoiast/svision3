// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Diego Iastrubni <diegoiast@gmail.com>

#pragma once

#include "svision3/command.hpp"
#include "svision3/events.hpp"
#include "svision3/painter.hpp"
#include "svision3/types.hpp"
#include <algorithm>
#include <functional>
#include <memory>
#include <nlohmann/json_fwd.hpp>
#include <optional>
#include <string>
#include <vector>

#define DECLARE_WIDGET(ClassName)                                                                  \
    std::string_view class_name() const override { return #ClassName; }

namespace svision3 {

class Window;

template <typename Derived> struct Fluent {
    Derived &self() { return static_cast<Derived &>(*this); }
};

class Widget {
  public:
    virtual ~Widget() = default;

    // This is a global flag, which will force all widgets to draw a red
    // dashed-border around the perimiters and dotted red border around
    // layouts.
    static bool debug_show_frames;

    // This is a global flag. When set, the window will draw an overlay next
    // to the hovered widget showing its to_json() attributes (type,
    // dimensions, and other properties).
    static bool debug_show_inspector;

    void add_command(Command::Ptr cmd) { commands_.push_back(std::move(cmd)); }
    void remove_command(Command::Ptr const &cmd) {
        auto it = std::find(commands_.begin(), commands_.end(), cmd);
        if (it != commands_.end()) {
            commands_.erase(it);
        }
    }
    std::vector<Command::Ptr> const &commands() const { return commands_; }

    void draw(Painter &painter);
    virtual void paint(Painter &painter) = 0;
    virtual bool handle_mouse(MouseEvent const &event) = 0;
    virtual bool handle_key(KeyEvent const &event) { return false; }

    // The window-level shortcut this widget owns for a key press, if any (a menu item's
    // accelerator). The window asks for these before the focused widget sees a key that has
    // Ctrl, Alt or Super held, so an accelerator wins over text input.
    virtual Command::Ptr accelerator_for(KeyEvent const &event) const { return nullptr; }
    virtual Size size_hint() const { return {0, 0}; }

    virtual void set_rect(Rect const &rect) {
        if (rect_ == rect) {
            return;
        }
        rect_ = rect;
        state.layout_dirty = true;
    }
    Rect const &rect() const { return rect_; }

    // FIXME: is this needed? rect can do this already
    bool hit_test(Point p) const {
        return p.x >= 0 && p.x <= rect_.width && p.y >= 0 && p.y <= rect_.height;
    }

    // Re-layouts widgets, and parent. Then redraws main window.
    void invalidate_layout();

    virtual Widget &set_layout_dirty(bool dirty);
    virtual bool is_layout_dirty() const { return state.layout_dirty; }
    virtual Widget &set_focusable(bool f);
    virtual bool is_focusable() const { return state.focusable; }
    virtual Widget &set_focused(bool focused);
    virtual bool is_focused() const { return state.focused; }
    virtual Widget &set_enabled(bool e);
    virtual bool is_enabled() const { return state.enabled; }
    virtual Widget &set_visible(bool v);
    virtual bool is_visible() const { return state.visible; }
    virtual Widget &set_on_top(bool v);
    virtual bool is_on_top() const { return state.on_top; }

    // Whether a widget_at()/find_focusable_at() traversal is allowed to resolve directly to this
    // widget as a click/hover target. Purely decorative widgets that never act on mouse input
    // (e.g. Label) should return false so a parent container -- most notably WindowTitleBar --
    // can treat a hit on them as "no interactive child here" and fall back to handling the event
    // itself (e.g. starting a window drag) instead of the event being silently swallowed by a
    // child whose handle_mouse() is a no-op.
    virtual bool blocks_hit_test() const { return true; }

    // FIXME: really? is this a good API?
    bool can_get_non_focus_input() const { return state.non_focus_input; }

    // Whether focusing this widget makes it the application's command context --
    // the thing whose commands() fill the menus and toolbars (see CommandSource).
    //
    // Opt-in, and deliberately so. Most focusable widgets are chrome rather than
    // documents: a toolbar combobox, a button, a dock header's filter field. If
    // every focused widget became the context, clicking a button would empty the
    // Edit menu, and a LineInput in a toolbar -- which registers its own
    // cut/copy/paste -- would quietly hijack it. Document-shaped widgets turn this
    // on for themselves; anything else focuses without disturbing the menus.
    bool is_command_context() const { return state.command_context; }
    Widget &set_command_context(bool enabled) {
        state.command_context = enabled;
        return *this;
    }

    virtual void on_focus() {}
    virtual void on_blur() {}
    virtual void on_theme_changed();

    bool is_effectively_visible() const;
    Widget &show() {
        set_visible(true);
        return *this;
    }
    Widget &hide() {
        set_visible(false);
        return *this;
    }

    void set_min_size(Size s) { min_size_ = s; }
    void set_max_size(Size s) { max_size_ = s; }
    Size min_size() const { return min_size_; }
    Size max_size() const { return max_size_; }

    virtual Widget *find_focusable_at(Point p) {
        if (is_focusable() && state.enabled && state.visible && hit_test(p)) {
            return this;
        }
        return nullptr;
    }

    virtual void collect_focusables(std::vector<Widget *> &out) {
        if (is_focusable() && is_enabled() && is_visible()) {
            out.push_back(this);
        }
    }

    virtual CursorShape cursor() const { return CursorShape::Arrow; }

    virtual Widget *widget_at(Point p) {
        if (state.visible && hit_test(p)) {
            return this;
        }
        return nullptr;
    }

    virtual bool trigger_mnemonic(std::string_view /*key*/) { return false; }
    virtual void collect_mnemonics(std::vector<Widget *> &out) { (void)out; }
    virtual void for_each_child(std::function<void(Widget *)> const &callback) { (void)callback; }

    static bool dispatch_mouse_event(Widget *w, MouseEvent const &event);

    virtual void set_window(Window *w) { window_ = w; }
    Window *window() const { return window_; }

    // FIXME: this calls the platform->rasterizer. I wonder how can we improve
    // FIXME: in practice Platform and Painter should have the same rasterizer
    //        - but in practice this may differ. We should choose the rasterizer
    //        from the painter.
    Size measure_text(std::string_view text, float font_size, FontFamily font = FontFamily::System,
                      bool bold = false, bool italic = false) const;
    Painter::FontMetrics font_metrics(float font_size, FontFamily font = FontFamily::System) const;

    void set_parent(Widget *p) { parent_ = p; }
    Widget *parent() const { return parent_; }

    auto map_to_window(Point p) const -> Point;
    auto map_from_window(Point p) const -> Point;

    Widget &set_tooltip(std::string text);
    virtual std::string const &tooltip() const { return state.tooltip; }

    void set_markdown_tooltip(std::string markdown);
    bool tooltip_is_markdown() const { return state.tooltip_markdown; }
    Widget &set_background_color(std::optional<Color> c);
    std::optional<Color> background_color() const { return background_color_; }

    virtual nlohmann::json to_json() const;
    virtual void from_json(nlohmann::json const &j);
    virtual std::string_view class_name() const { return "Widget"; }

    // When enabled, Widget::paint_background() draws a standard bordered frame and
    // Widget::draw() clips content to the rounded interior. Call in the constructor.
    Widget &set_frame(bool enabled, bool sunken = false);
    bool has_frame() const { return has_frame_; }

    virtual void paint_background(Painter &painter);
    virtual float content_inset() const;

    // Delivers a key event to this widget, honoring its focus gate: matches
    // registered command shortcuts first (regardless of focus), then calls
    // handle_key() only if the widget is focused or accepts non-focus input.
    // Containers forwarding key events to a child (e.g. TabWidget to its
    // current tab) should call this instead of handle_key() directly, so the
    // child's own focus state is respected rather than bypassed.
    bool dispatch_key_event(KeyEvent const &event);
    // Runs only this widget's own commands for the key, not handle_key(). Returns true when one
    // of them ran. Window uses it so a focused widget's shortcut (its Ctrl+A) wins over a window
    // accelerator with the same key.
    bool dispatch_own_command(KeyEvent const &event);

  protected:
    struct {
        bool layout_dirty = true;
        bool focused = false;
        bool enabled = true;
        bool visible = true;
        bool focusable = false;
        bool non_focus_input = false;
        bool command_context = false;
        bool on_top = false;
        bool tooltip_markdown = false;
        std::string tooltip;
    } state;

    Rect rect_;
    Size min_size_;
    Size max_size_;

    // FIXME: convert to weak_reference
    Window *window_ = nullptr;
    // FIXME: convert to weak_reference
    Widget *parent_ = nullptr;
    std::vector<Command::Ptr> commands_;
    std::optional<Color> background_color_;
    bool has_frame_ = false;
    bool frame_sunken_ = false;
};

} // namespace svision3
