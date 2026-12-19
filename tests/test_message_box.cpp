// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Diego Iastrubni <diegoiast@gmail.com>

#include "scoped_application.hpp"
#include "svision3/events.hpp"
#include "svision3/line_input.hpp"
#include "svision3/message_box.hpp"
#include "svision3/text_edit.hpp"
#include "svision3/window.hpp"
#include <catch2/catch_test_macros.hpp>

using namespace svision3;

namespace {

auto press(Window &window, Key key) -> void {
    auto event = KeyEvent{};
    event.type = KeyEvent::Type::Press;
    event.key = key;
    window.handle_key(event);
}

auto type(Window &window, std::string const &text) -> void {
    for (auto c : text) {
        auto event = KeyEvent{};
        event.type = KeyEvent::Type::Press;
        event.text = std::string(1, c);
        window.handle_key(event);
    }
}

} // namespace

TEST_CASE("MessageBox: Enter answers with the default button", "[messagebox]") {
    auto scoped = ScopedApplication{};
    auto replies = 0;
    auto reply = MessageBoxReply{};
    auto box = MessageBox(nullptr).message("Delete?").buttons(MessageBoxButtons::YesNo).show();
    box.then([&](MessageBoxReply const &r) {
        replies++;
        reply = r;
    });
    REQUIRE(box.is_open());
    press(*box.window(), Key::Enter);
    REQUIRE(replies == 1);
    REQUIRE(reply.result == MessageBoxResult::Yes);
    REQUIRE(reply.button == -1);
    REQUIRE_FALSE(box.is_open());

    // Answered once: later keys and closes don't call back again.
    press(*box.window(), Key::Escape);
    box.window()->request_close();
    REQUIRE(replies == 1);
}

TEST_CASE("MessageBox: Escape and the title bar's close button cancel", "[messagebox]") {
    auto scoped = ScopedApplication{};
    auto result = MessageBoxResult::Ok;

    auto escaped = MessageBox(nullptr).buttons(MessageBoxButtons::OkCancel).show();
    escaped.then([&](MessageBoxResult r) { result = r; }); // old-style callback
    press(*escaped.window(), Key::Escape);
    REQUIRE(result == MessageBoxResult::Cancel);

    result = MessageBoxResult::Ok;
    auto closed = MessageBox(nullptr).buttons(MessageBoxButtons::OkCancel).show();
    closed.then([&](MessageBoxResult r) { result = r; });
    closed.window()->request_close();
    REQUIRE(result == MessageBoxResult::Cancel);
    REQUIRE_FALSE(closed.is_open());
}

TEST_CASE("MessageBox: custom buttons with default and escape buttons", "[messagebox]") {
    auto scoped = ScopedApplication{};
    enum { Overwrite = 1, Skip = 2, Rename = 3, Abort = 4 };
    auto make = [] {
        return MessageBox(nullptr)
            .message("file.txt exists")
            .add_button("Overwrite", Overwrite)
            .add_button("Skip", Skip)
            .add_button("Rename", Rename)
            .add_button("Abort", Abort)
            .default_button(Skip)
            .escape_button(Abort)
            .show();
    };
    auto reply = MessageBoxReply{};

    auto by_enter = make();
    by_enter.then([&](MessageBoxReply const &r) { reply = r; });
    press(*by_enter.window(), Key::Enter);
    REQUIRE(reply.result == MessageBoxResult::Custom);
    REQUIRE(reply.button == Skip);

    auto by_escape = make();
    by_escape.then([&](MessageBoxReply const &r) { reply = r; });
    press(*by_escape.window(), Key::Escape);
    REQUIRE(reply.button == Abort);

    auto by_close = make();
    by_close.then([&](MessageBoxReply const &r) { reply = r; });
    by_close.window()->request_close();
    REQUIRE(reply.button == Abort);
}

TEST_CASE("MessageBox: input and checkbox values reach the reply", "[messagebox]") {
    auto scoped = ScopedApplication{};
    auto reply = MessageBoxReply{};
    auto box = MessageBox(nullptr)
                   .title("Rename")
                   .message("New name:")
                   .input("old-name.txt")
                   .checkbox("Apply to all", true)
                   .buttons(MessageBoxButtons::OkCancel)
                   .show();
    box.then([&](MessageBoxReply const &r) { reply = r; });
    // The input has focus, so Enter is the default button, not the input's.
    press(*box.window(), Key::Enter);
    REQUIRE(reply.result == MessageBoxResult::Ok);
    REQUIRE(reply.text == "old-name.txt");
    REQUIRE(reply.checked);
}

