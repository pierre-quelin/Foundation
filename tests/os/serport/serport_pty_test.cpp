/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 */

#include "tools/design/config/Config.hpp"
#include "tools/design/factory/ApplicationServices.hpp"
#include "tools/design/factory/Factory.hpp"
#include "os/serport/FactorySerport.hpp"
#include "os/serport/Serport.h"
#include "util/chrono/Delay.hpp"

#include <boost/test/unit_test.hpp>

#if defined(__linux__)
#include <fcntl.h>
#include <stdlib.h>
#include <unistd.h>
#endif

#include <cstring>
#include <string>

namespace
{

using tools::design::ApplicationServices;
using tools::design::config::createLocalFromString;
using tools::design::factory::create;
using os::serport::ISerport;
using os::serport::FactorySerport;
using namespace util::chrono::literals;

} // namespace

BOOST_AUTO_TEST_SUITE(serport_pty_suite)

#if defined(__linux__)
BOOST_AUTO_TEST_CASE(serport_linux_pty_roundtrip_and_controls)
{
    const int master = ::posix_openpt(O_RDWR | O_NOCTTY);
    BOOST_REQUIRE_GE(master, 0);
    BOOST_REQUIRE_EQUAL(::grantpt(master), 0);
    BOOST_REQUIRE_EQUAL(::unlockpt(master), 0);
    const char* slaveName = ::ptsname(master);
    BOOST_REQUIRE(slaveName != nullptr);

    const std::string json = std::string(R"({
      "Port": {
        "InstanceOf": "os::serport::FactorySerport",
        "DeviceName": ")") +
                             slaveName + R"("
      }
    })";
    const auto center = createLocalFromString(json);
    ApplicationServices app;
    app.config = center;

    auto port = create<FactorySerport>(app, center->root()["Port"]);
    BOOST_REQUIRE(port);
    BOOST_CHECK(port->isReady());

    BOOST_CHECK(
        port->setParams(ISerport::BitRate::BITRATE_115200,
                        ISerport::DataBit::DATABIT_8,
                        ISerport::Parity::PARITY_NONE,
                        ISerport::StopBit::STOPBIT_1) ==
        os::serport::SerialError::None);
    BOOST_CHECK(port->setFlowCtrl(ISerport::FlowCtrl::FLOW_CTRL_NONE) ==
                os::serport::SerialError::None);

    const char tx[] = "PING";
    const auto wr = port->write(tx, 4);
    BOOST_CHECK(wr.ok());
    BOOST_CHECK_EQUAL(wr.value, 4U);

    char masterRx[16] = {};
    const ssize_t nMaster = ::read(master, masterRx, sizeof(masterRx));
    BOOST_REQUIRE_EQUAL(nMaster, 4);
    BOOST_CHECK_EQUAL(std::string(masterRx, 4), "PING");

    const char masterTx[] = "PONG";
    BOOST_REQUIRE_EQUAL(::write(master, masterTx, 4), 4);

    char rx[16] = {};
    const auto rd = port->read(rx, 4, 500_ms);
    BOOST_REQUIRE(rd.ok());
    BOOST_REQUIRE_EQUAL(rd.value, 4U);
    BOOST_CHECK_EQUAL(std::string(rx, 4), "PONG");

    BOOST_CHECK(port->getNRead().ok());
    BOOST_CHECK(port->getNWrite().error == os::serport::SerialError::NotSupported);
    BOOST_CHECK(port->cancel() == os::serport::SerialError::NotSupported);
    BOOST_CHECK(port->flush() == os::serport::SerialError::None);
    BOOST_CHECK(port->rflush() == os::serport::SerialError::None);
    BOOST_CHECK(port->wflush() == os::serport::SerialError::None);

    port.reset();
    ::close(master);
}
#else
BOOST_AUTO_TEST_CASE(serport_linux_pty_skipped_non_linux)
{
    BOOST_CHECK(true);
}
#endif

BOOST_AUTO_TEST_SUITE_END()
