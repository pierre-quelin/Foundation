/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 */

#include "os/serport/Serport.h"

#include "tools/design/config/Node.hpp"
#include "tools/design/factory/ApplicationServices.hpp"
#include "tools/design/factory/Register.hpp"

#include <cerrno>
#include <fcntl.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

using namespace std;
using namespace tools::design;
using namespace tools::design::config;
using namespace tools::design::factory;
using namespace os::serport;


/**
 * Constructor
 */
Serport::Serport(const std::string& deviceName,
                 std::unique_ptr<util::logger::Logger> logger) :
    _portName(deviceName),
    _log(std::move(logger)),
    _fd(-1),
    _bPortReady(false)
{
    BitRate bitRate   = BitRate::BITRATE_9600;
    Parity parity     = Parity::PARITY_NONE;
    DataBit dataBit   = DataBit::DATABIT_8;
    StopBit stopBit   = StopBit::STOPBIT_1;
    FlowCtrl flowCtrl = FlowCtrl::FLOW_CTRL_NONE;

    if (SerialError::None != openPort())
    {
        // We tolerate a start-up without being able to open the port
        // -> we leave ready to false and the user can use reset() to retry to open the port
        return;
    }

    // Disable canonical input (not set = raw input)
    // Disable echoing of input characters
    // Do not echo erase character as BS-SP-BS
    _tio.c_lflag &= ~(ICANON | ECHO | ECHOE | ISIG);
    // Local connection, no modem control
    // Enable receiving characters
    _tio.c_cflag |= (CLOCAL | CREAD);
    // No postprocess output (not set = raw output)
    _tio.c_oflag &= ~OPOST;
    // The minimum number of characters to read
    _tio.c_cc[VMIN] = 0; // 0 char min but reset at each read()
    // The time to wait for the first character read (tenths of seconds)
    _tio.c_cc[VTIME] = 0; // No timeout but reset at each read()

    // Make changes now without waiting for data to complete
    if (SerialError::None != configurePort())
    {
        return;
    }

    if ((SerialError::None != setParams(bitRate, dataBit, parity, stopBit)) ||
        (SerialError::None != setFlowCtrl(flowCtrl)) ||
        (SerialError::None != applyModemCtrlToPort()))
    {
        return;
    }

    // Flush read and write buffers
    (void)flush();

    _bPortReady = true;
}

/**
 * Destructor
 */
Serport::~Serport()
{
    // Restore old port settings and close the serial port
    closePort();
}

SerialError Serport::setParams(BitRate bRate, DataBit nData, Parity parity, StopBit nStop)
{
    const std::lock_guard<std::recursive_mutex> lock(_mutex);

    SerialError returnValue = SerialError::None;

    // Baud rate
    switch (bRate)
    {
        case BitRate::BITRATE_1200:
            _tio.c_cflag &= ~CBAUD;
            _tio.c_cflag |= B1200;
            break;
        case BitRate::BITRATE_2400:
            _tio.c_cflag &= ~CBAUD;
            _tio.c_cflag |= B2400;
            break;
        case BitRate::BITRATE_4800:
            _tio.c_cflag &= ~CBAUD;
            _tio.c_cflag |= B4800;
            break;
        case BitRate::BITRATE_9600:
            _tio.c_cflag &= ~CBAUD;
            _tio.c_cflag |= B9600;
            break;
        case BitRate::BITRATE_19200:
            _tio.c_cflag &= ~CBAUD;
            _tio.c_cflag |= B19200;
            break;
        case BitRate::BITRATE_38400:
            _tio.c_cflag &= ~CBAUD;
            _tio.c_cflag |= B38400;
            break;
        case BitRate::BITRATE_57600:
            _tio.c_cflag &= ~CBAUD;
            _tio.c_cflag |= B57600;
            break;
        case BitRate::BITRATE_115200:
            _tio.c_cflag &= ~CBAUD;
            _tio.c_cflag |= B115200;
            break;
        default:
            returnValue = SerialError::InvalidParameter;
            break;
    }

    // Data bits per byte
    switch (nData)
    {
        case DataBit::DATABIT_5:
            _tio.c_cflag &= ~CSIZE;
            _tio.c_cflag |= CS5;
            break;
        case DataBit::DATABIT_6:
            _tio.c_cflag &= ~CSIZE;
            _tio.c_cflag |= CS6;
            break;
        case DataBit::DATABIT_7:
            _tio.c_cflag &= ~CSIZE;
            _tio.c_cflag |= CS7;
            break;
        case DataBit::DATABIT_8:
            _tio.c_cflag &= ~CSIZE;
            _tio.c_cflag |= CS8;
            break;
        default:
            returnValue = SerialError::InvalidParameter;
            break;
    }

    // Parity
    switch (parity)
    {
        case Parity::PARITY_NONE:
            _tio.c_cflag &= ~PARENB;
            break;
        case Parity::PARITY_ODD:
            _tio.c_cflag |= PARENB;
            _tio.c_cflag |= PARODD;
            break;
        case Parity::PARITY_EVEN:
            _tio.c_cflag |= PARENB;
            _tio.c_cflag &= ~PARODD;
            break;
        case Parity::PARITY_MARK:
        case Parity::PARITY_SPACE:
        default:
            returnValue = SerialError::InvalidParameter;
            break;
    }

    // Stop bits
    switch (nStop)
    {
        case StopBit::STOPBIT_1:
            _tio.c_cflag &= ~CSTOPB;
            break;
        case StopBit::STOPBIT_15:
            returnValue = SerialError::InvalidParameter;
            break;
        case StopBit::STOPBIT_2:
            _tio.c_cflag |= CSTOPB;
            break;
        default:
            returnValue = SerialError::InvalidParameter;
            break;
    }

    if (SerialError::None != returnValue)
    {
        return SerialError::InvalidParameter;
    }

    return configurePort();
}

