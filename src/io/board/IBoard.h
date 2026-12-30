/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file IBoard.h
 * @brief Generic I/O board Interface
 */
#pragma once

#include "io/IoError.hpp"
#include "tools/design/factory/IObject.hpp"
#include "tools/design/signal/Signal.hpp"

#include <memory>
#include <string>

namespace io::board
{

/** @brief Abstract interface representing a hardware board and its named peripherals. */
class IBoard
{
public:
    virtual ~IBoard() = default;

    /**
     * @brief Initializes the board
     *
     * @return @ref io::IoError status.
     */
    [[nodiscard]] virtual io::IoError init() = 0;

    /**
     * @brief Returns a board item cast to @p T, or nullptr if absent or incompatible.
     */
    template <typename T>
    [[nodiscard]] std::shared_ptr<T> item(const std::string& name) const
    {
        return std::dynamic_pointer_cast<T>(findItem(name));
    }

    /**
     * @brief The IBoard state
     */
    enum class State
    {
        Ready,   /**< Ready */
        NotReady /**< NotReady */
    };
    /** @brief state. */
    virtual State state() = 0;

    /**
     * @brief IBoard Observers
     * @note For RAII pattern see boost::signals2::scoped_connection
     */
    tools::design::signal::Signal<void(State)> stateChanged;

protected:
    [[nodiscard]] virtual std::shared_ptr<tools::design::factory::IObject>
    /** @brief findItem. */
    findItem(const std::string& name) const = 0;
};

} // namespace io::board
