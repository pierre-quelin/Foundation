/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 */

#include "tools/design/ipc/BridgeSession.hpp"
#include "tools/design/time/ITimeManager.hpp"

#include <utility>

namespace tools::design::ipc
{

BridgeSession::BridgeSession(IBridgeTransport& transport) : _transport(transport)
{
    _transport.setMessageHandler([this](const BridgeMessage& msg) { onIncoming(msg); });
}

BridgeSession::~BridgeSession()
{
    _transport.setMessageHandler({});
}

void BridgeSession::setEventHandler(BridgeMessageHandler handler)
{
    std::lock_guard<std::mutex> lock(_handlersMutex);
    _eventHandler = std::move(handler);
}

void BridgeSession::setRequestHandler(BridgeMessageHandler handler)
{
    std::lock_guard<std::mutex> lock(_handlersMutex);
    _requestHandler = std::move(handler);
}

std::optional<BridgeMessage> BridgeSession::request(const BridgeDomain domain,
                                                    const std::string_view op,
                                                    util::json::Json payload,
                                                    const util::chrono::Delay timeout)
{
    const auto idStr = std::to_string(_nextId.fetch_add(1U, std::memory_order_relaxed));
    auto pending     = std::make_shared<PendingCall>();
    {
        std::lock_guard<std::mutex> lock(_pendingMutex);
        _pending[idStr] = pending;
    }

    BridgeMessage req;
    req.domain  = domain;
    req.type    = BridgeMessageType::Req;
    req.id      = idStr;
    req.op      = std::string(op);
    req.payload = std::move(payload);

    if (!_transport.send(req))
    {
        std::lock_guard<std::mutex> lock(_pendingMutex);
        _pending.erase(idStr);
        return std::nullopt;
    }

    std::unique_lock<std::mutex> callLock(pending->mutex);
    const bool ok = tools::design::time::waitFor(
        pending->cv, callLock, timeout, [&]() { return pending->done; });
    if (!ok)
    {
        std::lock_guard<std::mutex> lock(_pendingMutex);
        _pending.erase(idStr);
        return std::nullopt;
    }

    return pending->response;
}

bool BridgeSession::emitEvent(const BridgeDomain domain,
                              const std::string_view op,
                              util::json::Json payload)
{
    BridgeMessage evt;
    evt.domain  = domain;
    evt.type    = BridgeMessageType::Evt;
    evt.op      = std::string(op);
    evt.payload = std::move(payload);
    return _transport.send(evt);
}

bool BridgeSession::reply(const BridgeMessage& req,
                          const BridgeStatus status,
                          util::json::Json payload,
                          const std::string_view errorCode,
                          const std::string_view errorMsg)
{
    BridgeMessage rsp;
    rsp.domain       = req.domain;
    rsp.type         = BridgeMessageType::Rsp;
    rsp.id           = req.id;
    rsp.op           = req.op;
    rsp.status       = status;
    rsp.errorCode    = std::string(errorCode);
    rsp.errorMessage = std::string(errorMsg);
    rsp.payload      = std::move(payload);
    return _transport.send(rsp);
}

void BridgeSession::onIncoming(const BridgeMessage& msg)
{
    if (msg.type == BridgeMessageType::Rsp && !msg.id.empty())
    {
        std::shared_ptr<PendingCall> pending;
        {
            std::lock_guard<std::mutex> lock(_pendingMutex);
            const auto it = _pending.find(msg.id);
            if (it != _pending.end())
            {
                pending = it->second;
                _pending.erase(it);
            }
        }
        if (pending)
        {
            {
                std::lock_guard<std::mutex> callLock(pending->mutex);
                pending->response = msg;
                pending->done     = true;
            }
            pending->cv.notify_all();
            return;
        }
    }

    BridgeMessageHandler handler;
    {
        std::lock_guard<std::mutex> lock(_handlersMutex);
        if (msg.type == BridgeMessageType::Req)
        {
            handler = _requestHandler;
        }
        else if (msg.type == BridgeMessageType::Evt)
        {
            handler = _eventHandler;
        }
    }
    if (handler)
    {
        handler(msg);
    }
}

void LoopbackBridgeTransport::linkPair(LoopbackBridgeTransport& a, LoopbackBridgeTransport& b)
{
    std::scoped_lock lock(a._mutex, b._mutex);
    a._peer = &b;
    b._peer = &a;
}

bool LoopbackBridgeTransport::open()
{
    BridgeLinkStateHandler handler;
    {
        std::lock_guard<std::mutex> lock(_mutex);
        _state  = LinkState::Online;
        handler = _linkHandler;
    }
    if (handler)
    {
        handler(LinkState::Online);
    }
    return true;
}

void LoopbackBridgeTransport::close()
{
    BridgeLinkStateHandler handler;
    {
        std::lock_guard<std::mutex> lock(_mutex);
        _state  = LinkState::Offline;
        handler = _linkHandler;
    }
    if (handler)
    {
        handler(LinkState::Offline);
    }
}

LinkState LoopbackBridgeTransport::state() const
{
    std::lock_guard<std::mutex> lock(_mutex);
    return _state;
}

bool LoopbackBridgeTransport::send(const BridgeMessage& message)
{
    LoopbackBridgeTransport* peer = nullptr;
    {
        std::lock_guard<std::mutex> lock(_mutex);
        if (_state != LinkState::Online || _peer == nullptr)
        {
            return false;
        }
        peer = _peer;
    }
    // Roundtrip through NDJSON wire format to catch serialization regressions in tests.
    const std::string line = encodeNdjsonLine(message);
    BridgeMessage decoded;
    if (!tryDecodeNdjsonLine(line, decoded))
    {
        return false;
    }
    peer->deliver(decoded);
    return true;
}

void LoopbackBridgeTransport::setMessageHandler(BridgeMessageHandler handler)
{
    std::lock_guard<std::mutex> lock(_mutex);
    _messageHandler = std::move(handler);
}

void LoopbackBridgeTransport::setLinkStateHandler(BridgeLinkStateHandler handler)
{
    std::lock_guard<std::mutex> lock(_mutex);
    _linkHandler = std::move(handler);
}

void LoopbackBridgeTransport::deliver(const BridgeMessage& message)
{
    BridgeMessageHandler handler;
    {
        std::lock_guard<std::mutex> lock(_mutex);
        if (_state != LinkState::Online)
        {
            return;
        }
        handler = _messageHandler;
    }
    if (handler)
    {
        handler(message);
    }
}

} // namespace tools::design::ipc
