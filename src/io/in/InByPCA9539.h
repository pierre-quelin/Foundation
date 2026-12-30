/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file InByPCA9539.h
 * @brief A PCA9539 I/O Input. Can aggregate several inputs.
 */
#pragma once

#include "driver/chip/PCA9539.h"
#include "io/in/IIn.h"
#include "tools/design/factory/IObject.hpp"
#include "tools/design/signal/Signal.hpp"

#include <memory>
#include <utility>
#include <vector>

namespace tools::design
{
struct ApplicationServices;
}

namespace tools::design::config
{
class Node;
}

namespace io::in
{

/** @brief @ref io::in::IIn digital input backed by @ref driver::chip::PCA9539. */
class InByPCA9539 : public tools::design::factory::IObject, public IIn
{
public:
    ~InByPCA9539() override = default;
    /** @brief InByPCA9539. */
    InByPCA9539(const tools::design::ApplicationServices& app,
                const tools::design::config::Node& node);
    InByPCA9539(const InByPCA9539&)            = delete;
    InByPCA9539& operator=(const InByPCA9539&) = delete;
    InByPCA9539(InByPCA9539&&)                 = delete;
    InByPCA9539& operator=(InByPCA9539&&)      = delete;

    [[nodiscard]] io::IoError init() override;

    [[nodiscard]] util::error::Result<unsigned int, io::IoError> get() const override;

    /** @brief refreshValues. */
    [[nodiscard]] io::IoError refreshValues(uint16_t reg);

private:
    InByPCA9539(const std::shared_ptr<driver::chip::PCA9539>& device,
                const std::vector<std::pair<driver::chip::PCA9539::Pin, driver::chip::PCA9539::Polarity>>& pins);

    /**
     * @brief Computes the input value from the register value.
     *
     * @param reg The register value
     * @return The input value
     */
    [[nodiscard]] unsigned int computeIn(uint16_t reg) const;

    std::shared_ptr<driver::chip::PCA9539> _device;
    std::vector<std::pair<driver::chip::PCA9539::Pin, driver::chip::PCA9539::Polarity>> _pins;

    unsigned int _value;
    // boost::signals2::scoped_connection _cnx; // RAII
    tools::design::signal::ScopedConnection _cnx;
};

} // namespace io::in
