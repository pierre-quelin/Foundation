/**
 * @file iso1745_protocol_test.cpp
 * @brief Unit tests for protocol::serial::iso1745 (Iso1745Checksum, Iso1745Framing).
 */

#include <boost/test/unit_test.hpp>

#include "protocol/serial/iso1745/Iso1745Checksum.hpp"
#include "protocol/serial/iso1745/Iso1745Framing.hpp"

#include <algorithm>
#include <vector>

using namespace protocol::serial::iso1745;

BOOST_AUTO_TEST_SUITE(iso1745_protocol_suite)

BOOST_AUTO_TEST_CASE(checksums_crc16_arc_and_lrc_xor)
{
    const std::uint8_t empty = 0;
    BOOST_CHECK_EQUAL(crc16Arc(&empty, 0), 0x0000U);

    const std::vector<std::uint8_t> vec{'1', '2', '3', '4', '5', '6', '7', '8', '9'};
    BOOST_CHECK_EQUAL(crc16Arc(vec.data(), vec.size()), 0xBB3DU);

    const std::vector<std::uint8_t> lrcVec{0x01, 0x02, 0x03, 0xFF};
    BOOST_CHECK_EQUAL(lrcXor(lrcVec.data(), lrcVec.size()), 0xFFU);
}

BOOST_AUTO_TEST_CASE(iso1745_framing_roundtrip_stuffing_and_etb)
{
    const std::vector<std::uint8_t> payload{
        0x11, toByte(ControlByte::Dle), toByte(ControlByte::Etx), toByte(ControlByte::Etb), 0x22};
    const auto blocks = Iso1745Framing::encodeBlocks(payload, 3U, true);
    BOOST_REQUIRE_EQUAL(blocks.size(), 2U);

    std::vector<std::uint8_t> concatenated;
    for (const auto& b : blocks)
    {
        concatenated.insert(concatenated.end(), b.begin(), b.end());
    }

    // Feed 2 bytes at a time to verify incremental decoding across partial chunks
    std::vector<std::uint8_t> stream;
    std::vector<std::uint8_t> reassembled;
    for (std::size_t off = 0; off < concatenated.size(); off += 2U)
    {
        const auto end = std::min(concatenated.size(), off + 2U);
        stream.insert(stream.end(),
                      concatenated.begin() + static_cast<std::ptrdiff_t>(off),
                      concatenated.begin() + static_cast<std::ptrdiff_t>(end));
        for (;;)
        {
            std::size_t consumed = 0;
            std::vector<std::uint8_t> out;
            std::uint8_t term = 0;
            if (!Iso1745Framing::tryDecodeBlock(stream, consumed, out, term, true))
            {
                break;
            }
            stream.erase(stream.begin(), stream.begin() + static_cast<std::ptrdiff_t>(consumed));
            reassembled.insert(reassembled.end(), out.begin(), out.end());
        }
    }
    BOOST_CHECK(stream.empty());
    BOOST_CHECK(reassembled == payload);
}

BOOST_AUTO_TEST_SUITE_END()
