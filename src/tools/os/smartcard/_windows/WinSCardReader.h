/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file WinSCardReader.h
 * @brief Windows PC/SC (@c WinSCard) implementation of @ref tools::os::smartcard::ISmartCardReader.
 */
#pragma once

#include "tools/os/smartcard/ISmartCardReader.hpp"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <winscard.h>

#include <cstdint>
#include <string>
#include <vector>

namespace tools::os::smartcard
{

/**
 * @brief Windows @c WinSCard backend for @ref ISmartCardReader.
 *
 * Uses the native Windows Smart Card API (@c winscard.lib) with zero external
 * third-party dependencies.
 */
class WinSCardReader final : public ISmartCardReader
{
public:
    WinSCardReader() = default;
    ~WinSCardReader() override;

    WinSCardReader(const WinSCardReader&)            = delete;
    WinSCardReader& operator=(const WinSCardReader&) = delete;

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
    SmartCardStatus ensureContext();
    static SmartCardStatus mapError(LONG scStatus) noexcept;

    SCARDCONTEXT _context{0};
    SCARDHANDLE _card{0};
    DWORD _activeProtocol{0};
    TransmissionProtocol _protocol{TransmissionProtocol::Any};
    std::vector<std::uint8_t> _atr;
};

} // namespace tools::os::smartcard
