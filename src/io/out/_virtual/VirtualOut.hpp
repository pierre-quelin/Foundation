/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file VirtualOut.hpp
 * @brief Simulated digital output driver.
 */
#pragma once

#include "io/out/IOut.h"
#include "tools/design/objkit/ObjKit.hpp"

#include <atomic>

namespace io::out
{

/** @brief In-memory @ref io::out::IOut implementation for tests and simulation. */
class VirtualOut final : public tools::design::objkit::ObjKit, public IOut
{
public:
    /** @brief VirtualOut. */
    VirtualOut(const tools::design::ApplicationServices& app,
               const tools::design::config::Node& node);
    ~VirtualOut() override = default;

    [[nodiscard]] io::IoError init() override;
    [[nodiscard]] io::IoError set(unsigned int value) override;
    [[nodiscard]] util::error::Result<unsigned int, io::IoError> get() const override;

private:
    std::atomic<unsigned int> _value{0U};
};

} // namespace io::out
