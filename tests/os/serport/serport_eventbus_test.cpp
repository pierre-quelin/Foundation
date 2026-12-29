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
#include "tools/design/factory/IObject.hpp"
#include "tools/design/factory/Obtain.hpp"
#include "tools/design/factory/Register.hpp"
#include "tools/design/ipc/EventBusBoot.hpp"
#include "tools/design/ipc/IEventBus.hpp"
#include "os/serport/ISerport.h"
#include "os/serport/SerportGhost.hpp"
#include "util/chrono/Delay.hpp"
#include "util/logger/Logger.hpp"

#include <boost/test/unit_test.hpp>

#include <algorithm>
#include <chrono>
#include <cstring>
#include <deque>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

using namespace tools::design;
using namespace tools::design::config;
using namespace tools::design::factory;
using namespace tools::design::ipc;
using namespace util::chrono::literals;

namespace os::serport::test
{

class FakeSerport : public factory::IObject, public ISerport
{
public:
    FakeSerport(const ApplicationServices& /*app*/, Node /*node*/) {}

    [[nodiscard]] util::error::IoResult<SerialError> read(char* buffer, unsigned int size) override
    {
        return read(buffer, size, 0_ms);
    }

    [[nodiscard]] util::error::IoResult<SerialError> read(char* buffer, unsigned int size, util::chrono::Delay delay) override
    {
        const auto deadline =
            std::chrono::steady_clock::now() +
            std::chrono::duration_cast<std::chrono::milliseconds>(delay.toNanoseconds());
        for (;;)
        {
            {
                std::lock_guard<std::mutex> lock(_mutex);
                if (!_rx.empty())
                {
                    const unsigned int n =
                        static_cast<unsigned int>(std::min(_rx.size(), static_cast<std::size_t>(size)));
                    for (unsigned int i = 0; i < n; ++i)
                    {
                        buffer[i] = _rx.front();
                        _rx.pop_front();
                    }
                    return {static_cast<std::size_t>(n), SerialError::None};
                }
            }
            if (std::chrono::steady_clock::now() >= deadline)
            {
                return {0U, SerialError::Timeout};
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
    }

    [[nodiscard]] util::error::IoResult<SerialError> write(const char* buffer, unsigned int size) override
    {
        std::lock_guard<std::mutex> lock(_mutex);
        _rx.insert(_rx.end(), buffer, buffer + size);
        _ready = true;
        return {static_cast<std::size_t>(size), SerialError::None};
    }

    [[nodiscard]] util::error::Result<std::size_t, SerialError> getNRead() override
    {
        std::lock_guard<std::mutex> lock(_mutex);
        return {_rx.size(), SerialError::None};
    }

    [[nodiscard]] util::error::Result<std::size_t, SerialError> getNWrite() override { return {0U, SerialError::None}; }
    [[nodiscard]] SerialError flush() override { return SerialError::None; }
    [[nodiscard]] SerialError wflush() override { return SerialError::None; }
    [[nodiscard]] SerialError rflush() override
    {
        std::lock_guard<std::mutex> lock(_mutex);
        _rx.clear();
        return SerialError::None;
    }
    [[nodiscard]] SerialError cancel() override { return SerialError::None; }

    [[nodiscard]] SerialError setParams(BitRate bRate, DataBit nData, Parity parity, StopBit nStop) override
    {
        _bitrate   = bRate;
        _databit   = nData;
        _parity    = parity;
        _stopBit   = nStop;
        _paramsSet = true;
        return SerialError::None;
    }

    [[nodiscard]] SerialError setFlowCtrl(FlowCtrl flowCtrl) override
    {
        _flowctrl = flowCtrl;
        return SerialError::None;
    }

    [[nodiscard]] SerialError setModemCtrl(const ModemCtrl& /*modem*/) override
    {
        return SerialError::None;
    }

    [[nodiscard]] ModemStatus getModemStatus() const override
    {
        return {};
    }

    [[nodiscard]] bool isReady() const override { return _ready; }
    [[nodiscard]] SerialError reset() override { return SerialError::None; }

    [[nodiscard]] bool paramsSet() const { return _paramsSet; }

private:
    mutable std::mutex _mutex;
    std::deque<char> _rx;
    bool _ready     = true;
    bool _paramsSet = false;
};

} // namespace os::serport::test

FOUNDATION_FACTORY_REGISTER(os::serport::test::FakeSerport,
                            "os::serport::test::FakeSerport",
                            os_serport_test_FakeSerport)

namespace
{

[[nodiscard]] ApplicationServices makeApp(const std::string& json)
{
    ApplicationServices app;
    app.logs   = std::make_shared<util::logger::LogService>();
    app.config = createLocalFromString(json);
    return app;
}

constexpr const char* EchoJson = R"({
  "EventBus": {
    "InstanceOf": "tools::design::ipc::EventBus",
    "AppName": "Sample",
    "PlatformName": "MachineA"
  },
  "Board": {
    "Objects": {
      "ComPort": {
        "InstanceOf": "os::serport::test::FakeSerport",
        "Bridged": "os::serport::SerportBridge"
      }
    }
  }
})";

} // namespace

