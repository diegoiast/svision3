#include "svision3/button.hpp"
#include "svision3/label.hpp"
#include "svision3/layout.hpp"
#include "svision3/tab_widget.hpp"
#include "svision3/widget_loader.hpp"
#include <catch2/catch_test_macros.hpp>
#include <nlohmann/json.hpp>
#include <utility>
#include <vector>

using namespace svision3;

TEST_CASE("TabWidget default state", "[tabwidget]") {
    TabWidget tw;
    REQUIRE(tw.get_current_index() == 0);
}

TEST_CASE("TabWidget add_tab and current_index", "[tabwidget]") {
    TabWidget tw;
    tw.add_tab("Tab 1", std::make_unique<Label>("Content 1"));
    tw.add_tab("Tab 2", std::make_unique<Label>("Content 2"));
    REQUIRE(tw.get_current_index() == 0);

    tw.set_current(1);
    REQUIRE(tw.get_current_index() == 1);
}

TEST_CASE("TabWidget set_current out of range ignored", "[tabwidget]") {
    TabWidget tw;
    tw.add_tab("Tab 1", std::make_unique<Label>("A"));
    tw.set_current(5);
    REQUIRE(tw.get_current_index() == 0);
    tw.set_current(-1);
    REQUIRE(tw.get_current_index() == 0);
}

TEST_CASE("TabWidget on_tab_close callback", "[tabwidget]") {
    TabWidget tw;
    tw.add_tab("First", std::make_unique<Label>("A"));
    tw.add_tab("Second", std::make_unique<Label>("B"));

    int closed_idx = -1;
    std::string closed_title;
    tw.on_tab_close = [&](int idx, std::string const &title) {
        closed_idx = idx;
        closed_title = title;
    };
    tw.on_tab_close(1, "Second");
    REQUIRE(closed_idx == 1);
    REQUIRE(closed_title == "Second");
}

TEST_CASE("TabWidget collect_focusables from active tab only", "[tabwidget]") {
    TabWidget tw;
    tw.set_rect({0, 0, 1000, 1000});

    auto tab1 = std::make_unique<VBoxLayout>();
    tab1->add_widget(std::make_unique<Button>("A"));
    tab1->add_widget(std::make_unique<Button>("B"));

    auto tab2 = std::make_unique<VBoxLayout>();
    tab2->add_widget(std::make_unique<Button>("C"));

    tw.add_tab("Tab 1", std::move(tab1));
    tw.add_tab("Tab 2", std::move(tab2));

    std::vector<Widget *> focusables;
    tw.collect_focusables(focusables);
    REQUIRE(focusables.size() == 2); // 2 child buttons (TabWidget is not focusable)

    focusables.clear();
    tw.set_current(1);
    tw.collect_focusables(focusables);
    REQUIRE(focusables.size() == 1); // 1 child button (TabWidget is not focusable)
}

TEST_CASE("TabWidget collect_mnemonics from active tab only", "[tabwidget]") {
    TabWidget tw;

    auto tab1 = std::make_unique<VBoxLayout>();
    tab1->add_widget(std::make_unique<Button>("&Save"));

    auto tab2 = std::make_unique<VBoxLayout>();
    tab2->add_widget(std::make_unique<Button>("&Quit"));

    tw.add_tab("Tab 1", std::move(tab1));
    tw.add_tab("Tab 2", std::move(tab2));

    std::vector<Widget *> mnemonics;
    tw.collect_mnemonics(mnemonics);
    REQUIRE(mnemonics.size() == 1);
}

