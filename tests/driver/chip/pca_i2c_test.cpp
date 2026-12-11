/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 */

#include "driver/chip/PCA9539.h"
#include "driver/chip/PCA9633.h"
#include "driver/chip/PCA9635.h"
#include "io/in/InByPCA9539.h"
#include "io/pwm/PWMByPCA9633.h"
#include "io/pwm/PWMByPCA9635.h"
#include "protocol/i2c/I2C.h"
#include "tools/design/config/Config.hpp"
#include "tools/design/factory/ApplicationServices.hpp"
#include "tools/design/factory/Factory.hpp"
#include "tools/design/factory/Register.hpp"
#include "util/logger/Logger.hpp"

#include <boost/test/unit_test.hpp>

#include <array>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <memory>
#include <unordered_map>

namespace
{

using driver::chip::PCA9539;
using driver::chip::PCA9633;
using driver::chip::PCA9635;
using protocol::i2c::I2CMaster;
using tools::design::ApplicationServices;
using tools::design::config::createLocalFromString;
using tools::design::config::Node;
using tools::design::factory::createShared;
using tools::design::factory::install;
using tools::design::factory::Register;
using tools::design::factory::reset;

class MockI2CMaster final : public I2CMaster
{
public:
    MockI2CMaster() = default;
    MockI2CMaster(ApplicationServices&, const Node&) {}

    int init() override { return failNext ? (failNext = false, -1) : 0; }
    int setSpeed(Speed) override { return failNext ? (failNext = false, -1) : 0; }

    int read(uint8_t addr, uint8_t* buf, size_t len) override
    {
        if (failNext)
        {
            failNext = false;
            return -1;
        }
        const auto& mem = regs[addr];
        const uint8_t start = lastReg[addr];
        for (size_t i = 0; i < len; ++i)
        {
            buf[i] = mem[static_cast<uint8_t>(start + i)];
        }
        return static_cast<int>(len);
    }

    int write(uint8_t addr, const uint8_t* buf, size_t len) override
    {
        if (failNext)
        {
            failNext = false;
            return -1;
        }
        if (len == 0)
        {
            return 0;
        }
        const uint8_t reg = static_cast<uint8_t>(buf[0] & 0x7Fu);
        lastReg[addr]     = reg;
        auto& mem         = regs[addr];
        for (size_t i = 1; i < len; ++i)
        {
            mem[static_cast<uint8_t>(reg + (i - 1))] = buf[i];
        }
        return static_cast<int>(len);
    }

    int readByte(uint8_t addr, uint8_t cmd, uint8_t& value) override
    {
        if (failNext)
        {
            failNext = false;
            return -1;
        }
        value = regs[addr][static_cast<uint8_t>(cmd & 0x7Fu)];
        return 0;
    }

    int readWord(uint8_t addr, uint8_t cmd, uint16_t& value) override
    {
        if (failNext)
        {
            failNext = false;
            return -1;
        }
        const auto& mem = regs[addr];
        const uint8_t r = static_cast<uint8_t>(cmd & 0x7Fu);
        value           = static_cast<uint16_t>(mem[r] | (static_cast<uint16_t>(mem[static_cast<uint8_t>(r + 1)]) << 8));
        return 0;
    }

    int writeByte(uint8_t addr, uint8_t cmd, uint8_t value) override
    {
        if (failNext)
        {
            failNext = false;
            return -1;
        }
        regs[addr][static_cast<uint8_t>(cmd & 0x7Fu)] = value;
        return 0;
    }

    int writeWord(uint8_t addr, uint8_t cmd, uint16_t value) override
    {
        if (failNext)
        {
            failNext = false;
            return -1;
        }
        auto& mem                                      = regs[addr];
        const uint8_t r                                = static_cast<uint8_t>(cmd & 0x7Fu);
        mem[r]                                         = static_cast<uint8_t>(value & 0xFFu);
        mem[static_cast<uint8_t>(r + 1)]               = static_cast<uint8_t>((value >> 8) & 0xFFu);
        return 0;
    }

    std::unordered_map<uint8_t, std::array<uint8_t, 256>> regs;
    std::unordered_map<uint8_t, uint8_t> lastReg;
    bool failNext{false};
};

const Register<MockI2CMaster> regMockI2C("test::MockI2CMaster");
const Register<PCA9539> regPca9539("driver::chip::PCA9539");
const Register<PCA9633> regPca9633("driver::chip::PCA9633");
const Register<PCA9635> regPca9635("driver::chip::PCA9635");
const Register<io::in::InByPCA9539> regInPca9539("io::in::InByPCA9539");
const Register<io::pwm::PWMByPCA9633> regPwmPca9633("io::pwm::PWMByPCA9633");
const Register<io::pwm::PWMByPCA9635> regPwmPca9635("io::pwm::PWMByPCA9635");

} // namespace

