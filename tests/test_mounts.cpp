// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Diego Iastrubni <diegoiast@gmail.com>

#include "svision3/platform/mounts.hpp"
#include <array>
#include <catch2/catch_test_macros.hpp>
#include <fstream>
#include <set>

using namespace svision3;

#if defined(__linux__)
// Pseudo-filesystems, snap squashfs mounts, session tmpfs, and bind-mount
// noise must not show up as navigation locations; real mounts survive,
// with /proc/self/mounts octal escapes decoded and duplicates removed.
TEST_CASE("parse_mounts keeps real mounts and drops noise", "[mounts]") {
    auto const text =
        std::string{"proc /proc proc rw,nosuid,nodev,noexec,relatime 0 0\n"
                    "/dev/sda1 / ext4 rw,relatime 0 1\n"
                    "sysfs /sys sysfs rw,nosuid,nodev,noexec,relatime 0 0\n"
                    "tmpfs /run/user/1000 tmpfs rw,nosuid,nodev 0 0\n"
                    "/dev/sdb1 /media/user/USB\\040Drive vfat rw,nosuid,nodev 0 0\n"
                    "/dev/loop0 /snap/code/282 squashfs ro,nodev 0 0\n"
                    "/dev/sda2 /home ext4 rw,relatime 0 0\n"
                    "/dev/sda1 /boot/efi vfat rw,relatime 0 0\n"
                    "/dev/sda1 /boot/efi vfat rw,relatime 0 0\n"
                    "devtmpfs /dev devtmpfs rw,nosuid 0 0\n"
                    "tmpfs /dev/shm tmpfs rw,nosuid,nodev 0 0\n"
                    "/tmp/.mountAbC123 /tmp/.mountAbC123 fuse.codepointer rw 0 0\n"
                    "/dev/sda1 /var/snap/firefox/common/host-hunspell ext4 rw,relatime 0 0\n"};

    auto const mounts = parse_mounts(text);
    REQUIRE(mounts == std::vector<std::string>{"/", "/boot/efi", "/home", "/media/user/USB Drive"});
}
#endif

TEST_CASE("mount_points returns a non-empty unique root-first list", "[mounts]") {
    auto const mounts = mount_points();
    REQUIRE_FALSE(mounts.empty());
#if defined(_WIN32)
    REQUIRE(mounts.front().size() == 2);
#else
    REQUIRE(mounts.front() == "/");
#endif
    auto const unique = std::set<std::string>{mounts.begin(), mounts.end()};
    REQUIRE(unique.size() == mounts.size());
}

#if defined(__linux__)
// mount_points() must agree with parsing the live /proc/self/mounts:
// same reader, same filter, no drift between the two paths.
TEST_CASE("mount_points matches the live /proc/self/mounts", "[mounts]") {
    auto file = std::ifstream{"/proc/self/mounts"};
    REQUIRE(file.good());

    auto text = std::string{};
    auto buf = std::array<char, 8192>{};
    while (file) {
        file.read(buf.data(), static_cast<std::streamsize>(buf.size()));
        text.append(buf.data(), static_cast<size_t>(file.gcount()));
    }

    REQUIRE(mount_points() == parse_mounts(text));
}
#endif
