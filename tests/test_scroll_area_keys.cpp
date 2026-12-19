// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Diego Iastrubni <diegoiast@gmail.com>

// A ScrollArea whose content has nothing focusable (an HtmlView showing a
// document) could not be reached with Tab and did not scroll on any key, so a
// document viewer was mouse only.

#include "svision3/button.hpp"
#include "svision3/layout.hpp"
#include "svision3/scroll_area.hpp"
#include "svision3/theme.hpp"
#include "svision3/theme_factory.hpp"
#include "svision3/window.hpp"
#include <catch2/catch_test_macros.hpp>

using namespace svision3;

namespace {

class TallWidget : public Widget {
  public:
    std::string_view class_name() const override { return "TallWidget"; }
    Size size_hint() const override { return {300, 4000}; }
    void paint(Painter &) override {}
    bool handle_mouse(MouseEvent const &) override { return false; }
};

auto key(Key k, bool ctrl = false) -> KeyEvent {
    auto e = KeyEvent{};
    e.type = KeyEvent::Type::Press;
    e.key = k;
    e.ctrl = ctrl;
    return e;
}

// A button, then a ScrollArea holding `content`.
struct Fixture {
    Window win{"scroll keys", {400, 300}};
    Button *button = nullptr;
    ScrollArea *area = nullptr;

    explicit Fixture(std::shared_ptr<Widget> content) {
        Theme::set_current(ThemeFactory::create(ThemeStyle::Win95, ColorScheme::Light));
        auto root = std::make_unique<VBoxLayout>();
        auto b = std::make_shared<Button>("before");
        button = b.get();
        auto a = std::make_shared<ScrollArea>();
        area = a.get();
        a->set_content(std::move(content));
        root->add_widget(std::move(b));
        root->add_widget(std::move(a), 1);
        win.set_root(std::move(root));
        win.handle_resize({400, 300});
    }
};

} // namespace

TEST_CASE("Tab reaches a ScrollArea whose content can't take focus", "[scroll_area][keynav]") {
    Fixture f(std::make_shared<TallWidget>());
    f.win.set_focused_widget(f.button);

    f.win.handle_key(key(Key::Tab));
    REQUIRE(f.win.focused_widget() == f.area);
}

TEST_CASE("A focused ScrollArea scrolls on navigation keys", "[scroll_area][keynav]") {
    Fixture f(std::make_shared<TallWidget>());
    f.win.set_focused_widget(f.area);
    REQUIRE(f.area->scroll_y() == 0.0f);

    f.win.handle_key(key(Key::Down));
    auto line = f.area->scroll_y();
    REQUIRE(line > 0.0f);

    f.win.handle_key(key(Key::PageDown));
    REQUIRE(f.area->scroll_y() > line * 2);

    f.win.handle_key(key(Key::End));
    auto bottom = f.area->scroll_y();
    REQUIRE(bottom > 0.0f);
    f.win.handle_key(key(Key::Down));
    REQUIRE(f.area->scroll_y() == bottom);

    f.win.handle_key(key(Key::PageUp));
    REQUIRE(f.area->scroll_y() < bottom);

    f.win.handle_key(key(Key::Home));
    REQUIRE(f.area->scroll_y() == 0.0f);
}

TEST_CASE("A focused ScrollArea leaves Ctrl chords to its holder", "[scroll_area][keynav]") {
    Fixture f(std::make_shared<TallWidget>());
    f.win.set_focused_widget(f.area);

    REQUIRE_FALSE(f.area->handle_key(key(Key::PageDown, true)));
    REQUIRE(f.area->scroll_y() == 0.0f);

    auto fired = 0;
    auto cmd = Command::create("Close viewer", [&] { fired++; });
    cmd->set_shortcut("Escape");
    f.win.add_command(cmd);
    f.win.handle_key(key(Key::Escape));
    REQUIRE(fired == 1);
}

TEST_CASE("Keys declined by a focused child don't scroll the area", "[scroll_area][keynav]") {
    auto content = std::make_shared<VBoxLayout>();
    auto inner = std::make_shared<Button>("inside");
    auto *inner_raw = inner.get();
    content->add_widget(std::move(inner));
    content->add_widget(std::make_shared<TallWidget>());
    Fixture f(std::move(content));

    // The area is not a Tab stop of its own when the content has one.
    f.win.set_focused_widget(f.button);
    f.win.handle_key(key(Key::Tab));
    REQUIRE(f.win.focused_widget() == inner_raw);

    f.win.handle_key(key(Key::PageDown));
    REQUIRE(f.area->scroll_y() == 0.0f);
}