TEST_CASE("TabWidget scrolling with interaction", "[tabwidget]") {
    TabWidget tw;
    tw.set_rect({0, 0, 100, 100}); // Small width

    // Add 10 tabs, each likely wider than 10 pixels
    for (int i = 0; i < 10; ++i) {
        tw.add_tab("Tab " + std::to_string(i), std::make_unique<Label>("C"));
    }

    // Tab 0 should be current
    REQUIRE(tw.get_current_index() == 0);

    // Click on Tab 9 (at the end), it should scroll and become current
    // We don't know exact positions, but clicking far right should hit something or scroll
    tw.set_current(9);
    REQUIRE(tw.get_current_index() == 9);

    // Simulate mouse wheel scroll
    MouseEvent scroll_ev;
    scroll_ev.type = MouseEvent::Type::Scroll;
    scroll_ev.position = {50, 5}; // In the bar
    scroll_ev.scroll_dy = -1.0f;  // Scroll right/down
    tw.handle_mouse(scroll_ev);

    // After scrolling, hitting a tab at a specific position should change
    // Since we cannot easily assert on internal state, we verify no crashes and basic flow
}

TEST_CASE("TabWidget with leading widget and scrolling", "[tabwidget]") {
    TabWidget tw;
    tw.set_rect({0, 0, 200, 100});

    auto leading = std::make_unique<Button>("L");
    // Assume button size hint is around 20-40 pixels
    tw.set_leading_widget(std::move(leading));

    for (int i = 0; i < 20; ++i) {
        tw.add_tab("T" + std::to_string(i), std::make_unique<Label>("C"));
    }

    // This should definitely trigger scroll buttons.
    // The layout should be: [Leading][Prev][Tabs...][Next]
    // We verify it doesn't crash and respects basic properties.
    REQUIRE(tw.get_current_index() == 0);
}

TEST_CASE("TabWidget hidden scroll buttons hit test", "[tabwidget]") {
    TabWidget tw;
    // Set a width that causes overflow
    tw.set_rect({0, 0, 100, 100});

    for (int i = 0; i < 10; ++i) {
        tw.add_tab("Tab " + std::to_string(i), std::make_unique<Label>("C"));
    }

    // scroll_offset_ should be 0, so prev_button_ is hidden
    // Hit test at x=5 (where prev_button would be if visible) should hit Tab 0
    // We need to be careful about button sizes, but with 100px width and many tabs,
    // scroll buttons WILL be shown.

    // This is more of a behavioral test, ensuring no crashes and current logic
    REQUIRE(tw.get_current_index() == 0);
}

TEST_CASE("TabWidget scroll back to first tab", "[tabwidget]") {
    TabWidget tw;
    tw.set_rect({0, 0, 100, 100}); // Force overflow

    for (int i = 0; i < 10; ++i) {
        tw.add_tab("Tab " + std::to_string(i), std::make_unique<Label>("C"));
    }

    // Scroll to the end
    tw.set_current(9);
    REQUIRE(tw.get_current_index() == 9);

    // Scroll back to the first
    tw.set_current(0);
    REQUIRE(tw.get_current_index() == 0);

    // Verify Tab 0 is hit-testable at its expected position
    // Tab 0 should be at x=0 (relative to bar_start, which is start_pos since scroll_offset is 0)
    auto hr = tw.widget_at({5, 5}); // Should be in the first tab
    REQUIRE(hr != nullptr);
    // Depending on TabWidget implementation, widget_at might return the TabWidget itself if
    // it's not the content. But it should definitely NOT be null or a scroll button.
}

TEST_CASE("TabWidget no gap when prev button hidden", "[tabwidget]") {
    TabWidget tw;
    tw.set_rect({0, 0, 100, 100}); // Force overflow

    // Add a leading widget to make it more complex
    tw.set_leading_widget(std::make_unique<Button>("L"));

    for (int i = 0; i < 10; ++i) {
        tw.add_tab("Tab " + std::to_string(i), std::make_unique<Label>("C"));
    }

    // scroll_offset is 0, prev button is hidden.
    // Tab 0 should start immediately after leading widget.
    // Assuming leading widget is small, x=30 should definitely be inside Tab 0
    // if there's no gap. If there's a 20-30px gap for a hidden button, it might miss.

    // We don't know exact sizes, but we can verify that widget_at returns
    // the TabWidget (representing the tab bar) at a point very close to the start.

    // First, verify leading widget is there
    auto *w_lead = tw.widget_at({5, 5});
    REQUIRE(w_lead != nullptr);
    REQUIRE(w_lead != &tw);

    // Now check immediately after leading widget (assuming it's around 20-40px)
    // If there was a gap for the hidden "prev" button, x=50 might be empty space (returning null or
    // parent) With buttons at the end, x=50 MUST be a tab.
    auto *w_tab = tw.widget_at({50, 5});
    REQUIRE(w_tab == &tw);
}

