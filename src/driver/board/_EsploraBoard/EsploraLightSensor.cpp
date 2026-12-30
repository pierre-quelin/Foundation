/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 */

#include "EsploraLightSensor.h"

#include "tools/design/factory/Register.hpp"

using namespace driver::board;

EsploraLightSensor::EsploraLightSensor([[maybe_unused]] const tools::design::ApplicationServices& app,
                                       [[maybe_unused]] const tools::design::config::Node& node)
{
}

io::IoError EsploraLightSensor::init()
{
    _inited = true;
    return io::IoError::None;
}

util::error::Result<double, io::IoError> EsploraLightSensor::get() const
{
    if (!_inited)
    {
        return {0.0, io::IoError::NotInitialized};
    }
    return {_value, io::IoError::None};
}

void EsploraLightSensor::push(double value)
{
    if (_value == value)
    {
        return;
    }
    _value = value;
    valueChanged(_value);
}

FOUNDATION_FACTORY_REGISTER(driver::board::EsploraLightSensor,
                            "driver::board::EsploraLightSensor",
                            driver_board_EsploraLightSensor)
