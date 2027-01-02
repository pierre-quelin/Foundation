/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file io_eventbus_extra_test.cpp
 */

#include "io/adc/AdcBridge.hpp"
#include "io/adc/AdcGhost.hpp"
#include "io/adc/VirtualADC.hpp"
#include "io/board/BoardBridge.hpp"
#include "io/board/BoardGhost.hpp"
#include "io/board/VirtualBoard.hpp"
#include "io/led/LedBridge.hpp"
#include "io/led/LedGhost.hpp"
#include "io/led/RGBWLedBridge.hpp"
#include "io/led/RGBWLedGhost.hpp"
#include "io/led/VirtualLed.hpp"
#include "io/led/VirtualRGBWLed.hpp"
#include "io/pwm/PwmBridge.hpp"
#include "io/pwm/PwmGhost.hpp"
#include "io/pwm/VirtualPWM.hpp"
#include "tools/design/config/Config.hpp"
#include "tools/design/factory/ApplicationServices.hpp"
#include "tools/design/ipc/EventBusBoot.hpp"
#include "util/logger/Logger.hpp"

#include <boost/test/unit_test.hpp>

#include <chrono>
#include <memory>

BOOST_AUTO_TEST_SUITE(io_eventbus_extra_suite)

BOOST_AUTO_TEST_CASE(adc_led_rgbw_pwm_and_board_roundtrip)
{
    tools::design::ApplicationServices app;
    app.logs   = std::make_shared<util::logger::LogService>();
    app.config = tools::design::config::createLocalFromString(R"({
      "EventBus": {
        "InstanceOf": "tools::design::ipc::EventBus",
        "AppName": "Sample",
        "PlatformName": "MachineA"
      },
      "Board": {
        "InstanceOf": "io::board::VirtualBoard",
        "Objects": {
          "adc": { "InstanceOf": "io::adc::VirtualADC", "InitialValue": 123.5 },
          "led": { "InstanceOf": "io::led::VirtualLed" },
          "rgb": { "InstanceOf": "io::led::VirtualRGBWLed" },
          "pwm": { "InstanceOf": "io::pwm::VirtualPWM" }
        }
      }
    })");

    tools::design::ipc::wireEventBus(app, app.config->root()["EventBus"]);

    const auto boardNode = app.config->root()["Board"];
    const auto objs      = boardNode["Objects"];
    auto adcL            = std::make_shared<io::adc::VirtualADC>(app, objs["adc"]);
    auto ledL            = std::make_shared<io::led::VirtualLed>(app, objs["led"]);
    auto rgbL            = std::make_shared<io::led::VirtualRGBWLed>(app, objs["rgb"]);
    auto pwmL            = std::make_shared<io::pwm::VirtualPWM>(app, objs["pwm"]);
    auto brdL            = std::make_shared<io::board::VirtualBoard>(app, boardNode);

    io::adc::AdcBridge adcB(app, objs["adc"], adcL);
    io::adc::AdcGhost adcG(app, objs["adc"]);
    adcG.start();
    adcB.start();
    BOOST_CHECK_CLOSE(adcG.get().value, 123.5, 1e-6);
    adcL->inject(456.25);
    BOOST_CHECK_CLOSE(adcG.get().value, 456.25, 1e-6);

    io::led::LedBridge ledB(app, objs["led"], ledL);
    io::led::LedGhost ledG(app, objs["led"]);
    ledG.start();
    ledB.start();
    BOOST_CHECK(ledG.state(io::led::ILed::State::Blinking) == io::IoError::None);
    BOOST_CHECK(ledL->state() == io::led::ILed::State::Blinking);

    io::led::RGBWLedBridge rgbB(app, objs["rgb"], rgbL);
    io::led::RGBWLedGhost rgbG(app, objs["rgb"]);
    rgbG.start();
    rgbB.start();
    BOOST_CHECK(rgbG.brightness({{io::led::IRGBWLed::ColorId::RED, 64.0F}}) == io::IoError::None);
    BOOST_CHECK_CLOSE(rgbL->brightness().at(io::led::IRGBWLed::ColorId::RED), 64.0F, 1e-5);

    io::pwm::PwmBridge pwmB(app, objs["pwm"], pwmL);
    io::pwm::PwmGhost pwmG(app, objs["pwm"]);
    pwmG.start();
    pwmB.start();
    BOOST_CHECK(pwmG.dutyCycleCtrl({33.0F, util::chrono::Delay::fromMilliseconds(25)}) == io::IoError::None);
    BOOST_CHECK(pwmG.state(io::pwm::IPWM::State::On) == io::IoError::None);
    BOOST_CHECK(pwmL->state() == io::pwm::IPWM::State::On);
    BOOST_CHECK_CLOSE(pwmL->dutyCycleCtrl().percent, 33.0F, 1e-5);

    io::board::BoardBridge brdB(app, boardNode, brdL);
    auto rem = tools::design::config::createLocalFromString(R"({
      "Board": {
        "InstanceOf": "io::board::BoardGhost",
        "Objects": {
          "adc": { "InstanceOf": "io::adc::AdcGhost" },
          "pwm": { "InstanceOf": "io::pwm::PwmGhost" }
        }
      }
    })");
    tools::design::ApplicationServices remoteApp;
    remoteApp.logs     = app.logs;
    remoteApp.config   = rem;
    remoteApp.eventBus = app.eventBus;
    io::board::BoardGhost brdG(remoteApp, rem->root()["Board"]);
    brdG.start();
    brdB.start();
    BOOST_CHECK(brdG.init() == io::IoError::None);
    BOOST_CHECK(brdG.state() == io::board::IBoard::State::Ready);
    BOOST_CHECK(brdG.item<io::adc::IADC>("adc") != nullptr);
    BOOST_CHECK(brdG.item<io::pwm::IPWM>("pwm") != nullptr);
}


