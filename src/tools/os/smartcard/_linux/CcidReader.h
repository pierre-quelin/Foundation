/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file CcidReader.h
 * @brief Linux USB CCID (@c libusb-1.0) implementation of @ref tools::os::smartcard::ISmartCardReader.
 */
#pragma once

#include "tools/os/smartcard/ISmartCardReader.hpp"

#include <cstdint>
#include <string>
#include <vector>

struct libusb_context;
struct libusb_device_handle;

namespace tools::os::smartcard
{

/**
 * @brief Linux USB CCID backend for @ref ISmartCardReader using @c libusb-1.0.
 *
 * Discovers USB interfaces of class @c 0x0B (Smart Card / CCID) and exchanges
 * ISO/IEC 7816-4 APDUs via USB CCID Rev 1.1 Bulk-OUT / Bulk-IN transfers.
 */
class CcidReader final : public ISmartCardReader
{
public:
    CcidReader() = default;
    ~CcidReader() override;

    CcidReader(const CcidReader&)            = delete;
    CcidReader& operator=(const CcidReader&) = delete;

    SmartCardStatus listReaders(std::vector<std::string>& readers) override;
    SmartCardStatus connect(std::string_view readerName,
                            ShareMode shareMode,
                            TransmissionProtocol preferredProtocol) override;
    SmartCardStatus disconnect(ResetDisposition disposition) override;

    [[nodiscard]] bool isConnected() const noexcept override;
    [[nodiscard]] TransmissionProtocol activeProtocol() const noexcept override;
    [[nodiscard]] const std::vector<std::uint8_t>& atr() const noexcept override;

    SmartCardStatus transmit(const std::vector<std::uint8_t>& commandApdu,
                             std::vector<std::uint8_t>& responseApdu) override;

private:
    struct EndpointInfo
    {
        std::string name;
        std::uint8_t bus{0};
        std::uint8_t address{0};
        std::uint8_t interfaceNumber{0};
        std::uint8_t slot{0};
        std::uint8_t bulkOutEp{0};
        std::uint8_t bulkInEp{0};
        std::uint16_t maxPacketOut{64U};
        std::uint16_t maxPacketIn{64U};
    };

    SmartCardStatus ensureContext();
    SmartCardStatus enumerateEndpoints(std::vector<EndpointInfo>& out);
    SmartCardStatus exchangeFrame(const std::vector<std::uint8_t>& tx,
                                  struct CcidResponse& rx);
    std::uint8_t nextSeq() noexcept;

    libusb_context* _context{nullptr};
    libusb_device_handle* _handle{nullptr};
    EndpointInfo _activeEndpoint{};
    std::uint8_t _seq{0};
    bool _connected{false};
    TransmissionProtocol _protocol{TransmissionProtocol::Any};
    std::vector<std::uint8_t> _atr;
};

} // namespace tools::os::smartcard
