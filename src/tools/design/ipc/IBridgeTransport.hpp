/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file IBridgeTransport.hpp
 * @brief Transport-agnostic interface for unified bridge links (LAN OS-TLS, USB AOA, loopback).
 */
#pragma once

#include "tools/design/ipc/BridgeProtocol.hpp"
#include "tools/design/ipc/LinkState.hpp"

#include <functional>

namespace tools::design::ipc
{

/** @brief BridgeMessageHandler. */
using BridgeMessageHandler   = std::function<void(const BridgeMessage&)>;
/** @brief BridgeLinkStateHandler. */
using BridgeLinkStateHandler = std::function<void(LinkState)>;

/**
 * @brief Bidirectional framed message transport for Foundation and RTM bridges.
 */
class IBridgeTransport
{
public:
    virtual ~IBridgeTransport() = default;

    /** @brief Open / start the underlying link. @return true on success. */
    virtual bool open() = 0;

    /** @brief Close the underlying link. */
    virtual void close() = 0;

    /** @brief Current link state. */
    [[nodiscard]] virtual LinkState state() const = 0;

    /** @brief Send one framed @ref tools::design::ipc::BridgeMessage. @return true if queued/sent. */
    virtual bool send(const BridgeMessage& message) = 0;

    /** @brief Register callback invoked when a decoded @ref tools::design::ipc::BridgeMessage arrives. */
    virtual void setMessageHandler(BridgeMessageHandler handler) = 0;

    /** @brief Register callback invoked when link state transitions. */
    virtual void setLinkStateHandler(BridgeLinkStateHandler handler) = 0;
};

} // namespace tools::design::ipc
