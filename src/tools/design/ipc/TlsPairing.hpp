/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file TlsPairing.hpp
 * @brief LocalSend-style TOFU pairing metadata (SHA-256 fingerprint pinning, 6-digit code, QR JSON).
 */
#pragma once

#include "util/json/Json.hpp"

#include <cstdint>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>

namespace tools::design::ipc
{

/**
 * @brief Normalize a hex SHA-256 certificate fingerprint (strips ':' / spaces, lowercases).
 * @return 64-char lowercase hex string, or std::nullopt if invalid.
 */
[[nodiscard]] std::optional<std::string> normalizeSha256Fingerprint(std::string_view raw);

/**
 * @brief Compute a deterministic 6-digit visual pairing code from a normalized SHA-256 fingerprint.
 */
[[nodiscard]] std::string computeShortPairingCode(std::string_view normalizedSha256);

/** @brief QR / discovery payload exchanged during LocalSend-style initial pairing. */
struct PairingInfo
{
    std::string host;
    std::uint16_t port{0};
    std::string serviceName;
    std::string sha256Fingerprint;

    [[nodiscard]] std::string shortCode() const
    {
        return computeShortPairingCode(sha256Fingerprint);
    }

    [[nodiscard]] std::string toJsonString() const;
    [[nodiscard]] static std::optional<PairingInfo> fromJsonString(std::string_view jsonText);
};

/**
 * @brief Thread-safe Trust-On-First-Use (TOFU) pinned peer certificate store.
 */
class PinnedPeerStore
{
public:
    bool trust(std::string peerId, std::string_view sha256Fingerprint);
    [[nodiscard]] bool isTrusted(std::string_view peerId,
                                 std::string_view sha256Fingerprint) const;
    [[nodiscard]] std::optional<std::string> fingerprintFor(std::string_view peerId) const;
    bool revoke(std::string_view peerId);
    void clear();

    [[nodiscard]] util::json::Json toJson() const;
    bool loadJson(const util::json::Json& root);

private:
    mutable std::mutex _mutex;
    std::map<std::string, std::string, std::less<>> _pins;
};

} // namespace tools::design::ipc
