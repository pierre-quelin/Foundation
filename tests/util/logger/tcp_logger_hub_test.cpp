/**
 * Copyright (c) 2021–2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 */

#include "tools/os/socket/Runtime.hpp"
#include "util/logger/TcpLoggerHub.hpp"

#include <boost/test/unit_test.hpp>

#include <array>
#include <chrono>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
using NativeSocket = SOCKET;
constexpr NativeSocket InvalidSocket = INVALID_SOCKET;
using SocketLength = int;
void closeSocket(NativeSocket socket)
{
    closesocket(socket);
}
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
using NativeSocket = int;
constexpr NativeSocket InvalidSocket = -1;
using SocketLength = socklen_t;
void closeSocket(NativeSocket socket)
{
    close(socket);
}
#endif

namespace
{

class ClientSocket
{
public:
    explicit ClientSocket(NativeSocket socket = InvalidSocket) :
        _socket(socket)
    {
    }

    ~ClientSocket()
    {
        if (_socket != InvalidSocket)
        {
            closeSocket(_socket);
        }
    }

    ClientSocket(const ClientSocket&)            = delete;
    ClientSocket& operator=(const ClientSocket&) = delete;

    ClientSocket(ClientSocket&& other) noexcept :
        _socket(std::exchange(other._socket, InvalidSocket))
    {
    }

