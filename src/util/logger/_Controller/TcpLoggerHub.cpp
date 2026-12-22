/**
 * Copyright (c) 2021–2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file TcpLoggerHub.cpp
 */

#include "util/logger/TcpLoggerHub.hpp"

#include "util/logger/LoggerCommands.hpp"
#include "util/logger/StreamText.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace util
{
namespace logger
{

namespace
{

using TcpSocket = tools::os::socket::TcpSocket;

std::uint16_t commandPortFor(std::uint16_t tracePort)
{
    if (tracePort == 0 || tracePort == std::numeric_limits<std::uint16_t>::max())
    {
        throw std::invalid_argument("TcpLoggerHub trace port must be between 1 and 65534");
    }
    return static_cast<std::uint16_t>(tracePort + 1);
}

std::string uppercase(std::string value)
{
    for (char& ch : value)
    {
        ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    }
    return value;
}

} // namespace

struct TcpLoggerHub::Session
{
    TcpSocket socket;
    std::mutex writeMutex;
    std::unique_ptr<tools::os::thread::Thread> thread;
    bool traceStream{false};
    bool connected{true};
};

TcpLoggerHub::TcpLoggerHub(std::uint16_t port) :
    _port(port),
    _commandPort(commandPortFor(port))
{
    start();
}

TcpLoggerHub::~TcpLoggerHub()
{
    stop();
}

void TcpLoggerHub::setLogService(std::shared_ptr<LogService> logs)
{
    std::lock_guard<std::mutex> lock(_sessionsMutex);
    _logs = std::move(logs);
}

std::size_t TcpLoggerHub::clientCount() const
{
    std::lock_guard<std::mutex> lock(_sessionsMutex);
    return static_cast<std::size_t>(std::count_if(
        _sessions.begin(), _sessions.end(), [](const auto& session)
        { return session->connected; }));
}

void TcpLoggerHub::start()
{
    if (_running.load())
    {
        return;
    }

    if (!_socketRuntime.isInitialized())
    {
        std::cerr << "TcpLoggerHub: socket runtime init failed (error "
                  << tools::os::socket::Socket::lastError() << ")\n";
        return;
    }

    _listener = TcpSocket::listen(_port, 8);
    if (!_listener.valid())
    {
        std::cerr << "TcpLoggerHub: bind() failed on trace port " << _port << " (error "
                  << tools::os::socket::Socket::lastError() << ")\n";
        return;
    }

    _commandListener = TcpSocket::listen(_commandPort, 8);
    if (!_commandListener.valid())
    {
        std::cerr << "TcpLoggerHub: bind() failed on command port " << _commandPort << " (error "
                  << tools::os::socket::Socket::lastError() << ")\n";
        _listener.close();
        return;
    }

    _running.store(true);
    _traceAcceptThread = std::make_unique<tools::os::thread::Thread>(
        [this]()
        { acceptLoop(_listener, true); },
        "TcpLoggerHub.TraceAccept");
    _commandAcceptThread = std::make_unique<tools::os::thread::Thread>(
        [this]()
        { acceptLoop(_commandListener, false); },
        "TcpLoggerHub.CommandAccept");
    _traceAcceptThread->start();
    _commandAcceptThread->start();

    std::cerr << "TcpLoggerHub: trace stream listening on port " << _port
              << ", commands on port " << _commandPort
              << " (connect: nc 127.0.0.1 " << _port << ")\n";
}

void TcpLoggerHub::stop()
{
    if (!_running.exchange(false))
    {
        return;
    }

    _listener.shutdownBoth();
    _commandListener.shutdownBoth();
#ifdef _WIN32
    _listener.close();
    _commandListener.close();
#endif

    std::vector<std::shared_ptr<Session>> sessions;
    {
        std::lock_guard<std::mutex> lock(_sessionsMutex);
        sessions.swap(_sessions);
    }
    for (const auto& session : sessions)
    {
        if (session)
        {
            std::lock_guard<std::mutex> lock(session->writeMutex);
            session->socket.shutdownBoth();
#ifdef _WIN32
            session->socket.close();
#endif
        }
    }

    if (_traceAcceptThread)
    {
        _traceAcceptThread->join();
        _traceAcceptThread.reset();
    }
    if (_commandAcceptThread)
    {
        _commandAcceptThread->join();
        _commandAcceptThread.reset();
    }

#ifndef _WIN32
    _listener.close();
    _commandListener.close();
#endif

    for (const auto& session : sessions)
    {
        if (session && session->thread)
        {
            session->thread->join();
            session->thread.reset();
        }
        if (session)
        {
            std::lock_guard<std::mutex> lock(session->writeMutex);
            session->socket.close();
        }
    }
}

bool TcpLoggerHub::isRunning() const
{
    return _running.load();
}

void TcpLoggerHub::acceptLoop(TcpSocket& listener, bool traceStream)
{
    while (_running.load())
    {
        TcpSocket client = listener.accept();
        if (!client.valid())
        {
            if (_running.load())
            {
                continue;
            }
            break;
        }

        auto session          = std::make_shared<Session>();
        session->socket       = std::move(client);
        session->traceStream  = traceStream;
        reapSessions();
        std::lock_guard<std::mutex> lock(_sessionsMutex);
        if (!_running.load())
        {
            session->socket.close();
            break;
        }

        _sessions.push_back(session);
        session->thread = std::make_unique<tools::os::thread::Thread>(
            [this, session]()
            {
                if (session->traceStream)
                {
                    runTraceSession(session);
                }
                else
                {
                    runCommandSession(session);
                }
            },
            traceStream ? "TcpLoggerHub.Trace" : "TcpLoggerHub.Command");
        session->thread->start();
    }
}

void TcpLoggerHub::runTraceSession(const std::shared_ptr<Session>& session)
{
    std::array<char, 1024> buffer{};
    while (_running.load())
    {
        if (session->socket.recv(buffer.data(), buffer.size()) <= 0)
        {
            break;
        }
    }
    removeSession(session);
}

void TcpLoggerHub::runCommandSession(const std::shared_ptr<Session>& session)
{
    std::array<char, 1024> buffer{};
    std::string line;

    while (_running.load())
    {
        const int received = session->socket.recv(buffer.data(), buffer.size());
        if (received <= 0)
        {
            break;
        }

        for (int i = 0; i < received; ++i)
        {
            if (buffer[static_cast<std::size_t>(i)] != '\n')
            {
                line.push_back(buffer[static_cast<std::size_t>(i)]);
                continue;
            }

            if (!line.empty() && line.back() == '\r')
            {
                line.pop_back();
            }
            const std::string command = uppercase(line);
            if (command == "QUIT" || command == "EXIT")
            {
                (void)sendToSession(*session, "Bye.\n.\n");
                removeSession(session);
                return;
            }

            std::shared_ptr<LogService> logs;
            {
                std::lock_guard<std::mutex> lock(_sessionsMutex);
                logs = _logs;
            }
            const std::string response =
                logs ? processLoggerCommand(*logs, line) : "LogService not configured.";
            if (!sendToSession(*session, response + "\n.\n"))
            {
                removeSession(session);
                return;
            }
            line.clear();
        }
    }

    removeSession(session);
}

void TcpLoggerHub::removeSession(const std::shared_ptr<Session>& session)
{
    {
        std::lock_guard<std::mutex> lock(_sessionsMutex);
        session->connected = false;
    }
    std::lock_guard<std::mutex> lock(session->writeMutex);
    session->socket.close();
}

void TcpLoggerHub::reapSessions()
{
    std::vector<std::shared_ptr<Session>> finished;
    {
        std::lock_guard<std::mutex> lock(_sessionsMutex);
        for (auto it = _sessions.begin(); it != _sessions.end();)
        {
            if (!(*it)->connected)
            {
                finished.push_back(std::move(*it));
                it = _sessions.erase(it);
            }
            else
            {
                ++it;
            }
        }
    }

    for (const auto& session : finished)
    {
        if (session->thread)
        {
            session->thread->join();
            session->thread.reset();
        }
    }
}

bool TcpLoggerHub::sendToSession(Session& session, std::string_view data)
{
    std::lock_guard<std::mutex> lock(session.writeMutex);
    return sendStreamText(session.socket, data);
}

void TcpLoggerHub::broadcast(const char* data, std::size_t size)
{
    const std::string payload = normalizeCrLf(std::string_view(data, size));

    std::vector<std::shared_ptr<Session>> sessions;
    {
        std::lock_guard<std::mutex> lock(_sessionsMutex);
        for (const auto& session : _sessions)
        {
            if (session->traceStream && session->connected)
            {
                sessions.push_back(session);
            }
        }
    }

    for (const auto& session : sessions)
    {
        std::lock_guard<std::mutex> lock(session->writeMutex);
        if (!session->socket.sendAll(payload))
        {
            session->socket.shutdownBoth();
        }
    }
}

void TcpLoggerHub::sink_it_(const spdlog::details::log_msg& msg)
{
    spdlog::memory_buf_t formatted;
    // pattern_formatter already appends its eol ("\n"); do not push another.
    formatter_->format(msg, formatted);
    broadcast(formatted.data(), formatted.size());
}

void TcpLoggerHub::flush_()
{
}

} // namespace logger
} // namespace util
