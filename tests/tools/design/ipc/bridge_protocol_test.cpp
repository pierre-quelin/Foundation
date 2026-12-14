/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 */

#include "tools/design/ipc/BridgeProtocol.hpp"
#include "tools/design/ipc/BridgeSession.hpp"
#include "tools/design/ipc/LanBridgeTransport.hpp"
#include "tools/design/ipc/TlsPairing.hpp"

#include <boost/test/unit_test.hpp>

#include <string>

using namespace tools::design::ipc;

BOOST_AUTO_TEST_CASE(bridge_protocol_ndjson_roundtrip_and_framer)
{
    BridgeMessage req;
    req.domain  = BridgeDomain::Hal;
    req.type    = BridgeMessageType::Req;
    req.id      = "42";
    req.op      = "hal.exchange_batch";
    req.payload = {{"apdus", {"00A4040008", "00B2013C1D"}}, {"stopOnError", true}};

    const std::string line = encodeNdjsonLine(req);
    BOOST_REQUIRE(!line.empty());
    BOOST_CHECK_EQUAL(line.back(), '\n');

    BridgeMessage decoded;
    BOOST_REQUIRE(tryDecodeNdjsonLine(line, decoded));
    BOOST_CHECK(decoded.domain == BridgeDomain::Hal);
    BOOST_CHECK(decoded.type == BridgeMessageType::Req);
    BOOST_CHECK_EQUAL(decoded.id, "42");
    BOOST_CHECK_EQUAL(decoded.op, "hal.exchange_batch");
    BOOST_CHECK_EQUAL(decoded.payload["stopOnError"].get<bool>(), true);

    // Split across partial chunks + CRLF
    NdjsonFramer framer;
    const std::size_t split = line.size() / 2U;
    BOOST_CHECK(framer.feed(std::string_view(line).substr(0, split)).empty());
    BOOST_CHECK_GT(framer.bufferedBytes(), 0U);
    const auto msgs = framer.feed(std::string_view(line).substr(split));
    BOOST_REQUIRE_EQUAL(msgs.size(), 1U);
    BOOST_CHECK_EQUAL(msgs[0].id, "42");
    BOOST_CHECK_EQUAL(framer.bufferedBytes(), 0U);
}

BOOST_AUTO_TEST_CASE(bridge_session_loopback_request_reply_and_event)
{
    LoopbackBridgeTransport clientLink;
    LoopbackBridgeTransport serverLink;
    LoopbackBridgeTransport::linkPair(clientLink, serverLink);

    BridgeSession client(clientLink);
    BridgeSession server(serverLink);

    server.setRequestHandler([&](const BridgeMessage& req) {
        BOOST_CHECK(req.domain == BridgeDomain::Sam);
        BOOST_CHECK_EQUAL(req.op, "sam.transmit_batch");
        server.reply(req, BridgeStatus::Ok, {{"rapdus", {"9000", "9000"}}});
    });

    std::string lastEventOp;
    client.setEventHandler([&](const BridgeMessage& evt) { lastEventOp = evt.op; });

    BOOST_REQUIRE(clientLink.open());
    BOOST_REQUIRE(serverLink.open());

    const auto rsp = client.request(
        BridgeDomain::Sam, "sam.transmit_batch", {{"slot", 0}, {"apdus", {"0084000004"}}});
    BOOST_REQUIRE(rsp.has_value());
    BOOST_CHECK(rsp->status == BridgeStatus::Ok);
    BOOST_CHECK_EQUAL(rsp->payload["rapdus"].size(), 2U);

    BOOST_CHECK(server.emitEvent(BridgeDomain::Hal, "hal.card_present", {{"uid", "04AABBCC"}}));
    BOOST_CHECK_EQUAL(lastEventOp, "hal.card_present");
}

BOOST_AUTO_TEST_CASE(tls_pairing_fingerprint_qr_and_pinned_store)
{
    const std::string rawFp =
        "AA:BB:CC:DD:EE:FF:00:11:22:33:44:55:66:77:88:99:"
        "AA:BB:CC:DD:EE:FF:00:11:22:33:44:55:66:77:88:99";
    const auto norm = normalizeSha256Fingerprint(rawFp);
    BOOST_REQUIRE(norm.has_value());
    BOOST_CHECK_EQUAL(norm->size(), 64U);

    PairingInfo info;
    info.host              = "192.168.1.50";
    info.port              = 9443U;
    info.serviceName       = "NfcBridge";
    info.sha256Fingerprint = *norm;

    const auto parsed = PairingInfo::fromJsonString(info.toJsonString());
    BOOST_REQUIRE(parsed.has_value());
    BOOST_CHECK_EQUAL(parsed->host, "192.168.1.50");
    BOOST_CHECK_EQUAL(parsed->port, 9443U);
    BOOST_CHECK_EQUAL(parsed->shortCode(), info.shortCode());
    BOOST_CHECK_EQUAL(parsed->shortCode().size(), 6U);

    PinnedPeerStore store;
    BOOST_CHECK(store.trust("phone-1", rawFp));
    BOOST_CHECK(store.isTrusted("phone-1", *norm));
    BOOST_CHECK(!store.isTrusted("phone-1", std::string(64U, '0')));

    PinnedPeerStore restored;
    BOOST_REQUIRE(restored.loadJson(store.toJson()));
    BOOST_CHECK(restored.isTrusted("phone-1", *norm));
    BOOST_CHECK(restored.revoke("phone-1"));
    BOOST_CHECK(!restored.isTrusted("phone-1", *norm));
}

BOOST_AUTO_TEST_CASE(lan_bridge_transport_initializes_os_tls_identity)
{
    LanBridgeOptions opts;
    opts.role        = LanBridgeRole::Server;
    opts.port        = 0U;
    opts.serviceName = "FoundationTestBridge";

    LanBridgeTransport transport(opts);
#if defined(_WIN32) || defined(FOUNDATION_HAS_SYSTEM_OPENSSL)
    BOOST_CHECK(transport.isOsTlsReady());
    const auto fp = transport.localSha256Fingerprint();
    BOOST_CHECK_EQUAL(fp.size(), 64U);
    BOOST_CHECK_EQUAL(transport.pairingInfo().shortCode().size(), 6U);
#else
    BOOST_CHECK(!transport.isOsTlsReady());
#endif
}
