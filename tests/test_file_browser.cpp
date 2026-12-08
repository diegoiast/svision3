// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Diego Iastrubni <diegoiast@gmail.com>

#include "svision3/file_browser_widget.hpp"
#include "svision3/theme.hpp"
#include <catch2/catch_test_macros.hpp>
#include <filesystem>
#include <fstream>
#include <vector>

#if !defined(_WIN32)
#include <sys/stat.h>
#endif

using namespace svision3;

// The list-mode TableView shares its model with the icon grid and the
// details TableView, and ItemModel::on_data_changed is a single slot --
// only the last view constructed (details) keeps its handler. The browser
// must therefore re-fit the list columns explicitly on load and on view
// switches, or the column keeps the width it measured against the empty
// model at construction time (header text only) and filenames truncate.
TEST_CASE("FileBrowserWidget list mode fits the name column to the longest filename",
          "[file-browser]") {
    auto const dir = std::filesystem::temp_directory_path() / "svision3_file_browser_test";
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);

    auto const long_name = std::string{"a-very-long-filename-for-truncation-test.txt"};
    {
        auto out = std::ofstream{dir / long_name};
        out << "x";
    }
    {
        auto out = std::ofstream{dir / "b.txt"};
        out << "x";
    }

    auto browser = FileBrowserWidget{};
    browser.set_current_path(dir.string());
    browser.set_view_mode(FileBrowserWidget::ViewMode::List);

    REQUIRE(browser.list_view() != nullptr);

    auto const font_size = Theme::current().palette.fonts.size;
    auto const longest = browser.measure_text(long_name, font_size).width;
    REQUIRE(browser.list_view()->column_width(0) >= longest);

    // Switching away and back must keep the fitted width (a mode switch
    // changes the model's column count, so widths are recomputed there too).
    browser.set_view_mode(FileBrowserWidget::ViewMode::Details);
    browser.set_view_mode(FileBrowserWidget::ViewMode::List);
    CHECK(browser.list_view()->column_width(0) >= longest);

    // List mode stretches the single name column to the widget width, so
    // at a 400px viewport it exceeds even the fitted-to-longest width.
    browser.list_view()->set_rect({0, 0, 400, 150});
    CHECK(browser.list_view()->column_width(0) > longest + 16.0f);

    std::filesystem::remove_all(dir);
}

// Changing directory replaces the entries wholesale: every view's scroll
// position must go back to (0, 0) and its scrollbar range must be
// recomputed for the new directory, not left over from the previous one.
TEST_CASE("FileBrowserWidget resets view scroll on directory change", "[file-browser]") {
    auto const base = std::filesystem::temp_directory_path() / "svision3_file_browser_scroll";
    std::filesystem::remove_all(base);

    auto make_files = [](std::filesystem::path const &dir, int count, std::string const &prefix) {
        std::filesystem::create_directories(dir);
        for (auto i = 0; i < count; ++i) {
            auto out = std::ofstream{dir / (prefix + std::to_string(i) + ".txt")};
            out << "x";
        }
    };

    auto const many_a = base / "many_a";
    auto const many_b = base / "many_b";
    auto const few = base / "few";
    make_files(many_a, 60, "file");
    make_files(many_b, 60, "other");
    make_files(few, 2, "file");

    auto browser = FileBrowserWidget{};
    browser.set_current_path(many_a.string());

    auto *list = browser.list_view();
    auto *details = browser.details_view();
    auto *grid = browser.icon_grid();
    REQUIRE(list != nullptr);
    REQUIRE(details != nullptr);
    REQUIRE(grid != nullptr);

    // Scroll every view away from the top in the many-file directory.
    list->set_rect({0, 0, 400, 150});
    list->scroll_to(0.0f, 100000.0f);
    details->set_rect({0, 0, 400, 150});
    details->scroll_to(0.0f, 100000.0f);
    grid->set_rect({0, 0, 400, 200});
    grid->ScrollableWidget::scroll_to(0.0f, 100000.0f);
    REQUIRE(list->scroll_y() > 0.0f);
    REQUIRE(details->scroll_y() > 0.0f);
    REQUIRE(grid->scroll_y() > 0.0f);

    // Switching to another (equally tall) directory resets the position.
    browser.set_current_path(many_b.string());
    CHECK(list->scroll_x() == 0.0f);
    CHECK(list->scroll_y() == 0.0f);
    CHECK(details->scroll_x() == 0.0f);
    CHECK(details->scroll_y() == 0.0f);
    CHECK(grid->scroll_x() == 0.0f);
    CHECK(grid->scroll_y() == 0.0f);

    // Switching to a short directory also refreshes the scrollable range:
    // scrolling to the bottom must clamp to 0, not to the previous
    // directory's maximum.
    browser.set_current_path(few.string());
    list->scroll_to(0.0f, 100000.0f);
    details->scroll_to(0.0f, 100000.0f);
    grid->ScrollableWidget::scroll_to(0.0f, 100000.0f);
    CHECK(list->scroll_y() == 0.0f);
    CHECK(details->scroll_y() == 0.0f);
    CHECK(grid->scroll_y() == 0.0f);

    std::filesystem::remove_all(base);
}

// scan_dir() must get past an entry it cannot measure: on Linux a FIFO has no
// file size, and file_size() throws for it. The scan used to run inside one
// try/catch around the whole loop, so the first such entry ended it right there
// and everything readdir returned after it vanished from the listing -- in a
// real home directory that is how "src" went missing.
#if !defined(_WIN32)
TEST_CASE("FileBrowserWidget lists a directory through an entry with no file size",
          "[file-browser]") {
    auto const dir = std::filesystem::temp_directory_path() / "svision3_file_browser_fifo";
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);

    auto names = std::vector<std::string>{};
    for (auto i = 0; i < 5; ++i) {
        auto const name = "fifo_" + std::to_string(i);
        // Every entry is a FIFO, so whichever one readdir yields first would
        // have aborted the old scan: the check does not depend on its order.
        REQUIRE(::mkfifo((dir / name).c_str(), 0600) == 0);
        names.push_back(name);
    }

    auto browser = FileBrowserWidget{};
    browser.set_current_path(dir.string());

    auto const model = browser.list_view()->model();
    REQUIRE(model != nullptr);
    REQUIRE(model->row_count() == names.size());
    for (auto const &name : names) {
        auto found = false;
        for (auto r = size_t{0}; r < model->row_count(); ++r) {
            found = found || model->cell_text(r, 0) == name;
        }
        CHECK(found);
    }

    std::filesystem::remove_all(dir);
}
#endif
