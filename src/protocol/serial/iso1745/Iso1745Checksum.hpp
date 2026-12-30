/**
 * @file Iso1745Checksum.hpp
 * @brief Standard serial link checksums: CRC-16/ARC (ISO 1745 / STP403) and XOR LRC (ISO 1155).
 */
#pragma once

#include <cstddef>
#include <cstdint>

/** @brief Serial link framing protocols. */
namespace protocol::serial::iso1745
{

/**
 * @brief Compute CRC-16/ARC (polynomial 0xA001, init 0x0000).
 * @note ISO 1745 / STP403 wire format stores the 16-bit value in little-endian (LSB then MSB).
 */
[[nodiscard]] inline std::uint16_t crc16Arc(const std::uint8_t* data, const std::size_t len) noexcept
{
    std::uint16_t crc = 0;
    for (std::size_t i = 0; i < len; ++i)
    {
        crc ^= static_cast<std::uint16_t>(data[i]);
        for (int b = 0; b < 8; ++b)
        {
            if ((crc & 1U) != 0U)
            {
                crc = static_cast<std::uint16_t>((crc >> 1) ^ 0xA001U);
            }
            else
            {
                crc = static_cast<std::uint16_t>(crc >> 1);
            }
        }
    }
    return crc;
}

/** @brief Compute ISO 1155 Longitudinal Redundancy Check (XOR of all bytes). */
[[nodiscard]] inline std::uint8_t lrcXor(const std::uint8_t* data, const std::size_t len) noexcept
{
    std::uint8_t lrc = 0;
    for (std::size_t i = 0; i < len; ++i)
    {
        lrc ^= data[i];
    }
    return lrc;
}

} // namespace protocol::serial::iso1745
