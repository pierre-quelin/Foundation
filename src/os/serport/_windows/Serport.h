/**
 * Copyright (c) 2021–2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file Serport.h
 * @brief Serial port driver using the serial ports of a Windows PC.
 */
#pragma once

// windows.h before ISerport.h so PARITY_* #undef in ISerport.h takes effect.
// clang-format off
#include <windows.h> // HANDLE, DCB, COMMTIMEOUTS

#if defined(WIN32)
// Prevent Windows namespace pollution
// Undefine macros defined in Windows headers that conflict with ISerport::Parity
#undef PARITY_NONE
#undef PARITY_ODD
#undef PARITY_EVEN
#undef PARITY_MARK
#undef PARITY_SPACE
#endif

#include "os/serport/ISerport.h"
#include "tools/design/objkit/ObjKit.hpp"
// clang-format on

#include <chrono>
#include "util/logger/Logger.hpp"

#include <memory>
#include <mutex>
#include <string>

namespace tools::design
{
struct ApplicationServices;
}

namespace tools::design::config
{
class Node;
}

namespace os::serport
{

class Serport : public ISerport
{
public:
    ~Serport() override;
    Serport(const Serport&)            = delete;
    Serport& operator=(const Serport&) = delete;
    Serport(Serport&&)                 = delete;
    Serport& operator=(Serport&&)      = delete;

    [[nodiscard]] util::error::IoResult<SerialError> read(char* buffer, unsigned int size) override; ///< Does not work on Windows
    [[nodiscard]] util::error::IoResult<SerialError> read(char* buffer, unsigned int size, util::chrono::Delay delay) override;
    [[nodiscard]] util::error::IoResult<SerialError> write(const char* buffer, unsigned int size) override;
    [[nodiscard]] util::error::Result<std::size_t, SerialError> getNRead() override;
    [[nodiscard]] util::error::Result<std::size_t, SerialError> getNWrite() override;
    [[nodiscard]] SerialError flush() override;
    [[nodiscard]] SerialError wflush() override;
    [[nodiscard]] SerialError rflush() override;
    [[nodiscard]] SerialError cancel() override;
    [[nodiscard]] SerialError setParams(BitRate bRate, DataBit nData,
                                        Parity parity, StopBit nStop) override;
    [[nodiscard]] SerialError setFlowCtrl(FlowCtrl flowCtrl) override;
    [[nodiscard]] SerialError setModemCtrl(const ModemCtrl& modem) override;
    [[nodiscard]] ModemStatus getModemStatus() const override;
    [[nodiscard]] bool isReady() const override { return _bPortReady; }
    [[nodiscard]] SerialError reset() override;

    explicit Serport(const std::string& deviceName,
                     std::unique_ptr<util::logger::Logger> logger = nullptr);

protected:
    [[nodiscard]] SerialError openPort(const std::string& portname);
    void closePort();
    [[nodiscard]] SerialError configurePort();
    void applyModemCtrlToDcb();
    [[nodiscard]] util::error::IoResult<SerialError> internalRead(char* buffer, unsigned int size, unsigned long tout);
    void changePortReady(bool ready);


private:
    std::string _portName;                             ///< Device name
    const std::unique_ptr<util::logger::Logger> _log;  ///< Optional wire trace logger
    bool _bPortReady;           ///< Port state
    HANDLE _hComm;              ///< Port handle
    DCB _dcb;                   ///< Port configuration
    COMMTIMEOUTS _commTimeouts; ///< Port time-outs configuration

    std::recursive_mutex _mutex; // Protection against concurrent opening/parameterization
    std::mutex _mutexRead;       // Protection against concurrent reads
    std::mutex _mutexWrite;      // Protection against concurrent writes

    // Windows events for asynchronous I/O and cancellation management
    HANDLE _readEvent;
    HANDLE _writeEvent;
    bool _canceledRead;
    bool _canceledWrite;
};

class FactorySerport final : public tools::design::objkit::ObjKit, public Serport
{
public:
    FactorySerport(tools::design::ApplicationServices& app,
                   const tools::design::config::Node& node);

private:
    [[nodiscard]] std::unique_ptr<util::logger::Logger> acquireLogger(
        tools::design::ApplicationServices& app);
};

} // namespace os::serport
