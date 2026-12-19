// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Diego Iastrubni <diegoiast@gmail.com>

#include "svision3/desktop.hpp"

namespace svision3::Desktop {

auto volume_space(std::filesystem::path const &path) -> std::optional<std::filesystem::space_info> {
    auto ec = std::error_code{};
    auto info = std::filesystem::space(path, ec);
    if (ec) {
        return std::nullopt;
    }
    return info;
}

} // namespace svision3::Desktop
