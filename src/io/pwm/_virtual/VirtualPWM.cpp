/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 */

#include "io/pwm/VirtualPWM.hpp"

#include "tools/design/factory/Register.hpp"

#include <mutex>

namespace io::pwm
{

VirtualPWM::VirtualPWM(const tools::design::ApplicationServices& app,
                       tools::design::config::Node node) :
    ObjKit(app, std::move(node))
{
}

io::IoError VirtualPWM::init()
{
    return io::IoError::None;
}

IPWM::State VirtualPWM::state() const
{
    const std::shared_lock lock(_mutex);
    return _state;
}

io::IoError VirtualPWM::state(const State& state)
{
    const std::unique_lock lock(_mutex);
    _state = state;
    return io::IoError::None;
}

IPWM::DutyCycleCtrl VirtualPWM::dutyCycleCtrl() const
{
    const std::shared_lock lock(_mutex);
    return _duty;
}

io::IoError VirtualPWM::dutyCycleCtrl(const DutyCycleCtrl& value)
{
    const std::unique_lock lock(_mutex);
    _duty = value;
    return io::IoError::None;
}

} // namespace io::pwm

FOUNDATION_FACTORY_REGISTER(io::pwm::VirtualPWM,
                            "io::pwm::VirtualPWM",
                            io_pwm_VirtualPWM)