TEST_CASE("MessageBox: a progress box is driven and closed through its Future", "[messagebox]") {
    auto scoped = ScopedApplication{};
    auto box = MessageBox(nullptr).title("Copying").message("Starting").progress().show();
    box.set_progress(0.5f).set_message("file 2 of 4").set_progress(2.0f);
    REQUIRE(box.is_open());

    box.close(MessageBoxResult::Ok);
    REQUIRE_FALSE(box.is_open());
    // then() after the answer runs at once with it.
    auto result = MessageBoxResult::Cancel;
    box.then([&](MessageBoxResult r) { result = r; });
    REQUIRE(result == MessageBoxResult::Ok);
    // Updates after closing are ignored.
    box.set_progress(1.0f).set_message("late");
}

TEST_CASE("MessageBox: a progress box's lone Cancel button and Escape", "[messagebox]") {
    auto scoped = ScopedApplication{};
    auto result = MessageBoxResult::Ok;
    auto box = MessageBox(nullptr).progress().show();
    box.then([&](MessageBoxResult r) { result = r; });
    press(*box.window(), Key::Escape);
    REQUIRE(result == MessageBoxResult::Cancel);
}

TEST_CASE("MessageBox: custom widgets are readable in then()", "[messagebox]") {
    auto scoped = ScopedApplication{};
    auto name = std::make_unique<LineInput>("name");
    auto *name_ptr = name.get();
    auto seen = std::string{};
    auto box = MessageBox(nullptr)
                   .message("Create a folder")
                   .add_widget(std::move(name))
                   .focus(name_ptr)
                   .buttons(MessageBoxButtons::OkCancel)
                   .show();
    box.then([&](MessageBoxReply const &) { seen = name_ptr->text(); });
    REQUIRE(box.window()->focused_widget() == name_ptr);
    type(*box.window(), "docs");
    // The field has no on_submit, so Enter reaches the default button.
    press(*box.window(), Key::Enter);
    REQUIRE_FALSE(box.is_open());
    REQUIRE(seen == "docs");
}

TEST_CASE("MessageBox: a widget that uses Enter keeps it", "[messagebox]") {
    auto scoped = ScopedApplication{};
    auto notes = std::make_unique<TextEdit>("");
    auto *notes_ptr = notes.get();
    auto result = MessageBoxResult::Ok;
    auto box = MessageBox(nullptr)
                   .message("Notes")
                   .add_widget(std::move(notes), 1)
                   .focus(notes_ptr)
                   .buttons(MessageBoxButtons::OkCancel)
                   .resizable()
                   .show();
    box.then([&](MessageBoxResult r) { result = r; });
    type(*box.window(), "a");
    press(*box.window(), Key::Enter);
    type(*box.window(), "b");
    REQUIRE(box.is_open());
    REQUIRE(notes_ptr->text() == "a\nb");
    // Escape is not the TextEdit's, so it still cancels.
    press(*box.window(), Key::Escape);
    REQUIRE(result == MessageBoxResult::Cancel);
}

TEST_CASE("MessageBox: disabled default and escape buttons", "[messagebox]") {
    auto scoped = ScopedApplication{};
    auto replies = 0;
    auto box = MessageBox(nullptr)
                   .input("")
                   .add_button("Create", 1)
                   .add_button("Cancel", 2)
                   .default_button(1)
                   .escape_button(2)
                   .show();
    box.then([&](MessageBoxReply const &) { replies++; });
    box.set_button_enabled(1, false).set_button_enabled(2, false);
    press(*box.window(), Key::Enter);
    press(*box.window(), Key::Escape);
    box.window()->request_close();
    REQUIRE(replies == 0);
    REQUIRE(box.is_open());

    box.set_button_enabled(1, true);
    press(*box.window(), Key::Enter);
    REQUIRE(replies == 1);
}

TEST_CASE("MessageBox: resizable and initial size", "[messagebox]") {
    auto scoped = ScopedApplication{};
    auto fixed = MessageBox(nullptr).message("fixed").show();
    REQUIRE(fixed.window()->max_size().width == fixed.window()->size().width);

    auto big = MessageBox(nullptr).message("big").resizable().initial_size({700, 500}).show();
    REQUIRE(big.window()->size().width >= 700);
    REQUIRE(big.window()->size().height >= 500);
    REQUIRE(big.window()->max_size().width == 0);
}
