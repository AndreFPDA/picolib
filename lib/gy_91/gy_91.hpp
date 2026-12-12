#ifndef GY_91_HPP
#define GY_91_HPP

#include "hardware/i2c.h"

#include <cstddef>
#include <cstdint>

class Gy91 {
public:
    static constexpr uint8_t MpuAddress = 0x68;
    static constexpr uint8_t Bmp280Address = 0x76;

    struct ImuRawData {
        int16_t accel_x;
        int16_t accel_y;
        int16_t accel_z;
        int16_t gyro_x;
        int16_t gyro_y;
        int16_t gyro_z;
    };

    struct Bmp280RawData {
        int32_t pressure;
        int32_t temperature;
    };

    Gy91(i2c_inst_t *i2c_port, uint sda_pin, uint scl_pin,
         uint baudrate = 400000);

    bool initialize();
    bool initializeBmp280();
    bool readMpuId(uint8_t &id);
    bool readBmp280Id(uint8_t &id);
    bool readImuRaw(ImuRawData &data);
    bool readBmp280Raw(Bmp280RawData &data);

private:
    i2c_inst_t *i2c_port_;
    uint sda_pin_;
    uint scl_pin_;
    uint baudrate_;
    bool bus_initialized_ = false;

    int writeRegister(uint8_t address, uint8_t reg, uint8_t value);
    int readRegisters(uint8_t address, uint8_t reg, uint8_t *data,
                      std::size_t length);
};

#endif
