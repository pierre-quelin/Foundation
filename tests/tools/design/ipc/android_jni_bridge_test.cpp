/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file android_jni_bridge_test.cpp
 * @brief Host unit tests for Android JNI @ref tools::design::ipc::LanBridgeTransport backend.
 */
#include <boost/test/unit_test.hpp>

#include "tools/design/ipc/LanBridgeTransport.hpp"
#include "tools/design/ipc/_android/AndroidTlsBridgeOps.hpp"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <string>
#include <vector>

namespace
{

using tools::design::ipc::BridgeDomain;
using tools::design::ipc::BridgeMessage;
using tools::design::ipc::BridgeMessageType;
using tools::design::ipc::LanBridgeOptions;
using tools::design::ipc::LanBridgeRole;
using tools::design::ipc::LanBridgeTransport;
using tools::design::ipc::LinkState;
using tools::design::ipc::android::AndroidTlsBridgeOps;
using tools::design::ipc::android::ReadFrameResult;
using tools::design::ipc::android::ReadFrameStatus;
using tools::design::ipc::android::setAndroidTlsBridgeOpsFactory;

struct FakeBridgeState
{
    bool ready{true};
    bool openResult{true};
    bool sendResult{true};
    std::string localFp{"AA:BB:CC:DD:EE:FF:00:11:22:33:44:55:66:77:88:99:AA:BB:CC:DD:EE:FF:00:11:22:33:44:55:66:77:88:99"};
    std::string peerFp{"11:22:33:44:55:66:77:88:99:00:AA:BB:CC:DD:EE:FF:11:22:33:44:55:66:77:88:99:00:AA:BB:CC:DD:EE:FF"};

    std::mutex mutex;
    std::condition_variable cv;
    bool closed{false};
    std::deque<ReadFrameResult> incoming;
    std::vector<std::string> sentLines;

    void pushIncoming(ReadFrameResult item)
    {
        {
            std::lock_guard<std::mutex> lock(mutex);
            incoming.push_back(std::move(item));
        }
        cv.notify_all();
    }
};

class FakeAndroidTlsBridgeOps final : public AndroidTlsBridgeOps
{
public:
    explicit FakeAndroidTlsBridgeOps(std::shared_ptr<FakeBridgeState> st) : _st(std::move(st)) {}

    bool isReady() const noexcept override { return _st->ready; }

    bool open(const LanBridgeOptions&) override
    {
        std::lock_guard<std::mutex> lock(_st->mutex);
        _st->closed = false;
        return _st->openResult;
    }

    void close() noexcept override
    {
        {
            std::lock_guard<std::mutex> lock(_st->mutex);
            _st->closed = true;
        }
        _st->cv.notify_all();
    }

    bool sendLine(const std::string& ndjsonLine) override
    {
        std::lock_guard<std::mutex> lock(_st->mutex);
        _st->sentLines.push_back(ndjsonLine);
        return _st->sendResult;
    }

    ReadFrameResult readLine() override
    {
        std::unique_lock<std::mutex> lock(_st->mutex);
        _st->cv.wait(lock, [this]() { return _st->closed || !_st->incoming.empty(); });
        if (!_st->incoming.empty())
        {
            ReadFrameResult out = std::move(_st->incoming.front());
            _st->incoming.pop_front();
            return out;
        }
        return {ReadFrameStatus::Closed, {}};
    }

    std::string localSha256Fingerprint() const override { return _st->localFp; }
    std::string lastPeerFingerprint() const override { return _st->peerFp; }

private:
    std::shared_ptr<FakeBridgeState> _st;
};

struct ScopedFactoryReset
{
    ~ScopedFactoryReset() { setAndroidTlsBridgeOpsFactory(nullptr); }
};

} // namespace

BOOST_AUTO_TEST_SUITE(AndroidJniBridgeTests)

