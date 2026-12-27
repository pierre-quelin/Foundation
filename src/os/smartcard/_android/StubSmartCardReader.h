/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file StubSmartCardReader.h
 * @brief Android stub implementation of @ref os::smartcard::ISmartCardReader (no libusb / PC/SC).
 */
#pragma once

#include "os/smartcard/ISmartCardReader.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace os::smartcard
{

/**
 * @brief Android no-op stub backend for @ref ISmartCardReader.
 */
class StubSmartCardReader final : public ISmartCardReader
{
public:
    StubSmartCardReader()           = default;
    ~StubSmartCardReader() override = default;

    StubSmartCardReader(const StubSmartCardReader&)            = delete;
    StubSmartCardReader& operator=(const StubSmartCardReader&) = delete;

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
    std::vector<std::uint8_t> _atr;
};

} // namespace os::smartcard
