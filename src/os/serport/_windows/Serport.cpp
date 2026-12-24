/**
 * Copyright (c) 2021–2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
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

using namespace std;
using namespace tools::design;
using namespace tools::design::config;
using namespace tools::design::factory;
using namespace os::serport;

// Prefixes for buffer traces
static const std::string TxPrefix("S ");
static const std::string RxPrefix("R ");

/**
 * Constructor
 */
Serport::Serport(const std::string& deviceName) :
    _portName(deviceName),
    _bPortReady(false),
    _hComm(NULL),
    _readEvent(NULL),
    _writeEvent(NULL),
    _canceledRead(false),
    _canceledWrite(false)
{
    BitRate bitRate   = Serport::BitRate::BITRATE_9600;
    Parity parity     = Serport::Parity::PARITY_NONE;
    DataBit dataBit   = Serport::DataBit::DATABIT_8;
    StopBit stopBit   = Serport::StopBit::STOPBIT_1;
    FlowCtrl flowCtrl = Serport::FlowCtrl::FLOW_CTRL_NONE;

    // Default settings
    _commTimeouts.ReadIntervalTimeout         = 0;
    _commTimeouts.ReadTotalTimeoutMultiplier  = 0;
    _commTimeouts.ReadTotalTimeoutConstant    = 0;
    _commTimeouts.WriteTotalTimeoutMultiplier = 0;
    _commTimeouts.WriteTotalTimeoutConstant   = 0;
    _dcb.DCBlength                            = sizeof(_dcb);
    // _dcb.BaudRate     initialized by setParams
    _dcb.fBinary                              = TRUE;
    // _dcb.fParity      initialized by setParams
    _dcb.fOutxCtsFlow                         = FALSE;
    _dcb.fOutxDsrFlow                         = FALSE;
    _dcb.fDtrControl                          = DTR_CONTROL_DISABLE;
    _dcb.fDsrSensitivity                      = FALSE;
    // _dcb.fOutX        initialized by setFlowCtrl
    // _dcb.fInX         initialized by setFlowCtrl
    _dcb.fErrorChar                           = FALSE;
    _dcb.fNull                                = FALSE;
    _dcb.fRtsControl                          = RTS_CONTROL_DISABLE;
    // Modem lines: applied from _modemCtrl (default Off/Off) via applyModemCtrlToDcb().
    _dcb.fAbortOnError                        = FALSE;
    _dcb.fDummy2                              = 0;
    _dcb.wReserved                            = 0;
    _dcb.XonLim                               = 10;
    _dcb.XoffLim                              = 100;
    // _dcb.ByteSize     initialized by setParams
    // _dcb.Parity       initialized by setParams
    // _dcb.StopBits     initialized by setParams
    _dcb.XonChar                              = 0x11;
    _dcb.XoffChar                             = 0x13;
    _dcb.ErrorChar                            = 0;
    _dcb.EofChar                              = 0;
    _dcb.EvtChar                              = 0;
    _dcb.wReserved1                           = 0;

    // Opening the device with the default parameters
    bool ready = false;
    if (SerialError::None != openPort("\\\\.\\" + _portName))
    {
        // We tolerate a start-up without being able to open the port
        // -> we leave ready to false and the user can use reset() to retry to open the port
//        logErr( "os::Serport - open [%s] ERROR %08x ", _portName, errno );
    }
    else
    {
        // Read initial port parameters
        if (!GetCommState(_hComm, &_dcb))
        {
//            logErr( "os::Serport - GetCommState Error." );
            return;
        }

        // Configure the port with default parameters
        if ((SerialError::None != setParams(bitRate, dataBit, parity, stopBit)) &&
            (SerialError::None != setFlowCtrl(flowCtrl)))
        {
//            logErr( "os::Serport - Configure device" );
            return;
        }

        // Configure timeouts
        if (!::SetCommTimeouts(_hComm, &_commTimeouts))
        {
//            logErr( "os::Serport - SetCommTimeouts Error" );
            return;
        }

        ready = true;
    }

    // Events
    string stmp = "read.";
    stmp.append(_portName);
    _readEvent = ::CreateEvent(NULL, true, false, stmp.c_str());
    if (!_readEvent)
    {
//        logErr( "os::Serport - create readEvent %08x", ::GetLastError() );
        return;
    }
    stmp = "write.";
    stmp.append(_portName);
    _writeEvent = ::CreateEvent(NULL, true, false, stmp.c_str());
    if (!_writeEvent)
    {
//        logErr( "os::Serport - create writeEvent %08x", ::GetLastError() );
        return;
    }

    // Switch the port to ready if everything is OK
    changePortReady(ready);
}

