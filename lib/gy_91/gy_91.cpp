#include "gy_91.hpp"

#include "hardware/gpio.h"
#include "pico/stdlib.h"

namespace {
constexpr uint8_t MpuWhoAmIRegister = 0x75;
constexpr uint8_t MpuPowerManagementRegister = 0x6B;
constexpr uint8_t MpuInterruptPinConfigRegister = 0x37;
constexpr uint8_t MpuI2cMasterControlRegister = 0x24;
constexpr uint8_t MpuI2cSlave0AddressRegister = 0x25;
constexpr uint8_t MpuI2cSlave0RegisterRegister = 0x26;
constexpr uint8_t MpuI2cSlave0ControlRegister = 0x27;
constexpr uint8_t MpuI2cMasterStatusRegister = 0x36;
constexpr uint8_t MpuUserControlRegister = 0x6A;
constexpr uint8_t MpuExternalSensorDataRegister = 0x49;
constexpr uint8_t MpuAccelDataRegister = 0x3B;
constexpr uint8_t Bmp280IdRegister = 0xD0;
constexpr uint8_t Bmp280ControlRegister = 0xF4;
constexpr uint8_t Bmp280PressureDataRegister = 0xF7;
constexpr uint8_t MagnetometerIdRegister = 0x00;
constexpr uint8_t MagnetometerStatus1Register = 0x02;
constexpr uint8_t MagnetometerControlRegister = 0x0A;
constexpr uint8_t MagnetometerExpectedId = 0x48;
constexpr uint8_t MagnetometerDataReady = 0x01;
constexpr uint8_t MagnetometerOverflow = 0x08;
constexpr uint8_t MpuI2cMasterEnable = 0x20;
constexpr uint8_t MpuI2cSlave0Nack = 0x01;
}

Gy91::Gy91(i2c_inst_t *i2c_port, uint sda_pin, uint scl_pin, uint baudrate)
    : i2c_port_(i2c_port),
      sda_pin_(sda_pin),
      scl_pin_(scl_pin),
      baudrate_(baudrate) {}

bool Gy91::initialize() {
    if (i2c_port_ == nullptr) {
        return false;
    }

    i2c_init(i2c_port_, baudrate_);
    gpio_set_function(sda_pin_, GPIO_FUNC_I2C);
    gpio_set_function(scl_pin_, GPIO_FUNC_I2C);
    gpio_pull_up(sda_pin_);
    gpio_pull_up(scl_pin_);
    bus_initialized_ = true;

    if (writeRegister(MpuAddress, MpuPowerManagementRegister, 0x01) != 2) {
        return false;
    }
    sleep_ms(50);

    if (writeRegister(MpuAddress, MpuInterruptPinConfigRegister, 0x02) != 2) {
        return false;
    }
    sleep_ms(10);
    return true;
}

bool Gy91::initializeBmp280() {
    return writeRegister(Bmp280Address, Bmp280ControlRegister, 0x27) == 2;
}

bool Gy91::initializeMagnetometer() {
    magnetometer_initialized_ = false;

    uint8_t id = 0;
    if (readRegisters(MagnetometerAddress, MagnetometerIdRegister, &id, 1) != 1 ||
        id != MagnetometerExpectedId) {
        return false;
    }

    if (writeRegister(MagnetometerAddress, MagnetometerControlRegister, 0x00) != 2) {
        return false;
    }
    sleep_ms(10);

    if (writeRegister(MagnetometerAddress, MagnetometerControlRegister, 0x16) != 2) {
        return false;
    }
    sleep_ms(10);
    magnetometer_initialized_ = true;
    return true;
}

Gy91::MagnetometerProbeResult Gy91::probeMagnetometerViaMpuMaster(uint8_t &id) {
    uint8_t original_interrupt_config = 0;
    uint8_t original_user_control = 0;
    uint8_t original_master_control = 0;
    if (readRegisters(MpuAddress, MpuInterruptPinConfigRegister,
                      &original_interrupt_config, 1) != 1 ||
        readRegisters(MpuAddress, MpuUserControlRegister,
                      &original_user_control, 1) != 1 ||
        readRegisters(MpuAddress, MpuI2cMasterControlRegister,
                      &original_master_control, 1) != 1) {
        return MagnetometerProbeResult::Error;
    }

    bool setup_ok = true;
    setup_ok &= writeRegister(MpuAddress, MpuInterruptPinConfigRegister, 0x00) == 2;
    setup_ok &= writeRegister(MpuAddress, MpuUserControlRegister,
                              original_user_control & ~MpuI2cMasterEnable) == 2;
    setup_ok &= writeRegister(MpuAddress, MpuI2cMasterControlRegister, 0x0D) == 2;
    setup_ok &= writeRegister(MpuAddress, MpuI2cSlave0AddressRegister,
                              0x80 | MagnetometerAddress) == 2;
    setup_ok &= writeRegister(MpuAddress, MpuI2cSlave0RegisterRegister,
                              MagnetometerIdRegister) == 2;
    setup_ok &= writeRegister(MpuAddress, MpuI2cSlave0ControlRegister, 0x81) == 2;
    setup_ok &= writeRegister(MpuAddress, MpuUserControlRegister,
                              original_user_control | MpuI2cMasterEnable) == 2;

    bool read_ok = false;
    bool nack = true;
    if (setup_ok) {
        sleep_ms(10);
        uint8_t status = 0;
        read_ok =
            readRegisters(MpuAddress, MpuI2cMasterStatusRegister, &status, 1) == 1;
        if (read_ok) {
            nack = (status & MpuI2cSlave0Nack) != 0;
        }
        if (read_ok && !nack) {
            read_ok = readRegisters(MpuAddress, MpuExternalSensorDataRegister,
                                    &id, 1) == 1;
        }
    }

    bool restore_ok = true;
    restore_ok &= writeRegister(MpuAddress, MpuI2cSlave0ControlRegister, 0x00) == 2;
    restore_ok &= writeRegister(MpuAddress, MpuUserControlRegister,
                                original_user_control) == 2;
    restore_ok &= writeRegister(MpuAddress, MpuI2cMasterControlRegister,
                                original_master_control) == 2;
    restore_ok &= writeRegister(MpuAddress, MpuInterruptPinConfigRegister,
                                original_interrupt_config) == 2;
    if (!setup_ok || !read_ok || !restore_ok) {
        return MagnetometerProbeResult::Error;
    }
    return nack ? MagnetometerProbeResult::NoResponse
                : MagnetometerProbeResult::DeviceResponded;
}

