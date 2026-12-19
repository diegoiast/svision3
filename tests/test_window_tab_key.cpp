// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Diego Iastrubni <diegoiast@gmail.com>

// Tab and Ctrl+Tab used to go to the focused widget and then straight to focus
// traversal, so neither a parent container nor a window command could ever see
// them. A twin panel file manager needs Tab to switch panels and Ctrl+Tab to
// switch tabs.

#include "svision3/button.hpp"
#include "svision3/layout.hpp"
#include "svision3/text_edit.hpp"
#include "svision3/theme.hpp"
#include "svision3/theme_factory.hpp"
#include "svision3/window.hpp"
#include <catch2/catch_test_macros.hpp>

using namespace svision3;

namespace {

auto tab_key(bool ctrl = false, bool shift = false) -> KeyEvent {
    auto e = KeyEvent{};
    e.type = KeyEvent::Type::Press;
    e.key = Key::Tab;
    e.ctrl = ctrl;
    e.shift = shift;
    return e;
}

// A window holding `first` and a button after it, with `first` focused.
struct Fixture {
    Window win{"tab key", {400, 300}};
    VBoxLayout *root = nullptr;
    Widget *first = nullptr;
    Button *second = nullptr;

    explicit Fixture(std::shared_ptr<Widget> first_widget) {
        Theme::set_current(ThemeFactory::create(ThemeStyle::Win11, ColorScheme::Light));
        auto layout = std::make_unique<VBoxLayout>();
        root = layout.get();
        first = first_widget.get();
        auto button = std::make_shared<Button>("second");
        second = button.get();
        layout->add_widget(std::move(first_widget));
        layout->add_widget(std::move(button));
        win.set_root(std::move(layout));
        win.handle_resize({400, 300});
        win.set_focused_widget(first);
    }
};

} // namespace

TEST_CASE("Unclaimed Tab and Shift+Tab move focus", "[window][keynav]") {
    Fixture f(std::make_shared<Button>("first"));

    f.win.handle_key(tab_key());
    REQUIRE(f.win.focused_widget() == f.second);

    f.win.handle_key(tab_key(false, true));
    REQUIRE(f.win.focused_widget() == f.first);
}

TEST_CASE("A window command bound to Tab takes it from focus traversal", "[window][keynav]") {
    Fixture f(std::make_shared<Button>("first"));
    auto fired = 0;
    auto cmd = Command::create("Switch side", [&] { fired++; });
    cmd->set_shortcut("Tab");
    f.win.add_command(cmd);

    f.win.handle_key(tab_key());
    REQUIRE(fired == 1);
    REQUIRE(f.win.focused_widget() == f.first);

    // Shift+Tab is a different shortcut, so it still moves focus.
    f.win.handle_key(tab_key(false, true));
    REQUIRE(fired == 1);
    REQUIRE(f.win.focused_widget() == f.second);
}

TEST_CASE("Window commands receive Ctrl+Tab and Ctrl+Shift+Tab", "[window][keynav]") {
    Fixture f(std::make_shared<Button>("first"));
    auto next = 0;
    auto previous = 0;
    auto next_cmd = Command::create("Next tab", [&] { next++; });
    next_cmd->set_shortcut("Ctrl+Tab");
    auto previous_cmd = Command::create("Previous tab", [&] { previous++; });
    previous_cmd->set_shortcut("Ctrl+Shift+Tab");
    f.win.add_command(next_cmd);
    f.win.add_command(previous_cmd);

    f.win.handle_key(tab_key(true));
    f.win.handle_key(tab_key(true, true));
    REQUIRE(next == 1);
    REQUIRE(previous == 1);
    REQUIRE(f.win.focused_widget() == f.first);
}

TEST_CASE("A parent of the focused widget can claim Tab", "[window][keynav]") {
    Fixture f(std::make_shared<Button>("first"));
    auto fired = 0;
    auto cmd = Command::create("Switch pane", [&] { fired++; });
    cmd->set_shortcut("Tab");
    f.root->add_command(cmd);

    f.win.handle_key(tab_key());
    REQUIRE(fired == 1);
    REQUIRE(f.win.focused_widget() == f.first);
}

TEST_CASE("TextEdit keeps Tab, and Ctrl+Tab still leaves it", "[window][keynav][textedit]") {
    Fixture f(std::make_shared<TextEdit>("one\ntwo"));

    f.win.handle_key(tab_key());
    REQUIRE(f.win.focused_widget() == f.first);

    f.win.handle_key(tab_key(true));
    REQUIRE(f.win.focused_widget() == f.second);
}

TEST_CASE("A window command takes Ctrl+Tab even from a TextEdit", "[window][keynav][textedit]") {
    Fixture f(std::make_shared<TextEdit>("one\ntwo"));
    auto fired = 0;
    auto cmd = Command::create("Next tab", [&] { fired++; });
    cmd->set_shortcut("Ctrl+Tab");
    f.win.add_command(cmd);

    f.win.handle_key(tab_key(true));
    REQUIRE(fired == 1);
    REQUIRE(f.win.focused_widget() == f.first);
}
