/**
 * Copyright (c) 2021–2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file TcpLoggerHub.hpp
 * @brief Separate TCP ports for live logs and logger control commands.
 */
#pragma once

#include "os/socket/Runtime.hpp"
#include "os/socket/TcpSocket.hpp"
#include "os/thread/Thread.h"
#include "util/logger/ILoggerCtrl.hpp"
#include "util/logger/Logger.hpp"

#include <spdlog/sinks/base_sink.h>
#include <spdlog/spdlog.h>

#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <vector>

namespace util
{
namespace logger
{

/**
 * @brief spdlog sink + @c ILoggerCtrl with adjacent trace and command ports.
 *
 * Protocol contract:
 * - UTF-8 text over TCP, with LF or CRLF line endings; no Telnet negotiation.
 * - Trace clients connect to @c port() and receive log lines only.
 * - Command clients connect to @c commandPort() and send one command per line.
 * - Each command response is one or more text lines followed by a line
 *   containing only @c .; connections may be reused for multiple commands.
 * - Supported commands include @c gll, @c sll, and @c help.
 *
 * By default, traces listen on port 8023 and commands on port 8024. This
 * unauthenticated, unencrypted protocol should only be exposed to trusted
 * networks. The wire format is specified in @c _docs/LoggerProtocol.abnf.
 */
class TcpLoggerHub final : public spdlog::sinks::base_sink<std::mutex>, public ILoggerCtrl
{
public:
    /** @brief DefaultPort. */
    static constexpr std::uint16_t DefaultPort = 8023;
    /** @brief DefaultCommandPort. */
    static constexpr std::uint16_t DefaultCommandPort = DefaultPort + 1;

    /** @brief TcpLoggerHub. */
    explicit TcpLoggerHub(std::uint16_t port = DefaultPort);
    ~TcpLoggerHub() override;

    TcpLoggerHub(const TcpLoggerHub&)            = delete;
    TcpLoggerHub& operator=(const TcpLoggerHub&) = delete;

    /** @brief Enables command processing (optional until set). */
    void setLogService(std::shared_ptr<LogService> logs);

    /** @brief Trace stream port. The command port is always the next port. */
    [[nodiscard]] std::uint16_t port() const { return _port; }
    /** @brief commandPort. */
    [[nodiscard]] std::uint16_t commandPort() const { return _commandPort; }
    /** @brief clientCount. */
    [[nodiscard]] std::size_t clientCount() const;

    void start() override;
    void stop() override;
    [[nodiscard]] bool isRunning() const override;

protected:
    /** @brief sink_it_. */
    void sink_it_(const spdlog::details::log_msg& msg) override;
    /** @brief flush_. */
    void flush_() override;

private:
    struct Session;

    void acceptLoop(os::socket::TcpSocket& listener, bool traceStream);
    void runTraceSession(const std::shared_ptr<Session>& session);
    void runCommandSession(const std::shared_ptr<Session>& session);
    void removeSession(const std::shared_ptr<Session>& session);
    void reapSessions();
    void broadcast(const char* data, std::size_t size);
    [[nodiscard]] bool sendToSession(Session& session, std::string_view data);

    os::socket::Runtime _socketRuntime;
    std::uint16_t _port;
    std::uint16_t _commandPort;
    std::shared_ptr<LogService> _logs;
    std::atomic<bool> _running{false};
    std::unique_ptr<os::thread::Thread> _traceAcceptThread;
    std::unique_ptr<os::thread::Thread> _commandAcceptThread;
    os::socket::TcpSocket _listener;
    os::socket::TcpSocket _commandListener;
    mutable std::mutex _sessionsMutex;
    std::vector<std::shared_ptr<Session>> _sessions;
};

namespace sinks
{

/** @return TCP logger hub sink (separate stream and command ports). */
inline spdlog::sink_ptr tcpStream(std::uint16_t port = TcpLoggerHub::DefaultPort)
{
    return std::make_shared<TcpLoggerHub>(port);
}

} // namespace sinks
} // namespace logger
} // namespace util
