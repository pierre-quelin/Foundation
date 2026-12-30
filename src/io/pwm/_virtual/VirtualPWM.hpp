/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file VirtualPWM.hpp
 * @brief Simulated PWM output driver.
 */
#pragma once

#include "io/pwm/IPWM.h"
#include "tools/design/objkit/ObjKit.hpp"

#include <shared_mutex>

namespace io::pwm
{

/** @brief In-memory @ref io::pwm::IPWM implementation for tests and simulation. */
class VirtualPWM final : public tools::design::objkit::ObjKit, public IPWM
{
public:
    /** @brief VirtualPWM. */
    VirtualPWM(const tools::design::ApplicationServices& app,
               const tools::design::config::Node& node);
    ~VirtualPWM() override = default;

    [[nodiscard]] io::IoError init() override;
    [[nodiscard]] State state() const override;
    [[nodiscard]] io::IoError state(const State& state) override;
    [[nodiscard]] DutyCycleCtrl dutyCycleCtrl() const override;
    [[nodiscard]] io::IoError dutyCycleCtrl(const DutyCycleCtrl& value) override;

private:
    mutable std::shared_mutex _mutex;
    State _state{State::Off};
    DutyCycleCtrl _duty{};
};

} // namespace io::pwm