    [[nodiscard]] NativeSocket get() const
    {
        return _socket;
    }

private:
    NativeSocket _socket;
};

std::uint16_t findAdjacentPorts()
{
    for (unsigned attempt = 0; attempt < 100; ++attempt)
    {
        const NativeSocket traceSocket = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        const NativeSocket commandSocket = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (traceSocket == InvalidSocket || commandSocket == InvalidSocket)
        {
            if (traceSocket != InvalidSocket)
            {
                closeSocket(traceSocket);
            }
            if (commandSocket != InvalidSocket)
            {
                closeSocket(commandSocket);
            }
            throw std::runtime_error("could not create sockets to select test ports");
        }

        sockaddr_in traceAddress{};
        traceAddress.sin_family      = AF_INET;
        traceAddress.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        traceAddress.sin_port        = 0;
        bool available               = bind(traceSocket, reinterpret_cast<sockaddr*>(&traceAddress),
                                            sizeof(traceAddress)) == 0;
        SocketLength addressSize     = sizeof(traceAddress);
        if (available)
        {
            available = getsockname(traceSocket, reinterpret_cast<sockaddr*>(&traceAddress),
                                    &addressSize) == 0;
        }

        const auto tracePort = ntohs(traceAddress.sin_port);
        if (available && tracePort < 65535)
        {
            sockaddr_in commandAddress{};
            commandAddress.sin_family      = AF_INET;
            commandAddress.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
            commandAddress.sin_port        = htons(static_cast<std::uint16_t>(tracePort + 1));
            available = bind(commandSocket, reinterpret_cast<sockaddr*>(&commandAddress),
                             sizeof(commandAddress)) == 0;
        }
        else
        {
            available = false;
        }

        closeSocket(traceSocket);
        closeSocket(commandSocket);
        if (available)
        {
            return tracePort;
        }
    }

    throw std::runtime_error("could not reserve adjacent test ports");
}

void setReceiveTimeout(NativeSocket socket)
{
#if defined(_WIN32)
    const DWORD timeoutMs = 2000;
    setsockopt(socket, SOL_SOCKET, SO_RCVTIMEO,
               reinterpret_cast<const char*>(&timeoutMs), sizeof(timeoutMs));
#else
    const timeval timeout{2, 0};
    setsockopt(socket, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
#endif
}

ClientSocket connectTo(std::uint16_t port)
{
    ClientSocket client{::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP)};
    if (client.get() == InvalidSocket)
    {
        throw std::runtime_error("could not create logger test client");
    }

    sockaddr_in address{};
    address.sin_family      = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port        = htons(port);
    if (connect(client.get(), reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0)
    {
        throw std::runtime_error("could not connect to logger test port");
    }
    setReceiveTimeout(client.get());
    return client;
}

void sendText(NativeSocket socket, const std::string& text)
{
    std::size_t sentTotal = 0;
    while (sentTotal < text.size())
    {
#if defined(_WIN32)
        const int sent = send(socket, text.data() + sentTotal,
                              static_cast<int>(text.size() - sentTotal), 0);
#else
        const auto sent = send(socket, text.data() + sentTotal, text.size() - sentTotal, 0);
#endif
        if (sent <= 0)
        {
            throw std::runtime_error("could not send logger test request");
        }
        sentTotal += static_cast<std::size_t>(sent);
    }
}

std::string readLine(NativeSocket socket)
{
    std::string line;
    while (line.size() < 4096)
    {
        char ch = 0;
        const int received = static_cast<int>(recv(socket, &ch, 1, 0));
        if (received <= 0)
        {
            throw std::runtime_error("logger test connection closed before a line ended");
        }
        line.push_back(ch);
        if (ch == '\n')
        {
            return line;
        }
    }
    throw std::runtime_error("logger test line exceeded the test buffer");
}

std::string readResponse(NativeSocket socket)
{
    std::string response;
    while (true)
    {
        const std::string line = readLine(socket);
        response += line;
        if (line == ".\r\n" || line == ".\n")
        {
            return response;
        }
    }
}

bool readableWithin(NativeSocket socket, long milliseconds)
{
    fd_set readSet;
    FD_ZERO(&readSet);
    FD_SET(socket, &readSet);
    timeval timeout{};
    timeout.tv_sec  = milliseconds / 1000;
    timeout.tv_usec = (milliseconds % 1000) * 1000;
#if defined(_WIN32)
    return select(0, &readSet, nullptr, nullptr, &timeout) > 0;
#else
    return select(socket + 1, &readSet, nullptr, nullptr, &timeout) > 0;
#endif
}

} // namespace

BOOST_AUTO_TEST_CASE(tcp_logger_hub_rejects_trace_ports_without_adjacent_command_port)
{
    BOOST_CHECK_THROW(util::logger::TcpLoggerHub(0), std::invalid_argument);
    BOOST_CHECK_THROW(util::logger::TcpLoggerHub(65535), std::invalid_argument);
}

BOOST_AUTO_TEST_CASE(tcp_logger_hub_keeps_command_and_trace_channels_separate)
{
    tools::os::socket::Runtime runtime;
    BOOST_REQUIRE(runtime.isInitialized());
    const auto tracePort = findAdjacentPorts();

    auto hub = std::make_shared<util::logger::TcpLoggerHub>(tracePort);
    BOOST_REQUIRE(hub->isRunning());
    BOOST_REQUIRE_EQUAL(hub->commandPort(), tracePort + 1);

    util::logger::InitParams sinks{hub};
    auto logs = std::make_shared<util::logger::LogService>(sinks);
    hub->setLogService(logs);
    util::logger::Logger logger{logs, "CommandTest"};

    auto commandClient = connectTo(hub->commandPort());
    auto traceClient   = connectTo(hub->port());
    for (unsigned attempt = 0; attempt < 100 && hub->clientCount() < 2; ++attempt)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    BOOST_REQUIRE_EQUAL(hub->clientCount(), 2u);

    sendText(commandClient.get(), "gll\n");
    BOOST_TEST(readResponse(commandClient.get()) == "CommandTest: Info\r\n.\r\n");

    sendText(commandClient.get(), "sll CommandTest Debug\n");
    BOOST_TEST(readResponse(commandClient.get()) ==
               "Set Log Level of module CommandTest to Debug.\r\n.\r\n");

    sendText(commandClient.get(), "gll CommandTest\n");
    BOOST_TEST(readResponse(commandClient.get()) ==
               "Log Level of module CommandTest is Debug.\r\n.\r\n");

    logger.log(util::logger::LogService::LogLevel::INFO, "trace-channel-marker");
    BOOST_TEST(readLine(traceClient.get()).find("trace-channel-marker") != std::string::npos);
    BOOST_TEST(!readableWithin(commandClient.get(), 100));

    hub->setLogService(nullptr);
    hub->stop();
}
