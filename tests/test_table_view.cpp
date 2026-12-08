#include "svision3/table_view.hpp"
#include "svision3/theme.hpp"
#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_tostring.hpp>

using namespace svision3;

static std::shared_ptr<StringTableModel> make_model() {
    return std::make_shared<StringTableModel>(std::vector<std::string>{"Name", "Age", "City"},
                                              std::vector<std::vector<std::string>>{
                                                  {"Alice", "30", "London"},
                                                  {"Bob", "25", "Paris"},
                                                  {"Charlie", "35", "Berlin"},
                                                  {"Diana", "28", "Tokyo"},
                                                  {"Eve", "32", "NYC"},
                                              });
}

TEST_CASE("StringTableModel basics", "[tableview]") {
    auto m = make_model();
    REQUIRE(m->row_count() == 5);
    REQUIRE(m->column_count() == 3);
    REQUIRE(m->header_text(0) == "Name");
    REQUIRE(m->header_text(1) == "Age");
    REQUIRE(m->header_text(2) == "City");
    REQUIRE(m->cell_text(0, 0) == "Alice");
    REQUIRE(m->cell_text(0, 2) == "London");
    REQUIRE(m->cell_text(4, 1) == "32");
}

TEST_CASE("StringTableModel out of range", "[tableview]") {
    auto m = make_model();
    REQUIRE(m->cell_text(99, 0).empty());
    REQUIRE(m->cell_text(0, 99).empty());
    REQUIRE(m->header_text(99).empty());
}

TEST_CASE("StringTableModel append and remove", "[tableview]") {
    auto m = make_model();
    REQUIRE(m->row_count() == 5);

    bool notified = false;
    m->on_data_changed = [&] { notified = true; };

    m->append_row({"Frank", "40", "Rome"});
    REQUIRE(m->row_count() == 6);
    REQUIRE(m->cell_text(5, 0) == "Frank");
    REQUIRE(notified);

    notified = false;
    m->remove_row(0);
    REQUIRE(m->row_count() == 5);
    REQUIRE(m->cell_text(0, 0) == "Bob");
    REQUIRE(notified);
}

TEST_CASE("StringTableModel set_data", "[tableview]") {
    auto m = make_model();
    bool notified = false;
    m->on_data_changed = [&] { notified = true; };

    m->set_data({"X", "Y"}, {{"1", "2"}, {"3", "4"}});
    REQUIRE(notified);
    REQUIRE(m->column_count() == 2);
    REQUIRE(m->row_count() == 2);
    REQUIRE(m->header_text(0) == "X");
    REQUIRE(m->cell_text(1, 1) == "4");
}

TEST_CASE("TableView default state", "[tableview]") {
    auto m = make_model();
    TableView tv(m);
    REQUIRE(!tv.selected_row());
    REQUIRE(tv.selection().empty());
    REQUIRE(tv.is_focusable());
    REQUIRE_FALSE(tv.multi_select());
    REQUIRE_FALSE(tv.alternating_row_colors());
    REQUIRE(tv.sort_column() == -1);
    REQUIRE(tv.sort_order() == SortOrder::None);
}

TEST_CASE("TableView set_selected_row", "[tableview]") {
    auto m = make_model();
    TableView tv(m);
    tv.set_selected_row(size_t{2});
    REQUIRE(tv.selected_row() == size_t{2});
    REQUIRE(tv.is_selected(2));
    REQUIRE_FALSE(tv.is_selected(0));
    REQUIRE(tv.selection().size() == 1);
}

TEST_CASE("TableView set_selected_row replaces previous", "[tableview]") {
    auto m = make_model();
    TableView tv(m);
    tv.set_selected_row(size_t{0});
    tv.set_selected_row(size_t{3});
    REQUIRE(tv.selection().size() == 1);
    REQUIRE_FALSE(tv.is_selected(0));
    REQUIRE(tv.is_selected(3));
}

TEST_CASE("TableView set_selected_row nullopt clears", "[tableview]") {
    auto m = make_model();
    TableView tv(m);
    tv.set_selected_row(size_t{2});
    tv.set_selected_row(std::nullopt);
    REQUIRE(tv.selection().empty());
    REQUIRE(!tv.selected_row());
}

TEST_CASE("TableView clear_selection", "[tableview]") {
    auto m = make_model();
    TableView tv(m);
    tv.set_selected_row(size_t{1});
    tv.clear_selection();
    REQUIRE(tv.selection().empty());
    REQUIRE(!tv.selected_row());
}

