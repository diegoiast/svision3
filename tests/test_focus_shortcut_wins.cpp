// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Diego Iastrubni <diegoiast@gmail.com>

// Ctrl+A in a focused text field selected the whole document of the editor, because a window
// accelerator (the Edit menu's Select All) ran before the field's own command. The field's own
// command must come first.

#include "svision3/line_input.hpp"
#include "svision3/layout.hpp"
#include "svision3/menu.hpp"
#include "svision3/menubar.hpp"
#include "svision3/theme.hpp"
#include "svision3/theme_factory.hpp"
#include "svision3/window.hpp"
#include <catch2/catch_test_macros.hpp>

using namespace svision3;

TEST_CASE("a focused field's Ctrl+A wins over a menu accelerator with the same key",
          "[window][keynav]") {
    Theme::set_current(ThemeFactory::create(ThemeStyle::Win11, ColorScheme::Light));
    Window win{"focus shortcut", {400, 300}};

    auto menubar = std::make_shared<MenuBar>();
    auto edit = menubar->add_menu("Edit");
    auto menu_ran = false;
    auto menu_select_all = Command::create("Menu Select All", [&] { menu_ran = true; });
    menu_select_all->set_shortcut("Ctrl+A");
    edit->add_action(menu_select_all);

    auto input = std::make_shared<LineInput>("hint");
    input->set_text("abc");

    auto layout = std::make_unique<VBoxLayout>();
    layout->add_widget(menubar);
    layout->add_widget(input);
    win.set_root(std::move(layout));
    win.handle_resize({400, 300});
    win.set_focused_widget(input.get());

    auto e = KeyEvent{};
    e.type = KeyEvent::Type::Press;
    e.key = Key::A;
    e.text = "a";
    e.ctrl = true;
    win.handle_key(e);

    CHECK_FALSE(menu_ran);

    // The field selected its text, so typing replaces all of it.
    auto typed = KeyEvent{};
    typed.type = KeyEvent::Type::Press;
    typed.text = "x";
    win.handle_key(typed);
    CHECK(input->text() == "x");
}
