/**
 * Copyright (c) 2021-2026 - Pierre Quélin <pierre.quelin.1972@gmail.com>
 *
 * All rights reserved
 *
 * For the full license text, see:
 * https://opensource.org/license/lgpl-3-0
 *
 * @file I2C.h
 * @brief Inter-IC or I2Cbus Interface.
 */
#pragma once

#include "util/error/Result.hpp"

#include <cstddef>
#include <cstdint>
#include <memory> // shared_ptr
#include <vector>

namespace protocol
{

namespace i2c
{

/** @brief Status codes for I2C bus transactions. */
enum class I2cError : std::uint8_t
{
    None = 0,
    NotInitialized,
    InvalidParameter,
    NotSupported,
    IoFailure,
};

/** @brief Abstract I2C bus master handling bus cycles, speed, and transfers. */
class I2CMaster
{
public:
    virtual ~I2CMaster()                   = default;
    I2CMaster()                            = default;
    I2CMaster(const I2CMaster&)            = delete;
    I2CMaster& operator=(const I2CMaster&) = delete;
    I2CMaster(I2CMaster&&)                 = delete;
    I2CMaster& operator=(I2CMaster&&)      = delete;

    /**
     * @brief Initializes the component. Necessary before its use or in case of error.
     *
     * @return @ref protocol::i2c::I2cError status.
     */
    [[nodiscard]] virtual I2cError init() { return I2cError::NotSupported; }
    /** @brief busCycleBegin. */
    [[nodiscard]] virtual I2cError busCycleBegin() { return I2cError::None; }
    /** @brief busCycleEnd. */
    [[nodiscard]] virtual I2cError busCycleEnd() { return I2cError::None; }

    /** @brief Speed. */
    enum class Speed
    {
        _10kbs  = 10,   /**< Low-speed mode */
        _100kbs = 100,  /**< Std mode */
        _200kbs = 200,  /**< */
        _400kbs = 400,  /**< Fast mode */
        _1mbs   = 1000, /**< Fast mode+ */
        _17mbs  = 1700, /**< High-speed mode */
        _34mbs  = 3400, /**< High-speed mode */
    };

    /**
     * @brief Set the I2C/SMBus.
     *
     * @param speed I2C bus speed (min:_100kbs max:_400kbs).
     * @return @ref protocol::i2c::I2cError status.
     */
    [[nodiscard]] virtual I2cError setSpeed(Speed speed)
    {
        (void)speed;
        return I2cError::NotSupported;
    }

    // I2C - 7 bits slave address.
    /**
     * @brief Read I2C data from a slave.
     *
     * @param addr The 7 bits slave address.
     * @param buf Data bytes read from the slave.
     * @param len The number of bytes to read from the slave.
     * @return transferred byte count and @ref protocol::i2c::I2cError status.
     */
    [[nodiscard]] virtual util::error::IoResult<I2cError> read(uint8_t addr, uint8_t* buf, size_t len)
    {
        (void)addr;
        (void)buf;
        (void)len;
        return {0U, I2cError::NotSupported};
    }

    /**
    * @brief Write I2C data to a slave.
    *
    * @param addr The 7 bit slave address.
    * @param buf Data bytes write to the slave.
    * @param len The number of bytes to write to the slave.
    * @return transferred byte count and @ref protocol::i2c::I2cError status.
    */
    [[nodiscard]] virtual util::error::IoResult<I2cError> write(uint8_t addr, const uint8_t* buf, size_t len)
    {
        (void)addr;
        (void)buf;
        (void)len;
        return {0U, I2cError::NotSupported};
    }

    // TODO - Generalization
    //   class Msg
    //   {
    //       uint16_t addr;
    //       uint16_t flags;
    //   #define I2C_M_RD        0x0001  /* guaranteed to be 0x0001! */
    //   #define I2C_M_TEN       0x0010  /* use only if I2C_FUNC_10BIT_ADDR */
    //   #define I2C_M_DMA_SAFE      0x0200  /* use only in kernel space */
    //   #define I2C_M_RECV_LEN      0x0400  /* use only if I2C_FUNC_SMBUS_READ_BLOCK_DATA */
    //   #define I2C_M_NO_RD_ACK     0x0800  /* use only if I2C_FUNC_PROTOCOL_MANGLING */
    //   #define I2C_M_IGNORE_NAK    0x1000  /* use only if I2C_FUNC_PROTOCOL_MANGLING */
    //   #define I2C_M_REV_DIR_ADDR  0x2000  /* use only if I2C_FUNC_PROTOCOL_MANGLING */
    //   #define I2C_M_NOSTART       0x4000  /* use only if I2C_FUNC_NOSTART */
    //   #define I2C_M_STOP      0x8000  /* use only if I2C_FUNC_PROTOCOL_MANGLING */
    //       uint16_t len;
    //       uint8_t *buf;
    //   };
    //   virtual int transfer(uint8_t slaveAddr, std::vector<Msg>& msgs);

    // SMBus - 7 bits slave address.
    /**
    * @brief SMBus "read byte" protocol
    *
    * @param addr The 7 bit slave address.
    * @param cmd The device command
    * @return received byte and @ref protocol::i2c::I2cError status.
    */
    [[nodiscard]] virtual util::error::Result<uint8_t, I2cError> readByte(uint8_t addr, uint8_t cmd)
    {
        (void)addr;
        (void)cmd;
        return {0U, I2cError::NotSupported};
    }

    /**
    * @brief SMBus "read word" protocol
    *
    * @param addr The 7 bit slave address.
    * @param cmd The device command
    * @return received word and @ref protocol::i2c::I2cError status.
    */
    [[nodiscard]] virtual util::error::Result<uint16_t, I2cError> readWord(uint8_t addr, uint8_t cmd)
    {
        (void)addr;
        (void)cmd;
        return {0U, I2cError::NotSupported};
    }