BOOST_AUTO_TEST_SUITE(pca_i2c_suite)

BOOST_AUTO_TEST_CASE(pca9539_pin_mode_digital_rw_and_error_injection)
{
    constexpr const char* json = R"({
      "I2C": { "InstanceOf": "test::MockI2CMaster" },
      "Expander": {
        "InstanceOf": "driver::chip::PCA9539",
        "I2CMaster": "I2C",
        "Address": 116
      }
    })";
    const auto center = createLocalFromString(json);
    ApplicationServices app;
    app.config = center;
    app.logs   = std::make_shared<util::logger::LogService>();
    install(app);

    auto i2c = createShared<MockI2CMaster>(app, center->root(), "I2C");
    auto pca = createShared<PCA9539>(app, center->root(), "Expander");
    BOOST_REQUIRE(i2c && pca);

    BOOST_CHECK_EQUAL(pca->pinMode(0x00FFu), 0);
    BOOST_CHECK_EQUAL(pca->pinMode(PCA9539::Pin::P00, PCA9539::Mode::OUTPUT), 0);
    BOOST_CHECK_EQUAL(pca->digitalWrite(0x0000u), 0);
    BOOST_CHECK_EQUAL(pca->digitalWrite(PCA9539::Pin::P00, PCA9539::State::HIGH), 0);

    // Input port 0 register (0x00) bit 1 set
    i2c->regs[116][0] = 0x02u;
    uint16_t seen     = 0;
    auto conn         = pca->update.connect([&seen](uint16_t v) { seen = v; });
    BOOST_CHECK_EQUAL(pca->busCycleBegin(), 0);
    BOOST_CHECK_EQUAL(seen, 0x0002u);

    PCA9539::State pinState = PCA9539::State::LOW;
    BOOST_CHECK_EQUAL(pca->digitalRead(PCA9539::Pin::P01, pinState), 0);
    BOOST_CHECK(pinState == PCA9539::State::HIGH);

    i2c->failNext = true;
    BOOST_CHECK_EQUAL(pca->pinMode(0xFFFFu), -1);

    conn.disconnect();
    reset();
}

BOOST_AUTO_TEST_CASE(pca9633_and_pwm_controls)
{
    constexpr const char* json = R"({
      "I2C": { "InstanceOf": "test::MockI2CMaster" },
      "Driver33": {
        "InstanceOf": "driver::chip::PCA9633",
        "I2CMaster": "I2C",
        "Address": 96
      },
      "Pwm": {
        "InstanceOf": "io::pwm::PWMByPCA9633",
        "PCA9633": "Driver33",
        "Led": "LED0"
      }
    })";
    const auto center = createLocalFromString(json);
    ApplicationServices app;
    app.config = center;
    app.logs   = std::make_shared<util::logger::LogService>();
    install(app);

    auto i2c = createShared<MockI2CMaster>(app, center->root(), "I2C");
    auto pca = createShared<PCA9633>(app, center->root(), "Driver33");
    auto pwm = createShared<io::pwm::PWMByPCA9633>(app, center->root(), "Pwm");
    BOOST_REQUIRE(i2c && pca && pwm);

    BOOST_CHECK_EQUAL(pca->wakeUp(), 0);
    BOOST_CHECK_EQUAL(pca->setModeGrpCtrl(PCA9633::GrpCtrl::DIMMING), 0);
    BOOST_CHECK_EQUAL(pca->setModeOutLogicState(PCA9633::LogicState::NOT_INVERTED), 0);
    BOOST_CHECK_EQUAL(pca->setModeOutDrv(PCA9633::Driver::TOTEM_POLE), 0);
    BOOST_CHECK_EQUAL(pca->setModeOutNE(PCA9633::OELogicState::OUTDRV), 0);
    BOOST_CHECK_EQUAL(pca->setLedDrvOut(PCA9633::Led::LED0, PCA9633::LedDriver::LDRx_BRI), 0);
    BOOST_CHECK_EQUAL(pca->setBrightness(PCA9633::Led::LED0, 128u), 0);
    BOOST_CHECK_EQUAL(i2c->regs[96][0x02], 128u);
    BOOST_CHECK_EQUAL(pca->sleep(), 0);

    BOOST_CHECK_EQUAL(pwm->init(), 0);
    BOOST_CHECK_EQUAL(pwm->dutyCycleCtrl({50u, std::chrono::milliseconds{0}}), 0);
    BOOST_CHECK_EQUAL(pwm->state(io::pwm::IPWM::State::On), 0);
    BOOST_CHECK_EQUAL(pwm->state(io::pwm::IPWM::State::Off), 0);

    i2c->failNext = true;
    BOOST_CHECK_EQUAL(pca->wakeUp(), -1);

    reset();
}