bool Gy91::readMpuId(uint8_t &id) {
    return readRegisters(MpuAddress, MpuWhoAmIRegister, &id, 1) == 1;
}

bool Gy91::readBmp280Id(uint8_t &id) {
    return readRegisters(Bmp280Address, Bmp280IdRegister, &id, 1) == 1;
}

bool Gy91::readImuRaw(ImuRawData &data) {
    uint8_t bytes[14];
    if (readRegisters(MpuAddress, MpuAccelDataRegister, bytes,
                      sizeof(bytes)) != static_cast<int>(sizeof(bytes))) {
        return false;
    }

    data.accel_x = static_cast<int16_t>(
        (static_cast<uint16_t>(bytes[0]) << 8) | bytes[1]);
    data.accel_y = static_cast<int16_t>(
        (static_cast<uint16_t>(bytes[2]) << 8) | bytes[3]);
    data.accel_z = static_cast<int16_t>(
        (static_cast<uint16_t>(bytes[4]) << 8) | bytes[5]);
    data.gyro_x = static_cast<int16_t>(
        (static_cast<uint16_t>(bytes[8]) << 8) | bytes[9]);
    data.gyro_y = static_cast<int16_t>(
        (static_cast<uint16_t>(bytes[10]) << 8) | bytes[11]);
    data.gyro_z = static_cast<int16_t>(
        (static_cast<uint16_t>(bytes[12]) << 8) | bytes[13]);
    return true;
}

bool Gy91::readBmp280Raw(Bmp280RawData &data) {
    uint8_t bytes[6];
    if (readRegisters(Bmp280Address, Bmp280PressureDataRegister, bytes,
                      sizeof(bytes)) != static_cast<int>(sizeof(bytes))) {
        return false;
    }

    data.pressure = static_cast<int32_t>(
        (static_cast<uint32_t>(bytes[0]) << 12) |
        (static_cast<uint32_t>(bytes[1]) << 4) |
        (static_cast<uint32_t>(bytes[2]) >> 4));
    data.temperature = static_cast<int32_t>(
        (static_cast<uint32_t>(bytes[3]) << 12) |
        (static_cast<uint32_t>(bytes[4]) << 4) |
        (static_cast<uint32_t>(bytes[5]) >> 4));
    return true;
}

bool Gy91::readMagnetometerRaw(MagnetometerRawData &data) {
    if (!magnetometer_initialized_) {
        return false;
    }

    uint8_t bytes[8];
    if (readRegisters(MagnetometerAddress, MagnetometerStatus1Register, bytes,
                      sizeof(bytes)) != static_cast<int>(sizeof(bytes)) ||
        (bytes[0] & MagnetometerDataReady) == 0 ||
        (bytes[7] & MagnetometerOverflow) != 0) {
        return false;
    }

    data.x = static_cast<int16_t>(
        (static_cast<uint16_t>(bytes[2]) << 8) | bytes[1]);
    data.y = static_cast<int16_t>(
        (static_cast<uint16_t>(bytes[4]) << 8) | bytes[3]);
    data.z = static_cast<int16_t>(
        (static_cast<uint16_t>(bytes[6]) << 8) | bytes[5]);
    return true;
}

int Gy91::writeRegister(uint8_t address, uint8_t reg, uint8_t value) {
    if (!bus_initialized_) {
        return -1;
    }

    uint8_t bytes[2] = {reg, value};
    return i2c_write_blocking(i2c_port_, address, bytes, sizeof(bytes), false);
}

int Gy91::readRegisters(uint8_t address, uint8_t reg, uint8_t *data,
                       std::size_t length) {
    if (!bus_initialized_) {
        return -1;
    }

    if (i2c_write_blocking(i2c_port_, address, &reg, 1, true) != 1) {
        return -1;
    }
    return i2c_read_blocking(i2c_port_, address, data, length, false);
}
