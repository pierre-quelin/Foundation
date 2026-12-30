/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file VirtualADC.hpp
 * @brief Simulated analog input driver.
 */
#pragma once

#include "io/adc/IADC.h"
#include "tools/design/objkit/ObjKit.hpp"

#include <atomic>

namespace io::adc
{

/** @brief In-memory @ref io::adc::IADC double supporting value injection in tests. */
class VirtualADC final : public tools::design::objkit::ObjKit, public IADC
{
public:
    /** @brief VirtualADC. */
    VirtualADC(const tools::design::ApplicationServices& app,
               const tools::design::config::Node& node);
    ~VirtualADC() override = default;

    [[nodiscard]] io::IoError init() override;
    [[nodiscard]] util::error::Result<double, io::IoError> get() const override;

    /** @brief inject. */
    void inject(double value);

private:
    std::atomic<double> _value{0.0};
};

} // namespace io::adc
