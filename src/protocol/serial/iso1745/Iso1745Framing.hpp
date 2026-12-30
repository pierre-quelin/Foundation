/**
 * @file Iso1745Framing.hpp
 * @brief ISO/IEC 1745 (Basic Mode Control Procedures) block framing with DLE transparency and CRC-16/ARC.
 */
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace protocol::serial::iso1745
{

/** @brief ISO/IEC 646 / ISO/IEC 1745 transmission control characters. */
enum class ControlByte : std::uint8_t
{
    Stx = 0x02, ///< Start of Text
    Etx = 0x03, ///< End of Text
    Eot = 0x04, ///< End of Transmission
    Ack = 0x06, ///< Positive Acknowledge
    Dle = 0x10, ///< Data Link Escape
    Dc1 = 0x11, ///< Device Control 1 (Polling)
    Dc2 = 0x12, ///< Device Control 2 (Selecting)
    Nak = 0x15, ///< Negative Acknowledge
    Etb = 0x17, ///< End of Transmission Block (intermediate multi-block terminator)
};

/** @brief toByte. */
[[nodiscard]] constexpr std::uint8_t toByte(const ControlByte c) noexcept
{
    return static_cast<std::uint8_t>(c);
}

/**
 * @brief Stateless ISO/IEC 1745 frame/block encoder & incremental decoder
 *        with DLE byte-stuffing and little-endian CRC-16/ARC.
 */
class Iso1745Framing
{
public:
    /** @brief encodeFrame. */
    [[nodiscard]] static std::vector<std::uint8_t> encodeFrame(
        const std::vector<std::uint8_t>& payload);

    /** @brief Encode one block with explicit @p terminator (Etx or Etb) and optional ETB DLE-stuffing. */
    [[nodiscard]] static std::vector<std::uint8_t> encodeBlock(
        const std::vector<std::uint8_t>& payload,
        std::uint8_t terminator,
        bool stuffEtb);

    /** @brief Split @p payload into ETB-chained blocks when @p etbEnabled and @p maxBlockSize > 0. */
    [[nodiscard]] static std::vector<std::vector<std::uint8_t>> encodeBlocks(
        const std::vector<std::uint8_t>& payload,
        std::size_t maxBlockSize,
        bool etbEnabled);

    /** @return true if a complete valid ETX frame was consumed from @p stream into @p payload. */
    [[nodiscard]] static bool tryDecodeFrame(const std::vector<std::uint8_t>& stream,
                                             std::size_t& consumed,
                                             std::vector<std::uint8_t>& payload);

    /**
     * @brief Decode one ETX or ETB block from @p stream; sets @p terminatorOut to Etx or Etb.
     * @return true if a complete valid block was consumed.
     */
    [[nodiscard]] static bool tryDecodeBlock(const std::vector<std::uint8_t>& stream,
                                             std::size_t& consumed,
                                             std::vector<std::uint8_t>& payload,
                                             std::uint8_t& terminatorOut,
                                             bool etbEnabled);
};

} // namespace protocol::serial::iso1745
