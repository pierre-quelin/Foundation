/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file Serport.h
 * @brief Serial port driver using the POSIX API.
 */
#pragma once

#include "os/serport/ISerport.h"
#include "tools/design/resilience/Resilience.hpp"
#include "util/logger/Logger.hpp"

#include <chrono>
#include <memory>
#include <mutex>
#include <string>
#include <termios.h>

namespace os::serport
{

/** @brief POSIX termios implementation of @ref os::serport::ISerport. */
class Serport : public ISerport
{
public:
    ~Serport() override;
    Serport(const Serport&)            = delete;
    Serport& operator=(const Serport&) = delete;
    Serport(Serport&&)                 = delete;
    Serport& operator=(Serport&&)      = delete;

    [[nodiscard]] util::error::IoResult<SerialError> read(char* buffer, unsigned int size) override;
    [[nodiscard]] util::error::IoResult<SerialError> read(char* buffer, unsigned int size, util::chrono::Delay delay) override;
    [[nodiscard]] util::error::IoResult<SerialError> write(const char* buffer, unsigned int size) override;
    [[nodiscard]] util::error::Result<std::size_t, SerialError> getNRead() override;
    [[nodiscard]] util::error::Result<std::size_t, SerialError> getNWrite() override
    {
        return {0U, SerialError::NotSupported};
    }
    [[nodiscard]] SerialError flush() override;
    [[nodiscard]] SerialError wflush() override;
    [[nodiscard]] SerialError rflush() override;
    [[nodiscard]] SerialError cancel() override { return SerialError::NotSupported; } ///< Not supported
    /** @brief setParams. */
    [[nodiscard]] SerialError setParams(BitRate bRate, DataBit nData, Parity parity, StopBit nStop) override;
    [[nodiscard]] SerialError setFlowCtrl(FlowCtrl flowCtrl) override;
    /** @brief setModemCtrl. */
    [[nodiscard]] SerialError setModemCtrl(const ModemCtrl& modem) override;
    /** @brief getModemStatus. */
    [[nodiscard]] ModemStatus getModemStatus() const override;
    /** @brief isReady. */
    [[nodiscard]] bool isReady() const override { return _bPortReady; }
    /** @brief resilience. */
    [[nodiscard]] tools::design::resilience::ResilienceMonitor& resilience() noexcept
    {
        return _resilience;
    }
    /** @brief resilience. */
    [[nodiscard]] const tools::design::resilience::ResilienceMonitor& resilience() const noexcept
    {
        return _resilience;
    }
    [[nodiscard]] SerialError reset() override;

    explicit Serport(const std::string& deviceName,
                     std::unique_ptr<util::logger::Logger> logger = nullptr);

protected:
    [[nodiscard]] SerialError openPort();
    /** @brief Closes the underlying serial port file descriptor. */
    void closePort();
    /** @brief Applies termios settings to the open serial port. */
    [[nodiscard]] SerialError configurePort();
    /** @brief applyModemCtrlToPort. */
    [[nodiscard]] SerialError applyModemCtrlToPort();

private:
    std::string _portName;                            ///< Device name
    const std::unique_ptr<util::logger::Logger> _log; ///< Optional wire trace logger
    int _fd;                                          ///< File descriptor
    bool _bPortReady;                                 ///< Port state
    std::recursive_mutex _mutex;                      // Protection against concurrent opening/parameterization
    std::mutex _mutexRead;                            // Protection against concurrent reads
    std::mutex _mutexWrite;                           // Protection against concurrent writes

    struct termios _tio;    ///< Current port settings
    struct termios _oldTio; ///< Previous port settings
    tools::design::resilience::ResilienceMonitor _resilience;
};

} // namespace os::serport
