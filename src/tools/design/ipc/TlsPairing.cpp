/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 */

#include "tools/design/ipc/TlsPairing.hpp"

#include <cstdio>

namespace tools::design::ipc
{

std::optional<std::string> normalizeSha256Fingerprint(const std::string_view raw)
{
    std::string out;
    out.reserve(64U);
    for (const char c : raw)
    {
        if (c == ':' || c == ' ' || c == '-')
        {
            continue;
        }
        if (c >= '0' && c <= '9')
        {
            out.push_back(c);
        }
        else if (c >= 'a' && c <= 'f')
        {
            out.push_back(c);
        }
        else if (c >= 'A' && c <= 'F')
        {
            out.push_back(static_cast<char>(c - 'A' + 'a'));
        }
        else
        {
            return std::nullopt;
        }
    }
    if (out.size() != 64U)
    {
        return std::nullopt;
    }
    return out;
}

std::string computeShortPairingCode(const std::string_view normalizedSha256)
{
    const auto norm = normalizeSha256Fingerprint(normalizedSha256);
    if (!norm.has_value())
    {
        return "000000";
    }
    std::uint32_t acc = 0U;
    for (std::size_t i = 0; i < 8U; ++i)
    {
        const char c = (*norm)[i];
        const std::uint32_t nibble =
            (c >= '0' && c <= '9') ? static_cast<std::uint32_t>(c - '0')
                                   : static_cast<std::uint32_t>(10 + (c - 'a'));
        acc = (acc << 4U) | nibble;
    }
    char buf[8]{};
    std::snprintf(buf, sizeof(buf), "%06u", static_cast<unsigned>(acc % 1000000U));
    return std::string(buf);
}

std::string PairingInfo::toJsonString() const
{
    const util::json::Json j = {
        {"v", 1},
        {"host", host},
        {"port", port},
        {"service", serviceName},
        {"sha256", sha256Fingerprint},
        {"code", shortCode()},
    };
    return j.dump();
}

std::optional<PairingInfo> PairingInfo::fromJsonString(const std::string_view jsonText)
{
    try
    {
        const auto j = util::json::Json::parse(jsonText);
        if (!j.is_object() || !j.contains("host") || !j.contains("port") || !j.contains("sha256"))
        {
            return std::nullopt;
        }
        if (!j["host"].is_string() || !j["port"].is_number_unsigned() || !j["sha256"].is_string())
        {
            return std::nullopt;
        }
        const auto norm = normalizeSha256Fingerprint(j["sha256"].get<std::string>());
        if (!norm.has_value())
        {
            return std::nullopt;
        }
        PairingInfo info;
        info.host              = j["host"].get<std::string>();
        info.port              = j["port"].get<std::uint16_t>();
        info.sha256Fingerprint = *norm;
        if (j.contains("service") && j["service"].is_string())
        {
            info.serviceName = j["service"].get<std::string>();
        }
        return info;
    }
    catch (...)
    {
        return std::nullopt;
    }
}

bool PinnedPeerStore::trust(std::string peerId, const std::string_view sha256Fingerprint)
{
    if (peerId.empty())
    {
        return false;
    }
    const auto norm = normalizeSha256Fingerprint(sha256Fingerprint);
    if (!norm.has_value())
    {
        return false;
    }
    std::lock_guard<std::mutex> lock(_mutex);
    _pins[std::move(peerId)] = *norm;
    return true;
}

bool PinnedPeerStore::isTrusted(const std::string_view peerId,
                                const std::string_view sha256Fingerprint) const
{
    const auto norm = normalizeSha256Fingerprint(sha256Fingerprint);
    if (!norm.has_value())
    {
        return false;
    }
    std::lock_guard<std::mutex> lock(_mutex);
    const auto it = _pins.find(peerId);
    return it != _pins.end() && it->second == *norm;
}

std::optional<std::string> PinnedPeerStore::fingerprintFor(const std::string_view peerId) const
{
    std::lock_guard<std::mutex> lock(_mutex);
    const auto it = _pins.find(peerId);
    if (it == _pins.end())
    {
        return std::nullopt;
    }
    return it->second;
}

bool PinnedPeerStore::revoke(const std::string_view peerId)
{
    std::lock_guard<std::mutex> lock(_mutex);
    const auto it = _pins.find(peerId);
    if (it == _pins.end())
    {
        return false;
    }
    _pins.erase(it);
    return true;
}

void PinnedPeerStore::clear()
{
    std::lock_guard<std::mutex> lock(_mutex);
    _pins.clear();
}

util::json::Json PinnedPeerStore::toJson() const
{
    std::lock_guard<std::mutex> lock(_mutex);
    util::json::Json out = util::json::Json::object();
    for (const auto& [k, v] : _pins)
    {
        out[k] = v;
    }
    return out;
}

bool PinnedPeerStore::loadJson(const util::json::Json& root)
{
    if (!root.is_object())
    {
        return false;
    }
    std::map<std::string, std::string, std::less<>> next;
    for (const auto& [k, v] : root.items())
    {
        if (!v.is_string())
        {
            return false;
        }
        const auto norm = normalizeSha256Fingerprint(v.get<std::string>());
        if (!norm.has_value())
        {
            return false;
        }
        next[k] = *norm;
    }
    std::lock_guard<std::mutex> lock(_mutex);
    _pins = std::move(next);
    return true;
}

} // namespace tools::design::ipc
