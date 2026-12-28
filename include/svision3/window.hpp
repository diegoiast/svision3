// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Diego Iastrubni <diegoiast@gmail.com>

#pragma once

#include "svision3/command.hpp"
#include "svision3/events.hpp"
#include "svision3/image.hpp"
#include "svision3/painter.hpp"
#include "svision3/subscription.hpp"
#include "svision3/toast_widget.hpp"
#include "svision3/types.hpp"
#include "svision3/widget.hpp"

#include <algorithm>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace svision3 {

class PlatformWindow;
class Theme;
class WindowTitleBar;

struct Popup {
    Rect bounds;
    std::function<void(Painter &)> on_paint;
    std::function<bool(MouseEvent const &)> on_mouse;
    std::function<bool(KeyEvent const &)> on_key;
    std::function<void()> on_close;
};

class Window {
  public:
    Window(std::string_view title, Size size, WindowOptions options = {});
    ~Window();

    Window(Window const &) = delete;
    Window &operator=(Window const &) = delete;

    void add_command(Command::Ptr cmd) { global_commands_.push_back(std::move(cmd)); }
    void remove_command(Command::Ptr const &cmd) {
        auto it = std::find(global_commands_.begin(), global_commands_.end(), cmd);
        if (it != global_commands_.end()) {
            global_commands_.erase(it);
        }
    }
    std::vector<Command::Ptr> const &global_commands() const { return global_commands_; }

    std::weak_ptr<Widget> add_widget(std::shared_ptr<Widget> widget);

    // Returns a weak_ptr to the widget passed in -- not to the CSD wrapper this
    // may put above it, which is an implementation detail of the window.
    std::weak_ptr<Widget> set_root(std::shared_ptr<Widget> root);
    void on_theme_changed();
    void show();
    void hide();
    void close();
    // What the user's close gestures call -- the title bar's close button,
    // Alt+F4, the window manager's close -- on every backend: asks
    // on_close_requested, then close()s unless it returned false. close()
    // itself never asks, so code closing its own window isn't re-entered.
    void request_close();
    // Return false to keep the window open (e.g. "save changes?"). Dialogs use
    // it to report a close by the title bar as a cancel.
    std::function<bool()> on_close_requested;
    void request_redraw(std::string_view reason = "other");

    void show_toast(std::string text, std::string title = "", std::string icon_path = "",
                    float timeout = 10.0f);
    void show_toast(ToastBuilder const &builder);
    void close_toast(ToastWidget *toast);
    void relayout_toasts();

    void open_popup(Popup popup);
    void close_popup();
    void close_all_popups();
    bool has_popup() const { return !popups_.empty(); }
    size_t num_popups() const { return popups_.size(); }

    std::function<bool(KeyEvent const &)> on_key;

    // Fired when the window moves to a display with a different DPI/scale factor.
    // The argument is the new scale (1.0 == 100%). Platforms deliver this from their
    // native per-window DPI-change notification, so it is event-driven, not polled.
    std::function<void(float)> on_scale_changed;

    void handle_paint(Painter &painter);
    void handle_mouse(MouseEvent const &event);
    // Called by platform backends when the pointer leaves the window entirely, so the
    // currently hovered widget receives a Leave event and clears its hover state (native
    // move events stop at the window edge and would otherwise leave it stuck hovered).
    void handle_mouse_leave();
    void handle_key(KeyEvent const &event);
    void handle_resize(Size new_size);
    void handle_activate(bool active);
    void handle_maximized(bool maximized);

    // Called by platform backends when the native window's scale factor changes.
    // Deduplicates, relayouts, repaints, and fires on_scale_changed.
    void handle_scale_changed(float new_scale);
    bool is_active() const { return is_active_; }
    bool is_maximized() const { return is_maximized_; }
    void relayout();

    Window &resize_to_fit();

    void set_cursor(CursorShape shape);

    void set_options(WindowOptions options) { options_ = options; }
    WindowOptions options() const { return options_; }

