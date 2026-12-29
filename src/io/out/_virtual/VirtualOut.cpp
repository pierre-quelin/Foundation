/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 */

#include "io/out/VirtualOut.hpp"

#include "tools/design/factory/Register.hpp"

namespace io::out
{

VirtualOut::VirtualOut(const tools::design::ApplicationServices& app,
                       tools::design::config::Node node) :
    ObjKit(app, std::move(node)),
    _value(config().value_or("InitialValue", 0U))
{
}

io::IoError VirtualOut::init()
{
    return io::IoError::None;
}

io::IoError VirtualOut::set(unsigned int value)
{
    _value.store(value, std::memory_order_release);
    return io::IoError::None;
}

util::error::Result<unsigned int, io::IoError> VirtualOut::get() const
{
    return {_value.load(std::memory_order_acquire), io::IoError::None};
}

} // namespace io::out

FOUNDATION_FACTORY_REGISTER(io::out::VirtualOut,
                            "io::out::VirtualOut",
                            io_out_VirtualOut)
