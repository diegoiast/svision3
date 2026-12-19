// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Diego Iastrubni <diegoiast@gmail.com>

// Objective-C++ only: shared by the macOS backends' .mm files.
#pragma once

#import <Cocoa/Cocoa.h>

#include "svision3/painter.hpp"
#include "svision3/types.hpp"

#include <string_view>

// The NSWindow both backends create. While a modal window other than this one
// is shown, it drops mouse and keyboard input; a click brings the modal window
// forward instead.
@interface TKWindow : NSWindow
@end

namespace svision3::macos {

// Visible modal windows, the most recently shown last. Only the last one gets
// input; removing it hands modality back to the one below. A window is pushed
// on show() and removed on hide(), close() or destruction.
auto modal_push(NSWindow *window) -> void;
auto modal_remove(NSWindow *window) -> void;
auto modal_top() -> NSWindow *;

// A new window, hidden. Honors the resizable, minimizable, maximizable,
// closable and movable options. Not released on close: ARC owns it.
auto create_window(std::string_view title, Size size, WindowOptions const &options) -> TKWindow *;

// Orders the window in and makes it key. With a modal parent it also stays
// above that parent (as a child window) and goes on top of the modal stack.
auto show_window(NSWindow *window, NSWindow *modal_parent) -> void;
// Orders the window out. A modal window leaves the modal stack and the window
// that now has input (the next modal window, else the parent) becomes key.
auto hide_window(NSWindow *window, NSWindow *modal_parent) -> void;

// The system font (or the fixed-pitch one) in the given size and style.
auto ns_font(float size, FontFamily family, bool bold = false, bool italic = false) -> NSFont *;

} // namespace svision3::macos