    // The effective decoration mode for this window (after the platform's needs_csd() fallback).
    DecorationMode decoration_mode() const { return decoration_mode_; }
    // Changes the mode at runtime by rebuilding the CSD chrome. Platforms that only negotiate
    // native decorations when the window is created may keep their existing frame until then.
    // Inherit is rejected: by the time a window exists, it already has a concrete mode.
    void set_decoration_mode(DecorationMode mode);

    // The theme that decides the CSD title bar's layout, geometry, colours and decoration glyphs.
    // For ThemeCsd this is Theme::current(); for PlatformCsd it is the detected desktop's theme,
    // so the title bar keeps the host's look while the application theme changes. For
    // PlatformCsdWithAppPalette it is the detected desktop's theme for layout/geometry/glyphs,
    // with Theme::current()->palette for colours.
    auto decoration_theme() const -> Theme const &;

    // Places an application widget in the CSD title bar: CsdWidgetPosition::Leading puts it before
    // the title label, CsdWidgetPosition::Trailing after it (between the title and the window
    // buttons on the usual layouts). The window keeps the widget and re-inserts it when the title
    // bar is rebuilt, e.g. on a theme change. Pass nullptr to remove the widget from that slot.
    // Ignored while decorations are native.
    void set_csd_widget(std::shared_ptr<Widget> widget,
                        CsdWidgetPosition position = CsdWidgetPosition::Leading);

    // Combine the requested WindowOptions with a live query of the native window/WM/compositor,
    // so an external, out-of-band change to the native window (e.g. a raw Win32/Cocoa call)
    // can only ever make an action *more* restricted than what was requested, never less.
    bool is_resizable() const;
    bool is_movable() const;
    bool is_minimizable() const;
    bool is_maximizable() const;
    bool is_closable() const;

    void start_system_move(uint32_t serial);
    void start_system_resize(WindowEdge edge, uint32_t serial);
    void minimize();
    void maximize();
    void restore();

    std::string_view title() const { return title_; }
    void set_title(std::string_view t);
    void set_icon(Icon const &icon);
    Icon get_icon() const;
    void set_min_size(Size s);
    void set_max_size(Size s);
    Size min_size() const;
    Size max_size() const { return max_size_; }
    Size content_min_size() const;
    Size size() const { return size_; }
    // The window's client area, excluding the CSD border/shadow that surrounds it -- popups
    // (menus, dropdowns, tooltips) must clamp to this, not to size(), or they end up positioned
    // out over the shadow instead of against the window's actual visible edge.
    Rect content_rect() const;

    int start_timer(float interval_sec, std::function<void()> callback, bool repeats = true);
    void stop_timer(int timer_id);

    void hide_tooltip();
    bool save_to_png(std::string const &path);
    nlohmann::json to_json() const;
    float scale_factor() const;

    PlatformWindow *platform_window() const;
    std::string_view painter_name() const;
    void grab_pointer();
    void ungrab_pointer();

    void set_focused_widget(Widget *w);
    Widget *focused_widget() const { return focused_widget_; }

    // Fires after the focused widget changes, with the new one (which may be
    // null). This is how anything that tracks "what is the user working on" stays
    // current without polling -- see CommandSource.
    [[nodiscard]] Subscription on_focus_changed(std::function<void(Widget *)> callback) {
        return focus_changed_.connect(std::move(callback));
    }

    // Fires from forget_widget(), with the root of the subtree being dropped.
    // Anything caching a raw Widget* of its own needs this for the same reason
    // the window does: ~Widget() does not announce itself.
    [[nodiscard]] Subscription on_widget_forgotten(std::function<void(Widget *)> callback) {
        return widget_forgotten_.connect(std::move(callback));
    }

    // True when `needle` is `root` or nested anywhere inside it. Exposed because
    // every listener of on_widget_forgotten() has to ask exactly this question.
    static bool contains_widget(Widget *root, Widget *needle);

    // Drops every reference the window holds to this widget and anything nested
    // inside it. Call before destroying a widget that may be focused or hovered:
    // the window keeps raw pointers, and ~Widget() does not announce itself, so
    // otherwise they are left dangling.
    void forget_widget(Widget *widget);

