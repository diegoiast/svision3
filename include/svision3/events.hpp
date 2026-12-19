// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Diego Iastrubni <diegoiast@gmail.com>

#pragma once

#include "svision3/types.hpp"
#include <string>

namespace svision3 {

// How far the pointer must travel from the press before the movement is
// treated as a drag rather than a click with jitter. Shared by every widget
// that starts a drag out of a press, so dragging feels the same everywhere.
inline constexpr auto drag_threshold = 5.0f;

// Values of MouseEvent::button. Every platform backend maps its native buttons
// to these, so widgets can compare against names instead of magic numbers.
// Buttons past Forward get 5 and up.
namespace MouseButton {
inline constexpr auto Left = 0;
inline constexpr auto Right = 1;
inline constexpr auto Middle = 2;
inline constexpr auto Back = 3;
inline constexpr auto Forward = 4;
} // namespace MouseButton

struct MouseEvent {
    enum class Type { Press, Release, Move, Drag, Scroll, Leave };
    Type type = Type::Move;
    Point position;
    uint32_t serial = 0;
    // One of the MouseButton values.
    int button = MouseButton::Left;
    int click_count = 1;
    bool shift = false;
    bool ctrl = false;
    bool alt = false;
    bool super = false;
    float scroll_dx = 0;
    float scroll_dy = 0;
};

enum class Key {
    NoKey = 0,
    Backspace,
    Delete,
    Left,
    Right,
    Up,
    Down,
    Home,
    End,
    PageUp,
    PageDown,
    Enter,
    Escape,
    Tab,
    Space,
    LeftAlt,
    RightAlt,
    LeftShift,
    RightShift,
    LeftControl,
    RightControl,
    LeftSuper,
    RightSuper,
    CapsLock,
    Plus,
    Minus,
    Equals,
    A,
    F1,
    F2,
    F3,
    F4,
    F5,
    F6,
    F7,
    F8,
    F9,
    F10,
    F11,
    F12,
    Number0,
    Number1,
    Number2,
    Number3,
    Number4,
    Number5,
    Number6,
    Number7,
    Number8,
    Number9,
    // Appended rather than sorted in, so existing values keep their numbers.
    Insert,
    Menu,
    Pause,
    PrintScreen,
};

struct KeyEvent {
    enum class Type { Press, Release };
    Type type = Type::Press;
    Key key = Key::NoKey;
    std::string text;
    bool shift = false;
    bool ctrl = false;
    bool alt = false;
    bool super = false;

    // True when any modifier beyond Shift is held.
    //
    // Shift is set apart because it modifies a binding rather than replacing it:
    // a widget that moves by a page on PageDown extends the selection by a page
    // on Shift+PageDown, and both are its own. Ctrl/Alt/Super instead form
    // separate chords that usually belong to somebody else -- a container, or the
    // application -- and a widget that handles them anyway swallows the event
    // before it can bubble up. Widgets implementing a bare (and optionally
    // shifted) binding use this to decline everything else.
    bool has_accel_modifier() const { return ctrl || alt || super; }
};

} // namespace svision3