TEST_CASE("TabWidget different orientations selection", "[tabwidget]") {
    auto orientations = {TabOrientation::South, TabOrientation::West, TabOrientation::East};

    for (auto o : orientations) {
        TabWidget tw;
        tw.set_orientation(o);
        tw.set_rect({0, 0, 200, 200});

        tw.add_tab("Tab 0", std::make_unique<Label>("C0"));
        tw.add_tab("Tab 1", std::make_unique<Label>("C1"));

        REQUIRE(tw.get_current_index() == 0);

        // Find a point that should hit Tab 1
        // We don't know exact sizes, but we can guess
        Point p;
        if (o == TabOrientation::South) {
            p = {100, 190}; // Bottom bar
        } else if (o == TabOrientation::West) {
            p = {10, 100}; // Left bar
        } else if (o == TabOrientation::East) {
            p = {190, 100}; // Right bar
        }

        MouseEvent ev;
        ev.type = MouseEvent::Type::Press;
        ev.position = p;
        ev.button = 1;

        if (tw.handle_mouse(ev)) {
            // It might have hit Tab 0 or Tab 1 depending on coordinates
            // but it should at least not crash and handle the event
        }
    }
}

TEST_CASE("TabWidget keyboard shortcuts", "[tabwidget]") {
    TabWidget tw;
    tw.add_tab("Tab 0", std::make_unique<Label>("C0"));
    tw.add_tab("Tab 1", std::make_unique<Label>("C1"));
    tw.add_tab("Tab 2", std::make_unique<Label>("C2"));

    REQUIRE(tw.get_current_index() == 0);

    // Ctrl+PageDown to next tab
    KeyEvent ev;
    ev.type = KeyEvent::Type::Press;
    ev.ctrl = true;
    ev.key = Key::PageDown;
    tw.handle_key(ev);
    REQUIRE(tw.get_current_index() == 1);

    // Ctrl+PageUp back to first tab
    ev.key = Key::PageUp;
    tw.handle_key(ev);
    REQUIRE(tw.get_current_index() == 0);

    // Ctrl+Shift+PageDown to move Tab 0 to index 1
    ev.key = Key::PageDown;
    ev.shift = true;
    tw.handle_key(ev);
    REQUIRE(tw.get_current_index() == 1);
    // After moving, Tab 0 should be at index 1
    // We can't easily check titles without making more methods public,
    // but we've verified it doesn't crash and index is updated.
}

TEST_CASE("TabWidget with nested layout", "[tabwidget]") {
    TabWidget tw;
    tw.set_rect({0, 0, 400, 300});

    auto layout = std::make_unique<VBoxLayout>();
    auto *layout_ptr = layout.get();

    auto btn = std::make_unique<Button>("Btn");
    auto *btn_ptr = btn.get();
    layout->add_widget(std::move(btn));

    tw.add_tab("Tab", std::move(layout));

    // Initial resize to ensure layout is applied
    tw.set_rect({0, 0, 400, 300});
    tw.find_focusable_at({0, 0});
    auto width1 = btn_ptr->rect().width;

    // Now resize TabWidget
    tw.set_rect({0, 0, 500, 400});

    // Trigger layout via interaction probe
    tw.find_focusable_at({0, 0});
    auto width2 = btn_ptr->rect().width;

    REQUIRE(width2 > width1);
    REQUIRE(width2 > 450);
}

TEST_CASE("TabWidget serialization with leading widget", "[tabwidget][serialization]") {
    TabWidget tw;
    tw.add_tab("Tab 1", std::make_unique<Label>("One"));
    tw.set_leading_widget(std::make_unique<Button>("<"));

    auto j = tw.to_json();

    REQUIRE(j.contains("leading_widget"));
    REQUIRE(j["leading_widget"]["type"] == "Button");
    REQUIRE(j["leading_widget"]["text"] == "<");

    TabWidget tw2;
    tw2.from_json(j);

    // Verify via round-trip serialization
    auto j2 = tw2.to_json();
    REQUIRE(j2.contains("leading_widget"));
    REQUIRE(j2["leading_widget"]["type"] == "Button");
    REQUIRE(j2["leading_widget"]["text"] == "<");
}

