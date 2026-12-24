/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 */

#include "protocol/usb/UsbAoaTransport.hpp"

#include <boost/test/unit_test.hpp>

#include <atomic>
#include <cstring>
#include <mutex>
#include <queue>
#include <string>

using namespace protocol::usb;
using namespace tools::design::ipc;

namespace
{

class FakeUsbAoaEndpoint final : public IUsbAoaEndpoint
{
public:
    bool openResult{true};
    std::vector<std::string> writtenLines;
    std::queue<std::string> rxChunks;
    std::atomic<bool> closed{false};
    std::mutex mutex;

    bool open(const UsbAoaConfig& /*config*/) override
    {
        closed.store(false);
        return openResult;
    }

    void close() override { closed.store(true); }

    [[nodiscard]] util::error::IoResult<UsbError> readBulk(std::uint8_t* dst,
                                                           const std::size_t maxBytes,
                                                           const std::uint32_t /*timeoutMs*/) override
    {
        if (closed.load())
        {
            return {0U, UsbError::NotOpen};
        }
        std::lock_guard<std::mutex> lock(mutex);
        if (rxChunks.empty())
        {
            return {0U, UsbError::Timeout};
        }
        const std::string chunk = std::move(rxChunks.front());
        rxChunks.pop();
        const std::size_t n = std::min(maxBytes, chunk.size());
        std::memcpy(dst, chunk.data(), n);
        return {n, UsbError::None};
    }

    bool writeBulk(const std::uint8_t* src,
                   const std::size_t len,
                   const std::uint32_t /*timeoutMs*/) override
    {
        std::lock_guard<std::mutex> lock(mutex);
        writtenLines.emplace_back(reinterpret_cast<const char*>(src), len);
        return true;
    }
};

} // namespace

BOOST_AUTO_TEST_CASE(usb_aoa_device_ids_and_transport_roundtrip)
{
    BOOST_CHECK(isAoaAccessoryDevice(AoaGoogleVid, AoaPidAccessory));
    BOOST_CHECK(isAoaAccessoryDevice(AoaGoogleVid, AoaPidAccessoryAdb));
    BOOST_CHECK(!isAoaAccessoryDevice(0x04D8U, 0x00DDU));

    auto fake = std::make_unique<FakeUsbAoaEndpoint>();
    auto* ptr = fake.get();

    BridgeMessage evt;
    evt.domain  = BridgeDomain::Hal;
    evt.type    = BridgeMessageType::Evt;
    evt.op      = "hal.card_present";
    evt.payload = {{"uid", "04112233"}};
    ptr->rxChunks.push(encodeNdjsonLine(evt));

    UsbAoaTransport transport(UsbAoaConfig{}, std::move(fake));
    std::string receivedOp;
    std::mutex rxMutex;
    transport.setMessageHandler([&](const BridgeMessage& msg) {
        std::lock_guard<std::mutex> lock(rxMutex);
        receivedOp = msg.op;
    });

    BOOST_REQUIRE(transport.open());
    BOOST_CHECK(transport.state() == LinkState::Online);

    BridgeMessage cmd;
    cmd.domain = BridgeDomain::Hal;
    cmd.type   = BridgeMessageType::Req;
    cmd.id     = "1";
    cmd.op     = "hal.exchange";
    BOOST_CHECK(transport.send(cmd));
    BOOST_CHECK_EQUAL(ptr->writtenLines.size(), 1U);

    for (int i = 0; i < 50; ++i)
    {
        {
            std::lock_guard<std::mutex> lock(rxMutex);
            if (!receivedOp.empty())
            {
                break;
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }

    {
        std::lock_guard<std::mutex> lock(rxMutex);
        BOOST_CHECK_EQUAL(receivedOp, "hal.card_present");
    }

    transport.close();
    BOOST_CHECK(transport.state() == LinkState::Offline);
}
