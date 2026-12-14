/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file WinSCardReader.cpp
 */

#include "tools/os/smartcard/_windows/WinSCardReader.h"
#include "tools/os/smartcard/SmartCardReaderFactory.hpp"

#include <algorithm>
#include <array>

namespace tools::os::smartcard
{

namespace
{

constexpr DWORD MaxAtrLen    = 64;
constexpr DWORD MaxRxApduLen = 264; // 256 data + 2 SW + headroom

DWORD toWinShareMode(const ShareMode mode) noexcept
{
    switch (mode)
    {
    case ShareMode::Shared:
        return SCARD_SHARE_SHARED;
    case ShareMode::Exclusive:
        return SCARD_SHARE_EXCLUSIVE;
    case ShareMode::Direct:
        return SCARD_SHARE_DIRECT;
    }
    return SCARD_SHARE_SHARED;
}

DWORD toWinProtocol(const TransmissionProtocol protocol) noexcept
{
    switch (protocol)
    {
    case TransmissionProtocol::Any:
        return SCARD_PROTOCOL_T0 | SCARD_PROTOCOL_T1;
    case TransmissionProtocol::T0:
        return SCARD_PROTOCOL_T0;
    case TransmissionProtocol::T1:
        return SCARD_PROTOCOL_T1;
    }
    return SCARD_PROTOCOL_T0 | SCARD_PROTOCOL_T1;
}

DWORD toWinDisposition(const ResetDisposition disposition) noexcept
{
    switch (disposition)
    {
    case ResetDisposition::Leave:
        return SCARD_LEAVE_CARD;
    case ResetDisposition::Reset:
        return SCARD_RESET_CARD;
    case ResetDisposition::Unpower:
        return SCARD_UNPOWER_CARD;
    }
    return SCARD_LEAVE_CARD;
}

TransmissionProtocol fromWinProtocol(const DWORD raw) noexcept
{
    if (raw == SCARD_PROTOCOL_T0)
    {
        return TransmissionProtocol::T0;
    }
    if (raw == SCARD_PROTOCOL_T1)
    {
        return TransmissionProtocol::T1;
    }
    return TransmissionProtocol::Any;
}

} // namespace

WinSCardReader::~WinSCardReader()
{
    if (_card != 0)
    {
        (void)SCardDisconnect(_card, SCARD_LEAVE_CARD);
        _card = 0;
    }
    if (_context != 0)
    {
        (void)SCardReleaseContext(_context);
        _context = 0;
    }
}

SmartCardStatus WinSCardReader::mapError(const LONG scStatus) noexcept
{
    switch (scStatus)
    {
    case SCARD_S_SUCCESS:
        return SmartCardStatus::Ok;
    case SCARD_E_NO_SERVICE:
    case SCARD_E_SERVICE_STOPPED:
        return SmartCardStatus::NoService;
    case SCARD_E_NO_READERS_AVAILABLE:
        return SmartCardStatus::NoReaders;
    case SCARD_E_UNKNOWN_READER:
        return SmartCardStatus::ReaderNotFound;
    case SCARD_E_NO_SMARTCARD:
    case SCARD_W_REMOVED_CARD:
        return SmartCardStatus::NoCard;
    case SCARD_E_SHARING_VIOLATION:
        return SmartCardStatus::SharingViolation;
    case SCARD_E_PROTO_MISMATCH:
        return SmartCardStatus::ProtocolMismatch;
    case SCARD_E_INVALID_PARAMETER:
        return SmartCardStatus::InvalidArgument;
    default:
        return SmartCardStatus::TransmitFailed;
    }
}

SmartCardStatus WinSCardReader::ensureContext()
{
    if (_context != 0)
    {
        return SmartCardStatus::Ok;
    }
    const LONG rc = SCardEstablishContext(SCARD_SCOPE_USER, nullptr, nullptr, &_context);
    if (rc != SCARD_S_SUCCESS)
    {
        _context = 0;
        return mapError(rc);
    }
    return SmartCardStatus::Ok;
}

SmartCardStatus WinSCardReader::listReaders(std::vector<std::string>& readers)
{
    readers.clear();
    const auto ctxStatus = ensureContext();
    if (ctxStatus != SmartCardStatus::Ok)
    {
        return ctxStatus;
    }

    DWORD bufLen = 0;
    LONG rc      = SCardListReadersA(_context, nullptr, nullptr, &bufLen);
    if (rc == SCARD_E_NO_READERS_AVAILABLE)
    {
        return SmartCardStatus::Ok;
    }
    if (rc != SCARD_S_SUCCESS || bufLen == 0)
    {
        return mapError(rc);
    }

    std::vector<char> multiSz(bufLen, '\0');
    rc = SCardListReadersA(_context, nullptr, multiSz.data(), &bufLen);
    if (rc != SCARD_S_SUCCESS)
    {
        return mapError(rc);
    }

    const char* p = multiSz.data();
    while (*p != '\0')
    {
        readers.emplace_back(p);
        p += readers.back().size() + 1U;
    }
    return SmartCardStatus::Ok;
}

SmartCardStatus WinSCardReader::connect(const std::string_view readerName,
                                        const ShareMode shareMode,
                                        const TransmissionProtocol preferredProtocol)
{
    if (readerName.empty())
    {
        return SmartCardStatus::InvalidArgument;
    }

    if (_card != 0)
    {
        (void)disconnect(ResetDisposition::Leave);
    }

    const auto ctxStatus = ensureContext();
    if (ctxStatus != SmartCardStatus::Ok)
    {
        return ctxStatus;
    }

    const std::string name(readerName);
    const LONG rc = SCardConnectA(_context,
                                  name.c_str(),
                                  toWinShareMode(shareMode),
                                  toWinProtocol(preferredProtocol),
                                  &_card,
                                  &_activeProtocol);
    if (rc != SCARD_S_SUCCESS)
    {
        _card           = 0;
        _activeProtocol = 0;
        _protocol       = TransmissionProtocol::Any;
        _atr.clear();
        return mapError(rc);
    }

    _protocol = fromWinProtocol(_activeProtocol);

    std::array<char, 256> readerBuf{};
    DWORD readerLen = static_cast<DWORD>(readerBuf.size());
    DWORD state     = 0;
    DWORD proto     = 0;
    std::array<BYTE, MaxAtrLen> atrBuf{};
    DWORD atrLen = static_cast<DWORD>(atrBuf.size());
    if (SCardStatusA(_card, readerBuf.data(), &readerLen, &state, &proto, atrBuf.data(), &atrLen) ==
        SCARD_S_SUCCESS)
    {
        _atr.assign(atrBuf.begin(), atrBuf.begin() + std::min<DWORD>(atrLen, MaxAtrLen));
    }
    else
    {
        _atr.clear();
    }

    return SmartCardStatus::Ok;
}

SmartCardStatus WinSCardReader::disconnect(const ResetDisposition disposition)
{
    if (_card == 0)
    {
        return SmartCardStatus::Ok;
    }

    const LONG rc = SCardDisconnect(_card, toWinDisposition(disposition));
    _card           = 0;
    _activeProtocol = 0;
    _protocol       = TransmissionProtocol::Any;
    _atr.clear();
    return mapError(rc);
}

bool WinSCardReader::isConnected() const noexcept
{
    return _card != 0;
}

TransmissionProtocol WinSCardReader::activeProtocol() const noexcept
{
    return _protocol;
}

const std::vector<std::uint8_t>& WinSCardReader::atr() const noexcept
{
    return _atr;
}

SmartCardStatus WinSCardReader::transmit(const std::vector<std::uint8_t>& commandApdu,
                                         std::vector<std::uint8_t>& responseApdu)
{
    responseApdu.clear();
    if (_card == 0)
    {
        return SmartCardStatus::NoCard;
    }
    if (commandApdu.empty())
    {
        return SmartCardStatus::InvalidArgument;
    }

    const SCARD_IO_REQUEST* pci =
        (_activeProtocol == SCARD_PROTOCOL_T1) ? SCARD_PCI_T1 : SCARD_PCI_T0;

    std::vector<BYTE> rxBuf(MaxRxApduLen, 0);
    DWORD rxLen = static_cast<DWORD>(rxBuf.size());

    const LONG rc = SCardTransmit(_card,
                                  pci,
                                  commandApdu.data(),
                                  static_cast<DWORD>(commandApdu.size()),
                                  nullptr,
                                  rxBuf.data(),
                                  &rxLen);
    if (rc != SCARD_S_SUCCESS || rxLen < 2U)
    {
        return rc != SCARD_S_SUCCESS ? mapError(rc) : SmartCardStatus::TransmitFailed;
    }

    responseApdu.assign(rxBuf.begin(), rxBuf.begin() + rxLen);
    return SmartCardStatus::Ok;
}

std::unique_ptr<ISmartCardReader> makeSmartCardReader()
{
    return std::make_unique<WinSCardReader>();
}

} // namespace tools::os::smartcard
