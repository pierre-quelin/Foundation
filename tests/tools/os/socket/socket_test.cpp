/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 */

#include "tools/os/socket/Runtime.hpp"
#include "tools/os/socket/Socket.hpp"
#include "tools/os/socket/TcpSocket.hpp"
#include "tools/os/socket/UdpSocket.hpp"

#include <boost/test/unit_test.hpp>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

#include <array>
#include <cstdint>
#include <cstring>
#include <string>
#include <thread>
#include <utility>

namespace
{

using tools::os::socket::Socket;
using tools::os::socket::TcpSocket;
using tools::os::socket::UdpSocket;

#if defined(_WIN32)
using NativeFd = SOCKET;
constexpr NativeFd kInvalidFd = INVALID_SOCKET;
void closeNative(NativeFd fd)
{
    ::closesocket(fd);
}
#else
using NativeFd = int;
constexpr NativeFd kInvalidFd = -1;
void closeNative(NativeFd fd)
{
    ::close(fd);
}
#endif

NativeFd connectLoopbackTcp(std::uint16_t port)
{
    const NativeFd fd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (fd == kInvalidFd)
    {
        return kInvalidFd;
    }

    sockaddr_in addr{};
    addr.sin_family      = AF_INET;
    addr.sin_port        = htons(port);
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

    if (::connect(fd, reinterpret_cast<const sockaddr*>(&addr), sizeof(addr)) != 0)
    {
        closeNative(fd);
        return kInvalidFd;
    }
    return fd;
}

} // namespace

BOOST_AUTO_TEST_SUITE(socket_suite)

BOOST_AUTO_TEST_CASE(default_socket_is_invalid)
{
    Socket sock;
    BOOST_CHECK(!sock.valid());
    BOOST_CHECK(!sock.sendAll("abc"));
    std::array<char, 8> buf{};
    BOOST_CHECK_EQUAL(sock.recv(buf.data(), buf.size()), -1);
    sock.close();
    BOOST_CHECK(!sock.valid());
}

BOOST_AUTO_TEST_CASE(udp_socket_loopback_send_and_recv)
{
    tools::os::socket::Runtime runtime;
    BOOST_CHECK(runtime.isInitialized());

    constexpr std::uint16_t port = 29461;
    UdpSocket receiver           = UdpSocket::bind(port);
    BOOST_REQUIRE(receiver.valid());

    UdpSocket movedReceiver = std::move(receiver);
    // cppcheck-suppress accessMoved
    BOOST_CHECK(!receiver.valid());
    BOOST_REQUIRE(movedReceiver.valid());

    UdpSocket sender = UdpSocket::open();
    BOOST_REQUIRE(sender.valid());

    const int sent = sender.sendTo("hello-udp", "127.0.0.1", port);
    BOOST_REQUIRE_EQUAL(sent, 9);

    std::array<char, 32> buf{};
    std::array<char, 32> host{};
    std::uint16_t senderPort = 0;
    const int recvd          = movedReceiver.recvFrom(buf.data(), buf.size(), host.data(), host.size(), &senderPort);
    BOOST_REQUIRE_EQUAL(recvd, 9);
    BOOST_CHECK_EQUAL(std::string(buf.data(), 9), "hello-udp");
    BOOST_CHECK_EQUAL(std::string(host.data()), "127.0.0.1");
    BOOST_CHECK_GT(senderPort, 0u);
}

BOOST_AUTO_TEST_CASE(tcp_socket_listen_accept_send_and_recv)
{
    tools::os::socket::Runtime runtime;
    BOOST_CHECK(runtime.isInitialized());

    constexpr std::uint16_t port = 29462;
    TcpSocket listener           = TcpSocket::listen(port, 4);
    BOOST_REQUIRE(listener.valid());

    std::string clientReceived;
    std::thread clientThread([&]() {
        const NativeFd fd = connectLoopbackTcp(port);
        if (fd == kInvalidFd)
        {
            return;
        }
        const char msg[] = "client->server";
        ::send(fd, msg, static_cast<int>(sizeof(msg) - 1), 0);

        std::array<char, 32> buf{};
        const int n = ::recv(fd, buf.data(), static_cast<int>(buf.size()), 0);
        if (n > 0)
        {
            clientReceived.assign(buf.data(), static_cast<std::size_t>(n));
        }
        closeNative(fd);
    });

    TcpSocket accepted = listener.accept();
    BOOST_REQUIRE(accepted.valid());

    std::array<char, 32> srvBuf{};
    const int n = accepted.recv(srvBuf.data(), srvBuf.size());
    BOOST_REQUIRE_EQUAL(n, 14);
    BOOST_CHECK_EQUAL(std::string(srvBuf.data(), 14), "client->server");

    BOOST_CHECK(accepted.sendAll("server->client"));
    accepted.shutdownBoth();
    accepted.close();
    listener.close();

    clientThread.join();
    BOOST_CHECK_EQUAL(clientReceived, "server->client");
}

BOOST_AUTO_TEST_SUITE_END()