BOOST_AUTO_TEST_CASE(pca9635_and_pwm_controls)
{
    constexpr const char* json = R"({
      "I2C": { "InstanceOf": "test::MockI2CMaster" },
      "Driver35": {
        "InstanceOf": "driver::chip::PCA9635",
        "I2CMaster": "I2C",
        "Address": 64
      },
      "Pwm": {
        "InstanceOf": "io::pwm::PWMByPCA9635",
        "PCA9635": "Driver35",
        "Led": "LED0"
      }
    })";
    const auto center = createLocalFromString(json);
    ApplicationServices app;
    app.config = center;
    app.logs   = std::make_shared<util::logger::LogService>();
    install(app);

    auto i2c = createShared<MockI2CMaster>(app, center->root(), "I2C");
    auto pca = createShared<PCA9635>(app, center->root(), "Driver35");
    auto pwm = createShared<io::pwm::PWMByPCA9635>(app, center->root(), "Pwm");
    BOOST_REQUIRE(i2c && pca && pwm);

    BOOST_CHECK_EQUAL(pca->wakeUp(), 0);
    BOOST_CHECK_EQUAL(pca->setModeGrpCtrl(PCA9635::GrpCtrl::DIMMING), 0);
    BOOST_CHECK_EQUAL(pca->setModeOutDrv(PCA9635::Driver::TOTEM_POLE), 0);
    BOOST_CHECK_EQUAL(pca->setLedDrvOut(PCA9635::Led::LED0, PCA9635::LedDriver::LDRx_BRI), 0);
    BOOST_CHECK_EQUAL(pca->setBrightness(PCA9635::Led::LED0, 200u), 0);
    BOOST_CHECK_EQUAL(i2c->regs[64][0x02], 200u);
    BOOST_CHECK_EQUAL(pca->sleep(), 0);

    BOOST_CHECK_EQUAL(pwm->init(), 0);
    BOOST_CHECK_EQUAL(pwm->dutyCycleCtrl({75u, std::chrono::milliseconds{0}}), 0);
    BOOST_CHECK_EQUAL(pwm->state(io::pwm::IPWM::State::On), 0);
    BOOST_CHECK_EQUAL(pwm->state(io::pwm::IPWM::State::Off), 0);

    i2c->failNext = true;
    BOOST_CHECK_EQUAL(pca->wakeUp(), -1);

    reset();
}

BOOST_AUTO_TEST_CASE(in_by_pca9539_reads_pin_state)
{
    constexpr const char* json = R"({
      "I2C": { "InstanceOf": "test::MockI2CMaster" },
      "Expander": {
        "InstanceOf": "driver::chip::PCA9539",
        "I2CMaster": "I2C",
        "Address": 116
      },
      "Input0": {
        "InstanceOf": "io::in::InByPCA9539",
        "PCA9539": "Expander",
        "Pins": [
          { "Pin": "P00", "Polarity": "NORMAL" }
        ]
      }
    })";
    const auto center = createLocalFromString(json);
    ApplicationServices app;
    app.config = center;
    app.logs   = std::make_shared<util::logger::LogService>();
    install(app);

    auto i2c   = createShared<MockI2CMaster>(app, center->root(), "I2C");
    auto pca   = createShared<PCA9539>(app, center->root(), "Expander");
    auto input = createShared<io::in::InByPCA9539>(app, center->root(), "Input0");
    BOOST_REQUIRE(i2c && pca && input);

    BOOST_CHECK_EQUAL(input->init(), 0);
    unsigned int val = 0;
    i2c->regs[116][0] = 0x01u;
    BOOST_CHECK_EQUAL(pca->busCycleBegin(), 0);
    BOOST_CHECK_EQUAL(input->get(val), 0);
    BOOST_CHECK_EQUAL(val, 1u);

    reset();
}

BOOST_AUTO_TEST_SUITE_END()
