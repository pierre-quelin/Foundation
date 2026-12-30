/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file BoardBridge.hpp
 */

#pragma once

#include "io/board/BoardTopics.hpp"
#include "io/board/IBoard.h"
#include "tools/design/config/Node.hpp"
#include "tools/design/factory/ApplicationServices.hpp"
#include "tools/design/factory/ILaunchable.hpp"
#include "tools/design/factory/IObject.hpp"
#include "tools/design/ipc/IEventBus.hpp"
#include "tools/design/ipc/ITransport.hpp"
#include "tools/design/signal/Signal.hpp"

#include <memory>
#include <mutex>

namespace io::board
{

/** @brief Exposes a local @ref io::board::IBoard instance over the EventBus. */
class BoardBridge : public tools::design::factory::IObject,
                    public tools::design::factory::ILaunchable
{
public:
    /** @brief BoardBridge. */
    BoardBridge(const tools::design::ApplicationServices& app, const tools::design::config::Node& node);
    /** @brief BoardBridge. */
    BoardBridge(const tools::design::ApplicationServices& app,
                const tools::design::config::Node& node,
                std::shared_ptr<IBoard> instance);
    ~BoardBridge() override;
    BoardBridge(const BoardBridge&)            = delete;
    BoardBridge& operator=(const BoardBridge&) = delete;
    void launch() override { start(); }
    /** @brief start. */
    void start();
    /** @brief stop. */
    void stop();

private:
    void onCmd(const tools::design::ipc::Envelope& env);
    void publishState();
    void publishStatus(bool ready);
    tools::design::ipc::IEventBus& _bus;
    tools::design::ipc::ITransport& _transport;
    BoardTopics _topics;
    std::shared_ptr<IBoard> _ownedInstance;
    IBoard& _instance;
    mutable std::mutex _mutex;
    bool _started                              = false;
    tools::design::ipc::SubscriptionId _cmdSub = 0;
    tools::design::signal::ScopedConnection _sigConn;
};

} // namespace io::board
