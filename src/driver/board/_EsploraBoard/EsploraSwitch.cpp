/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 */

#include "EsploraSwitch.h"

#include "tools/design/factory/Register.hpp"

using namespace driver::board;

EsploraSwitch::EsploraSwitch([[maybe_unused]] const tools::design::ApplicationServices& app,
                             [[maybe_unused]] const tools::design::config::Node& node)
{
}

io::IoError EsploraSwitch::init()
{
    _inited = true;
    return io::IoError::None;
}

util::error::Result<unsigned int, io::IoError> EsploraSwitch::get() const
{
    if (!_inited)
    {
        return {0U, io::IoError::NotInitialized};
    }
    return {_value, io::IoError::None};
}

void EsploraSwitch::push(unsigned int value)
{
    if (_value == value)
    {
        return;
    }
    _value = value;
    valueChanged(_value);
}

FOUNDATION_FACTORY_REGISTER(driver::board::EsploraSwitch,
                            "driver::board::EsploraSwitch",
                            driver_board_EsploraSwitch)
