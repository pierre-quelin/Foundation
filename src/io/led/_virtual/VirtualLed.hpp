/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file VirtualLed.hpp
 * @brief Simulated monochrome LED driver.
 */
#pragma once

#include "io/led/ILed.h"
#include "tools/design/objkit/ObjKit.hpp"

#include <shared_mutex>

namespace io::led
{

/** @brief In-memory @ref io::led::ILed implementation for tests and simulation. */
class VirtualLed final : public tools::design::objkit::ObjKit, public ILed
{
public:
    /** @brief VirtualLed. */
    VirtualLed(const tools::design::ApplicationServices& app,
               const tools::design::config::Node& node);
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

} // namespace io::led