BOOST_AUTO_TEST_CASE(ghosts_emit_signals_and_fail_cleanly_when_offline)
{
    tools::design::ApplicationServices app;
    app.logs   = std::make_shared<util::logger::LogService>();
    app.config = tools::design::config::createLocalFromString(R"({
      "EventBus": {
        "InstanceOf": "tools::design::ipc::EventBus",
        "AppName": "Sample",
        "PlatformName": "MachineA"
      },
      "Board": {
        "InstanceOf": "io::board::VirtualBoard",
        "Objects": {
          "adc": { "InstanceOf": "io::adc::VirtualADC", "InitialValue": 10.0 },
          "led": { "InstanceOf": "io::led::VirtualLed" },
          "pwm": { "InstanceOf": "io::pwm::VirtualPWM" }
        }
      }
    })");

    tools::design::ipc::wireEventBus(app, app.config->root()["EventBus"]);

    const auto boardNode = app.config->root()["Board"];
    const auto objs      = boardNode["Objects"];
    auto adcL            = std::make_shared<io::adc::VirtualADC>(app, objs["adc"]);
    auto brdL            = std::make_shared<io::board::VirtualBoard>(app, boardNode);

    io::adc::AdcBridge adcB(app, objs["adc"], adcL);
    io::adc::AdcGhost adcG(app, objs["adc"]);
    double seenAdc = 0.0;
    auto adcConn   = adcG.valueChanged.connect([&](double v) { seenAdc = v; });
    adcG.start();
    adcB.start();
    adcL->inject(88.5);
    BOOST_CHECK_CLOSE(seenAdc, 88.5, 1e-6);

    io::board::BoardBridge brdB(app, boardNode, brdL);
    tools::design::ApplicationServices remoteApp;
    remoteApp.logs     = app.logs;
    remoteApp.config   = app.config;
    remoteApp.eventBus = app.eventBus;
    io::board::BoardGhost brdG(remoteApp, boardNode);
    bool sawReady = false;
    auto brdConn  = brdG.stateChanged.connect(
        [&](io::board::IBoard::State st) { sawReady = (st == io::board::IBoard::State::Ready); });
    brdG.start();
    brdB.start();
    BOOST_CHECK(brdG.init() == io::IoError::None);
    BOOST_CHECK(sawReady);

    io::led::LedGhost ledG(app, objs["led"]);
    io::pwm::PwmGhost pwmG(app, objs["pwm"]);
    ledG.start();
    pwmG.start();

    app.eventBus->stop();
    BOOST_CHECK(!adcG.get().ok());
    BOOST_CHECK(brdG.init() == io::IoError::DeviceUnavailable);
    BOOST_CHECK(ledG.state(io::led::ILed::State::On) == io::IoError::DeviceUnavailable);
    BOOST_CHECK(ledG.state() == io::led::ILed::State::Off);
    BOOST_CHECK(pwmG.state(io::pwm::IPWM::State::On) == io::IoError::DeviceUnavailable);
    BOOST_CHECK(pwmG.state() == io::pwm::IPWM::State::Off);

    (void)adcConn;
    (void)brdConn;
}

BOOST_AUTO_TEST_SUITE_END()
