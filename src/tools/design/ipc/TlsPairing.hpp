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
    /** @brief host. */
    std::string host;
    /** @brief port. */
    std::uint16_t port{0};
    /** @brief serviceName. */
    std::string serviceName;
    /** @brief sha256Fingerprint. */
    std::string sha256Fingerprint;

    /** @brief shortCode. */
    [[nodiscard]] std::string shortCode() const
    {
        return computeShortPairingCode(sha256Fingerprint);
    }

    /** @brief toJsonString. */
    [[nodiscard]] std::string toJsonString() const;
    /** @brief fromJsonString. */
    [[nodiscard]] static std::optional<PairingInfo> fromJsonString(std::string_view jsonText);
};

/**
 * @brief Thread-safe Trust-On-First-Use (TOFU) pinned peer certificate store.
 */
class PinnedPeerStore
{
public:
    /** @brief trust. */
    bool trust(std::string peerId, std::string_view sha256Fingerprint);
    /** @brief isTrusted. */
    [[nodiscard]] bool isTrusted(std::string_view peerId,
                                 std::string_view sha256Fingerprint) const;
    /** @brief fingerprintFor. */
    [[nodiscard]] std::optional<std::string> fingerprintFor(std::string_view peerId) const;
    /** @brief revoke. */
    bool revoke(std::string_view peerId);
    /** @brief clear. */
    void clear();

    /** @brief toJson. */
    [[nodiscard]] util::json::Json toJson() const;
    /** @brief loadJson. */
    bool loadJson(const util::json::Json& root);

private:
    mutable std::mutex _mutex;
    std::map<std::string, std::string, std::less<>> _pins;
};

} // namespace tools::design::ipc
