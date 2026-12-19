// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Diego Iastrubni <diegoiast@gmail.com>

#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace svision3 {

// Hands files and URLs over to the desktop: default applications, the system
// file manager and the trash. Each platform has its own implementation
// (src/svision3/platform/desktop_*.cpp), so callers never need #ifdefs.
namespace Desktop {

struct Result {
    bool ok = false;
    std::string error;

    explicit operator bool() const { return ok; }
};

// Opens a file or directory with the application the desktop associates with
// it. Returns once the request is handed over, not when the application exits.
auto open(std::filesystem::path const &path) -> Result;

// Opens a URL ("https://...", "mailto:...") with the default handler.
auto open_url(std::string_view url) -> Result;

// Opens a file for editing. Windows has a separate "edit" association, used
// when the file type defines one; elsewhere this is the same as open().
auto edit(std::filesystem::path const &path) -> Result;

// Starts a program detached from this process, without a shell: args[0] is
// the program (looked up in PATH), the rest reach it verbatim, so file names
// need no quoting. Returns once it was started, not when it exits.
auto launch(std::vector<std::string> const &args) -> Result;

// Shows the item selected in the system file manager. Falls back to opening
// the containing directory where selecting is not supported.
auto reveal(std::filesystem::path const &path) -> Result;

// Moves a file or directory to the trash (recycle bin). Never deletes
// permanently: when the item cannot be trashed (no trash on that volume, a
// network share, ...) this fails and the caller decides what to do.
auto move_to_trash(std::filesystem::path const &path) -> Result;

struct Volume {
    // Where the volume is mounted: "/", "/media/usb", "C:\", "/Volumes/Backup".
    std::string path;
    // A name to show the user: the volume label when the platform has one,
    // otherwise the last path component.
    std::string label;
    bool removable = false;
};

// User-visible volumes. The first entry is always the root ("/" on Unix, the
// system drive on Windows); pseudo and system mounts are left out.
auto volumes() -> std::vector<Volume>;

// The user's home directory.
auto home_dir() -> std::filesystem::path;

// The base directory for per-user settings, shared by all applications:
// $XDG_CONFIG_HOME (or ~/.config), %APPDATA%, ~/Library/Application Support.
// Application::config_dir() appends the application's name.
auto config_dir() -> std::filesystem::path;

// Whether a file manager should hide this item by default: a leading dot on
// Unix (plus the "hidden" flag on macOS), the hidden attribute on Windows.
auto is_hidden(std::filesystem::path const &path) -> bool;

// Capacity and free space of the volume holding `path`.
auto volume_space(std::filesystem::path const &path) -> std::optional<std::filesystem::space_info>;

} // namespace Desktop
} // namespace svision3
