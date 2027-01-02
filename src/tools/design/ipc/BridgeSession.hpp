/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file BridgeSession.hpp
 * @brief Request/response correlation and in-memory loopback transport for @ref tools::design::ipc::IBridgeTransport.
 */
#pragma once

#include "tools/design/ipc/IBridgeTransport.hpp"
#include "util/chrono/Delay.hpp"

#include <atomic>
#include <condition_variable>
#include <map>
#include <memory>
#include <mutex>
#include <optional>

namespace tools::design::ipc
{

/**
 * @brief Synchronous request/response correlator + event dispatcher over @ref tools::design::ipc::IBridgeTransport.
 */
class BridgeSession
{
public:
    /** @brief BridgeSession. */
    explicit BridgeSession(IBridgeTransport& transport);
    ~BridgeSession();

    /** @brief setEventHandler. */
    void setEventHandler(BridgeMessageHandler handler);
    /** @brief setRequestHandler. */
    void setRequestHandler(BridgeMessageHandler handler);

    /**
     * @brief Send a @c Req message and block until matching @c Rsp arrives or @p timeout expires.
     */
    [[nodiscard]] std::optional<BridgeMessage> request(
        BridgeDomain domain,
        std::string_view op,
        util::json::Json payload    = util::json::Json::object(),
        util::chrono::Delay timeout = util::chrono::Delay::fromMilliseconds(3000));

    /** @brief Send an asynchronous @c Evt message. */
    bool emitEvent(BridgeDomain domain,
                   std::string_view op,
                   util::json::Json payload = util::json::Json::object());

    /** @brief Send a @c Rsp message matching @p req. */
    bool reply(const BridgeMessage& req,
               BridgeStatus status,
               util::json::Json payload  = util::json::Json::object(),
               std::string_view errorCode = {},
               std::string_view errorMsg  = {});

private:
    void onIncoming(const BridgeMessage& msg);

    struct PendingCall
    {
        std::mutex mutex;
        std::condition_variable cv;
        bool done{false};
        BridgeMessage response;
    };

    IBridgeTransport& _transport;
    std::atomic<std::uint64_t> _nextId{1U};
    std::mutex _pendingMutex;
    std::map<std::string, std::shared_ptr<PendingCall>> _pending;
    std::mutex _handlersMutex;
    BridgeMessageHandler _eventHandler;
    BridgeMessageHandler _requestHandler;
};

/**
 * @brief Paired in-memory @ref tools::design::ipc::IBridgeTransport for hardware-free unit tests.
 */
class LoopbackBridgeTransport final : public IBridgeTransport
{
public:
    /** @brief linkPair. */
    static void linkPair(LoopbackBridgeTransport& a, LoopbackBridgeTransport& b);

    bool open() override;
    void close() override;
    [[nodiscard]] LinkState state() const override;
    bool send(const BridgeMessage& message) override;
    void setMessageHandler(BridgeMessageHandler handler) override;
    void setLinkStateHandler(BridgeLinkStateHandler handler) override;

private:
    void deliver(const BridgeMessage& message);

    mutable std::mutex _mutex;
    LinkState _state{LinkState::Offline};
    LoopbackBridgeTransport* _peer{nullptr};
    BridgeMessageHandler _messageHandler;
    BridgeLinkStateHandler _linkHandler;
};

} // namespace tools::design::ipc