TEST_CASE("TableView select_all", "[tableview]") {
    auto m = make_model();
    TableView tv(m);
    tv.select_all();
    REQUIRE(tv.selection().size() == 5);
    for (size_t i = 0; i < 5; i++) {
        REQUIRE(tv.is_selected(i));
    }
}

TEST_CASE("TableView set_selection explicit set", "[tableview]") {
    auto m = make_model();
    TableView tv(m);
    tv.set_selection({1, 3, 4});
    REQUIRE(tv.selection().size() == 3);
    REQUIRE(tv.is_selected(1));
    REQUIRE(tv.is_selected(3));
    REQUIRE(tv.is_selected(4));
    REQUIRE_FALSE(tv.is_selected(0));
}

TEST_CASE("TableView on_selection_changed fires", "[tableview]") {
    auto m = make_model();
    TableView tv(m);
    std::optional<size_t> notified;
    tv.on_selection_changed = [&](std::optional<size_t> row) { notified = row; };
    tv.set_selected_row(size_t{3});
    REQUIRE(notified == size_t{3});
}

TEST_CASE("TableView set_model resets state", "[tableview]") {
    auto m1 = make_model();
    auto m2 = std::make_shared<StringTableModel>(
        std::vector<std::string>{"A"}, std::vector<std::vector<std::string>>{{"1"}, {"2"}});
    TableView tv(m1);
    tv.set_selected_row(size_t{2});
    tv.set_model(m2);
    REQUIRE(!tv.selected_row());
    REQUIRE(tv.selection().empty());
    REQUIRE(tv.model() == m2);
}

TEST_CASE("TableView with null model", "[tableview]") {
    TableView tv(nullptr);
    REQUIRE(!tv.selected_row());
    tv.set_selected_row(size_t{0});
    REQUIRE(!tv.selected_row());
    tv.select_all();
    REQUIRE(tv.selection().empty());
}

TEST_CASE("TableView column_width defaults and set", "[tableview]") {
    auto m = make_model();
    TableView tv(m);
    float default_w = tv.column_width(0);
    REQUIRE(default_w > 0);

    tv.set_column_width(1, 200.0f);
    REQUIRE(tv.column_width(1) == 200.0f);
    REQUIRE(tv.column_width(0) == default_w);
}

TEST_CASE("TableView column_width enforces minimum", "[tableview]") {
    auto m = make_model();
    TableView tv(m);
    tv.set_column_width(0, 5.0f);
    REQUIRE(tv.column_width(0) >= 40.0f);
}

// Column 0 cells paint an icon before the text (see TableView::paint), so
// auto-fit must budget for the icon and its gap -- measuring text width
// alone leaves the longest cells clipped by exactly that much.
TEST_CASE("TableView auto_fit_column budgets for column 0 icons", "[tableview]") {
    struct IconModel : StringTableModel {
        using StringTableModel::StringTableModel;

        Icon icon_at(size_t row, size_t col, int) const override {
            if (col != 0 || row >= row_count()) {
                return nullptr;
            }
            auto data = std::make_shared<ImageData>();
            data->width = 16;
            data->height = 16;
            data->channels = 4;
            data->pixels.assign(16 * 16 * 4, 0xFF);
            return data;
        }
    };

    auto const long_text = std::string{"a-very-long-filename-for-truncation-test"};
    auto m = std::make_shared<IconModel>(std::vector<std::string>{"Name"},
                                         std::vector<std::vector<std::string>>{{long_text}});
    TableView tv(m);
    tv.auto_fit_columns();

    auto const &style = Theme::current().style;
    auto const font_size = Theme::current().palette.fonts.size;
    auto const text_w = tv.measure_text(long_text, font_size).width;
    auto const needed =
        text_w + style.listView.item_padding_h + 16.0f + style.listView.item_padding;
    REQUIRE(tv.column_width(0) >= needed);
}

