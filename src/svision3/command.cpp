// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Diego Iastrubni <diegoiast@gmail.com>

#include "svision3/command.hpp"
#include "svision3/application.hpp"
#include "svision3/events.hpp"
#include "svision3/image.hpp"
#include <algorithm>
#include <cctype>
#include <nlohmann/json.hpp>
#include <vector>

namespace svision3 {

static std::vector<std::string> split(std::string_view s, char delim) {
    std::vector<std::string> result;
    size_t start = 0;
    size_t end = s.find(delim);
    while (end != std::string::npos) {
        result.emplace_back(s.substr(start, end - start));
        start = end + 1;
        end = s.find(delim, start);
    }
    result.emplace_back(s.substr(start));
    return result;
}

Shortcut Shortcut::parse(std::string_view s) {
    Shortcut result;
    auto parts = split(s, '+');

    for (auto &p : parts) {
        std::string low;
        low.reserve(p.size());
        for (char c : p) {
            low += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        }

        if (low == "ctrl" || low == "control") {
            result.ctrl = true;
        } else if (low == "alt") {
            result.alt = true;
        } else if (low == "shift") {
            result.shift = true;
        } else if (low == "super" || low == "meta" || low == "cmd" || low == "command") {
            result.super = true;
        } else if (low == "std" || low == "accel") {
#ifdef __APPLE__
            result.super = true;
#else
            result.ctrl = true;
#endif
        } else if (low == "backspace") {
            result.key = Key::Backspace;
        } else if (low == "delete" || low == "del") {
            result.key = Key::Delete;
        } else if (low == "insert" || low == "ins") {
            result.key = Key::Insert;
        } else if (low == "menu") {
            result.key = Key::Menu;
        } else if (low == "pause") {
            result.key = Key::Pause;
        } else if (low == "print" || low == "printscreen") {
            result.key = Key::PrintScreen;
        } else if (low == "left") {
            result.key = Key::Left;
        } else if (low == "right") {
            result.key = Key::Right;
        } else if (low == "up") {
            result.key = Key::Up;
        } else if (low == "down") {
            result.key = Key::Down;
        } else if (low == "home") {
            result.key = Key::Home;
        } else if (low == "end") {
            result.key = Key::End;
        } else if (low == "pageup") {
            result.key = Key::PageUp;
        } else if (low == "pagedown") {
            result.key = Key::PageDown;
        } else if (low == "enter" || low == "return") {
            result.key = Key::Enter;
        } else if (low == "escape" || low == "esc") {
            result.key = Key::Escape;
        } else if (low == "tab") {
            result.key = Key::Tab;
        } else if (low == "space") {
            result.key = Key::Space;
        } else if (low == "f1") {
            result.key = Key::F1;
        } else if (low == "f2") {
            result.key = Key::F2;
        } else if (low == "f3") {
            result.key = Key::F3;
        } else if (low == "f4") {
            result.key = Key::F4;
        } else if (low == "f5") {
            result.key = Key::F5;
        } else if (low == "f6") {
            result.key = Key::F6;
        } else if (low == "f7") {
            result.key = Key::F7;
        } else if (low == "f8") {
            result.key = Key::F8;
        } else if (low == "f9") {
            result.key = Key::F9;
        } else if (low == "f10") {
            result.key = Key::F10;
        } else if (low == "f11") {
            result.key = Key::F11;
        } else if (low == "f12") {
            result.key = Key::F12;
        } else if (!low.empty()) {
            result.character = low[0];
        }
    }
    return result;
}

bool Shortcut::matches(KeyEvent const &event) const {
    if (is_empty() || event.type != KeyEvent::Type::Press) {
        return false;
    }

    if (event.ctrl != ctrl || event.alt != alt || event.shift != shift || event.super != super) {
        return false;
    }

    if (key != Key::NoKey) {
        return event.key == key;
    }

    if (character != 0 && !event.text.empty()) {
        char ev_ch = static_cast<char>(std::tolower(static_cast<unsigned char>(event.text[0])));
        return ev_ch == character;
    }

    return false;
}

std::string const &Command::shortcut_string() const {
    static auto const none = std::string{};
    return shortcut_strings_.empty() ? none : shortcut_strings_.front();
}

Shortcut const &Command::shortcut() const {
    static auto const none = Shortcut{};
    return shortcuts_.empty() ? none : shortcuts_.front();
}

void Command::set_shortcut(std::string s) {
    shortcut_strings_.clear();
    shortcuts_.clear();
    add_shortcut(std::move(s));
}

void Command::add_shortcut(std::string s) {
    if (s.empty()) {
        return;
    }
    shortcuts_.push_back(Shortcut::parse(s));
    shortcut_strings_.push_back(std::move(s));
}

void Command::set_shortcuts(std::vector<std::string> shortcuts) {
    shortcut_strings_.clear();
    shortcuts_.clear();
    for (auto &s : shortcuts) {
        add_shortcut(std::move(s));
    }
}

bool Command::matches_key_event(KeyEvent const &event) const {
    return std::any_of(shortcuts_.begin(), shortcuts_.end(),
                       [&](Shortcut const &s) { return s.matches(event); });
}

std::string Command::printable_shortcut() const {
    std::string result = shortcut_string();
#ifdef __APPLE__
    size_t pos = result.find("Std+");
    if (pos != std::string::npos) {
        result.replace(pos, 4, "Cmd+");
    }
#else
    size_t pos = result.find("Std+");
    if (pos != std::string::npos) {
        result.replace(pos, 4, "Ctrl+");
    }
#endif
    return result;
}

void Command::set_icon(std::string icon) {
    icon_ = std::move(icon);
    icon_image_ = nullptr;
}

auto Command::icon_image() const -> Icon {
    if (icon_.empty() || !Application::has_instance()) {
        return icon_image_;
    }
    // Reload after an icon theme switch, not only the first time.
    auto &app = Application::instance();
    if (!icon_image_ || icon_generation_ != app.icon_generation()) {
        icon_image_ = app.load_icon(icon_, 16, "actions");
        icon_generation_ = app.icon_generation();
    }
    return icon_image_;
}

nlohmann::json Command::to_json() const {
    auto j = nlohmann::json::object();
    j["name"] = name_;
    if (!tooltip_.empty()) {
        j["tooltip"] = tooltip_;
    }
    if (!group_.empty()) {
        j["group"] = group_;
    }
    if (!icon_.empty()) {
        j["icon"] = icon_;
    }
    // "shortcut" alone stays the format for one shortcut, so files written
    // before alternates existed still read the same.
    if (!shortcut_strings_.empty()) {
        j["shortcut"] = shortcut_strings_.front();
    }
    if (shortcut_strings_.size() > 1) {
        j["shortcuts"] = shortcut_strings_;
    }
    if (!enabled_) {
        j["enabled"] = false;
    }
    // Both, and independently: a checkable command that happens to be unchecked
    // would otherwise come back as a plain action, and could then never be checked.
    if (checkable_) {
        j["checkable"] = true;
    }
    if (checked_) {
        j["checked"] = true;
    }
    return j;
}

void Command::from_json(nlohmann::json const &j) {
    if (j.contains("name")) {
        name_ = j["name"];
    }
    if (j.contains("tooltip")) {
        tooltip_ = j["tooltip"];
    }
    if (j.contains("group")) {
        group_ = j["group"];
    }
    if (j.contains("icon")) {
        set_icon(j["icon"]);
    }
    if (j.contains("shortcuts")) {
        set_shortcuts(j["shortcuts"].get<std::vector<std::string>>());
    } else if (j.contains("shortcut")) {
        set_shortcut(j["shortcut"]);
    }
    if (j.contains("enabled")) {
        enabled_ = j["enabled"];
    }
    if (j.contains("checkable")) {
        checkable_ = j["checkable"];
    }
    if (j.contains("checked")) {
        // An older document may carry "checked" without "checkable"; honour it
        // rather than dropping the state on the floor.
        checkable_ = checkable_ || j["checked"].get<bool>();
        checked_ = j["checked"];
    }
}

} // namespace svision3
