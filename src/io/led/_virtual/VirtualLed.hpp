/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file VirtualLed.hpp
 * @brief Simulated monochrome and RGBW LED drivers.
 */
#pragma once

#include "io/led/ILed.h"
#include "io/led/IRGBWLed.h"
#include "tools/design/objkit/ObjKit.hpp"

#include <shared_mutex>

namespace io::led
{

class VirtualLed final : public tools::design::objkit::ObjKit, public ILed
{
public:
    VirtualLed(tools::design::ApplicationServices& app,
               tools::design::config::Node node);
    ~VirtualLed() override = default;

    [[nodiscard]] io::IoError init() override;
    [[nodiscard]] State state() const override;
    [[nodiscard]] io::IoError state(const State& state) override;
    [[nodiscard]] BlinkCtrl blinkCtrl() const override;
    [[nodiscard]] io::IoError blinkCtrl(const BlinkCtrl& blinkCtrl) override;

private:
    mutable std::shared_mutex _mutex;
    State _state{State::Off};
    BlinkCtrl _blink{};
};

class VirtualRGBWLed final : public tools::design::objkit::ObjKit, public IRGBWLed
{
public:
    VirtualRGBWLed(tools::design::ApplicationServices& app,
                   tools::design::config::Node node);
    ~VirtualRGBWLed() override = default;

    [[nodiscard]] io::IoError init() override;
    [[nodiscard]] State state() const override;
    [[nodiscard]] io::IoError state(const State& state) override;
    [[nodiscard]] BlinkCtrl blinkCtrl() const override;
    [[nodiscard]] io::IoError blinkCtrl(const BlinkCtrl& blinkCtrl) override;
    [[nodiscard]] Color brightness() const override;
    [[nodiscard]] io::IoError brightness(const Color& color) override;

private:
    mutable std::shared_mutex _mutex;
    State _state{State::Off};
    BlinkCtrl _blink{};
    Color _color{};
};

} // namespace io::led