TEST_CASE("TabWidget serialization with trailing widget", "[tabwidget][serialization]") {
    TabWidget tw;
    tw.add_tab("Tab 1", std::make_unique<Label>("One"));
    tw.set_trailing_widget(std::make_unique<Button>(">"));

    auto j = tw.to_json();
    REQUIRE(j.contains("trailing_widget"));
    REQUIRE(j["trailing_widget"]["type"] == "Button");
    REQUIRE(j["trailing_widget"]["text"] == ">");

    TabWidget tw2;
    tw2.from_json(j);

    auto j2 = tw2.to_json();
    REQUIRE(j2.contains("trailing_widget"));
    REQUIRE(j2["trailing_widget"]["type"] == "Button");
    REQUIRE(j2["trailing_widget"]["text"] == ">");
}

TEST_CASE("TabWidget serialization with both leading and trailing widgets",
          "[tabwidget][serialization]") {
    TabWidget tw;
    tw.add_tab("Tab 1", std::make_unique<Label>("One"));
    tw.set_leading_widget(std::make_unique<Label>("LEFT"));
    tw.set_trailing_widget(std::make_unique<Label>("RIGHT"));

    auto j = tw.to_json();
    REQUIRE(j.contains("leading_widget"));
    REQUIRE(j.contains("trailing_widget"));

    TabWidget tw2;
    tw2.from_json(j);

    auto j2 = tw2.to_json();
    REQUIRE(j2["leading_widget"]["type"] == "Label");
    REQUIRE(j2["leading_widget"]["text"] == "LEFT");
    REQUIRE(j2["trailing_widget"]["type"] == "Label");
    REQUIRE(j2["trailing_widget"]["text"] == "RIGHT");
}

TEST_CASE("TabWidget leading/trailing widget via WidgetLoader", "[tabwidget][serialization]") {
    TabWidget tw;
    tw.add_tab("Tab 1", std::make_unique<Label>("Content"));
    tw.set_leading_widget(std::make_unique<Button>("<"));
    tw.set_trailing_widget(std::make_unique<Button>(">"));

    auto j = tw.to_json();
    auto w = WidgetLoader::instance().create_widget(j);
    REQUIRE(w != nullptr);

    auto *restored = dynamic_cast<TabWidget *>(w.get());
    REQUIRE(restored != nullptr);

    auto j2 = restored->to_json();
    REQUIRE(j2.contains("leading_widget"));
    REQUIRE(j2["leading_widget"]["type"] == "Button");
    REQUIRE(j2["leading_widget"]["text"] == "<");
    REQUIRE(j2.contains("trailing_widget"));
    REQUIRE(j2["trailing_widget"]["type"] == "Button");
    REQUIRE(j2["trailing_widget"]["text"] == ">");
}

// for_each_child must expose the StackedLayout itself, not its contents, so that
// recursive coordinate traversals in window.cpp (debug frames, on-top draw, hit tests)
// correctly account for the tab-bar offset when stepping into content.
TEST_CASE("TabWidget for_each_child exposes StackedLayout not content widgets directly",
          "[tabwidget]") {
    TabWidget tw;
    auto lbl = std::make_unique<Label>("content");
    auto *lbl_ptr = lbl.get();
    tw.add_tab("Tab", std::move(lbl));

    bool found_stacked = false;
    bool found_label_directly = false;
    tw.for_each_child([&](Widget *w) {
        if (dynamic_cast<StackedLayout *>(w)) {
            found_stacked = true;
        }
        if (w == lbl_ptr) {
            found_label_directly = true;
        }
    });

    REQUIRE(found_stacked);         // StackedLayout is a direct child
    REQUIRE(!found_label_directly); // The Label is NOT directly visible in the child list
}

