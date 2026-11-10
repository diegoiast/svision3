// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Diego Iastrubni <diegoiast@gmail.com>

#include "svision3/window_title_bar.hpp"
#include "i18n/translate.hpp"
#include "svision3/layout.hpp"
#include "svision3/painter.hpp"
#include "svision3/platform.hpp"
#include "svision3/theme.hpp"
#include "svision3/widget.hpp"
#include "svision3/window.hpp"

#include <algorithm>
#include <memory>
#include <spdlog/spdlog.h>

namespace svision3 {

// How far the pointer must travel from the press before a drag on a maximized window's title bar
// is treated as "the user wants to pull this window loose" rather than as a click.
static constexpr auto drag_threshold = 5.0f;

static auto widget_index(HBoxLayout const &layout, Widget const *widget) -> int {
    auto const &items = layout.items();
    for (auto i = 0; i < static_cast<int>(items.size()); ++i) {
        if (items[i].widget.get() == widget) {
            return i;
        }
    }
    return -1;
}

TitlebarButton::TitlebarButton(DecorationButton type, std::string tooltip, Size size_hint)
    : Button(""), type_(type), custom_size_hint(size_hint) {
    set_flat(true);
    set_tooltip(std::move(tooltip));
}

void TitlebarButton::paint(Painter &painter) {
    auto interaction = ButtonState::Normal;
    if (is_pressed()) {
        interaction = ButtonState::ClickedInside;
    } else if (is_hovered()) {
        interaction = ButtonState::Hovered;
    }
    auto wstate = WidgetState{
        .interaction = interaction,
        .focused = is_focused(),
        .enabled = is_enabled(),
        .window_active = window_ ? window_->is_active() : true,
        .checked = is_checked(),
    };
    // PlatformCsd and PlatformCsdWithAppPalette keep the platform's button glyphs even while the
    // application theme changes; only the palette source differs. ThemeCsd resolves to
    // Theme::current() here anyway.
    auto const &theme = window_ ? window_->decoration_theme() : Theme::current();
    theme.draw_window_button(painter, {0, 0, rect_.width, rect_.height}, type_, wstate);
}

TitleBarIcon::TitleBarIcon(Window *w) : Button(""), window_(w) {
    set_focusable(false);
    set_flat(true);
}

void TitleBarIcon::set_image(Icon const &icon) {
    icon_image_ = icon;
    if (window_) {
        window_->request_redraw("title bar icon");
    }
}

void TitleBarIcon::paint(Painter &painter) {
    // Deliberately not Button::paint(): the window icon is an affordance, not a button face.
    // Button draws a hover/pressed background, which around a 16px icon reads as a stray frame
    // floating in the title bar -- and Windows' own title bar icon has no hover treatment at all.
    // Button is still the base class for its press/state handling, just not its chrome.
    if (!icon_image_ || icon_image_->width <= 0 || icon_image_->height <= 0) {
        return;
    }
    // Scaled rather than drawn at native size: platform default icons aren't all 16x16 (X11's is
    // 32x32, for a crisper _NET_WM_ICON/taskbar image), and Widget::draw() clips to rect_, so a
    // larger source would otherwise just get cropped to its center instead of shrunk to fit.
    auto iw = static_cast<float>(icon_image_->width);
    auto ih = static_cast<float>(icon_image_->height);
    auto scale = std::min(rect_.width / iw, rect_.height / ih);
    auto dw = iw * scale;
    auto dh = ih * scale;
    painter.draw_image_scaled(*icon_image_,
                              {(rect_.width - dw) / 2.0f, (rect_.height - dh) / 2.0f, dw, dh});
}

bool TitleBarIcon::handle_mouse(MouseEvent const &event) {
    // Deliberately not Button's on_click: a system menu opens on press, not on release, which is
    // what Windows itself does for the title bar icon. Everything else (hover/pressed state) is
    // left to Button.
    if (event.type == MouseEvent::Type::Press && hit_test(event.position)) {
        // map_to_window() walks the real parent chain (icon -> layout -> WindowTitleBar ->
        // root_), so it already lands in full window-local coordinates, shadow included --
        // no separate compensation needed (see WindowTitleBar::create_title_layout()). The x
        // component is then pinned to the visible window's own left edge (content_rect().x,
        // past the CSD shadow/border) rather than kept as the icon's mapped position: native
        // window menus (KWin/Breeze included) anchor to the window edge when triggered from
        // the icon, not to wherever the icon happens to sit -- and not to the outer edge of
        // the invisible shadow padding either, which x=0 would land on.
        auto menu_pos = map_to_window({0, rect_.height});
        menu_pos.x = window_->content_rect().x;
        window_->platform_window()->show_system_menu(menu_pos);
        return true;
    }
    return Button::handle_mouse(event);
}

WindowTitleBar::WindowTitleBar(Window *w) { set_window(w); }

auto WindowTitleBar::create_title_layout() -> HBoxLayout * {
    layout = new HBoxLayout();
    layout->set_parent(this);
    return layout;
}

void WindowTitleBar::initializeTitleBar() {
    layout = create_title_layout();
    layout->set_window(window_);
    layout->set_margins(Margins{4.0f, 12.0, 4.0, 12.0f});
    layout->set_spacing(4.0f);

    icon_widget = new TitleBarIcon(window_);
    icon_widget->set_min_size({16, 16});
    icon_widget->set_max_size({16, 16});
    icon_widget->set_image(window_->get_icon());

    close_btn = new TitlebarButton(DecorationButton::Close, _("Close"));
    close_btn->on_click = [this] { window_->close(); };

    min_btn = new TitlebarButton(DecorationButton::Minimize, _("Minimize"));
    min_btn->on_click = [this] { window_->minimize(); };

    max_btn = new TitlebarButton(DecorationButton::Maximize, _("Zoom"));
    max_btn->on_click = [this] {
        if (window_->is_maximized()) {
            window_->restore();
        } else {
            window_->maximize();
        }
    };

    sync_button_states();

    layout->add_widget(std::unique_ptr<Widget>(icon_widget));
    title_label = new Label(std::string{window_->title()});
    title_label->set_alignment(Alignment::Center).set_shrinkable(true).set_elide(true);
    layout->add_widget(std::unique_ptr<Label>(title_label), 1);
    layout->add_widget(std::unique_ptr<Widget>(min_btn));
    layout->add_widget(std::unique_ptr<Widget>(max_btn));
    layout->add_widget(std::unique_ptr<Widget>(close_btn));
}

auto WindowTitleBar::create_btn(DecorationButton type) -> Button * {
    auto tooltip = std::string("");

    switch (type) {
    case DecorationButton::Close:
        tooltip = _("Close");
        break;
    case DecorationButton::Minimize:
        tooltip = _("Minimize");
        break;
    case DecorationButton::Maximize:
        tooltip = _("Maximize");
        break;
    case DecorationButton::Restore:
        tooltip = _("Restore");
        break;
    case DecorationButton::Menu:
        tooltip = _("Menu");
        break;
    }

    auto *btn = new TitlebarButton(type, tooltip);
    btn->on_click = [this, type, btn] {
        switch (type) {
        case DecorationButton::Close:
            window_->close();
            break;
        case DecorationButton::Minimize:
            window_->minimize();
            break;
        case DecorationButton::Maximize:
            window_->maximize();
            break;
        case DecorationButton::Restore:
            window_->restore();
            break;
        case DecorationButton::Menu: {
            auto menu_pos = map_to_window({btn->rect().x, btn->rect().y + btn->rect().height});
            window_->platform_window()->show_system_menu(menu_pos);
            break;
        }
        }
    };
    return btn;
}

void WindowTitleBar::sync_button_states() {
    if (min_btn) {
        min_btn->set_enabled(window_->is_minimizable());
    }
    if (max_btn) {
        max_btn->set_enabled(window_->is_maximizable());
        max_btn->set_tooltip(window_->is_maximized() ? _("Restore") : _("Maximize"));
        // The tooltip swap above only ever touched text -- the icon glyph itself was fixed to
        // whatever DecorationButton the theme constructed it with (always ::Maximize), so it
        // never actually showed "restore" once the window was maximized. max_btn is declared as
        // the generic Button* every other titlebar button uses, but every theme constructs it as
        // a TitlebarButton, so this cast is safe.
        if (auto *titlebar_btn = dynamic_cast<TitlebarButton *>(max_btn)) {
            titlebar_btn->set_type(window_->is_maximized() ? DecorationButton::Restore
                                                           : DecorationButton::Maximize);
        }
    }
    if (close_btn) {
        close_btn->set_enabled(window_->is_closable());
    }
}

Size WindowTitleBar::size_hint() const {
    auto const &theme = window_ ? window_->decoration_theme() : Theme::current();
    auto const &m = theme.style.window_decoration;
    return {100.0f, m.top};
}

void WindowTitleBar::paint(Painter &painter) {
    auto const &pal = window_->decoration_theme().palette;
    auto active = window_->is_active();
    auto bg = active ? pal.accent : pal.window;
    auto fg = active ? pal.highlighted_text : pal.text_disabled;

    // FIXME: it would be nice for this to be changable from other themes
    painter.fill_rect({0, 0, rect_.width, rect_.height}, bg);
    sync_button_states();

    // FIXME: update window label only when the window title changed
    title_label->set_text(std::string(window_->title()));
    // FIXME: update color on blur/active
    title_label->set_color(fg);
    layout->paint(painter);
}

void WindowTitleBar::set_rect(Rect const &rect) {
    Widget::set_rect(rect);
    if (layout) {
        layout->set_rect(rect);
    }
}

Widget *WindowTitleBar::widget_at(Point p) {
    if (!is_visible() || !hit_test(p)) {
        return nullptr;
    }
    // The layout is given this widget's own rect (see set_rect) and positions its children from
    // its own origin, so our local point can be handed straight down -- the same convention
    // handle_mouse() already relies on when it forwards events to the layout.
    //
    // Only resolve into a child that can actually act on the point (Widget::blocks_hit_test()).
    // title_label, for instance, stretches to fill the whole draggable middle of the bar but
    // never handles mouse input -- Press events go straight to whatever widget_at() resolves to
    // (no bubbling back up on rejection), so handing it a purely decorative child directly would
    // swallow the click before WindowTitleBar::handle_mouse() ever runs and the window could no
    // longer be dragged. Buttons/icon (which do handle input, or want tooltip hover resolution)
    // still resolve normally; anything that opts out is treated as part of the plain bar surface.
    if (layout) {
        if (auto *child = layout->widget_at(p); child && child->blocks_hit_test()) {
            return child;
        }
    }
    return this;
}

void WindowTitleBar::for_each_child(std::function<void(Widget *)> const &callback) {
    if (layout) {
        layout->for_each_child(callback);
    }
}

void WindowTitleBar::collect_mnemonics(std::vector<Widget *> &out) {
    // Widget's default does nothing, and the title bar is not a layout, so without this the walk
    // from Window::handle_key() stops here and Alt+letter never reaches a widget in the title bar.
    for_each_child([&out](Widget *child) {
        if (child->is_visible()) {
            child->collect_mnemonics(out);
        }
    });
}

void WindowTitleBar::set_icon(Icon const &icon) {
    if (icon_widget) {
        icon_widget->set_image(icon);
    } else {
        spdlog::warn("WindowTitleBar::set_icon called but icon_widget is null!");
    }
}

void WindowTitleBar::set_csd_widget(std::shared_ptr<Widget> widget, CsdWidgetPosition position) {
    if (!layout) {
        return;
    }
    auto leading = position == CsdWidgetPosition::Leading;
    auto &slot = leading ? leading_csd_widget : trailing_csd_widget;
    if (slot) {
        auto index = widget_index(*layout, slot.get());
        if (index >= 0) {
            layout->release_item(index);
        }
        slot.reset();
    }
    if (!widget || !title_label) {
        return;
    }

    auto title_index = widget_index(*layout, title_label);
    if (title_index < 0) {
        title_index = leading ? 0 : static_cast<int>(layout->items().size());
    }
    widget->set_window(window_);
    slot = widget;
    layout->insert_widget(leading ? title_index : title_index + 1, std::move(widget));
}

void WindowTitleBar::clear_csd_widgets() {
    set_csd_widget(nullptr, CsdWidgetPosition::Leading);
    set_csd_widget(nullptr, CsdWidgetPosition::Trailing);
}

void WindowTitleBar::pull_loose_from_maximized(MouseEvent const &event) {
    auto *platform = window_->platform_window();
    auto maximized_size = window_->size();

    // Where the pointer is on screen right now. Only knowable where the platform tracks window
    // positions at all -- on Wayland the restore below is all we can do, and the compositor is
    // the one that decides where the surface ends up.
    auto can_place = platform->can_set_position();
    auto pointer_in_window = map_to_window(event.position);
    auto origin = can_place ? platform->position() : Point{};

    window_->restore();

    if (!can_place) {
        return;
    }
    // On backends where unmaximizing is asynchronous the new size is not known yet, and placing
    // the window from the stale one would just shove it sideways for no reason.
    auto restored_size = window_->size();
    if (restored_size.width >= maximized_size.width) {
        return;
    }

    // Land the window under the pointer holding the same relative spot on the title bar that was
    // grabbed, which is what a native title bar does. The restored window carries a shadow inset
    // the maximized one does not, so the bar no longer starts at the window's own corner.
    auto const &style = Theme::current().style;
    auto inset = style.border_width + style.shadow.size;
    auto ratio = rect_.width > 0 ? press_position.x / rect_.width : 0.5f;
    auto grab_x = inset + ratio * std::max(0.0f, restored_size.width - 2 * inset);
    auto grab_y = inset + press_position.y;
    platform->set_position(
        {origin.x + pointer_in_window.x - grab_x, origin.y + pointer_in_window.y - grab_y});
}

bool WindowTitleBar::handle_mouse(MouseEvent const &event) {
    if (layout->handle_mouse(event)) {
        return true;
    }

    // Checked before the bounds test below: a drag that unmaximizes naturally pulls the pointer
    // off the bar, and the release ending it can land anywhere.
    if (pending_move) {
        if (event.type == MouseEvent::Type::Drag) {
            auto dx = event.position.x - press_position.x;
            auto dy = event.position.y - press_position.y;
            if (dx * dx + dy * dy < drag_threshold * drag_threshold) {
                return true;
            }
            pending_move = false;
            pull_loose_from_maximized(event);
            // The press serial, not the drag's: compositors validate a move request against the
            // input event that is meant to have started it.
            window_->start_system_move(press_serial);
            return true;
        }
        if (event.type == MouseEvent::Type::Release) {
            pending_move = false;
            return true;
        }
    }

    auto local_rect = Rect{0, 0, rect_.width, rect_.height};
    if (!local_rect.contains(event.position)) {
        return false;
    }

    if (event.type == MouseEvent::Type::Press) {
        if (event.button == 1) { // Right click
            auto menu_pos = map_to_window(event.position);
            window_->platform_window()->show_system_menu(menu_pos);
            return true;
        }
        if (event.click_count == 2) {
            if (window_->is_maximized()) {
                window_->restore();
            } else {
                window_->maximize();
            }
            return true;
        }
        if (window_->is_maximized() && !window_->platform_window()->system_move_unmaximizes()) {
            pending_move = true;
            press_position = event.position;
            press_serial = event.serial;
            return true;
        }
        // Handing the press straight over covers the maximized case too on platforms that pull
        // the window loose themselves -- including leaving it maximized when the press turns out
        // to be a plain click rather than a drag.
        window_->start_system_move(event.serial);
        return true;
    }
    return false;
}

} // namespace svision3