// With stretch enabled the last column fills the viewport width instead of
// stopping at its fitted width, adapting in both directions -- but never
// below the fitted width, where horizontal scrolling takes over instead.
TEST_CASE("TableView stretch_last_column fills the viewport width", "[tableview]") {
    auto m = make_model();

    auto plain = TableView{m};
    plain.set_rect({0, 0, 400, 150});
    plain.auto_fit_columns();
    auto const fitted_last = plain.column_width(2);
    REQUIRE_FALSE(plain.stretch_last_column());

    auto tv = TableView{m};
    tv.set_stretch_last_column(true);
    REQUIRE(tv.stretch_last_column());
    tv.set_rect({0, 0, 400, 150});
    tv.auto_fit_columns();

    // Non-last columns keep their fitted widths.
    REQUIRE(tv.column_width(0) == plain.column_width(0));
    REQUIRE(tv.column_width(1) == plain.column_width(1));
    REQUIRE(tv.column_width(2) > fitted_last);

    // Growing the widget grows the stretched column...
    tv.set_rect({0, 0, 600, 150});
    auto const wide = tv.column_width(2);
    REQUIRE(wide > fitted_last);

    // ...and shrinking it adapts back down, stopping at the fitted width.
    tv.set_rect({0, 0, 400, 150});
    REQUIRE(tv.column_width(2) < wide);
    tv.set_rect({0, 0, 200, 150});
    REQUIRE(tv.column_width(2) == fitted_last);
}

TEST_CASE("TableView multi_select toggle", "[tableview]") {
    auto m = make_model();
    TableView tv(m);
    REQUIRE_FALSE(tv.multi_select());
    tv.set_multi_select(true);
    REQUIRE(tv.multi_select());
}

TEST_CASE("TableView alternating_row_colors toggle", "[tableview]") {
    auto m = make_model();
    TableView tv(m);
    REQUIRE_FALSE(tv.alternating_row_colors());
    tv.set_alternating_row_colors(true);
    REQUIRE(tv.alternating_row_colors());
}

TEST_CASE("TableView relative coordinates", "[tableview]") {
    auto model = std::make_shared<StringTableModel>(
        std::vector<std::string>{"Col 1"},
        std::vector<std::vector<std::string>>{{"A"}, {"B"}, {"C"}});
    TableView tv(model);
    tv.set_rect({100, 100, 200, 200});

    MouseEvent e{};
    e.type = MouseEvent::Type::Press;

    // Relative position (10, 30) should succeed (hitting a row)
    // Header is ~20px, first row ends at ~40px.
    e.position = {10, 30};
    REQUIRE(tv.handle_mouse(e) == true);

    // Absolute position (110, 150) should fail because it's outside local [0, 200]
    e.position = {110, 150};
    REQUIRE(tv.handle_mouse(e) == false);
}

// Row/header pixel heights are theme-dependent, so rather than hardcode a y
// that happens to land on display row 0, scan down from the top for the
// first y that produces a non-empty tooltip -- row_at_y() is monotonic in y,
// so that's guaranteed to be display row 0. Returns the y it stopped at.
static float move_to_first_row(TableView &tv, float x = 10) {
    MouseEvent e{};
    e.type = MouseEvent::Type::Move;
    for (auto y = 0.0f; y < 300.0f; y += 1.0f) {
        e.position = {x, y};
        tv.handle_mouse(e);
        if (!tv.tooltip().empty()) {
            return y;
        }
    }
    return 0;
}

TEST_CASE("TableView set_column_comparator sorts numerically", "[tableview]") {
    auto model = std::make_shared<StringTableModel>(
        std::vector<std::string>{"N"},
        std::vector<std::vector<std::string>>{{"9"}, {"10"}, {"2"}});
    TableView tv(model);
    tv.set_rect({0, 0, 300, 300});
    tv.set_column_comparator(0, [](std::string_view a, std::string_view b) {
        return std::strtod(std::string(a).c_str(), nullptr) < std::strtod(std::string(b).c_str(), nullptr);
    });
    // Identifies the model row under display row 0 once sorted.
    tv.set_row_tooltip_provider([model](size_t row) -> std::string { return model->cell_text(row, 0); });

    MouseEvent e{};
    e.type = MouseEvent::Type::Release; // sort toggles on header release, not press
    e.position = {5, 5};                // header, column 0 -> ascending sort
    REQUIRE(tv.handle_mouse(e) == true);
    REQUIRE(tv.sort_column() == 0);

    // With ascending numeric sort, display row 0 must be "2" (the smallest
    // value), not "10" (which a lexicographic compare would put first).
    move_to_first_row(tv, 5);
    REQUIRE(tv.tooltip() == "2");
}

TEST_CASE("TableView row tooltip provider tracks hover", "[tableview]") {
    auto model = make_model();
    TableView tv(model);
    tv.set_rect({0, 0, 300, 300});
    tv.set_row_tooltip_provider(
        [](size_t row) -> std::string { return "row " + std::to_string(row); });

    REQUIRE(tv.tooltip().empty());
    REQUIRE_FALSE(tv.tooltip_is_markdown());

    move_to_first_row(tv);
    REQUIRE(tv.tooltip() == "row 0");
    REQUIRE_FALSE(tv.tooltip_is_markdown());
}

