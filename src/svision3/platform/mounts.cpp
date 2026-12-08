// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Diego Iastrubni <diegoiast@gmail.com>

#include "mounts.hpp"

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#elif defined(__linux__)
#include <array>
#include <fstream>
#elif defined(__APPLE__) || defined(__FreeBSD__) || defined(__DragonFly__)
#include <sys/mount.h>
#endif

#include <algorithm>

namespace svision3 {

namespace {

// "/" first, the rest sorted and de-duplicated. Callers push "/" (or the
// drives) before the remaining points.
auto sort_mounts(std::vector<std::string> mounts) -> std::vector<std::string> {
    if (mounts.size() > 1) {
        auto rest_begin = mounts.begin() + 1;
        std::sort(rest_begin, mounts.end());
        mounts.erase(std::unique(rest_begin, mounts.end()), mounts.end());
    }
    return mounts;
}

bool excluded_fstype(std::string_view fstype) {
    // Kernel-internal, session, and snap/AppImage squashfs mounts are
    // never places a user wants to navigate to.
    static constexpr std::string_view excluded[] = {
        "autofs",   "binfmt_misc", "bpf",      "cgroup",   "cgroup2", "configfs",
        "debugfs",  "devpts",      "devtmpfs", "efivarfs", "fusectl", "hugetlbfs",
        "mqueue",   "nsfs",        "proc",     "pstore",   "ramfs",   "securityfs",
        "squashfs", "sysfs",       "tmpfs",    "tracefs",
    };
    for (auto type : excluded) {
        if (fstype == type) {
            return true;
        }
    }
    return false;
}

bool excluded_prefix(std::string_view point) {
    static constexpr std::string_view excluded[] = {
        "/dev", "/proc", "/run/snapd", "/run/user", "/snap/", "/sys", "/tmp/.mount", "/var/snap/",
    };
    for (auto prefix : excluded) {
        if (!point.starts_with(prefix)) {
            continue;
        }
        // Match the prefix directory itself or anything beneath it, so
        // e.g. "/run/media/..." stays while "/run/user/..." goes. AppImage
        // mounts are "/tmp/.mountXXXXXX" with no separator after ".mount",
        // so that one matches as a plain prefix.
        if (prefix.ends_with(".mount") || prefix.ends_with('/') || point.size() == prefix.size() ||
            point[prefix.size()] == '/') {
            return true;
        }
    }
    return false;
}

} // namespace

#if defined(__linux__)
namespace {

// /proc/self/mounts escapes special bytes in paths as octal (\040 = space).
// Most mountpoints contain no escapes, so copy verbatim when none appear.
auto unescape_mountpoint(std::string_view text) -> std::string {
    if (text.find('\\') == std::string_view::npos) {
        return std::string{text};
    }
    auto out = std::string{};
    for (auto i = size_t{0}; i < text.size();) {
        if (text[i] == '\\' && i + 3 < text.size() && text[i + 1] >= '0' && text[i + 1] <= '7' &&
            text[i + 2] >= '0' && text[i + 2] <= '7' && text[i + 3] >= '0' && text[i + 3] <= '7') {
            auto byte = (text[i + 1] - '0') * 64 + (text[i + 2] - '0') * 8 + (text[i + 3] - '0');
            out.push_back(static_cast<char>(byte));
            i += 4;
        } else {
            out.push_back(text[i]);
            ++i;
        }
    }
    return out;
}

} // namespace

std::vector<std::string> parse_mounts(std::string_view text) {
    // Shared literal for the root entry and its comparison below. The view
    // points at read-only data, so it stays valid forever; the vector still
    // stores an owned std::string because that is the return type.
    static constexpr std::string_view root_mount = "/";
    auto mounts = std::vector<std::string>{std::string{root_mount}};
    mounts.reserve(8);

    // Fields are single-space separated (the kernel octal-escapes any space
    // inside a field), so plain find() both splits correctly and runs at
    // memchr speed. Only accepted mountpoints are materialized into strings.
    for (auto pos = size_t{0}; pos < text.size();) {
        auto const newline = text.find('\n', pos);
        auto const line = text.substr(
            pos, newline == std::string_view::npos ? std::string_view::npos : newline - pos);
        pos = newline == std::string_view::npos ? text.size() : newline + 1;

        auto const source_end = line.find(' ');
        if (source_end == std::string_view::npos || source_end == 0) {
            continue;
        }
        auto const point_end = line.find(' ', source_end + 1);
        if (point_end == std::string_view::npos) {
            continue;
        }
        auto const type_end = line.find(' ', point_end + 1);
        if (type_end == std::string_view::npos) {
            continue;
        }

        auto const mountpoint = line.substr(source_end + 1, point_end - source_end - 1);
        auto const fstype = line.substr(point_end + 1, type_end - point_end - 1);
        if (mountpoint.empty() || fstype.empty()) {
            continue;
        }
        // Prefix filtering on the raw field is equivalent here: the
        // excluded prefixes contain no bytes the kernel octal-escapes.
        if (mountpoint == root_mount || excluded_fstype(fstype) || excluded_prefix(mountpoint)) {
            continue;
        }
        mounts.push_back(unescape_mountpoint(mountpoint));
    }
    return sort_mounts(std::move(mounts));
}
#endif

std::vector<std::string> mount_points() {
#if defined(_WIN32)
    auto drives = std::vector<std::string>{};
    if (GetLogicalDrives() > 0) {
        for (char letter = 'A'; letter <= 'Z'; letter++) {
            auto drive_root = std::string{} + letter + ":\\";
            if (GetDriveTypeA(drive_root.c_str()) != DRIVE_NO_ROOT_DIR) {
                drives.push_back(std::string{} + letter + ":");
            }
        }
    }
    if (drives.empty()) {
        drives.push_back("C:");
    }
    return drives;
#elif defined(__linux__)
    // /proc/self/mounts is the calling process's mount namespace view
    // (/proc/mounts is the same file on current kernels, but the self
    // path stays correct under pid/mount namespace translation).
    auto file = std::ifstream{"/proc/self/mounts"};
    if (!file) {
        return {"/"};
    }
    auto text = std::string{};
    auto buf = std::array<char, 8192>{};
    while (file) {
        file.read(buf.data(), static_cast<std::streamsize>(buf.size()));
        text.append(buf.data(), static_cast<size_t>(file.gcount()));
    }
    return parse_mounts(text);
#elif defined(__APPLE__) || defined(__FreeBSD__) || defined(__DragonFly__)
    auto mounts = std::vector<std::string>{"/"};
    auto *buf = static_cast<struct statfs *>(nullptr);
    auto count = getmntinfo(&buf, MNT_WAIT);
    for (auto i = 0; i < count; ++i) {
        auto point = std::string{buf[i].f_mntonname};
        auto type = std::string{buf[i].f_fstypename};
        // Firmlink volumes under /System/Volumes are views of the same
        // filesystems, not places to navigate to.
        if (point == "/" || point.starts_with("/System/Volumes") || type == "autofs" ||
            type == "devfs" || type == "map") {
            continue;
        }
        mounts.push_back(std::move(point));
    }
    return sort_mounts(std::move(mounts));
#else
    return {"/"};
#endif
}

} // namespace svision3
