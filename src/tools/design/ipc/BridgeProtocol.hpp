/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file BridgeProtocol.hpp
 * @brief Unified NDJSON v1 bridge envelope for Serport, IO, HAL, SAM, and Ticketing bridges.
 */
#pragma once

#include "util/json/Json.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace tools::design::ipc
{

/** @brief BridgeProtocolVersion. */
inline constexpr std::uint32_t BridgeProtocolVersion = 1U;

/** @brief Logical domain multiplexed over a bridge transport. */
enum class BridgeDomain : std::uint8_t
{
    Sys       = 0,
    Serport   = 1,
    Io        = 2,
    Hal       = 3,
    Sam       = 4,
    Ticketing = 5,
};

/** @brief Message direction / kind. */
enum class BridgeMessageType : std::uint8_t
{
    Req = 0,
    Rsp = 1,
    Evt = 2,
};

/** @brief Response status. */
enum class BridgeStatus : std::uint8_t
{
    Ok    = 0,
    Error = 1,
};

/** @brief toString. */
[[nodiscard]] constexpr std::string_view toString(const BridgeDomain domain) noexcept
{
    switch (domain)
    {
    case BridgeDomain::Sys:
        return "sys";
    case BridgeDomain::Serport:
        return "serport";
    case BridgeDomain::Io:
        return "io";
    case BridgeDomain::Hal:
        return "hal";
    case BridgeDomain::Sam:
        return "sam";
    case BridgeDomain::Ticketing:
        return "ticketing";
    }
    return "sys";
}

/** @brief bridgeDomainFromString. */
[[nodiscard]] inline std::optional<BridgeDomain> bridgeDomainFromString(
    const std::string_view s) noexcept
{
    if (s == "sys")
    {
        return BridgeDomain::Sys;
    }
    if (s == "serport")
    {
        return BridgeDomain::Serport;
    }
    if (s == "io")
    {
        return BridgeDomain::Io;
    }
    if (s == "hal")
    {
        return BridgeDomain::Hal;
    }
    if (s == "sam")
    {
        return BridgeDomain::Sam;
    }
    if (s == "ticketing")
    {
        return BridgeDomain::Ticketing;
    }
    return std::nullopt;
}

/** @brief toString. */
[[nodiscard]] constexpr std::string_view toString(const BridgeMessageType type) noexcept
{
    switch (type)
    {
    case BridgeMessageType::Req:
        return "req";
    case BridgeMessageType::Rsp:
        return "rsp";
    case BridgeMessageType::Evt:
        return "evt";
    }
    return "req";
}

/** @brief bridgeMessageTypeFromString. */
[[nodiscard]] inline std::optional<BridgeMessageType> bridgeMessageTypeFromString(
    const std::string_view s) noexcept
{
    if (s == "req")
    {
        return BridgeMessageType::Req;
    }
    if (s == "rsp")
    {
        return BridgeMessageType::Rsp;
    }
    if (s == "evt")
    {
        return BridgeMessageType::Evt;
    }
    return std::nullopt;
}

/** @brief toString. */
[[nodiscard]] constexpr std::string_view toString(const BridgeStatus status) noexcept
{
    switch (status)
    {
    case BridgeStatus::Ok:
        return "ok";
    case BridgeStatus::Error:
        return "error";
    }
    return "ok";
}

/** @brief bridgeStatusFromString. */
[[nodiscard]] inline std::optional<BridgeStatus> bridgeStatusFromString(
    const std::string_view s) noexcept
{
    if (s == "ok")
    {
        return BridgeStatus::Ok;
    }
    if (s == "error")
    {
        return BridgeStatus::Error;
    }
    return std::nullopt;
}

/** @brief Unified bridge message envelope (NDJSON v1). */
struct BridgeMessage
{
    /** @brief v. */
    std::uint32_t v{BridgeProtocolVersion};
    /** @brief domain. */
    BridgeDomain domain{BridgeDomain::Sys};
    /** @brief type. */
    BridgeMessageType type{BridgeMessageType::Req};
    /** @brief id. */
    std::string id;
    /** @brief op. */
    std::string op;
    /** @brief status. */
    BridgeStatus status{BridgeStatus::Ok};
    /** @brief errorCode. */
    std::string errorCode;
    /** @brief errorMessage. */
    std::string errorMessage;
    /** @brief payload. */
    util::json::Json payload = util::json::Json::object();
};

/** @brief Serialize @p msg to a single-line NDJSON frame ending with '\n'. */
[[nodiscard]] std::string encodeNdjsonLine(const BridgeMessage& msg);

/** @brief Parse a single NDJSON line (trailing '\\r'/'\n' allowed). */
[[nodiscard]] bool tryDecodeNdjsonLine(std::string_view line, BridgeMessage& out);

/** @brief Encode raw bytes as lowercase hexadecimal string. */
[[nodiscard]] std::string bytesToHex(const std::vector<std::uint8_t>& bytes);

/** @brief Decode a hexadecimal string into raw bytes (nullopt on odd length or invalid char). */
[[nodiscard]] std::optional<std::vector<std::uint8_t>> hexToBytes(std::string_view hex);

/**
 * @brief Incremental NDJSON stream framer for TCP/TLS and USB Bulk streams.
 */
class NdjsonFramer
{
public:
    /** @brief Append raw stream bytes and extract all complete decoded @ref BridgeMessage frames. */
    std::vector<BridgeMessage> feed(std::string_view chunk);

    /** @brief Discard any buffered incomplete line. */
    void reset();

    /** @brief bufferedBytes. */
    [[nodiscard]] std::size_t bufferedBytes() const noexcept { return _buffer.size(); }

private:
    std::string _buffer;
};

} // namespace tools::design::ipc