/**
 * Destructor
 */
Serport::~Serport()
{
    // Completes reading and writing tasks
    (void)cancel();

    closePort();

    if (_readEvent)
        ::CloseHandle(_readEvent);
    if (_writeEvent)
        ::CloseHandle(_writeEvent);
}

SerialError Serport::setParams(ISerport::BitRate bRate, ISerport::DataBit nData,
                               ISerport::Parity parity, ISerport::StopBit nStop)
{
    const std::lock_guard<std::recursive_mutex> lock(_mutex);

    switch (bRate)
    {
        case Serport::BitRate::BITRATE_2400:
            _dcb.BaudRate = CBR_2400;
            break;
        case Serport::BitRate::BITRATE_4800:
            _dcb.BaudRate = CBR_4800;
            break;
        case Serport::BitRate::BITRATE_9600:
            _dcb.BaudRate = CBR_9600;
            break;
        case Serport::BitRate::BITRATE_19200:
            _dcb.BaudRate = CBR_19200;
            break;
        case Serport::BitRate::BITRATE_38400:
            _dcb.BaudRate = CBR_38400;
            break;
        case Serport::BitRate::BITRATE_57600:
            _dcb.BaudRate = CBR_57600;
            break;
        case Serport::BitRate::BITRATE_115200:
            _dcb.BaudRate = CBR_115200;
            break;
        default:
            _dcb.BaudRate = CBR_19200;
            break;
    }

    switch (nData)
    {
        case Serport::DataBit::DATABIT_5:
            _dcb.ByteSize = 5;
            break;
        case Serport::DataBit::DATABIT_6:
            _dcb.ByteSize = 6;
            break;
        case Serport::DataBit::DATABIT_7:
            _dcb.ByteSize = 7;
            break;
        case Serport::DataBit::DATABIT_8:
            _dcb.ByteSize = 8;
            break;
        default:
            _dcb.ByteSize = 8;
            break;
    }

    switch (parity)
    {
        case Serport::Parity::PARITY_NONE:
            _dcb.fParity = FALSE;
            _dcb.Parity  = NOPARITY;
            break;
        case Serport::Parity::PARITY_EVEN:
            _dcb.fParity = TRUE;
            _dcb.Parity  = EVENPARITY;
            break;
        case Serport::Parity::PARITY_ODD:
            _dcb.fParity = TRUE;
            _dcb.Parity  = ODDPARITY;
            break;
        case Serport::Parity::PARITY_MARK:
            _dcb.fParity = TRUE;
            _dcb.Parity  = MARKPARITY;
            break;
        case Serport::Parity::PARITY_SPACE:
            _dcb.fParity = TRUE;
            _dcb.Parity  = SPACEPARITY;
            break;
        default:
            _dcb.fParity = FALSE;
            _dcb.Parity  = NOPARITY;
            break;
    }

    switch (nStop)
    {
        case StopBit::STOPBIT_1:
            _dcb.StopBits = ONESTOPBIT;
            break;
        case StopBit::STOPBIT_15:
            _dcb.StopBits = ONE5STOPBITS;
            break;
        case StopBit::STOPBIT_2:
            _dcb.StopBits = TWOSTOPBITS;
            break;
        default:
            _dcb.StopBits = ONESTOPBIT;
            break;
    }

    applyModemCtrlToDcb();
    return configurePort();
}

