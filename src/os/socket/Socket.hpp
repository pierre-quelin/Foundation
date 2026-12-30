/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file Socket.hpp
 * @brief Portable socket handle and helpers.
 */
#pragma once

#include "tools/design/resilience/Resilience.hpp"
#include "util/logger/Logger.hpp"

#include <atomic>
#include <cstdint>
#include <memory>
#include <string_view>
#include <utility>

namespace os
{
namespace socket
{

/**
 * @brief RAII wrapper around a BSD socket handle.
 *
 * OS-specific details (Winsock init, send/recv, close) live in Socket.cpp.
 */
class Socket
{
public:
#if defined(_WIN32)
    using Handle = std::uintptr_t;
#else
    /** @brief Handle. */
    using Handle = int;
#endif

    Socket() = default;
    virtual ~Socket();

    /** @brief Socket. */
    Socket(Socket&& other) noexcept;
    /** @brief Overloaded operator=. */
    Socket& operator=(Socket&& other) noexcept;

    Socket(const Socket&)            = delete;
    Socket& operator=(const Socket&) = delete;

    /** @brief valid. */
    [[nodiscard]] bool valid() const;

    /** @brief sendAll. */
    [[nodiscard]] bool sendAll(std::string_view data) const;
    /** @brief sendAll. */
    [[nodiscard]] bool sendAll(const char* data, std::size_t size) const;

    /** @return Bytes received, 0 on orderly shutdown, -1 on error. */
    [[nodiscard]] int recv(void* buffer, std::size_t size) const;

    /** @brief close. */
    void close();

    /** @brief resilience. */
    [[nodiscard]] tools::design::resilience::ResilienceMonitor& resilience() noexcept
    {
        return _resilience;
    }

    /** @brief resilience. */
    [[nodiscard]] const tools::design::resilience::ResilienceMonitor& resilience() const noexcept
    {
        return _resilience;
    }

    /** @brief lastError. */
    [[nodiscard]] static int lastError();

protected:
#if defined(_WIN32)
    static constexpr Handle Invalid = static_cast<Handle>(~static_cast<Handle>(0));
#else
    /** @brief Invalid. */
    static constexpr Handle Invalid = -1;
#endif

    /** @brief Socket. */
    explicit Socket(Handle handle, std::unique_ptr<util::logger::Logger> wireLogger = nullptr);

    /** @brief rawHandle. */
    [[nodiscard]] Handle rawHandle() const noexcept
    {
        return _handle.load(std::memory_order_acquire);
    }

    /** @brief _handle. */
    std::atomic<Handle> _handle{Invalid};
    /** @brief _wireLog. */
    std::unique_ptr<util::logger::Logger> _wireLog;
    /** @brief _resilience. */
    mutable tools::design::resilience::ResilienceMonitor _resilience;
};

} // namespace socket
} // namespace os
