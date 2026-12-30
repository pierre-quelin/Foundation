/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 */

#include "io/adc/ADCByMCP2221.h"

#include "driver/chip/MCP2221Json.hpp"
#include "tools/design/factory/ApplicationServices.hpp"
#include "tools/design/factory/Obtain.hpp"
#include "tools/design/factory/Register.hpp"

#include <limits>

using namespace driver::chip;
using namespace io::adc;
using namespace std;
using namespace tools::design;
using namespace tools::design::config;
using namespace tools::design::factory;

ADCByMCP2221::ADCByMCP2221(const std::shared_ptr<MCP2221>& device,
                           const MCP2221::GPPin pin) :
    IADC(),
    _device(device),
    _gpPin(pin)
{
    _cnx = _device->update.connect([&](auto adcDatas)
                                   { (void)refreshValues(adcDatas); });
}

ADCByMCP2221::ADCByMCP2221(const ApplicationServices& app, const Node& node) :
    ADCByMCP2221(obtain<MCP2221>(app, node, "MCP2221"), node.at("GPPin").as<MCP2221::GPPin>())
{
}

io::IoError ADCByMCP2221::init()
{
    if ((protocol::i2c::I2cError::None != _device->setGPPinMode(_gpPin, MCP2221::GPMode::ADC)) ||
        (protocol::i2c::I2cError::None != _device->setADCVRef(MCP2221::GPVRef::VREF_VDD)))
    {
        return io::IoError::IoFailure;
    }
    return io::IoError::None;
}

util::error::Result<double, io::IoError> ADCByMCP2221::get() const
{
    const auto adcRd = _device->getADCData(_gpPin);
    if (!adcRd)
    {
        return {0.0, io::IoError::IoFailure};
    }
    return {static_cast<double>(adcRd.value), io::IoError::None};
}

io::IoError ADCByMCP2221::refreshValues(const std::array<unsigned int, 3>& adcDatas)
{
    unsigned int value = adcDatas[static_cast<int>(_gpPin) - 1];

    // Has changed since last refreshValue
    if (value != _value)
    {
        _value = value;
        // Informs observers
        valueChanged(static_cast<double>(_value));
    }

    return io::IoError::None;
}

FOUNDATION_FACTORY_REGISTER(io::adc::ADCByMCP2221,
                            "io::adc::ADCByMCP2221",
                            io_adc_ADCByMCP2221)