/**
 * Set software flow control (XON/XOFF). FLOW_CTRL_HW aliases ModemCtrl rtsCts=FlowControl.
 */
SerialError Serport::setFlowCtrl(FlowCtrl flowCtrl)
{
    const std::lock_guard<std::recursive_mutex> lock(_mutex);

    _flowctrl = flowCtrl;
    switch (flowCtrl)
    {
        case FlowCtrl::FLOW_CTRL_NONE:
            _tio.c_iflag &= ~(IXON | IXOFF | IXANY);
            break;
        case FlowCtrl::FLOW_CTRL_XON_XOFF:
            _tio.c_iflag |= (IXON | IXOFF | IXANY);
            break;
        case FlowCtrl::FLOW_CTRL_HW:
            _tio.c_iflag &= ~(IXON | IXOFF | IXANY);
            _modemCtrl.rtsCts = LinePairMode::FlowControl;
            break;
        default:
            return SerialError::InvalidParameter;
    }

    if (SerialError::None != configurePort())
    {
        return SerialError::InvalidParameter;
    }
    return applyModemCtrlToPort();
}

SerialError Serport::applyModemCtrlToPort()
{
    if (_fd < 0)
    {
        return SerialError::InvalidParameter;
    }

    // RTS/CTS: CRTSCTS only in FlowControl; otherwise clear and drive TIOCM_RTS.
    if (_modemCtrl.rtsCts == LinePairMode::FlowControl)
    {
        _tio.c_cflag |= CRTSCTS;
    }
    else
    {
        _tio.c_cflag &= ~CRTSCTS;
    }
    if (SerialError::None != configurePort())
    {
        return SerialError::InvalidParameter;
    }

    int status = 0;
    if (ioctl(_fd, TIOCMGET, &status) < 0)
    {
        return errno == ENOTTY &&
                       _modemCtrl.rtsCts == LinePairMode::Off &&
                       _modemCtrl.dtrDsr == LinePairMode::Off
                   ? SerialError::None
                   : SerialError::InvalidParameter;
    }

    if (_modemCtrl.rtsCts == LinePairMode::Assert)
    {
        status |= TIOCM_RTS;
    }
    else if (_modemCtrl.rtsCts == LinePairMode::Off)
    {
        status &= ~TIOCM_RTS;
    }
    // FlowControl: kernel owns RTS via CRTSCTS

    if (_modemCtrl.dtrDsr == LinePairMode::Assert ||
        _modemCtrl.dtrDsr == LinePairMode::FlowControl)
    {
        // Linux termios has no DTR/DSR HW flow equivalent to CRTSCTS; Assert DTR.
        status |= TIOCM_DTR;
    }
    else
    {
        status &= ~TIOCM_DTR;
    }

    if (ioctl(_fd, TIOCMSET, &status) < 0)
    {
        return SerialError::InvalidParameter;
    }
    return SerialError::None;
}

SerialError Serport::setModemCtrl(const ModemCtrl& modem)
{
    const std::lock_guard<std::recursive_mutex> lock(_mutex);
    _modemCtrl = modem;
    return applyModemCtrlToPort();
}

ModemStatus Serport::getModemStatus() const
{
    ModemStatus st{};
    if (!_bPortReady || _fd < 0)
    {
        return st;
    }
    int status = 0;
    if (ioctl(_fd, TIOCMGET, &status) < 0)
    {
        return st;
    }
    st.rts = (status & TIOCM_RTS) != 0;
    st.cts = (status & TIOCM_CTS) != 0;
    st.dtr = (status & TIOCM_DTR) != 0;
    st.dsr = (status & TIOCM_DSR) != 0;
    return st;
}

