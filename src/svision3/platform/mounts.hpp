// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Diego Iastrubni <diegoiast@gmail.com>

#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace svision3 {

// User-visible mount points for "Look in" location lists: drive letters
// on Windows ("C:", ...), mounted filesystems on Unix. The first entry
// is always the root ("/" on Unix, the first drive on Windows); the
// rest are sorted and de-duplicated. Pseudo-filesystems and other
// kernel/snap/AppImage noise are filtered out on Unix.
std::vector<std::string> mount_points();

#if defined(__linux__)
// Parses /proc/self/mounts-format text into mount_points()'s Linux result.
// Exposed for testing the filtering without depending on the host's
// actual mounts.
std::vector<std::string> parse_mounts(std::string_view text);
#endif

} // namespace svision3
