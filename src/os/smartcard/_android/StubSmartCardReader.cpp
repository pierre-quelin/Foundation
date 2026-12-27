/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file StubSmartCardReader.cpp
 */

#include "os/smartcard/_android/StubSmartCardReader.h"
#include "os/smartcard/SmartCardReaderFactory.hpp"

namespace os::smartcard
{

SmartCardStatus StubSmartCardReader::listReaders(std::vector<std::string>& readers)
{
    readers.clear();
    return SmartCardStatus::NoService;
}

SmartCardStatus StubSmartCardReader::connect(const std::string_view /*readerName*/,
                                             const ShareMode /*shareMode*/,
                                             const TransmissionProtocol /*preferredProtocol*/)
{
    return SmartCardStatus::NoService;
}

SmartCardStatus StubSmartCardReader::disconnect(const ResetDisposition /*disposition*/)
{
    return SmartCardStatus::Ok;
}

bool StubSmartCardReader::isConnected() const noexcept
{
    return false;
}

TransmissionProtocol StubSmartCardReader::activeProtocol() const noexcept
{
    return TransmissionProtocol::Any;
}

const std::vector<std::uint8_t>& StubSmartCardReader::atr() const noexcept
{
    return _atr;
}

SmartCardStatus StubSmartCardReader::transmit(const std::vector<std::uint8_t>& /*commandApdu*/,
                                              std::vector<std::uint8_t>& responseApdu)
{
    responseApdu.clear();
    return SmartCardStatus::NoService;
}

std::unique_ptr<ISmartCardReader> makeSmartCardReader()
{
    return std::make_unique<StubSmartCardReader>();
}

} // namespace os::smartcard
