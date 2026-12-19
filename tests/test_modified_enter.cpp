// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Diego Iastrubni <diegoiast@gmail.com>

// TableView and IconGrid used to treat Ctrl+Enter as a plain Enter and keep it,
// so an application could never bind Ctrl+Enter ("open in a new tab") while a
// view had focus: on_item_activated carries no modifiers.

#include "svision3/icon_grid.hpp"
#include "svision3/item_model.hpp"
#include "svision3/layout.hpp"
#include "svision3/table_view.hpp"
#include "svision3/theme.hpp"
#include "svision3/theme_factory.hpp"
#include "svision3/window.hpp"
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

using namespace svision3;

namespace {

auto enter_key(bool ctrl = false, bool shift = false, bool alt = false) -> KeyEvent {
    auto e = KeyEvent{};
    e.type = KeyEvent::Type::Press;
    e.key = Key::Enter;
    e.ctrl = ctrl;
    e.shift = shift;
    e.alt = alt;
    return e;
}

auto make_model() -> std::shared_ptr<StringListModel> {
    return std::make_shared<StringListModel>(std::vector<std::string>{"one", "two", "three"});
}

auto make_table(int &activated) -> std::shared_ptr<TableView> {
    auto table = std::make_shared<TableView>(make_model());
    table->set_rect({0, 0, 300, 300});
    table->set_focused(true);
    table->set_cursor_row(size_t{1});
    table->on_item_activated = [&](size_t) { activated++; };
    return table;
}

auto make_grid(int &activated) -> std::shared_ptr<IconGrid> {
    auto grid = std::make_shared<IconGrid>(make_model());
    grid->set_rect({0, 0, 300, 300});
    grid->set_focused(true);
    grid->set_selected(size_t{1});
    grid->on_item_activated = [&](size_t) { activated++; };
    return grid;
}

} // namespace

TEST_CASE("TableView activates on Enter and Shift+Enter only", "[tableview][keynav]") {
    auto activated = 0;
    auto table = make_table(activated);

    REQUIRE(table->handle_key(enter_key()));
    REQUIRE(table->handle_key(enter_key(false, true)));
    REQUIRE(activated == 2);

    REQUIRE_FALSE(table->handle_key(enter_key(true)));
    REQUIRE_FALSE(table->handle_key(enter_key(true, true)));
    REQUIRE_FALSE(table->handle_key(enter_key(false, false, true)));
    REQUIRE(activated == 2);
}

TEST_CASE("IconGrid activates on Enter and Shift+Enter only", "[icongrid][keynav]") {
    auto activated = 0;
    auto grid = make_grid(activated);

    REQUIRE(grid->handle_key(enter_key()));
    REQUIRE(grid->handle_key(enter_key(false, true)));
    REQUIRE(activated == 2);

    REQUIRE_FALSE(grid->handle_key(enter_key(true)));
    REQUIRE_FALSE(grid->handle_key(enter_key(true, true)));
    REQUIRE(activated == 2);
}

TEST_CASE("IconGrid declines Enter when nobody listens", "[icongrid][keynav]") {
    auto grid = std::make_shared<IconGrid>(make_model());
    grid->set_rect({0, 0, 300, 300});
    grid->set_focused(true);
    grid->set_selected(size_t{0});

    REQUIRE_FALSE(grid->handle_key(enter_key()));
}

TEST_CASE("Ctrl+Enter in a focused view reaches the commands of its parent",
          "[tableview][icongrid][window][keynav]") {
    Theme::set_current(ThemeFactory::create(ThemeStyle::Win11, ColorScheme::Light));
    auto activated = 0;
    auto use_grid = GENERATE(false, true);
    auto view = use_grid ? std::static_pointer_cast<Widget>(make_grid(activated))
                         : std::static_pointer_cast<Widget>(make_table(activated));
    auto *view_raw = view.get();

    Window win("modified enter", {400, 300});
    auto root = std::make_unique<VBoxLayout>();
    auto *root_raw = root.get();
    root->add_widget(std::move(view));
    win.set_root(std::move(root));
    win.handle_resize({400, 300});
    win.set_focused_widget(view_raw);

    auto new_tab = 0;
    auto other_side = 0;
    auto new_tab_cmd = Command::create("Open in new tab", [&] { new_tab++; });
    new_tab_cmd->set_shortcut("Ctrl+Enter");
    auto other_side_cmd = Command::create("Open in other side", [&] { other_side++; });
    other_side_cmd->set_shortcut("Ctrl+Shift+Enter");
    root_raw->add_command(new_tab_cmd);
    root_raw->add_command(other_side_cmd);

    win.handle_key(enter_key(true));
    win.handle_key(enter_key(true, true));
    win.handle_key(enter_key());

    REQUIRE(new_tab == 1);
    REQUIRE(other_side == 1);
    REQUIRE(activated == 1);
}
