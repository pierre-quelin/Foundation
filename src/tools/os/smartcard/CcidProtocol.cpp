/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file CcidProtocol.cpp
 */

#include "tools/os/smartcard/CcidProtocol.hpp"

#include <algorithm>
#include <array>

namespace tools::os::smartcard
{

namespace
{

void writeLe32(std::vector<std::uint8_t>& buf, const std::size_t offset, const std::uint32_t value)
{
    buf[offset]      = static_cast<std::uint8_t>(value & 0xFFU);
    buf[offset + 1U] = static_cast<std::uint8_t>((value >> 8U) & 0xFFU);
    buf[offset + 2U] = static_cast<std::uint8_t>((value >> 16U) & 0xFFU);
    buf[offset + 3U] = static_cast<std::uint8_t>((value >> 24U) & 0xFFU);
}

[[nodiscard]] std::uint32_t readLe32(const std::vector<std::uint8_t>& buf, const std::size_t offset)
{
    return static_cast<std::uint32_t>(buf[offset]) |
           (static_cast<std::uint32_t>(buf[offset + 1U]) << 8U) |
           (static_cast<std::uint32_t>(buf[offset + 2U]) << 16U) |
           (static_cast<std::uint32_t>(buf[offset + 3U]) << 24U);
}

[[nodiscard]] std::vector<std::uint8_t> makeHeader(const CcidMessageType type,
                                                   const std::uint32_t length,
                                                   const std::uint8_t slot,
                                                   const std::uint8_t seq,
                                                   const std::uint8_t b0,
                                                   const std::uint8_t b1,
                                                   const std::uint8_t b2)
{
    std::vector<std::uint8_t> frame(CcidConstants::HeaderSize + length, 0U);
    frame[0] = static_cast<std::uint8_t>(type);
    writeLe32(frame, 1U, length);
    frame[5] = slot;
    frame[6] = seq;
    frame[7] = b0;
    frame[8] = b1;
    frame[9] = b2;
    return frame;
}

} // namespace

std::vector<std::uint8_t> buildCcidIccPowerOn(const std::uint8_t slot,
                                              const std::uint8_t seq,
                                              const CcidPowerSelect power)
{
    return makeHeader(CcidMessageType::PcToRdrIccPowerOn,
                      0U,
                      slot,
                      seq,
                      static_cast<std::uint8_t>(power),
                      0U,
                      0U);
}

std::vector<std::uint8_t> buildCcidIccPowerOff(const std::uint8_t slot, const std::uint8_t seq)
{
    return makeHeader(CcidMessageType::PcToRdrIccPowerOff, 0U, slot, seq, 0U, 0U, 0U);
}

std::vector<std::uint8_t> buildCcidGetSlotStatus(const std::uint8_t slot, const std::uint8_t seq)
{
    return makeHeader(CcidMessageType::PcToRdrGetSlotStatus, 0U, slot, seq, 0U, 0U, 0U);
}

std::vector<std::uint8_t> buildCcidXfrBlock(const std::uint8_t slot,
                                            const std::uint8_t seq,
                                            const std::vector<std::uint8_t>& apdu,
                                            const std::uint8_t bwi,
                                            const std::uint16_t levelParam)
{
    const auto len = static_cast<std::uint32_t>(apdu.size());
    auto frame     = makeHeader(CcidMessageType::PcToRdrXfrBlock,
                            len,
                            slot,
                            seq,
                            bwi,
                            static_cast<std::uint8_t>(levelParam & 0xFFU),
                            static_cast<std::uint8_t>((levelParam >> 8U) & 0xFFU));
    std::copy(apdu.begin(), apdu.end(), frame.begin() + CcidConstants::HeaderSize);
    return frame;
}

std::vector<std::uint8_t> buildCcidSetParameters(const std::uint8_t slot,
                                                const std::uint8_t seq,
                                                const CcidProtocolNum protocol)
{
    if (protocol == CcidProtocolNum::T1)
    {
        static constexpr std::array<std::uint8_t, 7> T1Defaults{
            0x11U, 0x10U, 0x00U, 0x4DU, 0x00U, 0xFEU, 0x00U,
        };
        auto frame = makeHeader(CcidMessageType::PcToRdrSetParameters,
                                static_cast<std::uint32_t>(T1Defaults.size()),
                                slot,
                                seq,
                                static_cast<std::uint8_t>(CcidProtocolNum::T1),
                                0U,
                                0U);
        std::copy(T1Defaults.begin(), T1Defaults.end(), frame.begin() + CcidConstants::HeaderSize);
        return frame;
    }

    static constexpr std::array<std::uint8_t, 5> T0Defaults{
        0x11U, 0x00U, 0x00U, 0x0AU, 0x00U,
    };
    auto frame = makeHeader(CcidMessageType::PcToRdrSetParameters,
                            static_cast<std::uint32_t>(T0Defaults.size()),
                            slot,
                            seq,
                            static_cast<std::uint8_t>(CcidProtocolNum::T0),
                            0U,
                            0U);
    std::copy(T0Defaults.begin(), T0Defaults.end(), frame.begin() + CcidConstants::HeaderSize);
    return frame;
}

bool parseCcidResponse(const std::vector<std::uint8_t>& raw, CcidResponse& out)
{
    if (raw.size() < CcidConstants::HeaderSize)
    {
        return false;
    }

    const std::uint32_t dwLength = readLe32(raw, 1U);
    if (raw.size() < CcidConstants::HeaderSize + static_cast<std::size_t>(dwLength))
    {
        return false;
    }

    out.messageType        = static_cast<CcidMessageType>(raw[0]);
    out.slot               = raw[5];
    out.seq                = raw[6];
    out.iccStatus          = static_cast<CcidIccStatus>(raw[7] & 0x03U);
    out.cmdStatus          = static_cast<CcidCommandStatus>((raw[7] >> 6U) & 0x03U);
    out.error              = raw[8];
    out.chainOrClockStatus = raw[9];
    out.data.assign(raw.begin() + CcidConstants::HeaderSize,
                    raw.begin() + CcidConstants::HeaderSize + static_cast<std::ptrdiff_t>(dwLength));
    return true;
}

TransmissionProtocol inferProtocolFromAtr(const std::vector<std::uint8_t>& atr) noexcept
{
    if (atr.size() < 2U)
    {
        return TransmissionProtocol::T0;
    }

    const std::uint8_t t0 = atr[1];
    std::size_t idx       = 2U;

    for (std::uint8_t bit = 0x10U; bit <= 0x40U; bit = static_cast<std::uint8_t>(bit << 1U))
    {
        if ((t0 & bit) != 0U)
        {
            ++idx;
        }
    }

    if ((t0 & 0x80U) != 0U && idx < atr.size())
    {
        const std::uint8_t proto = static_cast<std::uint8_t>(atr[idx] & 0x0FU);
        if (proto == 1U)
        {
            return TransmissionProtocol::T1;
        }
    }
    return TransmissionProtocol::T0;
}

} // namespace tools::os::smartcard
