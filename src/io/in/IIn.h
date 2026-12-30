/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file IIn.h
 * @brief Input IO Interface
 */
#pragma once

#include "io/IoError.hpp"
#include "tools/design/signal/Signal.hpp"
#include "util/error/Result.hpp"

namespace io::in
{

/** @brief Abstract interface for digital input channels. */
class IIn
{
public:
    virtual ~IIn() = default;

    /**
     * @brief Initializes the specified input
     *
     * @return @ref io::IoError status.
     */
    [[nodiscard]] virtual io::IoError init() = 0;

    /**
     * @brief Get the input value.
     *
     * @return input value and @ref io::IoError status.
     */
    [[nodiscard]] virtual util::error::Result<unsigned int, io::IoError> get() const = 0;

    /**
     * @brief In Observers
     * @note For RAII pattern see boost::signals2::scoped_connection
     */
    tools::design::signal::Signal<void(unsigned int /* value */)> valueChanged;
};

} // namespace io::in
