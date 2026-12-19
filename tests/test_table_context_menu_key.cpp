// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Diego Iastrubni <diegoiast@gmail.com>

// TableView opened its row context menu only on a right click, and the row
// geometry was private, so the Menu key and Shift+F10 could not open it at the
// cursor row.

#include "svision3/item_model.hpp"
#include "svision3/layout.hpp"
#include "svision3/table_view.hpp"
#include "svision3/theme.hpp"
#include "svision3/theme_factory.hpp"
#include "svision3/window.hpp"
#include <catch2/catch_test_macros.hpp>
#include <optional>

using namespace svision3;

namespace {

auto key(Key k, bool shift = false, bool ctrl = false) -> KeyEvent {
    auto e = KeyEvent{};
    e.type = KeyEvent::Type::Press;
    e.key = k;
    e.shift = shift;
    e.ctrl = ctrl;
    return e;
}

auto make_model(size_t rows) -> std::shared_ptr<StringListModel> {
    auto items = std::vector<std::string>{};
    for (auto i = size_t{0}; i < rows; i++) {
        items.push_back("item " + std::to_string(i));
    }
    return std::make_shared<StringListModel>(std::move(items));
}

struct MenuCall {
    size_t row;
    Point pos;
};

auto make_table(size_t rows, std::optional<MenuCall> &call) -> std::unique_ptr<TableView> {
    Theme::set_current(ThemeFactory::create(ThemeStyle::Win95, ColorScheme::Light));
    auto table = std::make_unique<TableView>(make_model(rows));
    table->set_rect({0, 0, 300, 200});
    table->set_focused(true);
    table->set_row_context_menu_handler(
        [&call](size_t row, Point pos) { call = MenuCall{row, pos}; });
    return table;
}

auto inside(Rect const &r, Point p) -> bool {
    return p.x >= r.x && p.x <= r.x + r.width && p.y >= r.y && p.y <= r.y + r.height;
}

} // namespace

TEST_CASE("Menu and Shift+F10 open the context menu at the cursor row", "[tableview][keynav]") {
    auto call = std::optional<MenuCall>{};
    auto table = make_table(5, call);
    table->set_cursor_row(size_t{2});
    auto r = table->row_rect(2);

    REQUIRE(table->handle_key(key(Key::Menu)));
    REQUIRE(call);
    REQUIRE(call->row == 2);
    REQUIRE(inside(r, call->pos));
    REQUIRE(call->pos.y == r.y + r.height);
    REQUIRE(call->pos.x > r.x);

    call.reset();
    REQUIRE(table->handle_key(key(Key::F10, true)));
    REQUIRE(call);
    REQUIRE(call->row == 2);
}

TEST_CASE("Other keys near the menu keys don't open it", "[tableview][keynav]") {
    auto call = std::optional<MenuCall>{};
    auto table = make_table(5, call);
    table->set_cursor_row(size_t{1});

    REQUIRE_FALSE(table->handle_key(key(Key::F10)));
    REQUIRE_FALSE(table->handle_key(key(Key::Menu, false, true)));
    REQUIRE_FALSE(table->handle_key(key(Key::F10, true, true)));
    REQUIRE_FALSE(call);
}

TEST_CASE("The menu key declines without a cursor row or a handler", "[tableview][keynav]") {
    auto call = std::optional<MenuCall>{};
    auto table = make_table(5, call);
    REQUIRE_FALSE(table->handle_key(key(Key::Menu)));

    auto empty = make_table(0, call);
    REQUIRE_FALSE(empty->handle_key(key(Key::Menu)));

    auto no_handler = std::make_unique<TableView>(make_model(5));
    no_handler->set_rect({0, 0, 300, 200});
    no_handler->set_focused(true);
    no_handler->set_cursor_row(size_t{0});
    REQUIRE_FALSE(no_handler->handle_key(key(Key::Menu)));
    REQUIRE_FALSE(call);
}

TEST_CASE("The menu key scrolls a hidden cursor row into view", "[tableview][keynav]") {
    auto call = std::optional<MenuCall>{};
    auto table = make_table(200, call);
    table->set_cursor_row(size_t{150});
    table->scroll_to(0, 0);
    REQUIRE(table->scroll_y() == 0.0f);

    REQUIRE(table->handle_key(key(Key::Menu)));
    REQUIRE(call);
    REQUIRE(call->row == 150);
    REQUIRE(table->scroll_y() > 0.0f);
    REQUIRE(inside(table->rect(), call->pos));
}

TEST_CASE("row_rect follows scrolling", "[tableview]") {
    auto call = std::optional<MenuCall>{};
    auto table = make_table(200, call);
    auto rh = table->row_height();

    auto first = table->row_rect(0);
    auto second = table->row_rect(1);
    REQUIRE(first.height == rh);
    REQUIRE(second.y == first.y + rh);

    table->scroll_to(0, rh * 10);
    REQUIRE(table->row_rect(10).y == first.y);
    REQUIRE(table->row_rect(0).y < first.y);
}

TEST_CASE("row_rect is in window coordinates", "[tableview][window]") {
    Theme::set_current(ThemeFactory::create(ThemeStyle::Win95, ColorScheme::Light));
    Window win("row rect", {400, 300});
    auto root = std::make_unique<VBoxLayout>();
    auto spacer = std::make_shared<TableView>(make_model(3));
    auto table = std::make_shared<TableView>(make_model(3));
    auto *table_raw = table.get();
    root->add_widget(std::move(spacer), 1);
    root->add_widget(std::move(table), 1);
    win.set_root(std::move(root));
    win.handle_resize({400, 300});

    auto r = table_raw->row_rect(0);
    REQUIRE(r.y > table_raw->rect().y);
    REQUIRE(r.y < table_raw->rect().y + table_raw->rect().height);
}

TEST_CASE("Shift+F10 reaches a focused table before window commands", "[tableview][window][keynav]") {
    Theme::set_current(ThemeFactory::create(ThemeStyle::Win95, ColorScheme::Light));
    Window win("menu key", {400, 300});
    auto call = std::optional<MenuCall>{};
    auto table = std::make_shared<TableView>(make_model(5));
    auto *table_raw = table.get();
    table->set_row_context_menu_handler(
        [&call](size_t row, Point pos) { call = MenuCall{row, pos}; });
    auto root = std::make_unique<VBoxLayout>();
    root->add_widget(std::move(table), 1);
    win.set_root(std::move(root));
    win.handle_resize({400, 300});
    win.set_focused_widget(table_raw);
    table_raw->set_cursor_row(size_t{3});

    auto fired = 0;
    auto cmd = Command::create("Something else", [&] { fired++; });
    cmd->set_shortcut("Shift+F10");
    win.add_command(cmd);

    win.handle_key(key(Key::F10, true));
    REQUIRE(call);
    REQUIRE(call->row == 3);
    REQUIRE(fired == 0);
}
