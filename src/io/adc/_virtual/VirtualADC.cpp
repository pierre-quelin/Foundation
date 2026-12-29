/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 */

#include "io/adc/VirtualADC.hpp"

#include "tools/design/factory/Register.hpp"

namespace io::adc
{

VirtualADC::VirtualADC(const tools::design::ApplicationServices& app,
                       tools::design::config::Node node) :
    ObjKit(app, std::move(node)),
    _value(config().value_or("InitialValue", 0.0))
{
}

io::IoError VirtualADC::init()
{
    return io::IoError::None;
}

util::error::Result<double, io::IoError> VirtualADC::get() const
{
    return {_value.load(std::memory_order_acquire), io::IoError::None};
}

void VirtualADC::inject(double value)
{
    const double prev = _value.exchange(value, std::memory_order_acq_rel);
    if (prev != value)
    {
        valueChanged(value);
    }
}

} // namespace io::adc

FOUNDATION_FACTORY_REGISTER(io::adc::VirtualADC,
                            "io::adc::VirtualADC",
                            io_adc_VirtualADC)
