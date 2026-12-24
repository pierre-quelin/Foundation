/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 */

#include "protocol/usb/UsbAoaTransport.hpp"

#include <array>
#include <utility>

namespace protocol::usb
{

namespace
{

class NullUsbAoaEndpoint final : public IUsbAoaEndpoint
{
public:
    bool open(const UsbAoaConfig& /*config*/) override { return false; }
    void close() override {}
    [[nodiscard]] util::error::IoResult<UsbError> readBulk(std::uint8_t* /*dst*/, std::size_t /*maxBytes*/, std::uint32_t /*timeoutMs*/) override
    {
        return {0U, UsbError::NotOpen};
    }
    bool writeBulk(const std::uint8_t* /*src*/,
                   std::size_t /*len*/,
                   std::uint32_t /*timeoutMs*/) override
    {
        return false;
    }
};

} // namespace

UsbAoaTransport::UsbAoaTransport(UsbAoaConfig config, std::unique_ptr<IUsbAoaEndpoint> endpoint) :
    _config(std::move(config)),
    _endpoint(endpoint ? std::move(endpoint) : std::make_unique<NullUsbAoaEndpoint>())
{
}

UsbAoaTransport::~UsbAoaTransport()
{
    close();
}

void UsbAoaTransport::setState(const tools::design::ipc::LinkState next)
{
    tools::design::ipc::BridgeLinkStateHandler cb;
    {
        std::lock_guard<std::mutex> lock(_stateMutex);
        _state = next;
        cb     = _linkHandler;
    }
    if (cb)
    {
        cb(next);
    }
}

bool UsbAoaTransport::open()
{
    close();
    setState(tools::design::ipc::LinkState::Connecting);
    if (!_endpoint->open(_config))
    {
        setState(tools::design::ipc::LinkState::Offline);
        return false;
    }
    _stopRequested.store(false);
    setState(tools::design::ipc::LinkState::Online);
    _worker = std::thread([this]() { readLoop(); });
    return true;
}

void UsbAoaTransport::close()
{
    _stopRequested.store(true);
    _endpoint->close();
    if (_worker.joinable())
    {
        _worker.join();
    }
    setState(tools::design::ipc::LinkState::Offline);
}

tools::design::ipc::LinkState UsbAoaTransport::state() const
{
    std::lock_guard<std::mutex> lock(_stateMutex);
    return _state;
}

bool UsbAoaTransport::send(const tools::design::ipc::BridgeMessage& message)
{
    if (state() != tools::design::ipc::LinkState::Online)
    {
        return false;
    }
    const std::string line = tools::design::ipc::encodeNdjsonLine(message);
    std::lock_guard<std::mutex> lock(_writeMutex);
    return _endpoint->writeBulk(
        reinterpret_cast<const std::uint8_t*>(line.data()), line.size(), _config.writeTimeoutMs);
}

void UsbAoaTransport::setMessageHandler(tools::design::ipc::BridgeMessageHandler handler)
{
    std::lock_guard<std::mutex> lock(_stateMutex);
    _messageHandler = std::move(handler);
}

void UsbAoaTransport::setLinkStateHandler(tools::design::ipc::BridgeLinkStateHandler handler)
{
    std::lock_guard<std::mutex> lock(_stateMutex);
    _linkHandler = std::move(handler);
}

void UsbAoaTransport::readLoop()
{
    tools::design::ipc::NdjsonFramer framer;
    std::array<std::uint8_t, 4096U> buf{};

    while (!_stopRequested.load())
    {
        const auto res = _endpoint->readBulk(buf.data(), buf.size(), _config.readTimeoutMs);
        if (!res && res.error != UsbError::Timeout)
        {
            if (res.value > 0U)
            {
                const std::string_view partial(reinterpret_cast<const char*>(buf.data()), res.value);
                (void)framer.feed(partial);
            }
            break;
        }
        if (res.value == 0U)
        {
            continue;
        }
        const std::string_view chunk(reinterpret_cast<const char*>(buf.data()), res.value);
        const auto msgs = framer.feed(chunk);
        tools::design::ipc::BridgeMessageHandler cb;
        {
            std::lock_guard<std::mutex> lock(_stateMutex);
            cb = _messageHandler;
        }
        if (cb)
        {
            for (const auto& msg : msgs)
            {
                cb(msg);
            }
        }
    }

    if (!_stopRequested.load())
    {
        setState(tools::design::ipc::LinkState::Offline);
    }
}

} // namespace protocol::usb
