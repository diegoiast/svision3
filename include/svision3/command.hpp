// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Diego Iastrubni <diegoiast@gmail.com>

#pragma once

#include "svision3/events.hpp"
#include "svision3/image.hpp"
#include <cstdint>
#include <functional>
#include <memory>
#include <nlohmann/json_fwd.hpp>
#include <string>
#include <vector>

namespace svision3 {

struct Shortcut {
    bool ctrl = false;
    bool alt = false;
    bool shift = false;
    bool super = false;
    Key key = Key::NoKey;
    char character = 0;

    bool is_empty() const { return key == Key::NoKey && character == 0; }
    bool matches(class KeyEvent const &event) const;
    static Shortcut parse(std::string_view s);
};

class Command {
  public:
    using Ptr = std::shared_ptr<Command>;

    Command(std::string name, std::function<void()> execute, bool enabled = true)
        : name_(std::move(name)), execute_(std::move(execute)), enabled_(enabled) {}

    static Ptr create(std::string name, std::function<void()> execute, bool enabled = true) {
        return std::make_shared<Command>(std::move(name), std::move(execute), enabled);
    }

    std::string const &name() const { return name_; }
    void set_name(std::string name) { name_ = std::move(name); }

    std::string const &tooltip() const { return tooltip_; }
    void set_tooltip(std::string tooltip) { tooltip_ = std::move(tooltip); }

    std::string const &icon() const { return icon_; }
    void set_icon(std::string icon);
    auto icon_image() const -> Icon;

    // A freeform tag letting one flat command list feed several differently
    // filtered consumers -- a toolbar showing everything, an "Edit" menu showing
    // only the edit-related ones. Deliberately not an enum: the set of groups an
    // application (or a plugin) cares about is not knowable by the library.
    std::string const &group() const { return group_; }
    void set_group(std::string group) { group_ = std::move(group); }

    // A command can have several shortcuts, and any of them runs it (Ctrl+Tab
    // and Ctrl+PageDown both switching tabs, F10 and Alt+F4 both quitting). The
    // first is the primary one: menus show it, and shortcut(),
    // shortcut_string() and printable_shortcut() return it.
    std::string const &shortcut_string() const;
    Shortcut const &shortcut() const;
    // Replaces every shortcut with `s`; an empty string removes them all.
    void set_shortcut(std::string s);
    // Adds an alternate after the existing ones. An empty string is ignored.
    void add_shortcut(std::string s);
    void set_shortcuts(std::vector<std::string> shortcuts);
    std::vector<std::string> const &shortcut_strings() const { return shortcut_strings_; }
    std::string printable_shortcut() const;

    bool is_enabled() const { return enabled_; }
    void set_enabled(bool e) { enabled_ = e; }

    // A checkable command draws a check mark slot wherever it is shown, whether or
    // not it currently is checked -- so toggling one does not shift its label
    // sideways, and so a menu holding one is measured wide enough for the mark.
    bool is_checkable() const { return checkable_; }
    void set_checkable(bool c) { checkable_ = c; }

    // Following QAction: only a checkable command can be checked, and asking to
    // check one that is not is ignored rather than quietly making it checkable.
    // Reserving the mark's column is a layout decision, and it should be made
    // where the command is declared -- not as a side effect of setting state.
    bool is_checked() const { return checked_; }
    void set_checked(bool c) {
        if (!checkable_) {
            return;
        }
        checked_ = c;
    }

    void set_execute_func(std::function<void()> func) { execute_ = std::move(func); }

    nlohmann::json to_json() const;
    void from_json(nlohmann::json const &j);

    void execute() {
        if (enabled_ && execute_) {
            execute_();
        }
    }

    std::string display_text() const {
        if (name_.empty()) {
            return "???";
        }
        return name_;
    }

    bool matches_key_event(class KeyEvent const &event) const;

  private:
    std::string name_;
    std::string tooltip_;
    std::string group_;
    std::string icon_;
    mutable Icon icon_image_;
    mutable std::uint64_t icon_generation_ = 0;
    std::vector<std::string> shortcut_strings_;
    std::vector<Shortcut> shortcuts_;
    bool enabled_ = true;
    bool checkable_ = false;
    bool checked_ = false;
    std::function<void()> execute_;
};

// A place commands can be inserted into and removed from by index -- a toolbar,
// a menu. Deliberately minimal: it exists so that whatever generates a run of
// commands does not have to know which of the two it is filling, and so that it
// can confine itself to the slice of items it owns and leave neighbouring static
// content untouched.
class CommandSink {
  public:
    virtual ~CommandSink() = default;

    virtual void insert_command(int index, Command::Ptr cmd) = 0;
    virtual void insert_separator(int index) = 0;
    virtual void remove_range(int index, int count) = 0;
    virtual int item_count() const = 0;
};

} // namespace svision3