void Serport::applyModemCtrlToDcb()
{
    switch (_modemCtrl.rtsCts)
    {
        case LinePairMode::Assert:
            _dcb.fRtsControl  = RTS_CONTROL_ENABLE;
            _dcb.fOutxCtsFlow = FALSE;
            break;
        case LinePairMode::FlowControl:
            _dcb.fRtsControl  = RTS_CONTROL_HANDSHAKE;
            _dcb.fOutxCtsFlow = TRUE;
            break;
        case LinePairMode::Off:
        default:
            _dcb.fRtsControl  = RTS_CONTROL_DISABLE;
            _dcb.fOutxCtsFlow = FALSE;
            break;
    }

    switch (_modemCtrl.dtrDsr)
    {
        case LinePairMode::Assert:
            _dcb.fDtrControl  = DTR_CONTROL_ENABLE;
            _dcb.fOutxDsrFlow = FALSE;
            break;
        case LinePairMode::FlowControl:
            _dcb.fDtrControl  = DTR_CONTROL_HANDSHAKE;
            _dcb.fOutxDsrFlow = TRUE;
            break;
        case LinePairMode::Off:
        default:
            _dcb.fDtrControl  = DTR_CONTROL_DISABLE;
            _dcb.fOutxDsrFlow = FALSE;
            break;
    }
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
        case Serport::FlowCtrl::FLOW_CTRL_NONE:
            _dcb.fOutX = false;
            _dcb.fInX  = false;
            break;
        case Serport::FlowCtrl::FLOW_CTRL_XON_XOFF:
            _dcb.fOutX = true;
            _dcb.fInX  = true;
            break;
        case Serport::FlowCtrl::FLOW_CTRL_HW:
            _dcb.fOutX        = false;
            _dcb.fInX         = false;
            _modemCtrl.rtsCts = LinePairMode::FlowControl;
            applyModemCtrlToDcb();
            break;
        default:
            _dcb.fOutX = false;
            _dcb.fInX  = false;
            break;
    }

    return configurePort();
}

SerialError Serport::setModemCtrl(const ModemCtrl& modem)
{
    const std::lock_guard<std::recursive_mutex> lock(_mutex);
    _modemCtrl = modem;
    applyModemCtrlToDcb();
    return configurePort();
}

ModemStatus Serport::getModemStatus() const
{
    ModemStatus st{};
    if (!_bPortReady || _hComm == NULL || _hComm == INVALID_HANDLE_VALUE)
    {
        return st;
    }
    DWORD modem = 0;
    if (!::GetCommModemStatus(_hComm, &modem))
    {
        return st;
    }
    st.cts = (modem & MS_CTS_ON) != 0;
    st.dsr = (modem & MS_DSR_ON) != 0;
    // RTS/DTR are outputs: report requested drive state (asserted when Enable/Handshake).
    st.rts = (_modemCtrl.rtsCts != LinePairMode::Off);
    st.dtr = (_modemCtrl.dtrDsr != LinePairMode::Off);
    return st;
}

/**
 * Write data
 */
util::error::IoResult<SerialError> Serport::write(const char* buffer, unsigned int size)
{
    const std::lock_guard<std::mutex> lock(_mutexWrite);

    // If the port is not ready, try to reconnect it
    {
        const std::lock_guard<std::recursive_mutex> rlock(_mutex);
        if (!_bPortReady)
        {
            const auto err = reset();
            if (err != SerialError::None)
            {
                return {0U, err};
            }
        }
    }

    OVERLAPPED overlapped{};
    overlapped.hEvent = _writeEvent;
    _canceledWrite    = false;
    BOOL res          = ::WriteFile(_hComm, buffer, size, NULL, &overlapped);
    if ((0 == res) && (ERROR_IO_PENDING == (errno = ::GetLastError())))
    {
        WaitForSingleObject(_writeEvent, INFINITE);
        if (_canceledWrite)
        {
            ::CancelIo(_hComm);
//            logInfo( "Serport::write canceled" );
        }
        res = TRUE;
    }

    // Obtaining the result
    unsigned long nbBytes = 0;
    SerialError err       = SerialError::None;
    if (0 != res)
    {
        const BOOL ovlres = ::GetOverlappedResult(_hComm, &overlapped, &nbBytes, TRUE);
        if (0 == ovlres)
        {
            errno = ::GetLastError();
            err   = _canceledWrite ? SerialError::Canceled : SerialError::IoFailure;
        }
        else if (_canceledWrite)
        {
            err = SerialError::Canceled;
        }
    }
    // Error reporting
    else
    {
        err = SerialError::IoFailure;
        const std::lock_guard<std::recursive_mutex> rlock(_mutex);
        changePortReady(false);
//        logErr( "Serport::write ERROR %08x (size: %d)", errno, size );
    }

    return {static_cast<std::size_t>(nbBytes), err};
}

