// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Diego Iastrubni <diegoiast@gmail.com>

#pragma once

#include <functional>
#include <future>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "svision3/types.hpp"

namespace svision3 {

class Widget;
class Window;

enum class MessageBoxIcon { None, Information, Warning, Error, Question };
// Cancel: a lone Cancel button, the default for progress() boxes.
enum class MessageBoxButtons { Ok, OkCancel, YesNo, YesNoCancel, Cancel };
// Custom: one of the add_button() buttons was chosen; MessageBoxReply::button
// tells which.
enum class MessageBoxResult { Ok, Cancel, Yes, No, Custom };

// What then() receives. Converts to MessageBoxResult, so callbacks written as
// `[](MessageBoxResult r) {...}` keep working.
struct MessageBoxReply {
    MessageBoxResult result = MessageBoxResult::Cancel;
    // The id given to add_button(); -1 for a standard button, and for Escape
    // or the title bar's close button when there is no escape_button().
    int button = -1;
    // State of the checkbox() ("Don't ask again"); false without one.
    bool checked = false;
    // Contents of the input() field; empty without one.
    std::string text;

    operator MessageBoxResult() const { return result; }
};

class MessageBox {
  public:
    using Callback = std::function<void(MessageBoxReply const &)>;

    // Shared by the dialog's window and its Future.
    struct State;

    // Returned by show(). Also the handle of a box that is still open: update
    // a progress() box, or close it from code.
    class Future {
      public:
        explicit Future(std::shared_ptr<State> state);

        // Runs once, when the box is answered or closed. Set after the box was
        // already answered, it runs at once.
        Future &then(Callback callback);

        // For progress() boxes, 0..1.
        Future &set_progress(float value);
        // Replaces the message text ("Copying file 3 of 10").
        Future &set_message(std::string_view message);
        // Enables or disables a button, e.g. OK while a name is empty. Enter
        // and Escape skip a disabled default or escape button, and the title
        // bar's close button does nothing while the escape button is disabled.
        Future &set_button_enabled(int id, bool enabled);
        Future &set_button_enabled(MessageBoxResult result, bool enabled);
        // Closes the box as if answered with `result` (button -1), so then()
        // runs. Does nothing once it is closed.
        void close(MessageBoxResult result = MessageBoxResult::Ok);
        auto is_open() const -> bool;
        // The dialog's window.
        auto window() const -> std::shared_ptr<Window>;

      private:
        std::shared_ptr<State> state_;
    };

    explicit MessageBox(Window *parent);
    ~MessageBox();
    MessageBox(MessageBox &&) noexcept;
    MessageBox &operator=(MessageBox &&) noexcept;

    MessageBox &title(std::string_view t);
    MessageBox &message(std::string_view m);
    MessageBox &markdown(bool enabled = true);
    MessageBox &icon(MessageBoxIcon i);
    // A standard button set. Ignored once add_button() was used.
    MessageBox &buttons(MessageBoxButtons b);

    // Custom buttons, shown in the order added, replacing the standard set.
    // The reply has result Custom and button == id.
    MessageBox &add_button(std::string_view text, int id);
    // The button Enter activates (unless another button has focus), focused
    // when there is no input(). Defaults to the first button.
    MessageBox &default_button(int id);
    MessageBox &default_button(MessageBoxResult result);
    // The button Escape and the title bar's close button activate. Without
    // one they reply Cancel with button -1.
    MessageBox &escape_button(int id);
    MessageBox &escape_button(MessageBoxResult result);

    // A checkbox under the message, e.g. "Don't ask again". Its state is in
    // MessageBoxReply::checked, whichever way the box closes.
    MessageBox &checkbox(std::string_view text, bool checked = false);
    // A one-line text field under the message, focused, with `text` selected.
    // Enter activates the default button. The text is in MessageBoxReply::text.
    MessageBox &input(std::string_view text = "", std::string_view placeholder = "");
    // A progress bar under the message, driven through the Future. Switches
    // the buttons to a lone Cancel; call buttons() or add_button() afterwards
    // for others.
    MessageBox &progress();

    // Any widget, under the message. The box owns it; keep a raw pointer to
    // read it back, which is valid while the box is open and inside then().
    // `stretch` > 0 lets it take the height a resizable() box gains.
    // input(), progress(), checkbox() and add_widget() items appear in the
    // order they were called. A widget that handles Enter or Escape itself
    // (TextEdit, an open Combobox) keeps them; elsewhere Enter is the default
    // button and Escape the escape button.
    MessageBox &add_widget(std::unique_ptr<Widget> widget, int stretch = 0);
    // The widget focused when the box opens: one added with add_widget() (or
    // inside one). Default: the input(), else the default button.
    MessageBox &focus(Widget *widget);
    // Lets the user resize the box; the fitted size is its minimum. Default:
    // fixed to the fitted size.
    MessageBox &resizable(bool enabled = true);
    // The size the box opens with, at least the fitted size.
    MessageBox &initial_size(Size size);

    Future show();

    // Static convenience methods. They block, running the event loop until
    // the box is answered.
    static std::future<MessageBoxResult>
    show_static(Window *parent, std::string_view title, std::string_view message,
                MessageBoxIcon icon = MessageBoxIcon::Information,
                MessageBoxButtons buttons = MessageBoxButtons::Ok);

    static std::future<MessageBoxResult> information(Window *parent, std::string_view title,
                                                     std::string_view message);

    static std::future<MessageBoxResult> warning(Window *parent, std::string_view title,
                                                 std::string_view message);

    static std::future<MessageBoxResult> error(Window *parent, std::string_view title,
                                               std::string_view message);

    static std::future<MessageBoxResult> question(Window *parent, std::string_view title,
                                                  std::string_view message);

  private:
    struct ButtonSpec {
        std::string text;
        MessageBoxResult result = MessageBoxResult::Ok;
        int id = -1;
    };
    // Names a button: by result for a standard one, by id for a custom one.
    struct ButtonKey {
        MessageBoxResult result = MessageBoxResult::Ok;
        int id = -1;
        auto matches(ButtonSpec const &spec) const -> bool {
            return spec.result == result && spec.id == id;
        }
    };

    auto button_specs() const -> std::vector<ButtonSpec>;
    auto build() -> std::shared_ptr<State>;

    Window *parent_;
    std::string title_;
    std::string message_;
    MessageBoxIcon icon_ = MessageBoxIcon::Information;
    MessageBoxButtons buttons_ = MessageBoxButtons::Ok;
    bool markdown_ = false;
    std::vector<ButtonSpec> custom_buttons_;
    std::optional<ButtonKey> default_button_;
    std::optional<ButtonKey> escape_button_;
    std::optional<std::string> checkbox_text_;
    bool checkbox_checked_ = false;
    std::optional<std::string> input_text_;
    std::string input_placeholder_;

    // The content column under the message, in call order. Input, progress
    // and checkbox are placeholders; their widgets are made in build().
    struct ContentItem {
        enum class Kind { Input, Progress, Checkbox, Custom };
        Kind kind = Kind::Custom;
        std::unique_ptr<Widget> widget;
        int stretch = 0;
    };
    auto add_content(ContentItem::Kind kind) -> void;
    // build() moves the custom widgets out, so a MessageBox is shown once.
    std::vector<ContentItem> content_;
    Widget *focus_ = nullptr;
    bool resizable_ = false;
    std::optional<Size> initial_size_;
};

} // namespace svision3
