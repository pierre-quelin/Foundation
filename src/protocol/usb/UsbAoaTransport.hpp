/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file UsbAoaTransport.hpp
 * @brief Android Open Accessory (AOA 2.0) USB Bulk bridge transport (no root, no ADB required).
 */
#pragma once

#include "tools/design/ipc/IBridgeTransport.hpp"
#include "util/error/Result.hpp"

#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace protocol::usb
{

/** @brief Status codes for USB AOA transport operations. */
enum class UsbError : std::uint8_t
{
    None = 0,
    NotOpen,
    Timeout,
    InvalidParameter,
    IoFailure,
};

/** @brief AoaGoogleVid. */
inline constexpr std::uint16_t AoaGoogleVid        = 0x18D1U;
/** @brief AoaPidAccessory. */
inline constexpr std::uint16_t AoaPidAccessory     = 0x2D00U;
/** @brief AoaPidAccessoryAdb. */
inline constexpr std::uint16_t AoaPidAccessoryAdb  = 0x2D01U;

/** @brief Standard Android Open Accessory control request opcodes (bRequest). */
enum class AoaControlRequest : std::uint8_t
{
    GetProtocol = 51U,
    SendString  = 52U,
    Start       = 53U,
};

/** @brief Standard AOA string descriptor indices (wIndex for SendString). */
enum class AoaStringIndex : std::uint16_t
{
    Manufacturer = 0U,
    Model        = 1U,
    Description  = 2U,
    Version      = 3U,
    Uri          = 4U,
    Serial       = 5U,
};

/** @brief Accessory identification sent to Android during AOA negotiation. */
struct UsbAoaConfig
{
    /** @brief manufacturer. */
    std::string manufacturer{"PierreQuelin"};
    /** @brief model. */
    std::string model{"NfcBridge"};
    /** @brief description. */
    std::string description{"Foundation Unified Bridge"};
    /** @brief version. */
    std::string version{"1.0"};
    /** @brief uri. */
    std::string uri{"https://github.com/pierre-quelin/Foundation"};
    /** @brief serial. */
    std::string serial{"0001"};
    /** @brief readTimeoutMs. */
    std::uint32_t readTimeoutMs{250U};
    /** @brief writeTimeoutMs. */
    std::uint32_t writeTimeoutMs{1000U};
};

/** @brief Returns true if (@p vid, @p pid) is an Android device already in AOA mode. */
[[nodiscard]] constexpr bool isAoaAccessoryDevice(const std::uint16_t vid,
                                                  const std::uint16_t pid) noexcept
{
    return vid == AoaGoogleVid && (pid == AoaPidAccessory || pid == AoaPidAccessoryAdb);
}

/**
 * @brief Hardware abstraction for an AOA Bulk USB endpoint (enables hardware-free unit tests).
 */
class IUsbAoaEndpoint
{
public:
    virtual ~IUsbAoaEndpoint() = default;

    /** @brief Detect / switch an attached Android device into AOA mode and open Bulk IN/OUT. */
    virtual bool open(const UsbAoaConfig& config) = 0;

    /** @brief Close USB handle and release interface. */
    virtual void close() = 0;

    /** @brief Read up to @p maxBytes from Bulk IN, returning transferred byte count and @ref UsbError status. */
    [[nodiscard]] virtual util::error::IoResult<UsbError> readBulk(std::uint8_t* dst, std::size_t maxBytes, std::uint32_t timeoutMs) = 0;

    /** @brief Write @p len bytes to Bulk OUT. Returns true on full write. */
    virtual bool writeBulk(const std::uint8_t* src, std::size_t len, std::uint32_t timeoutMs) = 0;
};

/**
 * @brief @ref tools::design::ipc::IBridgeTransport over Android Open Accessory (USB Bulk NDJSON).
 */
class UsbAoaTransport final : public tools::design::ipc::IBridgeTransport
{
public:
    /** @brief UsbAoaTransport. */
    explicit UsbAoaTransport(UsbAoaConfig config                       = {},
                             std::unique_ptr<IUsbAoaEndpoint> endpoint = nullptr);
    ~UsbAoaTransport() override;

    UsbAoaTransport(const UsbAoaTransport&)            = delete;
    UsbAoaTransport& operator=(const UsbAoaTransport&) = delete;

    bool open() override;
    void close() override;
    [[nodiscard]] tools::design::ipc::LinkState state() const override;
    bool send(const tools::design::ipc::BridgeMessage& message) override;
    void setMessageHandler(tools::design::ipc::BridgeMessageHandler handler) override;
    void setLinkStateHandler(tools::design::ipc::BridgeLinkStateHandler handler) override;

private:
    void setState(tools::design::ipc::LinkState next);
    void readLoop();

    UsbAoaConfig _config;
    std::unique_ptr<IUsbAoaEndpoint> _endpoint;
    mutable std::mutex _stateMutex;
    tools::design::ipc::LinkState _state{tools::design::ipc::LinkState::Offline};
    tools::design::ipc::BridgeMessageHandler _messageHandler;
    tools::design::ipc::BridgeLinkStateHandler _linkHandler;
    std::mutex _writeMutex;
    std::atomic<bool> _stopRequested{false};
    std::thread _worker;
};

} // namespace protocol::usb