/**
 * @brief Read data (blocking)
 *
 * @param buffer
 * @param size
 * @return
 */
util::error::IoResult<SerialError> Serport::read(char* buffer, unsigned int size)
{
    return internalRead(buffer, size, 0);
}

/**
 * @brief Read data (with a time-out)
 *
 * @param buffer
 * @param size
 * @param delay
 * @return
 */
util::error::IoResult<SerialError> Serport::read(char* buffer, unsigned int size, util::chrono::Delay delay)
{
    const auto delayMs =
        std::chrono::duration_cast<std::chrono::milliseconds>(delay.toNanoseconds());
    return internalRead(buffer, size, static_cast<unsigned long>(delayMs.count()));
}

/**
 * @brief Reset the port
 *
 * @return
 */
SerialError Serport::reset()
{
    const std::lock_guard<std::recursive_mutex> lock(_mutex);

    closePort();

    if (const auto err = openPort("\\\\.\\" + _portName); err != SerialError::None)
    {
//        logInfo( "reset - openPort" );
        return err;
    }

    // Reconfigure
    if (const auto err = configurePort(); err != SerialError::None)
    {
        return err;
    }

    // Reconfiguring timeouts
    if (!::SetCommTimeouts(_hComm, &_commTimeouts))
    {
 //        logInfo( "reset - SetCommTimeouts Error" );
       return SerialError::IoFailure;
    }

    // Serial port is ready
    changePortReady(true);
    return SerialError::None;
}

/**
 * @brief Obtain the number of chars in the read buffer. Not implemented
 *
 * @return
 */
util::error::Result<std::size_t, SerialError> Serport::getNRead()
{
    return {0U, SerialError::NotSupported};
}

/**
 * @brief Obtain the number of chars in the write buffer. Not implemented
 *
 * @return
 */
util::error::Result<std::size_t, SerialError> Serport::getNWrite()
{
    return {0U, SerialError::NotSupported};
}

/**
 * @brief Clear the read and write buffers
 *
 * @return
 */
SerialError Serport::flush()
{
    return (0 == ::PurgeComm(_hComm, PURGE_RXCLEAR | PURGE_TXCLEAR))
               ? SerialError::IoFailure
               : SerialError::None;
}

/**
 * @brief Clear the write buffer
 *
 * @return
 */
SerialError Serport::wflush()
{
    return (0 == ::PurgeComm(_hComm, PURGE_TXCLEAR))
               ? SerialError::IoFailure
               : SerialError::None;
}

/**
 * @brief Clear the read buffer
 *
 * @return
 */
SerialError Serport::rflush()
{
    return (0 == ::PurgeComm(_hComm, PURGE_RXCLEAR))
               ? SerialError::IoFailure
               : SerialError::None;
}

/**
 * @brief Cancel a blocking operation (read/write)
 *
 * @return
 */
SerialError Serport::cancel()
{
    _canceledRead  = true;
    _canceledWrite = true;
    ::SetEvent(_readEvent);
    ::SetEvent(_writeEvent);
    return SerialError::None;
}

// Internal methods

/**
 * @brief Open the COM port
 *
 * @param portname
 * @return
 */
SerialError Serport::openPort(const std::string& portname)
{
    _hComm = CreateFile(portname.c_str(),
                        GENERIC_READ | GENERIC_WRITE,
                        0,
                        NULL,
                        OPEN_EXISTING,
                        FILE_FLAG_OVERLAPPED,
                        NULL);
    if (_hComm == INVALID_HANDLE_VALUE)
    {
//        logInfo( "os::openPort - open [%s] ERROR %08x ", portname, ::GetLastError() );
        return SerialError::NotOpen;
    }

    return SerialError::None;
}

/**
 * @brief Configure the COM port
 *
 * @return
 */
SerialError Serport::configurePort()
{
    // Assigns the config to the port
    if (!::SetCommState(_hComm, &_dcb))
    {
//        logError( "os::ConfigurePort - SetCommState ERROR %08x", ::GetLastError() );
        return SerialError::IoFailure;
    }

    return SerialError::None;
}

