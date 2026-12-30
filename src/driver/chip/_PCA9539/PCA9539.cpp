/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org
 */

#include "driver/chip/PCA9539.h"

#include "tools/design/config/Reference.hpp"
#include "tools/design/factory/ApplicationServices.hpp"
#include "tools/design/factory/Obtain.hpp"
#include "tools/design/factory/Register.hpp"

#include <ios>

using namespace driver::chip;
using namespace protocol::i2c;
using namespace std;
using namespace tools::design;
using namespace tools::design::config;
using namespace tools::design::factory;
using namespace util::logger;

PCA9539::PCA9539(const std::shared_ptr<I2CMaster>& master,
                 const std::shared_ptr<Logger>& logger,
                 uint8_t addr) :
    I2CSlave(master, addr),
    _logger(logger)
{
}

PCA9539::PCA9539(const ApplicationServices& app, const Node& node) :
    PCA9539(obtain<I2CMaster>(app, node, "I2CMaster"),
            app.loggerPtr(node),
            node["Address"].as<std::uint8_t>())
{
}

I2cError PCA9539::pinMode(uint16_t modes)
{
    const std::lock_guard lock(_mutex);

    if (const auto err = writeWord(static_cast<uint8_t>(Register::CONFIG), modes); err != I2cError::None)
    {
        logger().log(LogService::LogLevel::ERROR, "writeWord(CONFIG, 0x{:04x}) : Error", static_cast<int>(modes));
        return err;
    }
    return I2cError::None;
}

I2cError PCA9539::pinMode(uint16_t pins, Mode mode)
{
    const std::lock_guard lock(_mutex);

    const auto rd = readWord(static_cast<uint8_t>(Register::CONFIG));
    if (!rd)
    {
        logger().log(LogService::LogLevel::ERROR, "readWord(CONFIG, modes) : Error");
        return rd.error;
    }
    uint16_t modes = rd.value;

    if (mode == Mode::OUTPUT)
    {
        // Clear pins
        modes &= ~(pins & 0xFFFF);
    }
    else
    {
        // Set pins
        modes |= (pins & 0xFFFF);
    }

    if (const auto err = writeWord(static_cast<uint8_t>(Register::CONFIG), modes); err != I2cError::None)
    {
        logger().log(LogService::LogLevel::ERROR, "writeWord(CONFIG, 0x{:04x}) : Error", static_cast<int>(modes));
        return err;
    }
    return I2cError::None;
}

I2cError PCA9539::pinPolarity(uint16_t polarities)
{
    const std::lock_guard lock(_mutex);

    if (const auto err = writeWord(static_cast<uint8_t>(Register::POLARITY_INV), polarities); err != I2cError::None)
    {
        logger().log(LogService::LogLevel::ERROR, "writeWord(POLARITY_INV, 0x{:04x}) : Error", static_cast<int>(polarities));
        return err;
    }
    return I2cError::None;
}

I2cError PCA9539::pinPolarity(uint16_t pins, Polarity polarity)
{
    const std::lock_guard lock(_mutex);

    const auto rd = readWord(static_cast<uint8_t>(Register::POLARITY_INV));
    if (!rd)
    {
        logger().log(LogService::LogLevel::ERROR, "readWord(POLARITY_INV, polarities) : Error");
        return rd.error;
    }
    uint16_t polarities = rd.value;

    if (polarity == Polarity::NORMAL)
    {
        // Clear pins
        polarities &= ~(pins & 0xFFFF);
    }
    else
    {
        // Set pins
        polarities |= (pins & 0xFFFF);
    }

    if (const auto err = writeWord(static_cast<uint8_t>(Register::POLARITY_INV), polarities); err != I2cError::None)
    {
        logger().log(LogService::LogLevel::ERROR, "writeWord(POLARITY_INV, 0x{:04x}) : Error", static_cast<int>(polarities));
        return err;
    }
    return I2cError::None;
}

util::error::Result<uint16_t, I2cError> PCA9539::digitalRead()
{
    const std::lock_guard lock(_mutex); // TODO - review whether lock is needed

    const auto rd = readWord(static_cast<uint8_t>(Register::INPUT));
    if (!rd)
    {
        logger().log(LogService::LogLevel::ERROR, "readWord(INPUT, inputs) : Error");
        return {0U, rd.error};
    }
    return {rd.value, I2cError::None};
}

util::error::Result<PCA9539::State, I2cError> PCA9539::digitalRead(Pin pin)
{
    const std::lock_guard lock(_mutex); // TODO - review whether lock is needed

    const auto rd = readWord(static_cast<uint8_t>(Register::INPUT));
    if (!rd)
    {
        logger().log(LogService::LogLevel::ERROR, "readWord(INPUT, inputs) : Error");
        return {State::LOW, rd.error};
    }
    return {(rd.value & pin) != 0 ? State::HIGH : State::LOW, I2cError::None};
}

I2cError PCA9539::digitalWrite(uint16_t states)
{
    const std::lock_guard lock(_mutex);

    if (const auto err = writeWord(static_cast<uint8_t>(Register::OUTPUT), states); err != I2cError::None)
    {
        logger().log(LogService::LogLevel::ERROR, "writeWord(OUTPUT, 0x{:04x}) : Error", static_cast<int>(states));
        return err;
    }
    return I2cError::None;
}

I2cError PCA9539::digitalWrite(Pin pin, State state)
{
    const std::lock_guard lock(_mutex);

    const auto rd = readWord(static_cast<uint8_t>(Register::OUTPUT));
    if (!rd)
    {
        logger().log(LogService::LogLevel::ERROR, "readWord(OUTPUT, states) : Error");
        return rd.error;
    }
    uint16_t states = rd.value;

    if (state == State::LOW)
    {
        // Clear pins
        states &= ~(static_cast<uint16_t>(pin) & 0xFFFF);
    }
    else
    {
        // Set pins
        states |= static_cast<uint16_t>(pin) & 0xFFFF;
    }

    if (const auto err = writeWord(static_cast<uint8_t>(Register::OUTPUT), states); err != I2cError::None)
    {
        logger().log(LogService::LogLevel::ERROR, "writeWord(OUTPUT, 0x{:04x}) : Error", static_cast<int>(states));
        return err;
    }
    return I2cError::None;
}

I2cError PCA9539::busCycleBegin()
{
    const auto rd = digitalRead();
    if (!rd)
    {
        return rd.error;
    }
    update(rd.value);

    return I2cError::None;
}

FOUNDATION_FACTORY_REGISTER(driver::chip::PCA9539,
                            "driver::chip::PCA9539",
                            driver_chip_PCA9539)
