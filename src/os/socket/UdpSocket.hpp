/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file UdpSocket.hpp
 * @brief UDP socket wrapper.
 */
#pragma once

#include "os/socket/Socket.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

namespace os
{
namespace socket
{

/** @brief UDP datagram socket (bind / sendTo / recvFrom). */
class UdpSocket : public Socket
{
public:
    /** @return UDP socket bound to @p port on all interfaces, or invalid on failure. */
    [[nodiscard]] static UdpSocket bind(std::uint16_t port,
                                        std::unique_ptr<util::logger::Logger> wireLogger = nullptr);

    /** @return Unbound UDP socket (send-only until bound), or invalid on failure. */
    [[nodiscard]] static UdpSocket open(std::unique_ptr<util::logger::Logger> wireLogger = nullptr);

    /**
     * @brief Send a datagram to an IPv4 host.
     * @param data Payload bytes to send.
     * @param host Destination IPv4 address.
     * @param port Destination UDP port.
     * @return Bytes sent, or -1 on error.
     */
    [[nodiscard]] int sendTo(std::string_view data, const char* host, std::uint16_t port) const;

    /** @brief sendTo. */
    [[nodiscard]] int sendTo(const char* data, std::size_t size, const char* host, std::uint16_t port) const;

    /**
     * @brief Receive a datagram.
     * @param buffer Destination buffer.
     * @param size Buffer capacity in bytes.
     * @param hostOut Optional buffer for sender IPv4 string (may be null).
     * @param hostOutSize Capacity of @p hostOut in bytes.
     * @param portOut Optional sender port in host byte order (may be null).
     * @return Bytes received, or -1 on error.
     */
    [[nodiscard]] int recvFrom(void* buffer, std::size_t size, char* hostOut = nullptr, std::size_t hostOutSize = 0, std::uint16_t* portOut = nullptr) const;

private:
    using Socket::Socket;
};

} // namespace socket
} // namespace os
