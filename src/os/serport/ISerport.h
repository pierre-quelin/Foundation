/**
 * Copyright (c) 2021–2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file ISerport.h
 * @brief Serial port interface
 */
#pragma once

#include "util/chrono/Delay.hpp"
#include "util/error/Result.hpp"

#include <chrono>
#include <cstdint>

/** @brief Platform-independent serial port abstraction, drivers, and EventBus bridge. */
namespace os::serport
{

/** @brief Status codes for serial port operations. */
enum class SerialError : std::uint8_t
{
    None = 0,
    NotOpen,
    Timeout,
    Canceled,
    InvalidParameter,
    NotSupported,
    IoFailure,
};

/**
 * @brief Mode for one modem signal pair (RTS↔CTS or DTR↔DSR).
 *
 * - Off: force local output off; ignore remote input (no TX gating).
 * - Assert: force local output on; ignore remote input (e.g. CSC RTS).
 * - FlowControl: OS-driven handshake both ways (output auto + gate TX on input).
 */
enum class LinePairMode
{
    Off,
    Assert,
    FlowControl
};

/** @brief Requested RTS/CTS and DTR/DSR line modes for @ref os::serport::ISerport. */
struct ModemCtrl
{
    /** @brief rtsCts. */
    LinePairMode rtsCts{LinePairMode::Off};
    /** @brief dtrDsr. */
    LinePairMode dtrDsr{LinePairMode::Off};
};

/** @brief Live levels of the four modem lines (true = asserted / active). */
struct ModemStatus
{
    /** @brief rts. */
    bool rts{false};
    /** @brief cts. */
    bool cts{false};
    /** @brief dtr. */
    bool dtr{false};
    /** @brief dsr. */
    bool dsr{false};
};

/** @brief Platform-independent interface for serial ports and modem control lines. */
class ISerport
{
public:
    /** @brief BitRate. */
    enum class BitRate
    {
        BITRATE_1200   = 1200,
        BITRATE_2400   = 2400,
        BITRATE_4800   = 4800,
        BITRATE_9600   = 9600,
        BITRATE_19200  = 19200,
        BITRATE_38400  = 38400,
        BITRATE_57600  = 57600,
        BITRATE_115200 = 115200
    };

protected:
    /** @brief _bitrate. */
    BitRate _bitrate;

public:
    /** @brief getBitrate. */
    [[nodiscard]] BitRate getBitrate() const { return _bitrate; }
    /** @brief Parity. */
    enum class Parity
    {
        PARITY_NONE,
        PARITY_ODD,
        PARITY_EVEN,
        PARITY_MARK,
        PARITY_SPACE
    };

protected:
    /** @brief _parity. */
    Parity _parity;

public:
    /** @brief getParity. */
    [[nodiscard]] Parity getParity() const { return _parity; }
    /** @brief DataBit. */
    enum class DataBit
    {
        DATABIT_4 = 4,
        DATABIT_5 = 5,
        DATABIT_6 = 6,
        DATABIT_7 = 7,
        DATABIT_8 = 8
    };

protected:
    /** @brief _databit. */
    DataBit _databit;

public:
    /** @brief getDataBit. */
    [[nodiscard]] DataBit getDataBit() const { return _databit; }
    /** @brief StopBit. */
    enum class StopBit
    {
        STOPBIT_1  = 1,
        STOPBIT_2  = 2,
        STOPBIT_15 = 3
    };

protected:
    /** @brief _stopBit. */
    StopBit _stopBit;

public:
    /** @brief getStopBit. */
    [[nodiscard]] StopBit getStopBit() const { return _stopBit; }

    /**
     * @brief Software / legacy flow control.
     * @note Hardware RTS/CTS (and DTR/DSR) is configured via @c setModemCtrl.
     *       @c FLOW_CTRL_HW is kept as an alias that sets @c rtsCts to FlowControl.
     */
    enum class FlowCtrl
    {
        FLOW_CTRL_NONE,
        FLOW_CTRL_XON_XOFF,
        FLOW_CTRL_HW ///< deprecated alias → ModemCtrl.rtsCts = FlowControl
    };

protected:
    /** @brief _flowctrl. */
    FlowCtrl _flowctrl;
    /** @brief _modemCtrl. */
    ModemCtrl _modemCtrl{};

public:
    /** @brief getFlowCtrl. */
    [[nodiscard]] FlowCtrl getFlowCtrl() const { return _flowctrl; }
    /** @brief getModemCtrl. */
    [[nodiscard]] ModemCtrl getModemCtrl() const { return _modemCtrl; }

public:
    virtual ~ISerport() = default;
    ISerport() :
        _bitrate(BitRate::BITRATE_9600),
        _parity(Parity::PARITY_EVEN),
        _databit(DataBit::DATABIT_8),
        _stopBit(StopBit::STOPBIT_1),
        _flowctrl(FlowCtrl::FLOW_CTRL_NONE) {}
    ISerport(const ISerport&)            = delete;
    ISerport& operator=(const ISerport&) = delete;
    ISerport(ISerport&&)                 = delete;
    ISerport& operator=(ISerport&&)      = delete;

    /** @brief read. */
    [[nodiscard]] virtual util::error::IoResult<SerialError> read(char* buffer, unsigned int size)                            = 0;
    /** @brief read. */
    [[nodiscard]] virtual util::error::IoResult<SerialError> read(char* buffer, unsigned int size, util::chrono::Delay delay) = 0;
    /** @brief write. */
    [[nodiscard]] virtual util::error::IoResult<SerialError> write(const char* buffer, unsigned int size)                     = 0;
    /** @brief getNRead. */
    [[nodiscard]] virtual util::error::Result<std::size_t, SerialError> getNRead()                                            = 0;
    /** @brief getNWrite. */
    [[nodiscard]] virtual util::error::Result<std::size_t, SerialError> getNWrite()                                           = 0;
    /** @brief flush. */
    [[nodiscard]] virtual SerialError flush()                                                                                 = 0;
    /** @brief wflush. */
    [[nodiscard]] virtual SerialError wflush()                                                                                = 0;
    /** @brief rflush. */
    [[nodiscard]] virtual SerialError rflush()                                                                                = 0;
    /** @brief cancel. */
    [[nodiscard]] virtual SerialError cancel()                                                                                = 0;
    /** @brief setParams. */
    [[nodiscard]] virtual SerialError setParams(BitRate bRate, DataBit nData, Parity parity, StopBit nStop)                   = 0;
    /** @brief setFlowCtrl. */
    [[nodiscard]] virtual SerialError setFlowCtrl(FlowCtrl flowCtrl)                                                          = 0;
    /** @brief setModemCtrl. */
    [[nodiscard]] virtual SerialError setModemCtrl(const ModemCtrl& modem)                                                    = 0;
    /** @brief getModemStatus. */
    [[nodiscard]] virtual ModemStatus getModemStatus() const                                                                  = 0;
    /** @brief isReady. */
    [[nodiscard]] virtual bool isReady() const                                                                                = 0;
    /** @brief reset. */
    [[nodiscard]] virtual SerialError reset()                                                                                 = 0;
};

} // namespace os::serport