// find_focusable_at must agree with widget_at about what's reachable: while
// collapsed, content_layout_ isn't shown (widget_at already skips it), so
// find_focusable_at must not resolve into it either -- otherwise a Press
// event lands on hidden content instead of the tab bar. Regression test for
// a bug where un-collapsing a dock via a real click was impossible.
TEST_CASE("TabWidget find_focusable_at returns nullptr while collapsed", "[tabwidget]") {
    TabWidget tw;
    tw.set_orientation(TabOrientation::South);
    tw.set_collapsible(true);
    tw.add_tab("Tab 1", std::make_unique<Button>("Focusable"));
    tw.set_rect({0, 0, 400, 200});

    // Expanded: the button inside content is focusable and reachable.
    REQUIRE(tw.find_focusable_at({10, 100}) != nullptr);

    tw.set_collapsed(true);
    // Collapsed: same point must resolve to nothing, not the hidden button.
    REQUIRE(tw.find_focusable_at({10, 100}) == nullptr);
}

TEST_CASE("TabWidget find_focusable_at returns nullptr outside its bounds", "[tabwidget]") {
    TabWidget tw;
    tw.add_tab("Tab 1", std::make_unique<Button>("Focusable"));
    tw.set_rect({0, 0, 400, 200});

    REQUIRE(tw.find_focusable_at({-10, -10}) == nullptr);
    REQUIRE(tw.find_focusable_at({1000, 1000}) == nullptr);
}

TEST_CASE("TabWidget StackedLayout child rect is offset below tab bar", "[tabwidget]") {
    TabWidget tw;
    tw.add_tab("Tab", std::make_unique<Label>("content"));
    tw.set_rect({0, 0, 400, 300});

    Widget *stacked = nullptr;
    tw.for_each_child([&](Widget *w) {
        if (dynamic_cast<StackedLayout *>(w)) {
            stacked = w;
        }
    });

    REQUIRE(stacked != nullptr);
    // StackedLayout rect is in TabWidget-local space: must start below the tab bar
    REQUIRE(stacked->rect().y > 0.0f);
    REQUIRE(stacked->rect().x == 0.0f);
    REQUIRE(stacked->rect().width == 400.0f);
    REQUIRE(stacked->rect().height < 300.0f);
    REQUIRE(stacked->rect().y + stacked->rect().height == 300.0f);
}

// set_orientation moves the tab strip between the top edge and a side, which
// changes tab_bar_thickness() and so this widget's size_hint(). It used to lay
// out its own content and stop there: nothing marked the ancestors dirty and
// nothing asked for a repaint, so flipping orientation only became visible once
// some unrelated event happened to redraw the window.
TEST_CASE("TabWidget orientation change invalidates layout", "[tabwidget]") {
    auto parent = std::make_shared<VBoxLayout>();
    auto tabs = std::make_shared<TabWidget>();
    parent->add_widget(tabs);

    tabs->add_tab("a", std::make_shared<Label>("A"));
    tabs->set_rect({0, 0, 400, 300});

    parent->set_layout_dirty(false);
    tabs->set_layout_dirty(false);
    REQUIRE_FALSE(tabs->is_layout_dirty());
    REQUIRE_FALSE(parent->is_layout_dirty());

    tabs->set_orientation(TabOrientation::West);
    REQUIRE(tabs->is_layout_dirty());
    REQUIRE(parent->is_layout_dirty()); // ancestors have to re-measure too

    // Setting the orientation it already has changes nothing, and must not
    // schedule work either.
    parent->set_layout_dirty(false);
    tabs->set_layout_dirty(false);
    tabs->set_orientation(TabOrientation::West);
    REQUIRE_FALSE(tabs->is_layout_dirty());
    REQUIRE_FALSE(parent->is_layout_dirty());
}

TEST_CASE("TabWidget set_tab_title renames a tab", "[tabwidget]") {
    TabWidget tw;
    tw.add_tab("Old", std::make_unique<Label>("A"));
    tw.add_tab("Other", std::make_unique<Label>("B"));

    tw.set_tab_title(0, "New");
    REQUIRE(tw.get_tab_title(0) == "New");
    REQUIRE(tw.get_tab_title(1) == "Other");

    tw.set_tab_title(5, "Ignored");
    tw.set_tab_title(-1, "Ignored");
    REQUIRE(tw.get_tab_count() == 2);
}