    // A widget that receives keys ahead of the focused widget, for as long as it
    // holds the keyboard. A menubar navigated from the keyboard needs this: it is
    // not focused itself, and without it the arrow keys go to whatever widget is,
    // which is usually happy to consume them.
    void set_key_grab(Widget *widget) { key_grab_ = widget; }
    Widget *key_grab() const { return key_grab_; }

    struct Statistics {
        uint64_t total_draws = 0;
        double avg_fps = 0;
        double avg_draw_time_ms = 0;
        double avg_repaint_time_ms = 0;
    };

    Statistics const &statistics() const;
    void reset_statistics();
    void set_statistics_logging_enabled(bool enabled);
    bool is_statistics_logging_enabled() const;

  private:
    // (Re)builds root_ from content_root_, wrapping it with a CSD title bar when needed.
    void rebuild_chrome();
    void apply_csd_widgets();
    bool dispatch_key_event_recursive(Widget *w, KeyEvent const &event);
    bool dispatch_to_focus_chain(KeyEvent const &event);
    bool dispatch_to_focused_commands(KeyEvent const &event);
    bool dispatch_to_commands(KeyEvent const &event);
    // The first accelerator, under `w` or its children, for a modified key press.
    Command::Ptr find_accelerator(Widget *w, KeyEvent const &event) const;
    void focus_next(bool reverse);
    void update_tooltip(Widget *under, Point mouse_pos);
    void apply_tooltip_text_change();
    void show_tooltip();
    void show_rich_tooltip();
    void show_tooltip_window(std::string const &text, Point screen_pos);
    void hide_tooltip_window();
    void start_toast_timer();

    void draw_debug_frames_recursive(Painter &painter, Widget *widget);
    void draw_widget_inspector(Painter &painter);

    std::string title_;
    Size size_;
    uint32_t last_serial_ = 0;
    WindowOptions options_;
    DecorationMode decoration_mode_ = DecorationMode::Native;
    // The caller's root widget, kept separately from root_ (which may be the CSD wrapper VBox)
    // so switching decoration modes can re-wrap it without guessing the wrapper's structure.
    std::shared_ptr<Widget> content_root_;
    Size min_size_;
    Size max_size_;
    // FIXME: do we really need a "root" widget?
    std::shared_ptr<Widget> root_;
    WindowTitleBar *title_bar_ = nullptr;
    std::shared_ptr<Widget> leading_csd_widget_;
    std::shared_ptr<Widget> trailing_csd_widget_;
    std::vector<std::shared_ptr<Widget>> widgets_;
    std::vector<Command::Ptr> global_commands_;
    bool is_active_ = true;
    bool is_maximized_ = false;
    float scale_ = 1.0f;
    // Liveness flag for the theme observer only. Cannot be a weak_ptr<Window>
    // even though Application now owns windows by shared_ptr: the observer is
    // registered from the constructor, before any shared_ptr owns this.
    std::shared_ptr<bool> theme_observer_alive_ = std::make_shared<bool>(true);
    Widget *focused_widget_ = nullptr;
    Widget *saved_focus_ = nullptr;
    Widget *key_grab_ = nullptr;
    Signal<Widget *> focus_changed_;
    Signal<Widget *> widget_forgotten_;
    std::vector<Popup> popups_;
    CursorShape current_cursor_ = CursorShape::Arrow;
    Widget *hovered_widget_ = nullptr;
    Widget *captured_widget_ = nullptr;
    // Only tracked while debug_show_inspector is on. Unlike hovered_widget_ (which must respect
    // each widget's widget_at()/blocks_hit_test() so real dispatch -- e.g. window dragging via a
    // title bar's label -- keeps working), this resolves the deepest widget geometrically under
    // the pointer regardless of blocks_hit_test(), so the inspector can still show details for
    // purely-decorative widgets like Label. See draw_widget_inspector().
    Widget *inspector_widget_ = nullptr;

    Widget *tooltip_widget_ = nullptr;
    int tooltip_timer_id_ = 0;
    bool tooltip_visible_ = false;
    Point tooltip_mouse_pos_;
    std::string tooltip_text_;

    int toast_timer_id_ = 0;

    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace svision3
