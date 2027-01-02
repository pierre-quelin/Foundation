/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file IPWM.h
 * @brief PWM - Pulse Width Modulators Interface
 */
#pragma once

#include "io/IoError.hpp"
#include "util/chrono/Delay.hpp"

namespace io::pwm
{

/** @brief Abstract interface for pulse-width modulation (PWM) outputs. */
class IPWM
{
public:
    virtual ~IPWM() = default;

    /**
     * @brief Initialize the PWM.
     *
     * @return @ref io::IoError status.
     */
    [[nodiscard]] virtual io::IoError init() = 0;

    /** @brief State. */
    enum class State
    {
        Off,
        On
    };
    /**
     * @brief Return the current state
     *
     * @return The state
     */
    [[nodiscard]] virtual State state() const = 0;
    /**
     * @brief Set the PWM state
     * On : Starts the PWM port for an indefinite amount of time.
     * Off : Stops the PWM port.
     *
     * @param state The state
     * @return @ref io::IoError status.
     */
    [[nodiscard]] virtual io::IoError state(const State& state) = 0;

    /** @brief Duty-cycle configuration for @ref io::pwm::IPWM. */
    class DutyCycleCtrl
    {
    public:
        float percent            = 0;                                          /**< The duty cycle of the pulse as a percent of the cycle. [0;100] */
        util::chrono::Delay period{util::chrono::Delay::fromMilliseconds(10)}; /**< Duty cycle period - TODO - [min;max] values */
    };

    /**
     * @brief Return the current duty cycle used.
     *
     * @return The dutyCycleCtrl parameter
     */
    [[nodiscard]] virtual DutyCycleCtrl dutyCycleCtrl() const = 0;
    /**
     * @brief Defines the duty cycle
     *
     * @param value The dutyCycleCtrl parameter
     * @return @ref io::IoError status.
     */
    [[nodiscard]] virtual io::IoError dutyCycleCtrl(const DutyCycleCtrl& value) = 0;
};

} // namespace io::pwm
