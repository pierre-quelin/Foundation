/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file VirtualBoard.hpp
 * @brief Configuration-driven virtual I/O board.
 */
#pragma once

#include "io/board/IBoard.h"
#include "tools/design/objkit/ObjKit.hpp"

#include <memory>
#include <string>
#include <unordered_map>

namespace io::board
{

/** @brief In-memory @ref io::board::IBoard implementation for tests and simulation. */
class VirtualBoard final : public tools::design::objkit::ObjKit, public IBoard
{
public:
    /** @brief VirtualBoard. */
    VirtualBoard(const tools::design::ApplicationServices& app,
                 const tools::design::config::Node& node);
    ~VirtualBoard() override = default;

    [[nodiscard]] io::IoError init() override;
    /** @brief state. */
    [[nodiscard]] State state() override;

protected:
    [[nodiscard]] std::shared_ptr<tools::design::factory::IObject>
    /** @brief findItem. */
    findItem(const std::string& name) const override;

private:
    State _state{State::NotReady};
    std::unordered_map<std::string, std::shared_ptr<tools::design::factory::IObject>> _items;
};

} // namespace io::board