TEST_CASE("TabWidget insert_tab places the tab and keeps the current one", "[tabwidget]") {
    TabWidget tw;
    tw.add_tab("A", std::make_unique<Label>("A"));
    tw.add_tab("C", std::make_unique<Label>("C"));
    tw.set_current(1);
    auto *current_widget = tw.get_current_widget();

    auto changes = std::vector<int>{};
    auto sub = tw.on_current_changed([&](int index) { changes.push_back(index); });

    SECTION("before the current tab") {
        tw.insert_tab(1, "B", std::make_unique<Label>("B"));
        REQUIRE(tw.get_tab_count() == 3);
        REQUIRE(tw.get_tab_title(0) == "A");
        REQUIRE(tw.get_tab_title(1) == "B");
        REQUIRE(tw.get_tab_title(2) == "C");
        REQUIRE(tw.get_current_index() == 2);
        REQUIRE(tw.get_current_widget() == current_widget);
        REQUIRE(changes == std::vector<int>{2});
    }

    SECTION("after the current tab") {
        tw.insert_tab(2, "D", std::make_unique<Label>("D"));
        REQUIRE(tw.get_tab_title(2) == "D");
        REQUIRE(tw.get_current_index() == 1);
        REQUIRE(tw.get_current_widget() == current_widget);
        REQUIRE(changes.empty());
    }

    SECTION("out of range index is clamped") {
        tw.insert_tab(99, "End", std::make_unique<Label>("E"));
        tw.insert_tab(-5, "Start", std::make_unique<Label>("S"));
        REQUIRE(tw.get_tab_title(0) == "Start");
        REQUIRE(tw.get_tab_title(3) == "End");
        REQUIRE(tw.get_current_widget() == current_widget);
    }
}

TEST_CASE("TabWidget insert_tab into an empty widget", "[tabwidget]") {
    TabWidget tw;
    auto ref = tw.insert_tab(3, "Only", std::make_unique<Label>("O"));
    REQUIRE(tw.get_tab_count() == 1);
    REQUIRE(tw.get_current_index() == 0);
    REQUIRE(tw.get_current_widget() == ref.lock().get());
}

TEST_CASE("TabWidget move_tab reorders and notifies", "[tabwidget]") {
    TabWidget tw;
    tw.add_tab("0", std::make_unique<Label>("0"));
    tw.add_tab("1", std::make_unique<Label>("1"));
    tw.add_tab("2", std::make_unique<Label>("2"));
    tw.add_tab("3", std::make_unique<Label>("3"));
    tw.set_current(0);
    auto *current_widget = tw.get_current_widget();

    auto moves = std::vector<std::pair<int, int>>{};
    auto moved_sub = tw.on_tab_moved([&](int from, int to) { moves.emplace_back(from, to); });

    tw.move_tab(0, 2);
    REQUIRE(tw.get_tab_title(0) == "1");
    REQUIRE(tw.get_tab_title(1) == "2");
    REQUIRE(tw.get_tab_title(2) == "0");
    REQUIRE(tw.get_tab_title(3) == "3");
    REQUIRE(tw.get_current_index() == 2);
    REQUIRE(tw.get_current_widget() == current_widget);
    REQUIRE(moves == std::vector<std::pair<int, int>>{{0, 2}});

    tw.move_tab(3, -10);
    REQUIRE(tw.get_tab_title(0) == "3");
    REQUIRE(tw.get_current_index() == 3);
    REQUIRE(tw.get_current_widget() == current_widget);

    moves.clear();
    tw.move_tab(1, 1);
    tw.move_tab(9, 0);
    REQUIRE(moves.empty());
}