/**
 * @brief Close the COM port
 *
 */
void Serport::closePort()
{
    if (_hComm)
    {
        CloseHandle(_hComm);
    }
    _hComm = NULL;
}

/**
 * Read chars from the port
 *
 * @param[in] buffer where to store data
 * @param[size] how many chars to read
 * @param[in] inter-char timeout in milliseconds or zero for blocking read
 */
util::error::IoResult<SerialError> Serport::internalRead(char* buffer, unsigned int size, unsigned long tout)
{
    const std::lock_guard<std::mutex> lock(_mutexRead);

    {
        const std::lock_guard<std::recursive_mutex> rlock(_mutex);

        if (!_bPortReady)
        {
            const auto err = reset();
            if (err != SerialError::None)
            {
                return {0U, err};
            }
        }

         // Reconfigure the read timeout if necessary
       if (static_cast<DWORD>(tout) != _commTimeouts.ReadTotalTimeoutConstant)
        {
            _commTimeouts.ReadIntervalTimeout        = MAXDWORD;
            _commTimeouts.ReadTotalTimeoutMultiplier = MAXDWORD;
            _commTimeouts.ReadTotalTimeoutConstant   = tout;
            if (!::SetCommTimeouts(_hComm, &_commTimeouts))
            {
                changePortReady(false);
                //                logError( "os::internalRead - SetCommTimeouts ERROR %08x", ::GetLastError() );
                return {0U, SerialError::IoFailure};
            }
        }
    }

    // Reading with cancel management
    OVERLAPPED overlapped{};
    overlapped.hEvent = _readEvent;
    _canceledRead     = false;
    BOOL res          = ::ReadFile(_hComm, buffer, size, NULL, &overlapped);
    if ((0 == res) && (ERROR_IO_PENDING == (errno = ::GetLastError())))
    {
        WaitForSingleObject(_readEvent, INFINITE);
        if (_canceledRead)
        {
            ::CancelIo(_hComm);
//            logInfo( "Serport::internalRead canceled" );
        }
        res = TRUE;
    }

    // Getting the result
    unsigned long nbBytes = 0;
    SerialError err       = SerialError::None;
    if (0 != res)
    {
        const BOOL ovlres = ::GetOverlappedResult(_hComm, &overlapped, &nbBytes, TRUE);
        if (0 == ovlres)
        {
            errno = ::GetLastError();
            err   = _canceledRead ? SerialError::Canceled : SerialError::IoFailure;
        }
        else if (_canceledRead)
        {
            err = SerialError::Canceled;
        }
        else if (tout > 0UL && nbBytes == 0UL && size > 0U)
        {
            err = SerialError::Timeout;
        }
    }
    // Error reporting
    else
    {
        err = SerialError::IoFailure;
        const std::lock_guard<std::recursive_mutex> rlock(_mutex);
        changePortReady(false);
    }

    return {static_cast<std::size_t>(nbBytes), err};
}

/**
 * @brief Change the port ready state and notify listeners accordingly
 * The _mutex shall be locked when calling this method
 *
 * @param ready
 */
void Serport::changePortReady(bool ready)
{
    if (_bPortReady == ready)
        return;

    _bPortReady = ready;
    // TODO - Observer
    //    m_listenerManager.lock();
    //    for ( listenerIterator iter = beginListener();
    //          iter != endListener();
    //          ++iter )
    //    {
    //        if ( _bPortReady )
    //            ( *iter )->ready();
    //        else
    //            ( *iter )->notReady();
    //    }
    //    m_listenerManager.unlock();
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

Serport::Serport(ApplicationServices& app, const Node& node) :
    Serport(node.at("DeviceName").value<std::string>())
{
    (void)app;
    ModemCtrl modem{};
    if (node.contains("Modem"))
    {
        const Node m = node["Modem"];
        modem.rtsCts = parseLinePairMode(m.value_or("RtsCts", std::string{"Off"}));
        modem.dtrDsr = parseLinePairMode(m.value_or("DtrDsr", std::string{"Off"}));
    }
    (void)setModemCtrl(modem);
}

FOUNDATION_FACTORY_REGISTER(os::serport::Serport,
                            "os::serport::Serport",
                            os_serport_Serport)
