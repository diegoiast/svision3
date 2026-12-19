// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Diego Iastrubni <diegoiast@gmail.com>

#include "svision3/message_box.hpp"
#include "svision3/application.hpp"
#include "svision3/button.hpp"
#include "svision3/checkbox.hpp"
#include "svision3/command.hpp"
#include "svision3/events.hpp"
#include "svision3/label.hpp"
#include "svision3/layout.hpp"
#include "svision3/line_input.hpp"
#include "svision3/platform.hpp"
#include "svision3/progress_bar.hpp"
#include "svision3/rich_label.hpp"
#include "svision3/window.hpp"
#include "svision3/xdg_icons.hpp"

#include <algorithm>
#include <future>
#include <memory>

namespace svision3 {

// Everything the open box needs. The window's widgets hold it through their
// callbacks; it holds the window weakly, so there is no cycle. The widget
// pointers are owned by that window and only used while it is alive.
struct MessageBox::State {
    std::weak_ptr<Window> window;
    Callback callback;
    std::optional<MessageBoxReply> reply;

    Label *label = nullptr;
    RichLabel *rich_label = nullptr;
    Checkbox *checkbox = nullptr;
    LineInput *input = nullptr;
    ProgressBar *progress = nullptr;

    struct ButtonEntry {
        MessageBoxResult result;
        int id;
    };
    std::vector<ButtonEntry> buttons;
    std::vector<Button *> button_widgets;
    std::optional<size_t> default_index;
    std::optional<size_t> escape_index;

    // Answers the box once: records the reply (with the checkbox and input
    // state), closes the window, then runs the callback, so the callback may
    // open another dialog for the same parent.
    auto finish(MessageBoxResult result, int id) -> void {
        if (reply) {
            return;
        }
        auto r = MessageBoxReply{result, id, false, {}};
        auto win = window.lock();
        if (win) {
            r.checked = checkbox && checkbox->checked();
            r.text = input ? input->text() : std::string{};
        }
        reply = r;
        if (win) {
            win->close();
        }
        if (callback) {
            callback(*reply);
        }
    }

    auto activate(size_t index) -> void { finish(buttons[index].result, buttons[index].id); }

    auto enabled(size_t index) const -> bool {
        return index < button_widgets.size() && button_widgets[index]->is_enabled();
    }

    // Enter: the default button, unless it is disabled.
    auto press_default() -> void {
        if (default_index && enabled(*default_index)) {
            activate(*default_index);
        }
    }

    // Escape and the title bar's close button: the escape button (nothing while
    // it is disabled), or Cancel when the box has none.
    auto cancel() -> void {
        if (!escape_index) {
            finish(MessageBoxResult::Cancel, -1);
        } else if (enabled(*escape_index)) {
            activate(*escape_index);
        }
    }

