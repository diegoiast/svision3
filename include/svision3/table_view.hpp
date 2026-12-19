// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Diego Iastrubni <diegoiast@gmail.com>

#pragma once

#include "svision3/item_model.hpp"
#include "svision3/scrollable_widget.hpp"
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <vector>

namespace svision3 {

enum class SortOrder { None, Ascending, Descending };

class TableView : public ScrollableWidget, public Fluent<TableView> {
    DECLARE_WIDGET(TableView)
  public:
    explicit TableView(std::shared_ptr<ItemModel> model);

    nlohmann::json to_json() const override;
    void from_json(nlohmann::json const &j) override;

    TableView &set_model(std::shared_ptr<ItemModel> model);
    std::shared_ptr<ItemModel> model() const { return model_; }

    // Rows in this API (selected_row, selection, set_cursor_row, ensure_row_visible)
    // are *display* rows; they equal model rows unless the view itself sorts
    // (SortMode::View with an active sort column).
    std::optional<size_t> selected_row() const { return cursor_row_; }
    std::set<size_t> const &selection() const { return selection_; }
    TableView &set_selected_row(std::optional<size_t> row);
    TableView &set_selection(std::set<size_t> rows);
    TableView &select_all();
    TableView &clear_selection();
    bool is_selected(size_t row) const { return selection_.count(row) > 0; }

    bool multi_select() const { return multi_select_; }
    TableView &set_multi_select(bool enabled);

    // The cursor is the row keyboard navigation moves; the selection is the set
    // of marked rows. By default they move together (classic list behaviour).
    // With set_selection_follows_cursor(false) they are independent, as in a
    // file manager: arrows/Home/End/Page keys and plain clicks move only the
    // cursor, Ctrl+click toggles a mark, and Shift+move/Shift+click add marks.
    bool selection_follows_cursor() const { return selection_follows_cursor_; }
    TableView &set_selection_follows_cursor(bool follows);

    std::optional<size_t> cursor_row() const { return cursor_row_; }
    // Moves the cursor and scrolls it into view. With keep_selection=false the
    // selection is replaced by the cursor row, like set_selected_row().
    TableView &set_cursor_row(std::optional<size_t> row, bool keep_selection = true);
    TableView &ensure_row_visible(size_t row);
    // Where a display row is, in window coordinates: the visible width of the
    // view at the row's height. Outside the viewport when the row is scrolled
    // away. For placing something next to a row (a popup, an inline editor).
    Rect row_rect(size_t row) const;

    bool alternating_row_colors() const { return alternating_; }
    TableView &set_alternating_row_colors(bool enabled);

    // Size, in logical pixels, of the column 0 icon asked from
    // ItemModel::icon_at(). Rows grow to fit it. Default 16.
    int icon_size() const { return icon_size_; }
    TableView &set_icon_size(int size);

    bool show_header() const { return show_header_; }
    TableView &set_show_header(bool show);

    TableView &set_column_width(int column, float width);
    float column_width(int column) const;

    // When true, the last column expands to fill the viewport width (never
    // shrinking below its fitted/stored width), so a single-column table
    // behaves like a ListView. Off by default.
    bool stretch_last_column() const { return stretch_last_column_; }
    TableView &set_stretch_last_column(bool stretch);

    // Compares two cells of `column` and returns true if `a` sorts before `b`
    // (ascending order — TableView flips the result itself when the user has
    // sorted descending). Without one set, columns fall back to lexicographic
    // comparison of ItemModel::cell_text(), which sorts "10" before "9".
    using CellComparator = std::function<bool(std::string_view a, std::string_view b)>;
    TableView &set_column_comparator(int column, CellComparator less);

    // View: a header click sorts the rows inside the view (the default).
    // External: a header click only updates the sort indicator and fires
    // on_sort_requested; the model is expected to reorder its own rows. The
    // selection is left untouched, and display rows equal model rows.
    enum class SortMode { View, External };
    TableView &set_sort_mode(SortMode mode);
    SortMode sort_mode() const { return sort_mode_; }
    // Shows the header arrow without a click, e.g. to restore a saved sort. In
    // SortMode::View this also sorts.
    TableView &set_sort_indicator(int column, SortOrder order);

    // Typing selects the first row (searching down from the cursor, wrapping)
    // whose text in `column` starts with what was typed, case-insensitively.
    // The typed prefix resets after a short pause. A leading space is not
    // consumed, so Space stays available to the application.
    TableView &set_keyboard_search(bool enabled, int column = 0);
    bool keyboard_search() const { return keyboard_search_; }

