/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file Result.hpp
 * @brief Lightweight value-and-error return struct without exceptions or heap allocation.
 */
#pragma once

#include <cstddef>

namespace util::error
{

template <typename T, typename E>
struct [[nodiscard]] Result
{
    T value{};
    E error{}; ///< Convention: E::None == 0

    [[nodiscard]] constexpr bool ok() const noexcept
    {
        return error == E{};
    }

    [[nodiscard]] constexpr explicit operator bool() const noexcept
    {
        return ok();
    }
};

template <typename E>
using IoResult = Result<std::size_t, E>;

} // namespace util::error