/**
 * Writes up to size bytes to the serial port.
 *
 * @param[in] buffer the buffer to write.
 * @param[in] size the number of bytes to write.
 * @return transferred byte count and @ref SerialError status.
 */
util::error::IoResult<SerialError> Serport::write(const char* buffer, unsigned int size)
{
    const std::lock_guard<std::mutex> lock(_mutexWrite);

    {
        const std::lock_guard<std::recursive_mutex> lockParams(_mutex);
        if (!_bPortReady)
        {
            const auto err = reset();
            if (err != SerialError::None)
            {
                return {0U, err};
            }
        }
    }

    const ssize_t nbBytes = ::write(_fd, buffer, static_cast<size_t>(size));
    if (nbBytes < 0)
    {
        const std::lock_guard<std::recursive_mutex> lockParams(_mutex);
        _bPortReady = false;
        return {0U, SerialError::IoFailure};
    }

    if (_log != nullptr && nbBytes > 0)
    {
        _log->traceWire("TX", buffer, static_cast<std::size_t>(nbBytes));
    }
    return {static_cast<std::size_t>(nbBytes), SerialError::None};
}

/**
 * Attempts to read up to size bytes from the serial port (blocking).
 *
 * @param[out] buffer the read buffer.
 * @param[in] size number of bytes to read.
 * @return transferred byte count (which may be smaller than @p size) and @ref SerialError status.
 */
util::error::IoResult<SerialError> Serport::read(char* buffer, unsigned int size)
{
    const std::lock_guard<std::mutex> lock(_mutexRead);

    {
        const std::lock_guard<std::recursive_mutex> lockParams(_mutex);
        if (!_bPortReady)
        {
            const auto err = reset();
            if (err != SerialError::None)
            {
                return {0U, err};
            }
        }

        if ((0 != _tio.c_cc[VTIME]) || (1 != _tio.c_cc[VMIN]))
        {
            _tio.c_cc[VTIME] = 0;
            _tio.c_cc[VMIN]  = 1;

            const auto err = configurePort();
            if (err != SerialError::None)
            {
                _bPortReady = false;
                return {0U, err};
            }
        }
    }

    const ssize_t nbBytes = ::read(_fd, buffer, static_cast<size_t>(size));
    if (nbBytes < 0)
    {
        const std::lock_guard<std::recursive_mutex> lockParams(_mutex);
        _bPortReady = false;
        return {0U, SerialError::IoFailure};
    }

    if (_log != nullptr && nbBytes > 0)
    {
        _log->traceWire("RX", buffer, static_cast<std::size_t>(nbBytes));
    }
    return {static_cast<std::size_t>(nbBytes), SerialError::None};
}

/**
 * Attempts to read up to size bytes from the serial port (with a timeout).
 *
 * @param[out] buffer the read buffer.
 * @param[in] size number of bytes to read.
 * @param[in] delay a timeout (100ms min).
 * @return transferred byte count (which may be smaller than @p size) and @ref SerialError status
 * (@c SerialError::Timeout if no byte arrived).
 */
util::error::IoResult<SerialError> Serport::read(char* buffer, unsigned int size, util::chrono::Delay delay)
{
    const std::lock_guard<std::mutex> lock(_mutexRead);

    const auto delayMs =
        std::chrono::duration_cast<std::chrono::milliseconds>(delay.toNanoseconds());
    const int timeoutTenths = static_cast<int>(delayMs.count() / 100);

    {
        const std::lock_guard<std::recursive_mutex> lockParams(_mutex);
        if (!_bPortReady)
        {
            const auto err = reset();
            if (err != SerialError::None)
            {
                return {0U, err};
            }
        }

        if ((timeoutTenths != _tio.c_cc[VTIME]) || (0 != _tio.c_cc[VMIN]))
        {
            _tio.c_cc[VTIME] = static_cast<cc_t>(timeoutTenths);
            _tio.c_cc[VMIN]  = 0;

            const auto err = configurePort();
            if (err != SerialError::None)
            {
                _bPortReady = false;
                return {0U, err};
            }
        }
    }

    const ssize_t nbBytes = ::read(_fd, buffer, static_cast<size_t>(size));
    if (nbBytes < 0)
    {
        const std::lock_guard<std::recursive_mutex> lockParams(_mutex);
        _bPortReady = false;
        return {0U, SerialError::IoFailure};
    }
    if (nbBytes == 0 && size > 0U)
    {
        return {0U, SerialError::Timeout};
    }
    if (_log != nullptr && nbBytes > 0)
    {
        _log->traceWire("RX", buffer, static_cast<std::size_t>(nbBytes));
    }

    return {static_cast<std::size_t>(nbBytes), SerialError::None};
}

