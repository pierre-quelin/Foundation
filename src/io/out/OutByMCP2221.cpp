/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 */

#include "io/out/OutByMCP2221.h"

#include "driver/chip/MCP2221Json.hpp"
#include "tools/design/factory/ApplicationServices.hpp"
#include "tools/design/factory/Obtain.hpp"
#include "tools/design/factory/Register.hpp"

using namespace driver::chip;
using namespace io::out;
using namespace std;
using namespace tools::design;
using namespace tools::design::config;
using namespace tools::design::factory;

namespace
{

vector<MCP2221::GPPin> readGpPins(const Node& node)
{
    vector<MCP2221::GPPin> pins;
    const Node gpPins = node.at("GPPins");
    for (std::size_t i = 0; i < gpPins.size(); ++i)
    {
        pins.emplace_back(gpPins[i].at("GPPin").as<MCP2221::GPPin>());
    }
    return pins;
}

} // namespace

OutByMCP2221::OutByMCP2221(const std::shared_ptr<MCP2221>& device,
                           const std::vector<MCP2221::GPPin>& pins) :
    IOut(),
    _device(device),
    _pins(pins),
    _value(0)
{
}

OutByMCP2221::OutByMCP2221(const ApplicationServices& app, const Node& node) :
    OutByMCP2221(obtain<MCP2221>(app, node, "MCP2221"), readGpPins(node))
{
}

OutByMCP2221::~OutByMCP2221()
{
    (void)set(0);
}

io::IoError OutByMCP2221::init()
{
    // Restore the previous state before setting the pin mode to avoid unwanted switching.
    if (io::IoError::None != set(_value))
    {
        return io::IoError::IoFailure;
    }

    for (const auto& pin : _pins)
    {
        if ((protocol::i2c::I2cError::None != _device->setGPPinMode(pin, MCP2221::GPMode::GPIO)) &&
            (protocol::i2c::I2cError::None != _device->setGPIODirection(pin, MCP2221::GPIODirection::OUTPUT)))
        {
            return io::IoError::IoFailure;
        }
    }
    return io::IoError::None;
}

io::IoError OutByMCP2221::set(unsigned int value)
{
    const std::unique_lock<std::shared_mutex> lock(_mutex);
    // Change
    _value = value;

    // Apply
    unsigned int offset = 0;
    for (const auto& pin : _pins)
    {
        MCP2221::GPIOState state = (((value >> offset) & 1) == 1) ? MCP2221::GPIOState::HIGH : MCP2221::GPIOState::LOW;
        if (protocol::i2c::I2cError::None != _device->setGPIOState(pin, state))
        {
            return io::IoError::IoFailure;
        }
        offset++;
    }

    return io::IoError::None;
}

util::error::Result<unsigned int, io::IoError> OutByMCP2221::get() const
{
    const std::shared_lock<std::shared_mutex> lock(_mutex);
    return {_value, io::IoError::None};
}

FOUNDATION_FACTORY_REGISTER(io::out::OutByMCP2221,
                            "io::out::OutByMCP2221",
                            io_out_OutByMCP2221)