TEST_CASE("TableView row markdown tooltip provider marks markdown", "[tableview]") {
    auto model = make_model();
    TableView tv(model);
    tv.set_rect({0, 0, 300, 300});
    tv.set_row_markdown_tooltip_provider(
        [](size_t row) -> std::string { return "**row " + std::to_string(row) + "**"; });

    move_to_first_row(tv);
    REQUIRE(tv.tooltip() == "**row 0**");
    REQUIRE(tv.tooltip_is_markdown());

    // Moving off the rows (but still inside the widget's own rect, since
    // handle_mouse() bails out early for positions outside it) clears the
    // tooltip again.
    MouseEvent e{};
    e.type = MouseEvent::Type::Move;
    e.position = {10, 250};
    tv.handle_mouse(e);
    REQUIRE(tv.tooltip().empty());
}

TEST_CASE("TableView row context menu handler fires on right click", "[tableview]") {
    auto model = make_model();
    TableView tv(model);
    tv.set_rect({0, 0, 300, 300});

    auto fired_row = std::optional<size_t>{};
    auto fired_pos = Point{};
    tv.set_row_context_menu_handler([&](size_t row, Point pos) {
        fired_row = row;
        fired_pos = pos;
    });

    // Find display row 0's y using the same probe as the tooltip tests above.
    tv.set_row_tooltip_provider([](size_t row) -> std::string { return std::to_string(row); });
    auto probe_y = move_to_first_row(tv);
    REQUIRE(tv.tooltip() == "0");

    MouseEvent press{};
    press.type = MouseEvent::Type::Press;
    press.button = 1; // right click
    press.position = {10, probe_y};
    REQUIRE(tv.handle_mouse(press) == true);

    REQUIRE(fired_row.has_value());
    REQUIRE(*fired_row == 0);
    REQUIRE(fired_pos.x == 10);
    REQUIRE(fired_pos.y == probe_y);
    REQUIRE(tv.selected_row() == size_t{0});
}

TEST_CASE("TableView row tooltip refreshes when data changes under a stationary hover",
         "[tableview]") {
    auto model = std::make_shared<StringTableModel>(
        std::vector<std::string>{"Name"},
        std::vector<std::vector<std::string>>{{"Alice"}, {"Bob"}, {"Charlie"}});
    TableView tv(model);
    tv.set_rect({0, 0, 300, 300});
    tv.set_row_tooltip_provider(
        [model](size_t row) -> std::string { return model->cell_text(row, 0); });

    auto probe_y = move_to_first_row(tv);
    REQUIRE(tv.tooltip() == "Alice");

    // Simulate a filter box re-rendering the table (e.g. StringTableModel::set_data())
    // while the mouse sits still at the same y -- display row 0 now holds a
    // completely different row. Without a refresh the tooltip would keep
    // showing "Alice" since hovered_row_ (0) never changed.
    model->set_data({"Name"}, {{"Zed"}});
    REQUIRE(tv.tooltip() == "Zed");

    // Now the model shrinks further, to zero rows, out from under the same
    // hovered index -- the tooltip must clear rather than read a row that no
    // longer exists.
    model->set_data({"Name"}, {});
    REQUIRE(tv.tooltip().empty());

    // And re-populating without any further mouse movement stays cleared:
    // hovered_row_ was reset above, and nothing re-hovers it on its own.
    model->set_data({"Name"}, {{"New"}});
    REQUIRE(tv.tooltip().empty());

    // Only an actual hover (mouse move) brings a tooltip back.
    MouseEvent move{};
    move.type = MouseEvent::Type::Move;
    move.position = {10, probe_y};
    tv.handle_mouse(move);
    REQUIRE(tv.tooltip() == "New");
}

TEST_CASE("TableView row tooltip clears when the mouse leaves the widget", "[tableview]") {
    auto model = make_model();
    TableView tv(model);
    tv.set_rect({0, 0, 300, 300});
    tv.set_row_tooltip_provider(
        [](size_t row) -> std::string { return "row " + std::to_string(row); });

    move_to_first_row(tv);
    REQUIRE(tv.tooltip() == "row 0");

    MouseEvent leave{};
    leave.type = MouseEvent::Type::Leave;
    leave.position = {10, -50}; // wherever the mouse ended up outside the widget
    REQUIRE(tv.handle_mouse(leave) == true);
    REQUIRE(tv.tooltip().empty());
}
