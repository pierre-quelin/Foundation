/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file IOut.h
 * @brief Output IO Interface
 */
#pragma once

#include "io/IoError.hpp"
#include "util/error/Result.hpp"

namespace io::out
{

/** @brief Abstract interface for digital output channels. */
class IOut
{
public:
    virtual ~IOut() = default;

    /**
     * @brief Initializes the output
     *
     * @return @ref io::IoError status.
     */
    [[nodiscard]] virtual io::IoError init() = 0;

    /**
     * @brief Set the output value.
     *
     * @param value The output value.
     * @return @ref io::IoError status.
     */
    [[nodiscard]] virtual io::IoError set(unsigned int value) = 0;
    /**
     * @brief Get the output value.
     *
     * @return output value and @ref io::IoError status.
     */
    [[nodiscard]] virtual util::error::Result<unsigned int, io::IoError> get() const = 0;
};

} // namespace io::out
