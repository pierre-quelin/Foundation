/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file CcidProtocol.hpp
 * @brief Pure USB CCID Rev 1.1 frame codec (OS-agnostic, hardware-free testable).
 */
#pragma once

#include "os/smartcard/ISmartCardReader.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

/** @brief Smart-card reader abstraction (PC/SC) and CCID protocol support. */
namespace os::smartcard
{

/** @brief USB CCID Rev 1.1 bulk message types (bMessageType). */
enum class CcidMessageType : std::uint8_t
{
    PcToRdrSetParameters = 0x61U,
    PcToRdrIccPowerOn    = 0x62U,
    PcToRdrIccPowerOff   = 0x63U,
    PcToRdrGetSlotStatus = 0x65U,
    PcToRdrXfrBlock      = 0x6FU,

    RdrToPcDataBlock  = 0x80U,
    RdrToPcSlotStatus = 0x81U,
    RdrToPcParameters = 0x82U,
};

/** @brief Voltage selection for PC_to_RDR_IccPowerOn (bPowerSelect). */
enum class CcidPowerSelect : std::uint8_t
{
    Automatic = 0x00U,
    Volts5_0  = 0x01U,
    Volts3_0  = 0x02U,
    Volts1_8  = 0x03U,
};

/** @brief ICC status bits (bmICCStatus, bits 1..0 of bStatus). */
enum class CcidIccStatus : std::uint8_t
{
    PresentAndActive   = 0x00U,
    PresentAndInactive = 0x01U,
    NoIccPresent       = 0x02U,
};

/** @brief Command status bits (bmCommandStatus, bits 7..6 of bStatus). */
enum class CcidCommandStatus : std::uint8_t
{
    ProcessedNoError = 0x00U,
    Failed           = 0x01U,
    TimeExtension    = 0x02U,
};

/** @brief CCID bProtocolNum values for PC_to_RDR_SetParameters. */
enum class CcidProtocolNum : std::uint8_t
{
    T0 = 0x00U,
    T1 = 0x01U,
};

/** @brief USB CCID specification constants. */
struct CcidConstants
{
    /** @brief HeaderSize. */
    static constexpr std::size_t HeaderSize         = 10U;
    /** @brief UsbClassSmartCard. */
    static constexpr std::uint8_t UsbClassSmartCard = 0x0BU;
    /** @brief DescriptorType. */
    static constexpr std::uint8_t DescriptorType    = 0x21U;
};

/** @brief Parsed RDR_to_PC_* response frame. */
struct CcidResponse
{
    /** @brief messageType. */
    CcidMessageType messageType{CcidMessageType::RdrToPcDataBlock};
    /** @brief slot. */
    std::uint8_t slot{0};
    /** @brief seq. */
    std::uint8_t seq{0};
    /** @brief iccStatus. */
    CcidIccStatus iccStatus{CcidIccStatus::NoIccPresent};
    /** @brief cmdStatus. */
    CcidCommandStatus cmdStatus{CcidCommandStatus::Failed};
    /** @brief error. */
    std::uint8_t error{0};
    /** @brief chainOrClockStatus. */
    std::uint8_t chainOrClockStatus{0};
    /** @brief data. */
    std::vector<std::uint8_t> data;
};

/** @brief Build a 10-byte PC_to_RDR_IccPowerOn frame. */
[[nodiscard]] std::vector<std::uint8_t> buildCcidIccPowerOn(
    std::uint8_t slot,
    std::uint8_t seq,
    CcidPowerSelect power = CcidPowerSelect::Automatic);

/** @brief Build a 10-byte PC_to_RDR_IccPowerOff frame. */
[[nodiscard]] std::vector<std::uint8_t> buildCcidIccPowerOff(std::uint8_t slot, std::uint8_t seq);

/** @brief Build a 10-byte PC_to_RDR_GetSlotStatus frame. */
[[nodiscard]] std::vector<std::uint8_t> buildCcidGetSlotStatus(std::uint8_t slot, std::uint8_t seq);

/** @brief Build a PC_to_RDR_XfrBlock frame carrying an APDU payload. */
[[nodiscard]] std::vector<std::uint8_t> buildCcidXfrBlock(std::uint8_t slot,
                                                          std::uint8_t seq,
                                                          const std::vector<std::uint8_t>& apdu,
                                                          std::uint8_t bwi          = 0U,
                                                          std::uint16_t levelParam = 0U);

/** @brief Build a PC_to_RDR_SetParameters frame with default T=0 or T=1 parameters. */
[[nodiscard]] std::vector<std::uint8_t> buildCcidSetParameters(std::uint8_t slot,
                                                              std::uint8_t seq,
                                                              CcidProtocolNum protocol);

/** @brief Parse a raw RDR_to_PC_* frame into @p out. Returns false if malformed or truncated. */
[[nodiscard]] bool parseCcidResponse(const std::vector<std::uint8_t>& raw, CcidResponse& out);

/**
 * @brief Infer the default ISO/IEC 7816-3 transmission protocol (T=0 or T=1) from an ATR.
 *
 * Inspects T0 and TD1 (when present) per ISO/IEC 7816-3 §8.2.2; defaults to T=0
 * when no TD1 is advertised.
 */
[[nodiscard]] TransmissionProtocol inferProtocolFromAtr(
    const std::vector<std::uint8_t>& atr) noexcept;

} // namespace os::smartcard
