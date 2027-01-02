/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 */

#include "io/adc/VirtualADC.hpp"
#include "io/board/VirtualBoard.hpp"
#include "io/in/VirtualIn.hpp"
#include "io/led/VirtualLed.hpp"
#include "io/led/VirtualRGBWLed.hpp"
#include "io/out/VirtualOut.hpp"
#include "io/pwm/VirtualPWM.hpp"
#include "tools/design/config/Config.hpp"
#include "tools/design/config/ResolvePlatform.hpp"
#include "tools/design/factory/ApplicationServices.hpp"
#include "tools/design/factory/Factory.hpp"

#include <boost/test/unit_test.hpp>

#include <chrono>

namespace
{

using tools::design::ApplicationServices;
using tools::design::config::createLocalFromString;
using tools::design::config::PlatformResolvedNode;
using tools::design::factory::create;

} // namespace

BOOST_AUTO_TEST_SUITE(virtual_hardware_suite)

BOOST_AUTO_TEST_CASE(virtual_board_swaps_via_platform_overlay_and_drives_all_io)
{
    constexpr const char* json = R"({
      "Board": {
        "Platform": {
          "Hardware": {
            "InstanceOf": "driver::board::EsploraBoard"
          },
          "Virtual": {
            "InstanceOf": "io::board::VirtualBoard",
            "Objects": {
              "switch1":     { "InstanceOf": "io::in::VirtualIn" },
              "relay":       { "InstanceOf": "io::out::VirtualOut" },
              "lightSensor": { "InstanceOf": "io::adc::VirtualADC", "InitialValue": 512.0 },
              "heater":      { "InstanceOf": "io::pwm::VirtualPWM" },
              "statusLed":   { "InstanceOf": "io::led::VirtualLed" },
              "rgbLed":      { "InstanceOf": "io::led::VirtualRGBWLed" }
            }
          }
        }
      }
    })";

    auto center = createLocalFromString(json);
    ApplicationServices app;
    app.config       = center;
    app.platformName = "Virtual";

    PlatformResolvedNode resolved(center->root()["Board"], app.platformName);
    auto board = create<io::board::VirtualBoard>(app, resolved.get());
    BOOST_REQUIRE(board != nullptr);
    BOOST_CHECK(board->init() == io::IoError::None);
    BOOST_CHECK(board->state() == io::board::IBoard::State::Ready);

    auto sw = board->item<io::in::VirtualIn>("switch1");
    BOOST_REQUIRE(sw != nullptr);
    unsigned int observed = 0U;
    auto conn = sw->valueChanged.connect([&](unsigned int v) { observed = v; });
    sw->inject(1U);
    BOOST_CHECK_EQUAL(observed, 1U);
    BOOST_CHECK_EQUAL(board->item<io::in::IIn>("switch1")->get().value, 1U);

    auto relay = board->item<io::out::VirtualOut>("relay");
    BOOST_REQUIRE(relay != nullptr);
    BOOST_CHECK(relay->set(1U) == io::IoError::None);
    BOOST_CHECK_EQUAL(board->item<io::out::IOut>("relay")->get().value, 1U);

    auto adc = board->item<io::adc::VirtualADC>("lightSensor");
    BOOST_REQUIRE(adc != nullptr);
    BOOST_CHECK_CLOSE(board->item<io::adc::IADC>("lightSensor")->get().value, 512.0, 1e-6);
    adc->inject(777.5);
    BOOST_CHECK_CLOSE(board->item<io::adc::IADC>("lightSensor")->get().value, 777.5, 1e-6);

    auto pwm = board->item<io::pwm::IPWM>("heater");
    BOOST_REQUIRE(pwm != nullptr);
    BOOST_CHECK(pwm->state(io::pwm::IPWM::State::On) == io::IoError::None);
    io::pwm::IPWM::DutyCycleCtrl duty;
    duty.percent = 42.5F;
    duty.period  = util::chrono::Delay::fromMilliseconds(20);
    BOOST_CHECK(pwm->dutyCycleCtrl(duty) == io::IoError::None);
    BOOST_CHECK(pwm->state() == io::pwm::IPWM::State::On);
    BOOST_CHECK_CLOSE(pwm->dutyCycleCtrl().percent, 42.5F, 1e-5);

    auto led = board->item<io::led::ILed>("statusLed");
    BOOST_REQUIRE(led != nullptr);
    BOOST_CHECK(led->state(io::led::ILed::State::On) == io::IoError::None);
    BOOST_CHECK(led->state() == io::led::ILed::State::On);

    auto rgb = board->item<io::led::IRGBWLed>("rgbLed");
    BOOST_REQUIRE(rgb != nullptr);
    io::led::IRGBWLed::Color c{{io::led::IRGBWLed::ColorId::RED, 80.0F},
                               {io::led::IRGBWLed::ColorId::BLUE, 25.0F}};
    BOOST_CHECK(rgb->brightness(c) == io::IoError::None);
    BOOST_CHECK_CLOSE(rgb->brightness().at(io::led::IRGBWLed::ColorId::RED), 80.0F, 1e-5);
    BOOST_CHECK_CLOSE(rgb->brightness().at(io::led::IRGBWLed::ColorId::BLUE), 25.0F, 1e-5);
}

BOOST_AUTO_TEST_SUITE_END()
