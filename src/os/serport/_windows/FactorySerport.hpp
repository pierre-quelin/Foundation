/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file FactorySerport.hpp
 * @brief Factory-registered Windows serial port wrapper.
 */

#pragma once

#include "os/serport/Serport.h"
#include "tools/design/objkit/ObjKit.hpp"

#include <memory>

namespace tools::design
{
struct ApplicationServices;
}

namespace tools::design::config
{
class Node;
}

namespace util::logger
{
class Logger;
}

namespace os::serport
{

/** @brief Factory-registered Windows serial port combining ObjKit and @ref os::serport::Serport. */
class FactorySerport final : public tools::design::objkit::ObjKit, public Serport
{
public:
    /** @brief FactorySerport. */
    FactorySerport(const tools::design::ApplicationServices& app,
                   const tools::design::config::Node& node);

private:
    [[nodiscard]] std::unique_ptr<util::logger::Logger> acquireLogger(
        const tools::design::ApplicationServices& app);
};

} // namespace os::serport