    auto set_enabled(MessageBoxResult result, int id, bool on) -> void {
        for (auto i = size_t{0}; i < buttons.size() && i < button_widgets.size(); i++) {
            if (buttons[i].result == result && buttons[i].id == id) {
                button_widgets[i]->set_enabled(on);
            }
        }
        if (auto win = window.lock()) {
            win->request_redraw("message box button state");
        }
    }
};

MessageBox::Future::Future(std::shared_ptr<State> state) : state_(std::move(state)) {}

MessageBox::Future &MessageBox::Future::then(Callback callback) {
    if (state_->reply) {
        if (callback) {
            callback(*state_->reply);
        }
        return *this;
    }
    state_->callback = std::move(callback);
    return *this;
}

MessageBox::Future &MessageBox::Future::set_progress(float value) {
    if (auto win = state_->window.lock(); win && state_->progress && !state_->reply) {
        state_->progress->set_value(std::clamp(value, 0.0f, 1.0f));
        win->request_redraw("message box progress");
    }
    return *this;
}

MessageBox::Future &MessageBox::Future::set_message(std::string_view message) {
    if (auto win = state_->window.lock(); win && !state_->reply) {
        if (state_->label) {
            state_->label->set_text(std::string(message));
        } else if (state_->rich_label) {
            state_->rich_label->set_text(std::string(message));
        }
        win->request_redraw("message box message");
    }
    return *this;
}

MessageBox::Future &MessageBox::Future::set_button_enabled(int id, bool enabled) {
    state_->set_enabled(MessageBoxResult::Custom, id, enabled);
    return *this;
}

MessageBox::Future &MessageBox::Future::set_button_enabled(MessageBoxResult result, bool enabled) {
    state_->set_enabled(result, -1, enabled);
    return *this;
}

void MessageBox::Future::close(MessageBoxResult result) { state_->finish(result, -1); }

auto MessageBox::Future::is_open() const -> bool { return !state_->reply.has_value(); }

auto MessageBox::Future::window() const -> std::shared_ptr<Window> { return state_->window.lock(); }

MessageBox::MessageBox(Window *parent) : parent_(parent) {}
MessageBox::~MessageBox() = default;
MessageBox::MessageBox(MessageBox &&) noexcept = default;
MessageBox &MessageBox::operator=(MessageBox &&) noexcept = default;

auto MessageBox::add_content(ContentItem::Kind kind) -> void {
    // Calling input() (or the like) twice keeps the first position.
    for (auto const &item : content_) {
        if (item.kind == kind) {
            return;
        }
    }
    content_.push_back({kind, nullptr, 0});
}

MessageBox &MessageBox::title(std::string_view t) {
    title_ = std::string(t);
    return *this;
}

MessageBox &MessageBox::message(std::string_view m) {
    message_ = std::string(m);
    return *this;
}

MessageBox &MessageBox::icon(MessageBoxIcon i) {
    icon_ = i;
    return *this;
}

MessageBox &MessageBox::markdown(bool enabled) {
    markdown_ = enabled;
    return *this;
}

MessageBox &MessageBox::buttons(MessageBoxButtons b) {
    buttons_ = b;
    return *this;
}

MessageBox &MessageBox::add_button(std::string_view text, int id) {
    custom_buttons_.push_back({std::string(text), MessageBoxResult::Custom, id});
    return *this;
}

MessageBox &MessageBox::default_button(int id) {
    default_button_ = ButtonKey{MessageBoxResult::Custom, id};
    return *this;
}

MessageBox &MessageBox::default_button(MessageBoxResult result) {
    default_button_ = ButtonKey{result, -1};
    return *this;
}

MessageBox &MessageBox::escape_button(int id) {
    escape_button_ = ButtonKey{MessageBoxResult::Custom, id};
    return *this;
}

MessageBox &MessageBox::escape_button(MessageBoxResult result) {
    escape_button_ = ButtonKey{result, -1};
    return *this;
}

MessageBox &MessageBox::checkbox(std::string_view text, bool checked) {
    checkbox_text_ = std::string(text);
    checkbox_checked_ = checked;
    add_content(ContentItem::Kind::Checkbox);
    return *this;
}

MessageBox &MessageBox::input(std::string_view text, std::string_view placeholder) {
    input_text_ = std::string(text);
    input_placeholder_ = std::string(placeholder);
    add_content(ContentItem::Kind::Input);
    return *this;
}

MessageBox &MessageBox::progress() {
    buttons_ = MessageBoxButtons::Cancel;
    add_content(ContentItem::Kind::Progress);
    return *this;
}

MessageBox &MessageBox::add_widget(std::unique_ptr<Widget> widget, int stretch) {
    if (widget) {
        content_.push_back({ContentItem::Kind::Custom, std::move(widget), stretch});
    }
    return *this;
}

MessageBox &MessageBox::focus(Widget *widget) {
    focus_ = widget;
    return *this;
}

MessageBox &MessageBox::resizable(bool enabled) {
    resizable_ = enabled;
    return *this;
}

MessageBox &MessageBox::initial_size(Size size) {
    initial_size_ = size;
    return *this;
}

auto MessageBox::button_specs() const -> std::vector<ButtonSpec> {
    if (!custom_buttons_.empty()) {
        return custom_buttons_;
    }
    using R = MessageBoxResult;
    switch (buttons_) {
    case MessageBoxButtons::Ok:
        return {{"OK", R::Ok}};
    case MessageBoxButtons::OkCancel:
        return {{"OK", R::Ok}, {"Cancel", R::Cancel}};
    case MessageBoxButtons::YesNo:
        return {{"Yes", R::Yes}, {"No", R::No}};
    case MessageBoxButtons::YesNoCancel:
        return {{"Yes", R::Yes}, {"No", R::No}, {"Cancel", R::Cancel}};
    case MessageBoxButtons::Cancel:
        return {{"Cancel", R::Cancel}};
    }
    return {{"OK", R::Ok}};
}

auto MessageBox::build() -> std::shared_ptr<State> {
    auto state = std::make_shared<State>();
    // resize_to_fit() below only grows the window, so the fitted size wins
    // over a smaller initial_size().
    auto win = Application::instance().create_window(
        title_, initial_size_.value_or(Size{400, 160}),
        {.resizable = resizable_, .minimizable = false, .maximizable = false});
    state->window = win;

    auto root = std::make_unique<VBoxLayout>();
    root->set_margins({16, 16, 16, 16});
    root->set_spacing(12);

    // ── Message row ──────────────────────────────────────────────────────────
    auto msg_row = std::make_unique<HBoxLayout>();
    msg_row->set_spacing(12);
    msg_row->set_margins({});

    auto icon_name = std::string{};
    switch (icon_) {
    case MessageBoxIcon::Information:
        icon_name = XDG::IconStatus::dialogInformation;
        break;
    case MessageBoxIcon::Warning:
        icon_name = XDG::IconStatus::dialogWarning;
        break;
    case MessageBoxIcon::Error:
        icon_name = XDG::IconStatus::dialogError;
        break;
    case MessageBoxIcon::Question:
        icon_name = XDG::IconStatus::dialogQuestion;
        break;
    case MessageBoxIcon::None:
        break;
    }
    if (!icon_name.empty()) {
        auto icon_btn = std::make_unique<Button>("");
        icon_btn->set_icon(
            Application::instance().load_icon(icon_name, 32, XDG::IconContexts::status));
        icon_btn->set_enabled(false);
        msg_row->add_widget(std::move(icon_btn));
    }

    // The message column, beside the icon: the text, then the input, progress
    // bar, checkbox and custom widgets in the order they were added.
    auto column = std::make_unique<VBoxLayout>();
    column->set_spacing(8);
    column->set_margins({});
    // Without stretching content the message takes the spare height, as it
    // always did; with it, the stretching widgets do.
    auto content_stretches = std::any_of(content_.begin(), content_.end(),
                                         [](ContentItem const &item) { return item.stretch > 0; });
    auto message_stretch = content_stretches ? 0 : 1;
    if (markdown_) {
        auto label = std::make_unique<RichLabel>(message_);
        state->rich_label = label.get();
        column->add_widget(std::move(label), message_stretch);
    } else {
        auto label = std::make_unique<Label>(message_);
        state->label = label.get();
        column->add_widget(std::move(label), message_stretch);
    }
    for (auto &item : content_) {
        switch (item.kind) {
        case ContentItem::Kind::Input: {
            auto input = std::make_unique<LineInput>(input_placeholder_);
            input->set_text(input_text_.value_or(""));
            input->on_submit = [state](std::string const &, LineInput &) {
                state->press_default();
            };
            state->input = input.get();
            column->add_widget(std::move(input));
            break;
        }
        case ContentItem::Kind::Progress: {
            auto bar = std::make_unique<ProgressBar>();
            state->progress = bar.get();
            column->add_widget(std::move(bar));
            break;
        }
        case ContentItem::Kind::Checkbox: {
            auto check = std::make_unique<Checkbox>(checkbox_text_.value_or(""));
            check->set_checked(checkbox_checked_);
            state->checkbox = check.get();
            column->add_widget(std::move(check));
            break;
        }
        case ContentItem::Kind::Custom:
            column->add_widget(std::move(item.widget), item.stretch);
            break;
        }
    }
    content_.clear();
    msg_row->add_widget(std::move(column), 1);
    root->add_widget(std::move(msg_row), 1);

    // ── Button row ───────────────────────────────────────────────────────────
    auto btn_row = std::make_unique<HBoxLayout>();
    btn_row->set_spacing(8);
    btn_row->set_margins({});
    btn_row->add_widget(std::make_unique<Label>(""), 1); // right-align buttons

    auto specs = button_specs();
    auto button_widgets = std::vector<Button *>{};
    // The callbacks live in widgets the window owns; State holds the window
    // weakly, so capturing State (shared) here makes no cycle.
    for (auto i = size_t{0}; i < specs.size(); i++) {
        auto const &spec = specs[i];
        state->buttons.push_back({spec.result, spec.id});
        if (default_button_ && default_button_->matches(spec)) {
            state->default_index = i;
        }
        if (escape_button_ && escape_button_->matches(spec)) {
            state->escape_index = i;
        }
        auto btn = std::make_unique<Button>(spec.text);
        btn->on_click = [state, i] { state->activate(i); };
        button_widgets.push_back(btn.get());
        state->button_widgets.push_back(btn.get());
        btn_row->add_widget(std::move(btn));
    }
    // No default_button(), or one naming a button the box doesn't have.
    if (!state->default_index && !specs.empty()) {
        state->default_index = 0;
    }
    root->add_widget(std::move(btn_row));

    win->set_root(std::move(root));
    win->resize_to_fit();
    auto fitted = win->size();
    win->set_min_size(fitted);
    if (!resizable_) {
        win->set_max_size(fitted);
    }
    if (parent_ && parent_->platform_window() && win->platform_window()) {
        win->platform_window()->set_modal_for(parent_->platform_window());
    }

    // Enter and Escape are window commands, which run after the focused
    // widget: a widget that uses the key itself keeps it (a focused button
    // clicks, a TextEdit adds a line, an open Combobox closes its list), and
    // anywhere else they mean the default and the escape button.
    auto enter = Command::create("Default button", [state] { state->press_default(); });
    enter->set_shortcut("Enter");
    win->add_command(enter);
    auto escape = Command::create("Cancel", [state] { state->cancel(); });
    escape->set_shortcut("Escape");
    win->add_command(escape);
    // The title bar's close button, Alt+F4 or the window manager: a cancel.
    // cancel() closes the window itself, so the request doesn't close it again.
    win->on_close_requested = [state] {
        state->cancel();
        return false;
    };

    if (focus_) {
        win->set_focused_widget(focus_);
    } else if (state->input) {
        win->set_focused_widget(state->input);
        state->input->select_all_cmd->execute();
    } else if (state->default_index) {
        win->set_focused_widget(button_widgets[*state->default_index]);
    }
    return state;
}

MessageBox::Future MessageBox::show() {
    auto state = build();
    if (auto win = state->window.lock()) {
        win->show();
    }
    return Future(state);
}

std::future<MessageBoxResult> MessageBox::show_static(Window *parent, std::string_view title,
                                                      std::string_view message, MessageBoxIcon icon,
                                                      MessageBoxButtons buttons) {
    auto box = MessageBox(parent);
    box.title(title).message(message).icon(icon).buttons(buttons);
    auto future = box.show();
    Application::instance().run_until([&future] { return !future.is_open(); });

    auto result = MessageBoxResult::Cancel;
    future.then([&result](MessageBoxReply const &reply) { result = reply.result; });
    auto promise = std::promise<MessageBoxResult>{};
    promise.set_value(result);
    return promise.get_future();
}

std::future<MessageBoxResult> MessageBox::information(Window *parent, std::string_view title,
                                                      std::string_view message) {
    return show_static(parent, title, message, MessageBoxIcon::Information, MessageBoxButtons::Ok);
}

std::future<MessageBoxResult> MessageBox::warning(Window *parent, std::string_view title,
                                                  std::string_view message) {
    return show_static(parent, title, message, MessageBoxIcon::Warning, MessageBoxButtons::Ok);
}

std::future<MessageBoxResult> MessageBox::error(Window *parent, std::string_view title,
                                                std::string_view message) {
    return show_static(parent, title, message, MessageBoxIcon::Error, MessageBoxButtons::Ok);
}

std::future<MessageBoxResult> MessageBox::question(Window *parent, std::string_view title,
                                                   std::string_view message) {
    return show_static(parent, title, message, MessageBoxIcon::Question, MessageBoxButtons::YesNo);
}

} // namespace svision3
