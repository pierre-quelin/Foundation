/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 */

#include "io/board/VirtualBoard.hpp"

#include "tools/design/factory/Obtain.hpp"
#include "tools/design/factory/Register.hpp"

namespace io::board
{

VirtualBoard::VirtualBoard(const tools::design::ApplicationServices& app,
                           tools::design::config::Node node) :
    ObjKit(app, std::move(node))
{
    auto& svc      = services();
    const auto cfg = config();
    if (cfg.contains("Objects"))
    {
        for (const auto& [name, child] : cfg["Objects"].items())
        {
            (void)child;
            _items.emplace(
                name,
                tools::design::factory::createShared<tools::design::factory::IObject>(
                    svc, cfg, name));
        }
    }
}

io::IoError VirtualBoard::init()
{
    _state = State::Ready;
    stateChanged(State::Ready);
    return io::IoError::None;
}

IBoard::State VirtualBoard::state()
{
    return _state;
}

std::shared_ptr<tools::design::factory::IObject>
VirtualBoard::findItem(const std::string& name) const
{
    const auto it = _items.find(name);
    return it != _items.end() ? it->second : nullptr;
}

} // namespace io::board

FOUNDATION_FACTORY_REGISTER(io::board::VirtualBoard,
                            "io::board::VirtualBoard",
                            io_board_VirtualBoard)
