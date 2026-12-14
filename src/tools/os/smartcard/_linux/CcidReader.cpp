/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file CcidReader.cpp
 */

#include "tools/os/smartcard/_linux/CcidReader.h"
#include "tools/os/smartcard/CcidProtocol.hpp"
#include "tools/os/smartcard/SmartCardReaderFactory.hpp"

#include <libusb.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>

namespace tools::os::smartcard
{

namespace
{

constexpr int UsbTimeoutMs                = 5000;
constexpr int MaxWtxRetries               = 16;
constexpr std::size_t MaxRxBuffer         = 512U;
constexpr std::size_t CcidDescSlotsOffset = 4U;

[[nodiscard]] std::string readUsbString(libusb_device_handle* handle, const std::uint8_t index)
{
    if (handle == nullptr || index == 0U)
    {
        return {};
    }
    std::array<unsigned char, 128> buf{};
    const int len = libusb_get_string_descriptor_ascii(handle, index, buf.data(),
                                                       static_cast<int>(buf.size()));
    if (len <= 0)
    {
        return {};
    }
    std::string result(reinterpret_cast<const char*>(buf.data()), static_cast<std::size_t>(len));
    while (!result.empty() && result.back() == ' ')
    {
        result.pop_back();
    }
    return result;
}

[[nodiscard]] std::string formatReaderName(libusb_device* dev,
                                           const libusb_device_descriptor& desc,
                                           const std::uint8_t bus,
                                           const std::uint8_t addr,
                                           const std::uint8_t slot)
{
    std::string label;
    libusb_device_handle* tmpHandle = nullptr;
    if (libusb_open(dev, &tmpHandle) == LIBUSB_SUCCESS && tmpHandle != nullptr)
    {
        const std::string mfg  = readUsbString(tmpHandle, desc.iManufacturer);
        const std::string prod = readUsbString(tmpHandle, desc.iProduct);
        libusb_close(tmpHandle);

        if (!mfg.empty() && !prod.empty())
        {
            label = mfg + " " + prod;
        }
        else if (!prod.empty())
        {
            label = prod;
        }
        else if (!mfg.empty())
        {
            label = mfg;
        }
    }

    if (label.empty())
    {
        std::array<char, 32> idBuf{};
        std::snprintf(idBuf.data(),
                      idBuf.size(),
                      "USB CCID %04X:%04X",
                      static_cast<unsigned>(desc.idVendor),
                      static_cast<unsigned>(desc.idProduct));
        label = idBuf.data();
    }

    std::array<char, 48> suffix{};
    std::snprintf(suffix.data(),
                  suffix.size(),
                  " (%u:%u slot %u)",
                  static_cast<unsigned>(bus),
                  static_cast<unsigned>(addr),
                  static_cast<unsigned>(slot));
    return label + suffix.data();
}

} // namespace

CcidReader::~CcidReader()
{
    (void)disconnect(ResetDisposition::Leave);
    if (_context != nullptr)
    {
        libusb_exit(_context);
        _context = nullptr;
    }
}

std::uint8_t CcidReader::nextSeq() noexcept
{
    return _seq++;
}

SmartCardStatus CcidReader::ensureContext()
{
    if (_context != nullptr)
    {
        return SmartCardStatus::Ok;
    }
    if (libusb_init(&_context) != LIBUSB_SUCCESS || _context == nullptr)
    {
        _context = nullptr;
        return SmartCardStatus::NoService;
    }
    return SmartCardStatus::Ok;
}

SmartCardStatus CcidReader::enumerateEndpoints(std::vector<EndpointInfo>& out)
{
    out.clear();
    const auto ctxStatus = ensureContext();
    if (ctxStatus != SmartCardStatus::Ok)
    {
        return ctxStatus;
    }

    libusb_device** list = nullptr;
    const ssize_t count  = libusb_get_device_list(_context, &list);
    if (count < 0 || list == nullptr)
    {
        return SmartCardStatus::NoService;
    }

    for (ssize_t i = 0; i < count; ++i)
    {
        libusb_device* dev = list[i];
        libusb_device_descriptor devDesc{};
        if (libusb_get_device_descriptor(dev, &devDesc) != LIBUSB_SUCCESS)
        {
            continue;
        }

        libusb_config_descriptor* config = nullptr;
        if (libusb_get_active_config_descriptor(dev, &config) != LIBUSB_SUCCESS || config == nullptr)
        {
            continue;
        }

        const std::uint8_t bus  = libusb_get_bus_number(dev);
        const std::uint8_t addr = libusb_get_device_address(dev);

        for (std::uint8_t ifIdx = 0; ifIdx < config->bNumInterfaces; ++ifIdx)
        {
            const libusb_interface& iface = config->interface[ifIdx];
            for (int altIdx = 0; altIdx < iface.num_altsetting; ++altIdx)
            {
                const libusb_interface_descriptor& alt = iface.altsetting[altIdx];
                if (alt.bInterfaceClass != CcidConstants::UsbClassSmartCard)
                {
                    continue;
                }

                std::uint8_t bulkIn  = 0;
                std::uint8_t bulkOut = 0;
                std::uint16_t maxIn  = 64U;
                std::uint16_t maxOut = 64U;

                for (std::uint8_t epIdx = 0; epIdx < alt.bNumEndpoints; ++epIdx)
                {
                    const libusb_endpoint_descriptor& ep = alt.endpoint[epIdx];
                    if ((ep.bmAttributes & LIBUSB_TRANSFER_TYPE_MASK) != LIBUSB_TRANSFER_TYPE_BULK)
                    {
                        continue;
                    }
                    if ((ep.bEndpointAddress & LIBUSB_ENDPOINT_DIR_MASK) == LIBUSB_ENDPOINT_IN)
                    {
                        bulkIn = ep.bEndpointAddress;
                        maxIn  = ep.wMaxPacketSize;
                    }
                    else
                    {
                        bulkOut = ep.bEndpointAddress;
                        maxOut  = ep.wMaxPacketSize;
                    }
                }

                if (bulkIn == 0U || bulkOut == 0U)
                {
                    continue;
                }

                std::uint8_t slotCount = 1U;
                if (alt.extra != nullptr &&
                    static_cast<std::size_t>(alt.extra_length) > CcidDescSlotsOffset &&
                    alt.extra[1] == CcidConstants::DescriptorType)
                {
                    slotCount = static_cast<std::uint8_t>(alt.extra[CcidDescSlotsOffset] + 1U);
                }

                for (std::uint8_t slot = 0; slot < slotCount; ++slot)
                {
                    EndpointInfo info;
                    info.name            = formatReaderName(dev, devDesc, bus, addr, slot);
                    info.bus             = bus;
                    info.address         = addr;
                    info.interfaceNumber = alt.bInterfaceNumber;
                    info.slot            = slot;
                    info.bulkOutEp       = bulkOut;
                    info.bulkInEp        = bulkIn;
                    info.maxPacketOut    = maxOut;
                    info.maxPacketIn     = maxIn;
                    out.push_back(std::move(info));
                }
                break;
            }
        }
        libusb_free_config_descriptor(config);
    }

    libusb_free_device_list(list, 1);
    return SmartCardStatus::Ok;
}

SmartCardStatus CcidReader::listReaders(std::vector<std::string>& readers)
{
    readers.clear();
    std::vector<EndpointInfo> endpoints;
    const auto status = enumerateEndpoints(endpoints);
    if (status != SmartCardStatus::Ok)
    {
        return status;
    }

    readers.reserve(endpoints.size());
    for (const auto& ep : endpoints)
    {
        readers.push_back(ep.name);
    }
    return SmartCardStatus::Ok;
}

SmartCardStatus CcidReader::exchangeFrame(const std::vector<std::uint8_t>& tx,
                                          CcidResponse& rx)
{
    if (_handle == nullptr || tx.size() < CcidConstants::HeaderSize)
    {
        return SmartCardStatus::InvalidArgument;
    }

    int transferred = 0;
    int rc          = libusb_bulk_transfer(_handle,
                                  _activeEndpoint.bulkOutEp,
                                  const_cast<unsigned char*>(tx.data()),
                                  static_cast<int>(tx.size()),
                                  &transferred,
                                  UsbTimeoutMs);
    if (rc != LIBUSB_SUCCESS || transferred != static_cast<int>(tx.size()))
    {
        return SmartCardStatus::TransmitFailed;
    }

    if (_activeEndpoint.maxPacketOut > 0U &&
        (tx.size() % static_cast<std::size_t>(_activeEndpoint.maxPacketOut)) == 0U)
    {
        int zlpTransferred = 0;
        (void)libusb_bulk_transfer(_handle,
                                   _activeEndpoint.bulkOutEp,
                                   nullptr,
                                   0,
                                   &zlpTransferred,
                                   UsbTimeoutMs);
    }

    const std::uint8_t expectedSeq = tx[6];
    std::vector<std::uint8_t> rawRx(MaxRxBuffer, 0U);

    for (int attempt = 0; attempt < MaxWtxRetries; ++attempt)
    {
        int rxLen = 0;
        rc        = libusb_bulk_transfer(_handle,
                                  _activeEndpoint.bulkInEp,
                                  rawRx.data(),
                                  static_cast<int>(rawRx.size()),
                                  &rxLen,
                                  UsbTimeoutMs);
        if (rc != LIBUSB_SUCCESS || rxLen < static_cast<int>(CcidConstants::HeaderSize))
        {
            return SmartCardStatus::TransmitFailed;
        }

        std::vector<std::uint8_t> frame(rawRx.begin(), rawRx.begin() + rxLen);
        if (!parseCcidResponse(frame, rx) || rx.seq != expectedSeq)
        {
            return SmartCardStatus::TransmitFailed;
        }

        if (rx.cmdStatus == CcidCommandStatus::TimeExtension)
        {
            continue;
        }
        return SmartCardStatus::Ok;
    }

    return SmartCardStatus::TransmitFailed;
}

SmartCardStatus CcidReader::connect(const std::string_view readerName,
                                    const ShareMode /*shareMode*/,
                                    const TransmissionProtocol preferredProtocol)
{
    if (readerName.empty())
    {
        return SmartCardStatus::InvalidArgument;
    }

    if (_connected)
    {
        (void)disconnect(ResetDisposition::Leave);
    }

    std::vector<EndpointInfo> endpoints;
    const auto enumStatus = enumerateEndpoints(endpoints);
    if (enumStatus != SmartCardStatus::Ok)
    {
        return enumStatus;
    }
    if (endpoints.empty())
    {
        return SmartCardStatus::NoReaders;
    }

    const auto it = std::find_if(endpoints.begin(),
                                 endpoints.end(),
                                 [readerName](const EndpointInfo& ep) {
                                     return ep.name == readerName;
                                 });
    if (it == endpoints.end())
    {
        return SmartCardStatus::ReaderNotFound;
    }

    libusb_device** list = nullptr;
    const ssize_t count  = libusb_get_device_list(_context, &list);
    if (count < 0 || list == nullptr)
    {
        return SmartCardStatus::NoService;
    }

    libusb_device_handle* openedHandle = nullptr;
    for (ssize_t i = 0; i < count; ++i)
    {
        if (libusb_get_bus_number(list[i]) == it->bus &&
            libusb_get_device_address(list[i]) == it->address)
        {
            if (libusb_open(list[i], &openedHandle) != LIBUSB_SUCCESS)
            {
                openedHandle = nullptr;
            }
            break;
        }
    }
    libusb_free_device_list(list, 1);

    if (openedHandle == nullptr)
    {
        return SmartCardStatus::SharingViolation;
    }

    (void)libusb_set_auto_detach_kernel_driver(openedHandle, 1);
    if (libusb_claim_interface(openedHandle, static_cast<int>(it->interfaceNumber)) !=
        LIBUSB_SUCCESS)
    {
        libusb_close(openedHandle);
        return SmartCardStatus::SharingViolation;
    }

    _handle         = openedHandle;
    _activeEndpoint = *it;

    static constexpr std::array<CcidPowerSelect, 3> Voltages{
        CcidPowerSelect::Automatic,
        CcidPowerSelect::Volts5_0,
        CcidPowerSelect::Volts3_0,
    };

    CcidResponse powerRsp{};
    bool powered = false;
    for (const auto voltage : Voltages)
    {
        const auto powerReq = buildCcidIccPowerOn(_activeEndpoint.slot, nextSeq(), voltage);
        if (exchangeFrame(powerReq, powerRsp) == SmartCardStatus::Ok &&
            powerRsp.cmdStatus == CcidCommandStatus::ProcessedNoError &&
            powerRsp.iccStatus != CcidIccStatus::NoIccPresent)
        {
            powered = true;
            break;
        }
        if (powerRsp.iccStatus == CcidIccStatus::NoIccPresent)
        {
            (void)disconnect(ResetDisposition::Leave);
            return SmartCardStatus::NoCard;
        }
    }

    if (!powered)
    {
        (void)disconnect(ResetDisposition::Leave);
        return SmartCardStatus::TransmitFailed;
    }

    _atr = std::move(powerRsp.data);
    const auto inferred = inferProtocolFromAtr(_atr);
    _protocol           = (preferredProtocol == TransmissionProtocol::Any)
                              ? inferred
                              : preferredProtocol;

    const auto ccidProto = (_protocol == TransmissionProtocol::T1)
                               ? CcidProtocolNum::T1
                               : CcidProtocolNum::T0;
    CcidResponse paramRsp{};
    (void)exchangeFrame(buildCcidSetParameters(_activeEndpoint.slot, nextSeq(), ccidProto),
                        paramRsp);

    _connected = true;
    return SmartCardStatus::Ok;
}

SmartCardStatus CcidReader::disconnect(const ResetDisposition disposition)
{
    if (_handle == nullptr)
    {
        _connected = false;
        _protocol  = TransmissionProtocol::Any;
        _atr.clear();
        return SmartCardStatus::Ok;
    }

    if (disposition == ResetDisposition::Unpower ||
        disposition == ResetDisposition::Reset)
    {
        CcidResponse rsp{};
        (void)exchangeFrame(buildCcidIccPowerOff(_activeEndpoint.slot, nextSeq()), rsp);
    }

    (void)libusb_release_interface(_handle, static_cast<int>(_activeEndpoint.interfaceNumber));
    libusb_close(_handle);
    _handle    = nullptr;
    _connected = false;
    _protocol  = TransmissionProtocol::Any;
    _atr.clear();
    return SmartCardStatus::Ok;
}

bool CcidReader::isConnected() const noexcept
{
    return _connected;
}

TransmissionProtocol CcidReader::activeProtocol() const noexcept
{
    return _protocol;
}

const std::vector<std::uint8_t>& CcidReader::atr() const noexcept
{
    return _atr;
}

SmartCardStatus CcidReader::transmit(const std::vector<std::uint8_t>& commandApdu,
                                     std::vector<std::uint8_t>& responseApdu)
{
    responseApdu.clear();
    if (!_connected || _handle == nullptr)
    {
        return SmartCardStatus::NoCard;
    }
    if (commandApdu.empty())
    {
        return SmartCardStatus::InvalidArgument;
    }

    const auto frame = buildCcidXfrBlock(_activeEndpoint.slot, nextSeq(), commandApdu);
    CcidResponse rx{};
    const auto status = exchangeFrame(frame, rx);
    if (status != SmartCardStatus::Ok)
    {
        return status;
    }
    if (rx.cmdStatus != CcidCommandStatus::ProcessedNoError)
    {
        return (rx.iccStatus == CcidIccStatus::NoIccPresent)
                   ? SmartCardStatus::NoCard
                   : SmartCardStatus::TransmitFailed;
    }
    if (rx.data.size() < 2U)
    {
        return SmartCardStatus::TransmitFailed;
    }

    responseApdu = std::move(rx.data);
    return SmartCardStatus::Ok;
}

std::unique_ptr<ISmartCardReader> makeSmartCardReader()
{
    return std::make_unique<CcidReader>();
}

} // namespace tools::os::smartcard