BOOST_AUTO_TEST_CASE(UninitializedRuntimeFailsCleanly)
{
    ScopedFactoryReset guard;
    setAndroidTlsBridgeOpsFactory(nullptr);

    LanBridgeTransport transport(LanBridgeOptions{});
    BOOST_CHECK(!transport.isOsTlsReady());
    BOOST_CHECK(!transport.open());
    BOOST_CHECK(transport.state() == LinkState::Offline);
    BOOST_CHECK(transport.lastPeerFingerprint().empty());
}

BOOST_AUTO_TEST_CASE(TransitionsSendReceiveAndPairingMetadata)
{
    ScopedFactoryReset guard;
    auto fake = std::make_shared<FakeBridgeState>();
    setAndroidTlsBridgeOpsFactory([fake]() { return std::make_unique<FakeAndroidTlsBridgeOps>(fake); });

    LanBridgeOptions opts{};
    opts.role        = LanBridgeRole::Client;
    opts.host        = "127.0.0.1";
    opts.port        = 9443U;
    opts.serviceName = "FoundationAndroidTest";

    LanBridgeTransport transport(opts);
    std::vector<LinkState> transitions;
    transport.setLinkStateHandler([&transitions](LinkState s) { transitions.push_back(s); });

    std::mutex rxMutex;
    std::condition_variable rxCv;
    std::vector<BridgeMessage> received;
    transport.setMessageHandler([&](const BridgeMessage& msg)
                                {
        {
            std::lock_guard<std::mutex> lock(rxMutex);
            received.push_back(msg);
        }
        rxCv.notify_all(); });

    BOOST_REQUIRE(transport.isOsTlsReady());
    BOOST_REQUIRE(transport.open());
    BOOST_CHECK(transport.state() == LinkState::Online);

    BridgeMessage outgoing{};
    outgoing.domain = BridgeDomain::Sys;
    outgoing.type   = BridgeMessageType::Req;
    outgoing.id     = "req-1";
    outgoing.op     = "ping";
    BOOST_CHECK(transport.send(outgoing));
    BOOST_REQUIRE_EQUAL(fake->sentLines.size(), 1U);

    // Malformed line is ignored, valid line is decoded and delivered.
    fake->pushIncoming({ReadFrameStatus::Ok, "{broken"});
    fake->pushIncoming({ReadFrameStatus::Ok, tools::design::ipc::encodeNdjsonLine(outgoing)});

    {
        std::unique_lock<std::mutex> lock(rxMutex);
        BOOST_REQUIRE(rxCv.wait_for(lock, std::chrono::seconds(2), [&]() { return received.size() == 1U; }));
    }
    BOOST_CHECK_EQUAL(received[0].id, "req-1");
    BOOST_CHECK_EQUAL(received[0].op, "ping");

    const auto info = transport.pairingInfo();
    BOOST_CHECK_EQUAL(info.serviceName, "FoundationAndroidTest");
    BOOST_CHECK_EQUAL(info.port, 9443U);
    BOOST_CHECK_EQUAL(info.sha256Fingerprint.size(), 64U);
    BOOST_CHECK_EQUAL(transport.lastPeerFingerprint().size(), 64U);

    transport.close();
    BOOST_CHECK(transport.state() == LinkState::Offline);
    BOOST_REQUIRE_GE(transitions.size(), 3U);
    BOOST_CHECK(transitions.front() == LinkState::Connecting);
    BOOST_CHECK(transitions[1] == LinkState::Online);
    BOOST_CHECK(transitions.back() == LinkState::Offline);
}

BOOST_AUTO_TEST_CASE(HandshakeFailureTransitionsBackToOffline)
{
    ScopedFactoryReset guard;
    auto fake        = std::make_shared<FakeBridgeState>();
    fake->openResult = false;
    setAndroidTlsBridgeOpsFactory([fake]() { return std::make_unique<FakeAndroidTlsBridgeOps>(fake); });

    LanBridgeTransport transport(LanBridgeOptions{});
    BOOST_CHECK(!transport.open());
    BOOST_CHECK(transport.state() == LinkState::Offline);
}

BOOST_AUTO_TEST_SUITE_END()
