/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 */

#include "io/in/VirtualIn.hpp"

#include "tools/design/factory/Register.hpp"

namespace io::in
{

VirtualIn::VirtualIn(const tools::design::ApplicationServices& app,
                     tools::design::config::Node node) :
    ObjKit(app, std::move(node)),
    _value(config().value_or("InitialValue", 0U))
{
}

io::IoError VirtualIn::init()
{
    return io::IoError::None;
}

util::error::Result<unsigned int, io::IoError> VirtualIn::get() const
{
    return {_value.load(std::memory_order_acquire), io::IoError::None};
}

void VirtualIn::inject(unsigned int value)
{
    const unsigned int prev = _value.exchange(value, std::memory_order_acq_rel);
    if (prev != value)
    {
        valueChanged(value);
    }
}

} // namespace io::in

FOUNDATION_FACTORY_REGISTER(io::in::VirtualIn,
                            "io::in::VirtualIn",
                            io_in_VirtualIn)