    // Called with the *model* row index (accounting for the current sort)
    // whenever the hovered row changes, to build that row's tooltip on demand
    // (applied via Widget::set_tooltip()/set_markdown_tooltip(), so it shows
    // up through the normal tooltip pipeline). Returning "" shows no tooltip.
    // set_row_tooltip_provider() renders the result as plain text;
    // set_row_markdown_tooltip_provider() renders it as rich markdown.
    using RowTooltipProvider = std::function<std::string(size_t model_row)>;
    TableView &set_row_tooltip_provider(RowTooltipProvider provider);
    TableView &set_row_markdown_tooltip_provider(RowTooltipProvider provider);

    // Called on a right click (Press, button 1) over a data row, after
    // TableView has already selected that row -- with the *model* row index
    // (accounting for the current sort) and the click position in window
    // coordinates, ready to pass straight to ContextMenu::show()/Menu::show().
    // The Menu key and Shift+F10 call it too, for the cursor row (scrolled into
    // view), with a position just past the row's icon, at its bottom edge.
    using RowContextMenuHandler = std::function<void(size_t model_row, Point window_pos)>;
    TableView &set_row_context_menu_handler(RowContextMenuHandler handler);

    int sort_column() const { return sort_column_; }
    SortOrder sort_order() const { return sort_order_; }

    std::function<void(std::optional<size_t> row)> on_selection_changed;
    std::function<void(int column, SortOrder order)> on_sort_requested;
    std::function<void(size_t row)> on_item_activated;
    // Fires with the *model* row when the cursor moves, whether or not the
    // selection changed with it.
    std::function<void(std::optional<size_t> row)> on_cursor_changed;
    // Fires on any mouse press over a data row, before the default handling,
    // with the *model* row. Return true to consume the press (e.g. a middle
    // click opening a new tab); `event.button` is 0 left, 1 right, 2 middle.
    std::function<bool(size_t model_row, MouseEvent const &event)> on_row_pressed;
    std::function<void()> on_back_requested;

    void auto_fit_columns();
    void auto_fit_column(int column);

    void paint(Painter &painter) override;
    bool handle_mouse(MouseEvent const &event) override;
    bool handle_key(KeyEvent const &event) override;
    Size size_hint() const override;
    CursorShape cursor() const override;
    void set_rect(Rect const &rect) override;

    // Height of one row: the font's line height or icon_size(), whichever is
    // taller, plus the theme's padding. For page-size math and for sizing a
    // view to show N rows.
    float row_height() const;

  protected:
    void on_scroll(float x, float y) override;

  private:
    float header_height() const;
    float total_content_height() const;
    float total_content_width() const;
    void update_scroll_state();
    std::optional<size_t> row_at_y(float y) const;
    int column_at_x(float x) const;
    int header_resize_hit(float x, float y) const;
    void scroll_to_row(size_t row);
    void select_range_from_anchor();
    void notify_selection();
    void notify_cursor();
    void move_cursor(size_t row, bool extend);
    bool handle_keyboard_search(KeyEvent const &event);
    void ensure_column_widths();
    float displayed_column_width(int column) const;

    void rebuild_sort_index();
    size_t model_row(size_t display_row) const;
    void update_row_tooltip();

    std::shared_ptr<ItemModel> model_;
    std::vector<float> column_widths_;
    std::map<int, CellComparator> column_comparators_;
    RowTooltipProvider row_tooltip_provider_;
    bool row_tooltip_markdown_ = false;
    RowContextMenuHandler row_context_menu_handler_;
    std::vector<size_t> sort_indices_;
    std::set<size_t> selection_;
    std::optional<size_t> anchor_row_;
    std::optional<size_t> cursor_row_;
    std::optional<size_t> hovered_row_;
    std::optional<size_t> notified_cursor_row_;
    bool alternating_ = false;
    int icon_size_ = 16;
    bool multi_select_ = false;
    bool show_header_ = true;
    bool stretch_last_column_ = false;
    bool selection_follows_cursor_ = true;
    SortMode sort_mode_ = SortMode::View;
    bool keyboard_search_ = false;
    int keyboard_search_column_ = 0;
    std::string search_prefix_;
    // steady_clock milliseconds; kept as an integer so this header needn't include <chrono>.
    std::int64_t last_search_key_ms_ = 0;

    int sort_column_ = -1;
    SortOrder sort_order_ = SortOrder::None;

    int resize_col_ = -1;
    float resize_start_x_ = 0;
    float resize_start_w_ = 0;
    bool over_resize_grip_ = false;
};

} // namespace svision3