BOOST_AUTO_TEST_CASE(serport_ghost_bridge_echo)
{
    auto app = makeApp(EchoJson);
    wireEventBus(app, app.config->root()["EventBus"]);

    auto port  = createShared<os::serport::ISerport>(app, app.config->root()["Board"], "ComPort");
    auto ghost = createAs<os::serport::SerportGhost>(
        app, app.config->root()["Board"]["Objects"]["ComPort"], "os::serport::SerportGhost");
    auto* fake = dynamic_cast<os::serport::test::FakeSerport*>(port.get());
    BOOST_REQUIRE(fake != nullptr);
    BOOST_REQUIRE(app.instances);
    BOOST_CHECK(app.instances->contains("Board.ComPort"));
    BOOST_CHECK(app.instances->contains(derivedInstanceKey("Board.ComPort", "bridge")));

    ghost->start();
    std::this_thread::sleep_for(std::chrono::milliseconds(50));

    const char* msg = "AT";
    const auto wr = ghost->write(msg, 2);
    BOOST_CHECK(wr.ok());
    BOOST_CHECK_EQUAL(wr.value, 2U);

    char buf[8] = {};
    std::size_t n = 0;
    for (int i = 0; i < 40 && n == 0U; ++i)
    {
        const auto rd = ghost->read(buf, sizeof(buf), 50_ms);
        n             = rd.value;
    }
    BOOST_CHECK_EQUAL(n, 2U);
    BOOST_CHECK_EQUAL(std::string(buf, buf + n), "AT");

    BOOST_CHECK(ghost->setParams(os::serport::ISerport::BitRate::BITRATE_115200,
                                 os::serport::ISerport::DataBit::DATABIT_8,
                                 os::serport::ISerport::Parity::PARITY_NONE,
                                 os::serport::ISerport::StopBit::STOPBIT_1) ==
                os::serport::SerialError::None);
    BOOST_CHECK(fake->paramsSet());

    ghost->stop();
}

BOOST_AUTO_TEST_CASE(serport_ghost_offline_write_fails)
{
    constexpr const char* json = R"({
      "EventBus": {
        "InstanceOf": "tools::design::ipc::EventBus",
        "AppName": "Sample",
        "PlatformName": "MachineA"
      },
      "ComPortGhost": {
        "InstanceOf": "os::serport::SerportGhost"
      }
    })";

    auto app = makeApp(json);
    wireEventBus(app, app.config->root()["EventBus"]);

    auto ghost = createShared<os::serport::SerportGhost>(app, app.config->root()["ComPortGhost"]);
    ghost->start();
    app.eventBus->stop();
    const auto wr = ghost->write("x", 1);
    BOOST_CHECK(!wr.ok());
    ghost->stop();
}
