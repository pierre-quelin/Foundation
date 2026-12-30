/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file BoardGhost.hpp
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
#include "util/json/Json.hpp"

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>

namespace io::board
{

/** @brief Remote proxy implementing @ref io::board::IBoard over the EventBus. */
class BoardGhost : public tools::design::factory::IObject,
                   public IBoard,
                   public tools::design::factory::ILaunchable
{
public:
    /** @brief BoardGhost. */
    BoardGhost(const tools::design::ApplicationServices& app, const tools::design::config::Node& node);
    ~BoardGhost() override;
    BoardGhost(const BoardGhost&)            = delete;
    BoardGhost& operator=(const BoardGhost&) = delete;
    void launch() override { start(); }
    /** @brief start. */
    void start();
    /** @brief stop. */
    void stop();
    [[nodiscard]] io::IoError init() override;
    /** @brief state. */
    State state() override;

protected:
    /** @brief findItem. */
    [[nodiscard]] std::shared_ptr<tools::design::factory::IObject> findItem(const std::string& name) const override;

private:
    struct PendingCmd
    {
        std::mutex m;
        std::condition_variable cv;
        bool done = false;
        bool ok   = false;
    };
    [[nodiscard]] bool busOnline() const;
    [[nodiscard]] io::IoError sendCmd(const util::json::Json& body);
    void onValue(const tools::design::ipc::Envelope& env);
    void onRep(const tools::design::ipc::Envelope& env);
    void onStatus(const tools::design::ipc::Envelope& env);
    tools::design::ipc::IEventBus& _bus;
    tools::design::ipc::ITransport& _transport;
    BoardTopics _topics;
    std::unordered_map<std::string, std::shared_ptr<tools::design::factory::IObject>> _items;
    mutable std::mutex _mutex;
    bool _started       = false;
    bool _ready         = false;
    int _enumState      = 0;
    tools::design::ipc::SubscriptionId _valueSub  = 0;
    tools::design::ipc::SubscriptionId _repSub    = 0;
    tools::design::ipc::SubscriptionId _statusSub = 0;
    std::atomic<std::uint64_t> _corr{1};
    std::unordered_map<std::string, std::shared_ptr<PendingCmd>> _pending;
};

} // namespace io::board
