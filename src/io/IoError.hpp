/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file IoError.hpp
 * @brief Common error codes for generic I/O interfaces.
 */
#pragma once

#include <cstdint>

namespace io
{

/** @brief Status codes for generic I/O interfaces. */
enum class IoError : std::uint8_t
{
    None = 0,
    NotInitialized,
    InvalidParameter,
    DeviceUnavailable,
    Timeout,
    NotSupported,
    IoFailure,
};

} // namespace io
