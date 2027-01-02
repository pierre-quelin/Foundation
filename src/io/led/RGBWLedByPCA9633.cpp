/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 */

#include "io/led/RGBWLedByPCA9633.h"

#include "driver/chip/PCA9633Json.hpp"
#include "io/led/RGBWLedJson.hpp"
#include "tools/design/factory/ApplicationServices.hpp"
#include "tools/design/factory/Obtain.hpp"
#include "tools/design/factory/Register.hpp"

#include <map>
#include <mutex>
#include <utility>
#include <vector>

using namespace driver::chip;
using namespace io;
using namespace io::led;
using namespace std;
using namespace tools::design;
using namespace tools::design::config;
using namespace tools::design::factory;

namespace
{

map<IRGBWLed::ColorId, PCA9633::Led> readRgbwMapping(const Node& node)
{
    map<IRGBWLed::ColorId, PCA9633::Led> mapping;
    const Node mappingNode = node.at("Mapping");
    for (std::size_t i = 0; i < mappingNode.size(); ++i)
    {
        const Node color                                     = mappingNode[i];
        mapping[color.at("ColorId").as<IRGBWLed::ColorId>()] = color.at("Led").as<PCA9633::Led>();
    }
    return mapping;
}

} // namespace

RGBWLedByPCA9633::RGBWLedByPCA9633(const std::shared_ptr<PCA9633>& device,
                                   const std::map<IRGBWLed::ColorId, PCA9633::Led>& mapping) :
    IRGBWLed(),
    _device(device),
    _mapping(mapping),
    _state(ILed::State::Off)
{
    // Default color.
    // Used for blinking and Off -> On transition
    for (const auto& [id, led] : _mapping)
    {
        _color[id] = 100;
    }
}

RGBWLedByPCA9633::RGBWLedByPCA9633(const ApplicationServices& app, const Node& node) :
    RGBWLedByPCA9633(obtain<PCA9633>(app, node, "PCA9633"), readRgbwMapping(node))
{
}

RGBWLedByPCA9633::~RGBWLedByPCA9633()
{
    (void)state(State::Off);
}

io::IoError RGBWLedByPCA9633::init()
{
    // Restore previous state
    if (const auto err = state(_state); err != io::IoError::None)
    {
        return err;
    }
    if (const auto err = brightness(_color); err != io::IoError::None)
    {
        return err;
    }
    if (const auto err = blinkCtrl(_blinkCtrl); err != io::IoError::None)
    {
        return err;
    }

    return io::IoError::None;
}

ILed::State RGBWLedByPCA9633::state() const
{
    const std::shared_lock<std::shared_mutex> lock(_mutex);
    return _state;
}

io::IoError RGBWLedByPCA9633::state(const State& state)
{
    const std::unique_lock<std::shared_mutex> lock(_mutex);
    // Change
    _state = state;

    // Apply
    std::vector<std::pair<PCA9633::Led, PCA9633::LedDriver>> drivers;
    switch (state)
    {
        case ILed::State::Off:
            for (const auto& [id, led] : _mapping)
            {
                drivers.emplace_back(std::make_pair(_mapping[id], PCA9633::LedDriver::LDRx_OFF));
            }
            break;

        case ILed::State::On:
            // Stored by the PCA9633 (brightness(_color))
            for (const auto& [id, led] : _mapping)
            {
                // Not necessary cf. Constructor
                // if (_color.find(id) != _mapping.end())
                {
                    if (_color[id] <= 0.0f)
                    {
                        drivers.emplace_back(std::make_pair(_mapping[id], PCA9633::LedDriver::LDRx_OFF));
                    }
                    else if (_color[id] >= 100.0f)
                    {
                        drivers.emplace_back(std::make_pair(_mapping[id], PCA9633::LedDriver::LDRx_ON));
                    }
                    else
                    {
                        drivers.emplace_back(std::make_pair(_mapping[id], PCA9633::LedDriver::LDRx_BRI));
                    }
                }
            }
            break;

        case ILed::State::Blinking:
            // Stored by the PCA9633 (brightness(_color))
            for (const auto& [id, led] : _mapping)
            {
                if (_color[id] <= 0.0f)
                {
                    drivers.emplace_back(std::make_pair(_mapping[id], PCA9633::LedDriver::LDRx_OFF));
                }
                else
                {
                    drivers.emplace_back(std::make_pair(_mapping[id], PCA9633::LedDriver::LDRx_BRI_BLK));
                }
            }
            break;
    }
    if (protocol::i2c::I2cError::None != _device->setLedDrvOut(drivers))
    {
        return io::IoError::IoFailure;
    }

    return io::IoError::None;
}

ILed::BlinkCtrl RGBWLedByPCA9633::blinkCtrl() const
{
    const std::shared_lock<std::shared_mutex> lock(_mutex);
    return _blinkCtrl;
}

/**
 * @brief Set the blink control timing.
 * Attention, common for the 4 leds
 *
 * @param blinkCtrl The blink control timing.
 *      Min period value : 1s/24
 *      Max period value : 256s/24
 * @return 0 if successful, -1 otherwise.
 */
io::IoError RGBWLedByPCA9633::blinkCtrl(const BlinkCtrl& blinkCtrl)
{
    // Check min/max values
    const auto min = util::chrono::Delay::fromMilliseconds(1000 / 24);
    const auto max = util::chrono::Delay::fromMilliseconds(256000 / 24);
    if ((blinkCtrl.period < min) ||
        (blinkCtrl.period > max))
    {
        return io::IoError::IoFailure;
    }

    const std::unique_lock<std::shared_mutex> lock(_mutex);

    // Change
    _blinkCtrl = blinkCtrl;

    // Apply
    return (_device->setBlinkingGrpCtrl(static_cast<uint8_t>(blinkCtrl.percent * 255 / 100),
                                       static_cast<uint8_t>((blinkCtrl.period.toMillisecondsCount() * 25) / 1000 - 1)) == protocol::i2c::I2cError::None) ? io::IoError::None : io::IoError::IoFailure;
}

IRGBWLed::Color RGBWLedByPCA9633::brightness() const
{
    const std::shared_lock<std::shared_mutex> lock(_mutex);

    return _color;
}

io::IoError RGBWLedByPCA9633::brightness(const Color& color)
{
    {
        const std::unique_lock<std::shared_mutex> lock(_mutex);
        // Change
        for (const auto& [id, intensity] : color)
        {
            // If the ColorId is available
            if (_mapping.find(id) != _mapping.end())
            {
                _color[id] = intensity; // Merges with the previous value
            }
        }

        // Apply
        for (const auto& [id, intensity] : _color)
        {
            if (protocol::i2c::I2cError::None != _device->setBrightness(_mapping[id], static_cast<uint8_t>(intensity * 255 / 100)))
            {
                return io::IoError::IoFailure;
            }
        }
    }
    // Apply immediately.
    // Needed if _state==ILed::State::On and a driver used is LDRx_ON.
    if (io::IoError::None != state(_state))
    {
        return io::IoError::IoFailure;
    }

    return io::IoError::None;
}

FOUNDATION_FACTORY_REGISTER(io::led::RGBWLedByPCA9633,
                            "io::led::RGBWLedByPCA9633",
                            io_led_RGBWLedByPCA9633)