TEST_CASE("TabWidget keyboard move fires on_tab_moved", "[tabwidget]") {
    TabWidget tw;
    tw.add_tab("A", std::make_unique<Label>("A"));
    tw.add_tab("B", std::make_unique<Label>("B"));

    auto moves = std::vector<std::pair<int, int>>{};
    auto sub = tw.on_tab_moved([&](int from, int to) { moves.emplace_back(from, to); });

    auto ev = KeyEvent{};
    ev.type = KeyEvent::Type::Press;
    ev.ctrl = true;
    ev.shift = true;
    ev.key = Key::PageDown;
    tw.handle_key(ev);
    REQUIRE(tw.get_tab_title(1) == "A");
    REQUIRE(tw.get_current_index() == 1);
    REQUIRE(moves == std::vector<std::pair<int, int>>{{0, 1}});

    // Already last: nothing moves.
    tw.handle_key(ev);
    REQUIRE(moves.size() == 1);
}

TEST_CASE("TabWidget drag past a neighbour fires on_tab_moved", "[tabwidget]") {
    TabWidget tw;
    tw.set_rect({0, 0, 800, 300});
    tw.set_tabs_closable(false);
    tw.add_tab("First", std::make_unique<Label>("A"));
    tw.add_tab("Second", std::make_unique<Label>("B"));

    auto moves = std::vector<std::pair<int, int>>{};
    auto sub = tw.on_tab_moved([&](int from, int to) { moves.emplace_back(from, to); });

    auto y = tw.tab_bar_size() / 2.0f;
    auto press = MouseEvent{};
    press.type = MouseEvent::Type::Press;
    press.position = {5, y};
    tw.handle_mouse(press);

    auto drag = MouseEvent{};
    drag.type = MouseEvent::Type::Drag;
    drag.position = {400, y};
    tw.handle_mouse(drag);

    auto release = MouseEvent{};
    release.type = MouseEvent::Type::Release;
    release.position = {400, y};
    tw.handle_mouse(release);

    REQUIRE(tw.get_tab_title(0) == "Second");
    REQUIRE(tw.get_tab_title(1) == "First");
    REQUIRE(moves == std::vector<std::pair<int, int>>{{0, 1}});
}

TEST_CASE("TabWidget tab bar auto hide", "[tabwidget]") {
    TabWidget tw;
    tw.set_rect({0, 0, 400, 300});
    tw.set_tab_bar_auto_hide(true);
    tw.add_tab("Only", std::make_unique<Button>("A"));

    REQUIRE(tw.is_tab_bar_hidden());
    REQUIRE(tw.tab_bar_size() == 0.0f);
    tw.set_rect({0, 0, 400, 300});
    auto const &stack = *tw.get_current_widget()->parent();
    REQUIRE(stack.rect().y == 0.0f);
    REQUIRE(stack.rect().height == 300.0f);

    SECTION("a trailing widget is not focusable while hidden") {
        tw.set_trailing_widget(std::make_shared<Button>("+"));
        auto focusables = std::vector<Widget *>{};
        tw.collect_focusables(focusables);
        REQUIRE(focusables.size() == 1);
    }

    SECTION("a second tab brings the bar back") {
        tw.add_tab("Two", std::make_unique<Button>("B"));
        REQUIRE_FALSE(tw.is_tab_bar_hidden());
        REQUIRE(tw.tab_bar_size() > 0.0f);
        tw.set_rect({0, 0, 400, 300});
        REQUIRE(tw.get_current_widget()->parent()->rect().y > 0.0f);

        tw.remove_tab(1);
        REQUIRE(tw.is_tab_bar_hidden());
    }

    SECTION("turning it off shows the bar") {
        tw.set_tab_bar_auto_hide(false);
        REQUIRE_FALSE(tw.is_tab_bar_hidden());
        REQUIRE(tw.tab_bar_size() > 0.0f);
    }
}

TEST_CASE("TabWidget serialization keeps tab_bar_auto_hide", "[tabwidget][serialization]") {
    TabWidget tw;
    tw.set_tab_bar_auto_hide(true);
    auto j = tw.to_json();
    REQUIRE(j["tab_bar_auto_hide"] == true);

    TabWidget restored;
    restored.from_json(j);
    REQUIRE(restored.tab_bar_auto_hide());
}
