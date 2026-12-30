/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file IADC.h
 * @brief Analog to Digital Converter Interface
 */
#pragma once

#include "io/IoError.hpp"
#include "tools/design/signal/Signal.hpp"
#include "util/error/Result.hpp"

namespace io::adc
{

// units : boost (old) vs mp-units(new https://github.com/mpusz/units)
// cf. https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2019/p1935r0.html
// <boost/units/systems/si/electric_potential.hpp>
// template <class Unit>

// TODO - Rename AnalogIn
// Ref, Unit, Range,... ?

/** @brief Abstract interface for analog-to-digital converter channels. */
class IADC
{
public:
    virtual ~IADC() = default;

    /**
     * @brief Initializes the converter
     *
     * @return @ref io::IoError status.
     */
    [[nodiscard]] virtual io::IoError init() = 0;

    /**
     * @brief Read the digital value of the ADC
     *
     * @return converted value and @ref io::IoError status.
     */
    [[nodiscard]] virtual util::error::Result<double, io::IoError> get() const = 0;

    /**
     * @brief ADC Observers
     * @note For RAII pattern see boost::signals2::scoped_connection
     */
    tools::design::signal::Signal<void(double /* value */)> valueChanged;
};

} // namespace io::adc