/**
 * @brief Reset the port
 */
SerialError Serport::reset()
{
    const std::lock_guard<std::recursive_mutex> lock(_mutex);

    closePort();

    if (SerialError::None != openPort())
    {
        return SerialError::IoFailure;
    }

    if (SerialError::None != configurePort())
    {
        return SerialError::IoFailure;
    }

    _bPortReady = true;
    return SerialError::None;
}

/**
 * @brief Obtain the number of chars in the read buffer
 */
util::error::Result<std::size_t, SerialError> Serport::getNRead()
{
    if (_fd < 0)
    {
        return {0U, SerialError::NotOpen};
    }
    int nbBytesUnread = 0;
    if (ioctl(_fd, FIONREAD, &nbBytesUnread) < 0)
    {
        return {0U, SerialError::IoFailure};
    }
    return {static_cast<std::size_t>(nbBytesUnread), SerialError::None};
}

/**
 * @brief Clear the read and write buffers
 */
SerialError Serport::flush()
{
    return (0 != tcflush(_fd, TCIOFLUSH)) ? SerialError::IoFailure : SerialError::None;
}

/**
 * @brief Clear the write buffer
 */
SerialError Serport::wflush()
{
    return (0 != tcflush(_fd, TCOFLUSH)) ? SerialError::IoFailure : SerialError::None;
}

/**
 * @brief Clear the read buffer
 */
SerialError Serport::rflush()
{
    return (0 != tcflush(_fd, TCIFLUSH)) ? SerialError::IoFailure : SerialError::None;
}

SerialError Serport::openPort()
{
    // Open the device in non-blocking mode
    _fd = open(_portName.c_str(), O_RDWR | O_NOCTTY | O_NONBLOCK);
    if (_fd < 0)
    {
        return SerialError::NotOpen;
    }

    /**
     * cf. Serial-Programming-HOWTO.txt
     *
     * 3.  Opening
     *
     * "Normally, a serial device opens in "blocking" mode.  This means that
     * the open() will not return until the Carrier Detect line from the port
     * is active, e.g. modem, is active.  When opened with the O_NONBLOCK
     * flag set, the open() will return immediately regardless of the status
     * of the DCD line.  The "blocking" mode also affects the read() call.
     *
     * The fcntl(2) command can be used to change the O_NONBLOCK flag anytime
     * after the device has been opened."
     */
    // Restore blocking mode
    fcntl(_fd, F_SETFL, fcntl(_fd, F_GETFL) & ~O_NONBLOCK);

    // Save current port settings
    tcgetattr(_fd, &_oldTio);

    // Clear current port settings
    bzero(&_tio, sizeof(_tio));

    return SerialError::None;
}

SerialError Serport::configurePort()
{
    if (0 != tcsetattr(_fd, TCSANOW, &_tio))
    {
        return SerialError::IoFailure;
    }
    return SerialError::None;
}

void Serport::closePort()
{
    if (_fd >= 0)
    {
        tcsetattr(_fd, TCSANOW, &_oldTio);
        close(_fd);
        _fd = -1;
    }
}

namespace
{
LinePairMode parseLinePairMode(const std::string& s)
{
    if (s == "Assert" || s == "assert" || s == "Enable" || s == "On")
    {
        return LinePairMode::Assert;
    }
    if (s == "FlowControl" || s == "Flow" || s == "HW" || s == "Handshake")
    {
        return LinePairMode::FlowControl;
    }
    return LinePairMode::Off;
}
} // namespace

std::unique_ptr<util::logger::Logger> FactorySerport::acquireLogger(
    ApplicationServices& app)
{
    if (app.logs == nullptr)
    {
        return nullptr;
    }
    needLogger("Serport");
    return std::make_unique<util::logger::Logger>(logger());
}

FactorySerport::FactorySerport(ApplicationServices& app, const Node& node) :
    tools::design::objkit::ObjKit(app, node),
    Serport(node.at("DeviceName").value<std::string>(), acquireLogger(app))
{
    ModemCtrl modem{};
    if (node.contains("Modem"))
    {
        const Node m = node["Modem"];
        modem.rtsCts = parseLinePairMode(m.value_or("RtsCts", std::string{"Off"}));
        modem.dtrDsr = parseLinePairMode(m.value_or("DtrDsr", std::string{"Off"}));
    }
    (void)setModemCtrl(modem);
}

FOUNDATION_FACTORY_REGISTER(os::serport::FactorySerport,
                            "os::serport::FactorySerport",
                            os_serport_FactorySerport)
