/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file VirtualRGBWLed.cpp
 * @brief Simulated RGBW LED driver.
 */

#include "io/led/VirtualRGBWLed.hpp"

#include "tools/design/factory/Register.hpp"

#include <mutex>

namespace io::led
{

VirtualRGBWLed::VirtualRGBWLed(const tools::design::ApplicationServices& app,
                               tools::design::config::Node node) :
    ObjKit(app, std::move(node))
{
}

io::IoError VirtualRGBWLed::init()
{
    return io::IoError::None;
}

ILed::State VirtualRGBWLed::state() const
{
    const std::shared_lock lock(_mutex);
    return _state;
}

io::IoError VirtualRGBWLed::state(const State& state)
{
    const std::unique_lock lock(_mutex);
    _state = state;
    return io::IoError::None;
}

ILed::BlinkCtrl VirtualRGBWLed::blinkCtrl() const
{
    const std::shared_lock lock(_mutex);
    return _blink;
}

io::IoError VirtualRGBWLed::blinkCtrl(const BlinkCtrl& blinkCtrl)
{
    const std::unique_lock lock(_mutex);
    _blink = blinkCtrl;
    return io::IoError::None;
}

IRGBWLed::Color VirtualRGBWLed::brightness() const
{
    const std::shared_lock lock(_mutex);
    return _color;
}

io::IoError VirtualRGBWLed::brightness(const Color& color)
{
    const std::unique_lock lock(_mutex);
    for (const auto& [channel, value] : color)
    {
        _color[channel] = value;
    }
    return io::IoError::None;
}

} // namespace io::led

FOUNDATION_FACTORY_REGISTER(io::led::VirtualRGBWLed,
                            "io::led::VirtualRGBWLed",
                            io_led_VirtualRGBWLed)
