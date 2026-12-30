/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file VirtualIn.hpp
 * @brief Simulated digital input driver.
 */
#pragma once

#include "io/in/IIn.h"
#include "tools/design/objkit/ObjKit.hpp"

#include <atomic>

namespace io::in
{

/** @brief In-memory @ref io::in::IIn double supporting input injection in tests. */
class VirtualIn final : public tools::design::objkit::ObjKit, public IIn
{
public:
    /** @brief VirtualIn. */
    VirtualIn(const tools::design::ApplicationServices& app,
              const tools::design::config::Node& node);
    ~VirtualIn() override = default;

    [[nodiscard]] io::IoError init() override;
    [[nodiscard]] util::error::Result<unsigned int, io::IoError> get() const override;

    /** @brief inject. */
    void inject(unsigned int value);

private:
    std::atomic<unsigned int> _value{0U};
};

} // namespace io::in
