/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
  * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file StreamText.hpp
 * @brief Text helpers for logger control streams.
 */
#pragma once

#include <string>
#include <string_view>

namespace os
{
namespace socket
{
class Socket;
}
} // namespace os

namespace util
{
namespace logger
{

/** @brief LF → CRLF for TCP text clients (existing CRLF unchanged). */
[[nodiscard]] std::string normalizeCrLf(std::string_view data);

/** @brief Send line-oriented logger control or log stream text over a TCP socket. */
[[nodiscard]] bool sendStreamText(const os::socket::Socket& socket, std::string_view data);

} // namespace logger
} // namespace util