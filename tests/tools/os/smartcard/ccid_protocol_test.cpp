/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file ccid_protocol_test.cpp
 * @brief Hardware-free unit tests for USB CCID Rev 1.1 frame codec.
 */
#include <boost/test/unit_test.hpp>

#include "tools/os/smartcard/CcidProtocol.hpp"

#include <cstdint>
#include <vector>

using namespace tools::os::smartcard;

BOOST_AUTO_TEST_SUITE(ccid_protocol_suite)

BOOST_AUTO_TEST_CASE(build_power_on_and_off_and_slot_status)
{
    const auto powerOn = buildCcidIccPowerOn(1U, 0x0AU, CcidPowerSelect::Volts3_0);
    BOOST_REQUIRE_EQUAL(powerOn.size(), CcidConstants::HeaderSize);
    BOOST_CHECK_EQUAL(powerOn[0], static_cast<std::uint8_t>(CcidMessageType::PcToRdrIccPowerOn));
    BOOST_CHECK_EQUAL(powerOn[1], 0U);
    BOOST_CHECK_EQUAL(powerOn[5], 1U);
    BOOST_CHECK_EQUAL(powerOn[6], 0x0AU);
    BOOST_CHECK_EQUAL(powerOn[7], static_cast<std::uint8_t>(CcidPowerSelect::Volts3_0));

    const auto powerOff = buildCcidIccPowerOff(0U, 0x0BU);
    BOOST_REQUIRE_EQUAL(powerOff.size(), CcidConstants::HeaderSize);
    BOOST_CHECK_EQUAL(powerOff[0], static_cast<std::uint8_t>(CcidMessageType::PcToRdrIccPowerOff));
    BOOST_CHECK_EQUAL(powerOff[6], 0x0BU);

    const auto status = buildCcidGetSlotStatus(2U, 0x0CU);
    BOOST_REQUIRE_EQUAL(status.size(), CcidConstants::HeaderSize);
    BOOST_CHECK_EQUAL(status[0],
                      static_cast<std::uint8_t>(CcidMessageType::PcToRdrGetSlotStatus));
    BOOST_CHECK_EQUAL(status[5], 2U);
}

BOOST_AUTO_TEST_CASE(build_xfr_block_and_set_parameters)
{
    const std::vector<std::uint8_t> apdu{0x00U, 0x84U, 0x00U, 0x00U, 0x08U};
    const auto xfr = buildCcidXfrBlock(0U, 0x22U, apdu, 0x04U, 0x0000U);

    BOOST_REQUIRE_EQUAL(xfr.size(), CcidConstants::HeaderSize + apdu.size());
    BOOST_CHECK_EQUAL(xfr[0], static_cast<std::uint8_t>(CcidMessageType::PcToRdrXfrBlock));
    BOOST_CHECK_EQUAL(xfr[1], 5U);
    BOOST_CHECK_EQUAL(xfr[2], 0U);
    BOOST_CHECK_EQUAL(xfr[5], 0U);
    BOOST_CHECK_EQUAL(xfr[6], 0x22U);
    BOOST_CHECK_EQUAL(xfr[7], 0x04U);
    BOOST_CHECK((std::vector<std::uint8_t>(xfr.begin() + 10, xfr.end()) == apdu));

    const auto paramsT0 = buildCcidSetParameters(0U, 0x01U, CcidProtocolNum::T0);
    BOOST_REQUIRE_EQUAL(paramsT0.size(), CcidConstants::HeaderSize + 5U);
    BOOST_CHECK_EQUAL(paramsT0[7], static_cast<std::uint8_t>(CcidProtocolNum::T0));

    const auto paramsT1 = buildCcidSetParameters(0U, 0x02U, CcidProtocolNum::T1);
    BOOST_REQUIRE_EQUAL(paramsT1.size(), CcidConstants::HeaderSize + 7U);
    BOOST_CHECK_EQUAL(paramsT1[7], static_cast<std::uint8_t>(CcidProtocolNum::T1));
}

BOOST_AUTO_TEST_CASE(parse_data_block_and_time_extension_and_reject_truncated)
{
    const std::vector<std::uint8_t> validRaw{
        0x80U,
        0x04U, 0x00U, 0x00U, 0x00U,
        0x00U,
        0x15U,
        0x00U,
        0x00U,
        0x00U,
        0xAAU, 0xBBU, 0x90U, 0x00U,
    };

    CcidResponse rsp{};
    BOOST_REQUIRE(parseCcidResponse(validRaw, rsp));
    BOOST_CHECK(rsp.messageType == CcidMessageType::RdrToPcDataBlock);
    BOOST_CHECK_EQUAL(rsp.seq, 0x15U);
    BOOST_CHECK(rsp.iccStatus == CcidIccStatus::PresentAndActive);
    BOOST_CHECK(rsp.cmdStatus == CcidCommandStatus::ProcessedNoError);
    BOOST_CHECK((rsp.data == std::vector<std::uint8_t>{0xAAU, 0xBBU, 0x90U, 0x00U}));

    const std::vector<std::uint8_t> wtxRaw{
        0x80U, 0x00U, 0x00U, 0x00U, 0x00U, 0x01U, 0x16U, 0x82U, 0x01U, 0x00U,
    };
    BOOST_REQUIRE(parseCcidResponse(wtxRaw, rsp));
    BOOST_CHECK(rsp.cmdStatus == CcidCommandStatus::TimeExtension);
    BOOST_CHECK(rsp.iccStatus == CcidIccStatus::NoIccPresent);

    BOOST_CHECK(!parseCcidResponse({0x80U, 0x00U, 0x00U}, rsp));
    BOOST_CHECK(!parseCcidResponse(
        {0x80U, 0x04U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x90U}, rsp));
}

BOOST_AUTO_TEST_CASE(infer_protocol_from_atr_t0_and_t1)
{
    const std::vector<std::uint8_t> atrT0{0x3BU, 0x14U, 0x18U, 0x43U, 0x41U, 0x4CU, 0x59U};
    BOOST_CHECK(inferProtocolFromAtr(atrT0) == TransmissionProtocol::T0);

    const std::vector<std::uint8_t> atrT1{0x3BU, 0x80U, 0x81U, 0x01U, 0x76U};
    BOOST_CHECK(inferProtocolFromAtr(atrT1) == TransmissionProtocol::T1);

    const std::vector<std::uint8_t> atrT1WithTaTb{0x3BU, 0xB0U, 0x18U, 0x00U, 0x01U};
    BOOST_CHECK(inferProtocolFromAtr(atrT1WithTaTb) == TransmissionProtocol::T1);
}

BOOST_AUTO_TEST_CASE(ccid_rejects_inconsistent_dwlength_and_detects_bseq_mismatch)
{
    CcidResponse rsp{};

    const std::vector<std::uint8_t> overflowFrame{
        0x80U, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0x00U, 0x20U, 0x00U, 0x00U, 0x00U, 0x90U, 0x00U,
    };
    BOOST_CHECK(!parseCcidResponse(overflowFrame, rsp));

    const std::vector<std::uint8_t> staleSeqFrame{
        0x80U, 0x02U, 0x00U, 0x00U, 0x00U, 0x00U, 0x20U, 0x00U, 0x00U, 0x00U, 0x90U, 0x00U,
    };
    BOOST_REQUIRE(parseCcidResponse(staleSeqFrame, rsp));
    BOOST_CHECK_NE(rsp.seq, static_cast<std::uint8_t>(0x21U));
}

BOOST_AUTO_TEST_SUITE_END()
