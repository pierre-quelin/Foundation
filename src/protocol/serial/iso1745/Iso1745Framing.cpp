/**
 * @file Iso1745Framing.cpp
 */

#include "protocol/serial/iso1745/Iso1745Framing.hpp"

#include "protocol/serial/iso1745/Iso1745Checksum.hpp"

namespace protocol::serial::iso1745
{

std::vector<std::uint8_t> Iso1745Framing::encodeBlock(const std::vector<std::uint8_t>& payload,
                                                      const std::uint8_t terminator,
                                                      const bool stuffEtb)
{
    std::vector<std::uint8_t> forCrc = payload;
    forCrc.push_back(terminator);
    const std::uint16_t crc = crc16Arc(forCrc.data(), forCrc.size());

    std::vector<std::uint8_t> frame;
    frame.reserve(payload.size() * 2U + 4U);
    frame.push_back(toByte(ControlByte::Stx));
    for (const auto b : payload)
    {
        if (b == toByte(ControlByte::Etx) || b == toByte(ControlByte::Dle) ||
            (stuffEtb && b == toByte(ControlByte::Etb)))
        {
            frame.push_back(toByte(ControlByte::Dle));
        }
        frame.push_back(b);
    }
    frame.push_back(terminator);
    frame.push_back(static_cast<std::uint8_t>(crc & 0xFFU));
    frame.push_back(static_cast<std::uint8_t>((crc >> 8U) & 0xFFU));
    return frame;
}

std::vector<std::vector<std::uint8_t>> Iso1745Framing::encodeBlocks(
    const std::vector<std::uint8_t>& payload,
    const std::size_t maxBlockSize,
    const bool etbEnabled)
{
    std::vector<std::vector<std::uint8_t>> blocks;
    if (!etbEnabled || maxBlockSize == 0U || payload.size() <= maxBlockSize)
    {
        blocks.push_back(encodeBlock(payload, toByte(ControlByte::Etx), etbEnabled));
        return blocks;
    }

    std::size_t offset = 0U;
    while (offset < payload.size())
    {
        const std::size_t remaining = payload.size() - offset;
        const bool isLast           = remaining <= maxBlockSize;
        const std::size_t chunkLen  = isLast ? remaining : maxBlockSize;
        std::vector<std::uint8_t> chunk(payload.begin() + static_cast<std::ptrdiff_t>(offset),
                                        payload.begin() +
                                            static_cast<std::ptrdiff_t>(offset + chunkLen));
        blocks.push_back(encodeBlock(
            chunk,
            isLast ? toByte(ControlByte::Etx) : toByte(ControlByte::Etb),
            true));
        offset += chunkLen;
    }
    return blocks;
}

std::vector<std::uint8_t> Iso1745Framing::encodeFrame(const std::vector<std::uint8_t>& payload)
{
    return encodeBlock(payload, toByte(ControlByte::Etx), false);
}

bool Iso1745Framing::tryDecodeBlock(const std::vector<std::uint8_t>& stream,
                                    std::size_t& consumed,
                                    std::vector<std::uint8_t>& payload,
                                    std::uint8_t& terminatorOut,
                                    const bool etbEnabled)
{
    consumed      = 0;
    terminatorOut = 0;
    payload.clear();

    std::size_t i = 0;
    while (i < stream.size() && stream[i] != toByte(ControlByte::Stx))
    {
        ++i;
    }
    if (i >= stream.size())
    {
        return false;
    }
    ++i; // skip STX

    std::vector<std::uint8_t> raw;
    bool escaped = false;
    for (; i < stream.size(); ++i)
    {
        const auto b = stream[i];
        if (escaped)
        {
            raw.push_back(b);
            escaped = false;
            continue;
        }
        if (b == toByte(ControlByte::Dle))
        {
            escaped = true;
            continue;
        }
        if (b == toByte(ControlByte::Etx) ||
            (etbEnabled && b == toByte(ControlByte::Etb)))
        {
            if (i + 2U >= stream.size())
            {
                return false; // need CRC
            }
            const auto crcLo = stream[i + 1U];
            const auto crcHi = stream[i + 2U];
            std::vector<std::uint8_t> forCrc = raw;
            forCrc.push_back(b);
            const std::uint16_t expect = crc16Arc(forCrc.data(), forCrc.size());
            const std::uint16_t got =
                static_cast<std::uint16_t>((static_cast<std::uint16_t>(crcHi) << 8U) | crcLo);
            if (expect != got)
            {
                return false;
            }
            payload       = std::move(raw);
            terminatorOut = b;
            consumed      = i + 3U;
            return true;
        }
        raw.push_back(b);
    }
    return false;
}

bool Iso1745Framing::tryDecodeFrame(const std::vector<std::uint8_t>& stream,
                                    std::size_t& consumed,
                                    std::vector<std::uint8_t>& payload)
{
    std::uint8_t term = 0;
    return tryDecodeBlock(stream, consumed, payload, term, false);
}

} // namespace protocol::serial::iso1745
