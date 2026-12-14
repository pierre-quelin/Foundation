/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 */

#include "tools/design/ipc/BridgeProtocol.hpp"

#include <utility>

namespace tools::design::ipc
{

std::string encodeNdjsonLine(const BridgeMessage& msg)
{
    util::json::Json j = {
        {"v", msg.v},
        {"domain", toString(msg.domain)},
        {"type", toString(msg.type)},
        {"op", msg.op},
    };
    if (!msg.id.empty())
    {
        j["id"] = msg.id;
    }
    if (msg.type == BridgeMessageType::Rsp)
    {
        j["status"] = toString(msg.status);
        if (msg.status == BridgeStatus::Error)
        {
            if (!msg.errorCode.empty())
            {
                j["code"] = msg.errorCode;
            }
            if (!msg.errorMessage.empty())
            {
                j["message"] = msg.errorMessage;
            }
        }
    }
    if (!msg.payload.is_null() && (!msg.payload.is_object() || !msg.payload.empty()))
    {
        j["payload"] = msg.payload;
    }
    else
    {
        j["payload"] = util::json::Json::object();
    }

    std::string line = j.dump();
    line.push_back('\n');
    return line;
}

bool tryDecodeNdjsonLine(std::string_view line, BridgeMessage& out)
{
    while (!line.empty() && (line.back() == '\n' || line.back() == '\r'))
    {
        line.remove_suffix(1U);
    }
    if (line.empty())
    {
        return false;
    }

    try
    {
        const auto j = util::json::Json::parse(line);
        if (!j.is_object())
        {
            return false;
        }
        if (!j.contains("v") || !j["v"].is_number_unsigned())
        {
            return false;
        }
        const auto version = j["v"].get<std::uint32_t>();
        if (version != BridgeProtocolVersion)
        {
            return false;
        }
        if (!j.contains("domain") || !j["domain"].is_string() ||
            !j.contains("type") || !j["type"].is_string() ||
            !j.contains("op") || !j["op"].is_string())
        {
            return false;
        }

        const auto dom = bridgeDomainFromString(j["domain"].get<std::string>());
        const auto typ = bridgeMessageTypeFromString(j["type"].get<std::string>());
        if (!dom.has_value() || !typ.has_value())
        {
            return false;
        }

        BridgeMessage parsed;
        parsed.v      = version;
        parsed.domain = *dom;
        parsed.type   = *typ;
        parsed.op     = j["op"].get<std::string>();
        if (parsed.op.empty())
        {
            return false;
        }

        if (j.contains("id") && j["id"].is_string())
        {
            parsed.id = j["id"].get<std::string>();
        }
        if (parsed.type == BridgeMessageType::Rsp)
        {
            if (j.contains("status") && j["status"].is_string())
            {
                const auto st = bridgeStatusFromString(j["status"].get<std::string>());
                if (!st.has_value())
                {
                    return false;
                }
                parsed.status = *st;
            }
            if (j.contains("code") && j["code"].is_string())
            {
                parsed.errorCode = j["code"].get<std::string>();
            }
            if (j.contains("message") && j["message"].is_string())
            {
                parsed.errorMessage = j["message"].get<std::string>();
            }
        }
        if (j.contains("payload"))
        {
            parsed.payload = j["payload"];
        }

        out = std::move(parsed);
        return true;
    }
    catch (...)
    {
        return false;
    }
}

std::vector<BridgeMessage> NdjsonFramer::feed(const std::string_view chunk)
{
    std::vector<BridgeMessage> out;
    if (!chunk.empty())
    {
        _buffer.append(chunk.data(), chunk.size());
    }

    std::size_t pos = 0U;
    while (true)
    {
        const std::size_t nl = _buffer.find('\n', pos);
        if (nl == std::string::npos)
        {
            break;
        }
        const std::string_view line(_buffer.data() + pos, nl - pos);
        BridgeMessage msg;
        if (tryDecodeNdjsonLine(line, msg))
        {
            out.push_back(std::move(msg));
        }
        pos = nl + 1U;
    }

    if (pos > 0U)
    {
        _buffer.erase(0U, pos);
    }
    return out;
}

void NdjsonFramer::reset()
{
    _buffer.clear();
}

std::string bytesToHex(const std::vector<std::uint8_t>& bytes)
{
    static constexpr char kHexDigits[] = "0123456789abcdef";
    std::string out;
    out.reserve(bytes.size() * 2U);
    for (const std::uint8_t b : bytes)
    {
        out.push_back(kHexDigits[(b >> 4U) & 0x0FU]);
        out.push_back(kHexDigits[b & 0x0FU]);
    }
    return out;
}

std::optional<std::vector<std::uint8_t>> hexToBytes(const std::string_view hex)
{
    if ((hex.size() % 2U) != 0U)
    {
        return std::nullopt;
    }
    auto hexNibble = [](const char c) noexcept -> int {
        if (c >= '0' && c <= '9')
        {
            return c - '0';
        }
        if (c >= 'a' && c <= 'f')
        {
            return 10 + (c - 'a');
        }
        if (c >= 'A' && c <= 'F')
        {
            return 10 + (c - 'A');
        }
        return -1;
    };

    std::vector<std::uint8_t> out;
    out.reserve(hex.size() / 2U);
    for (std::size_t i = 0U; i < hex.size(); i += 2U)
    {
        const int hi = hexNibble(hex[i]);
        const int lo = hexNibble(hex[i + 1U]);
        if (hi < 0 || lo < 0)
        {
            return std::nullopt;
        }
        out.push_back(static_cast<std::uint8_t>((hi << 4U) | lo));
    }
    return out;
}

} // namespace tools::design::ipc
