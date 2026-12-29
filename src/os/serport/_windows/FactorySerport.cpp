/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file FactorySerport.cpp
 * @brief Factory-registered Windows serial port wrapper.
 */

#include "os/serport/FactorySerport.hpp"

#include "tools/design/config/Node.hpp"
#include "tools/design/factory/ApplicationServices.hpp"
#include "tools/design/factory/Register.hpp"
#include "tools/design/resilience/Resilience.hpp"
#include "util/logger/Logger.hpp"

#include <string>

namespace os::serport
{

using tools::design::ApplicationServices;
using tools::design::config::Node;

namespace
{

LinePairMode parseLinePairMode(const std::string& s)
{
    if (s == "Assert" || s == "assert" || s == "Enable" || s == "On")
    {
        return LinePairMode::Assert;
    }
    if (s == "FlowControl" || s == "Flow" || s == "HW" || s == "Handshake")
    {
        return LinePairMode::FlowControl;
    }
    return LinePairMode::Off;
}

} // namespace

std::unique_ptr<util::logger::Logger> FactorySerport::acquireLogger(
    const ApplicationServices& app)
{
    if (app.logs == nullptr)
    {
        return nullptr;
    }
    needLogger("Serport");
    return std::make_unique<util::logger::Logger>(logger());
}

FactorySerport::FactorySerport(const ApplicationServices& app, const Node& node) :
    tools::design::objkit::ObjKit(app, node),
    Serport(node.at("DeviceName").value<std::string>(), acquireLogger(app))
{
    resilience() = tools::design::resilience::ResilienceMonitor{
        tools::design::resilience::loadResilienceConfig(node)};
    if (isReady())
    {
        resilience().markConnected();
    }
    ModemCtrl modem{};
    if (node.contains("Modem"))
    {
        const Node m = node["Modem"];
        modem.rtsCts = parseLinePairMode(m.value_or("RtsCts", std::string{"Off"}));
        modem.dtrDsr = parseLinePairMode(m.value_or("DtrDsr", std::string{"Off"}));
    }
    (void)setModemCtrl(modem);
}

} // namespace os::serport

FOUNDATION_FACTORY_REGISTER(os::serport::FactorySerport,
                            "os::serport::FactorySerport",
                            os_serport_FactorySerport)