    /**
    * TODO - To be defined
    *
    * @return received bytes and @ref protocol::i2c::I2cError status.
    */
    [[nodiscard]] virtual util::error::Result<std::vector<uint8_t>, I2cError> readBlock(uint8_t addr, uint8_t cmd)
    {
        (void)addr;
        (void)cmd;
        return {{}, I2cError::NotSupported};
    }

    /**
    * @brief SMBus "write byte" protocol
    *
    * @param addr The 7 bit slave address.
    * @param cmd The device command
    * @param value The byte to be written
    * @return @ref protocol::i2c::I2cError status.
    */
    [[nodiscard]] virtual I2cError writeByte(uint8_t addr, uint8_t cmd, uint8_t value)
    {
        (void)addr;
        (void)cmd;
        (void)value;
        return I2cError::NotSupported;
    }

    /**
    * @brief SMBus "write word" protocol
    *
    * @param addr The 7 bit slave address.
    * @param cmd The device command
    * @param value The word to be written
    * @return @ref protocol::i2c::I2cError status.
    */
    [[nodiscard]] virtual I2cError writeWord(uint8_t addr, uint8_t cmd, uint16_t value)
    {
        (void)addr;
        (void)cmd;
        (void)value;
        return I2cError::NotSupported;
    }

    /**
    * TODO - To be defined
    *
    * @return @ref protocol::i2c::I2cError status.
    */
    [[nodiscard]] virtual I2cError writeBlock(uint8_t addr, uint8_t cmd, const std::vector<uint8_t>& values)
    {
        (void)addr;
        (void)cmd;
        (void)values;
        return I2cError::NotSupported;
    }
};

/** @brief Address-bound helper targeting one I2C peripheral on an @ref protocol::i2c::I2CMaster. */
class I2CSlave
{
public:
    virtual ~I2CSlave() = default;
    /** @brief I2CSlave. */
    I2CSlave(const std::shared_ptr<I2CMaster>& master, uint8_t addr) :
        _addr(addr),
        _master(master) {}
    I2CSlave(const I2CSlave&)            = delete;
    I2CSlave& operator=(const I2CSlave&) = delete;
    I2CSlave(I2CSlave&&)                 = delete;
    I2CSlave& operator=(I2CSlave&&)      = delete;

    /** @brief init. */
    [[nodiscard]] virtual I2cError init() { return I2cError::None; }
    /** @brief busCycleBegin. */
    [[nodiscard]] virtual I2cError busCycleBegin() { return I2cError::None; }
    /** @brief busCycleEnd. */
    [[nodiscard]] virtual I2cError busCycleEnd() { return I2cError::None; }

    // I2C
    /**
     * @brief Read I2C data from a slave.
     *
     * @param buf Data bytes read from the slave.
     * @param len The number of bytes to read from the slave.
     * @return transferred byte count and @ref protocol::i2c::I2cError status.
     */
    [[nodiscard]] virtual util::error::IoResult<I2cError> read(uint8_t* buf, size_t len) { return _master->read(_addr, buf, len); }

    /**
     * @brief Write I2C data to a slave.
     *
     * @param buf Data bytes write to the slave.
     * @param len The number of bytes to write to the slave.
     * @return transferred byte count and @ref protocol::i2c::I2cError status.
     */
    [[nodiscard]] virtual util::error::IoResult<I2cError> write(const uint8_t* buf, size_t len) { return _master->write(_addr, buf, len); }

    // SMBus
    /**
     * @brief SMBus "read byte" protocol
     *
     * @param cmd The device command
     * @return received byte and @ref protocol::i2c::I2cError status.
     */
    [[nodiscard]] virtual util::error::Result<uint8_t, I2cError> readByte(uint8_t cmd) { return _master->readByte(_addr, cmd); }

    /**
     * @brief SMBus "read word" protocol
     *
     * @param cmd The device command
     * @return received word and @ref protocol::i2c::I2cError status.
     */
    [[nodiscard]] virtual util::error::Result<uint16_t, I2cError> readWord(uint8_t cmd) { return _master->readWord(_addr, cmd); }
    /**
     * TODO - To be defined
     *
     * @return received bytes and @ref protocol::i2c::I2cError status.
     */
    [[nodiscard]] virtual util::error::Result<std::vector<uint8_t>, I2cError> readBlock(uint8_t cmd) { return _master->readBlock(_addr, cmd); }
    /**
     * @brief SMBus "write byte" protocol
     *
     * @param cmd The device command
     * @param value The byte to be written
     * @return @ref protocol::i2c::I2cError status.
     */
    [[nodiscard]] virtual I2cError writeByte(uint8_t cmd, uint8_t value) { return _master->writeByte(_addr, cmd, value); }
    /**
     * @brief SMBus "write word" protocol
     *
     * @param cmd The device command
     * @param value The word to be written
     * @return @ref protocol::i2c::I2cError status.
     */
    [[nodiscard]] virtual I2cError writeWord(uint8_t cmd, uint16_t value) { return _master->writeWord(_addr, cmd, value); }
    /**
     * TODO - To be defined
     *
     * @return @ref protocol::i2c::I2cError status.
     */
    [[nodiscard]] virtual I2cError writeBlock(uint8_t cmd, const std::vector<uint8_t>& values) { return _master->writeBlock(_addr, cmd, values); }

private:
    uint8_t _addr;
    std::shared_ptr<I2CMaster> _master;
};

} // namespace i2c

} // namespace protocol
