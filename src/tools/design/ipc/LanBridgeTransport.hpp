/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file LanBridgeTransport.hpp
 * @brief OS-managed TLS/mTLS bridge transport (Windows Schannel / Linux system OpenSSL).
 */
#pragma once

#include "tools/design/ipc/IBridgeTransport.hpp"
#include "tools/design/ipc/TlsPairing.hpp"

#include <cstdint>
#include <memory>
#include <string>

namespace tools::design::ipc
{

/** @brief Role of the local endpoint on the TCP/TLS link. */
enum class LanBridgeRole : std::uint8_t
{
    Server = 0,
    Client = 1,
};

/** @brief Configuration for @ref LanBridgeTransport. */
struct LanBridgeOptions
{
    /** @brief role. */
    LanBridgeRole role{LanBridgeRole::Server};
    /** @brief host. */
    std::string host{"0.0.0.0"};
    /** @brief port. */
    std::uint16_t port{9443U};
    /** @brief serviceName. */
    std::string serviceName{"FoundationBridge"};
    /** @brief pinnedPeers. */
    std::shared_ptr<PinnedPeerStore> pinnedPeers;
    /** @brief allowTrustOnFirstUse. */
    bool allowTrustOnFirstUse{false};
};

/**
 * @brief TCP + OS-native mTLS transport framing @ref BridgeMessage over NDJSON.
 *
 * Security updates are delegated to the OS:
 * - Windows: Schannel / CryptoAPI / CNG (Windows Update)
 * - Linux: system libssl / libcrypto (apt)
 */
class LanBridgeTransport final : public IBridgeTransport
{
public:
    /** @brief LanBridgeTransport. */
    explicit LanBridgeTransport(LanBridgeOptions options);
    ~LanBridgeTransport() override;

    LanBridgeTransport(const LanBridgeTransport&)            = delete;
    LanBridgeTransport& operator=(const LanBridgeTransport&) = delete;

    bool open() override;
    void close() override;
    [[nodiscard]] LinkState state() const override;
    bool send(const BridgeMessage& message) override;
    void setMessageHandler(BridgeMessageHandler handler) override;
    void setLinkStateHandler(BridgeLinkStateHandler handler) override;

    /** @brief Normalized 64-char hex SHA-256 fingerprint of the local self-signed identity. */
    [[nodiscard]] const std::string& localSha256Fingerprint() const;

    /** @brief Pairing payload (QR / 6-digit code) for LocalSend-style onboarding. */
    [[nodiscard]] PairingInfo pairingInfo() const;

    /** @brief Normalized SHA-256 fingerprint of the currently/last connected peer, if any. */
    [[nodiscard]] std::string lastPeerFingerprint() const;

    /** @brief True when the OS TLS backend initialized its local identity successfully. */
    [[nodiscard]] bool isOsTlsReady() const noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> _impl;
};

} // namespace tools::design::ipc
