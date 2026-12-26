/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file ISmartCardReader.hpp
 * @brief OS-agnostic ISO/IEC 7816-3/4 & PC/SC smart card reader interface.
 */
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace os::smartcard
{

/** @brief ISO/IEC 7816-3 transmission protocol negotiated with the ICC. */
enum class TransmissionProtocol : std::uint8_t
{
    Any = 0,
    T0  = 1,
    T1  = 2,
};

/** @brief PC/SC reader share mode upon connection. */
enum class ShareMode : std::uint8_t
{
    Shared    = 0,
    Exclusive = 1,
    Direct    = 2,
};

/** @brief Disposition applied when disconnecting from the ICC. */
enum class ResetDisposition : std::uint8_t
{
    Leave   = 0,
    Reset   = 1,
    Unpower = 2,
};

/** @brief Status returned by @ref os::smartcard::ISmartCardReader operations. */
enum class SmartCardStatus : int
{
    Ok               = 0,
    NoService        = -1,
    NoReaders        = -2,
    ReaderNotFound   = -3,
    NoCard           = -4,
    SharingViolation = -5,
    ProtocolMismatch = -6,
    TransmitFailed   = -7,
    InvalidArgument  = -8,
};

/**
 * @brief Standard OS-agnostic interface for an ISO/IEC 7816-3/4 smart card reader (PC/SC, CCID).
 *
 * Exchanges raw ISO 7816-4 APDU byte buffers (command -> response + SW1-SW2) to remain
 * decoupled from upper-layer business/ticketing stacks.
 */
class ISmartCardReader
{
public:
    virtual ~ISmartCardReader() = default;

    /** @brief Enumerate available smart card reader names on the host. */
    virtual SmartCardStatus listReaders(std::vector<std::string>& readers) = 0;

    /** @brief Connect to @p readerName and power up / negotiate protocol with the ICC. */
    virtual SmartCardStatus connect(std::string_view readerName,
                                    ShareMode shareMode,
                                    TransmissionProtocol preferredProtocol) = 0;

    /** @brief Disconnect from the current ICC applying @p disposition. */
    virtual SmartCardStatus disconnect(ResetDisposition disposition) = 0;

    /** @brief True when currently connected to an ICC. */
    [[nodiscard]] virtual bool isConnected() const noexcept = 0;

    /** @brief Active negotiated transmission protocol (T=0 or T=1). */
    [[nodiscard]] virtual TransmissionProtocol activeProtocol() const noexcept = 0;

    /** @brief Answer-To-Reset (ATR) bytes retrieved after connection. */
    [[nodiscard]] virtual const std::vector<std::uint8_t>& atr() const noexcept = 0;

    /** @brief Transmit a raw ISO/IEC 7816-4 command APDU and return raw response bytes (data + SW1-SW2). */
    virtual SmartCardStatus transmit(const std::vector<std::uint8_t>& commandApdu,
                                     std::vector<std::uint8_t>& responseApdu) = 0;
};

} // namespace os::smartcard
