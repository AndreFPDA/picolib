#include <stdio.h>

#include "pico/stdlib.h"
#include "pico/stdio_usb.h"
#include "lib/gy_91/gy_91.hpp"
#include "define.hpp"

int main() {
    stdio_init_all();
    sleep_ms(1500);
    while (!stdio_usb_connected()) {
        sleep_ms(100);
    }

    Gy91 gyroscope(I2C_PORT_GY, SDA_PIN_GY, SCL_PIN_GY);
    if (!gyroscope.initialize()) {
        printf("Falha ao inicializar o MPU-9250/MPU-9255\n");
    }

    uint8_t mpu_id = 0;
    if (gyroscope.readMpuId(mpu_id)) {
        printf("MPU WHO_AM_I: 0x%02X\n", mpu_id);
    } else {
        printf("Falha ao ler MPU em 0x%02X\n", Gy91::MpuAddress);
    }

    const bool magnetometer_initialized = gyroscope.initializeMagnetometer();
    if (magnetometer_initialized) {
        printf("AK8963 magnetometer initialized (ID 0x48)\n");
    } else {
        uint8_t auxiliary_magnetometer_id = 0;
        const auto probe_result =
            gyroscope.probeMagnetometerViaMpuMaster(auxiliary_magnetometer_id);
        if (probe_result == Gy91::MagnetometerProbeResult::DeviceResponded) {
            if (auxiliary_magnetometer_id == 0x48) {
                printf("AK8963 encontrado pelo mestre I2C auxiliar do MPU; "
                       "o bypass direto nao funcionou\n");
            } else {
                printf("Dispositivo no barramento auxiliar respondeu com ID 0x%02X\n",
                       auxiliary_magnetometer_id);
            }
        } else if (probe_result == Gy91::MagnetometerProbeResult::NoResponse) {
            printf("Nenhum dispositivo respondeu pelo mestre I2C auxiliar do MPU\n");
        } else {
            printf("Falha ao executar o teste pelo mestre I2C auxiliar do MPU\n");
        }
    }

    uint8_t bmp_id = 0;
    if (gyroscope.readBmp280Id(bmp_id)) {
        printf("BMP280 Chip ID: 0x%02X\n", bmp_id);
        if (!gyroscope.initializeBmp280()) {
            printf("Falha ao configurar BMP280\n");
        }
    } else {
        printf("Falha ao ler BMP280 em 0x%02X\n", Gy91::Bmp280Address);
    }

    bool mpu_read_error_reported = false;
    bool bmp_read_error_reported = false;
    bool magnetometer_read_error_reported = false;

    while (true) {
        Gy91::ImuRawData imu;
        if (gyroscope.readImuRaw(imu)) {
            mpu_read_error_reported = false;
            printf("ACC[raw]: %d, %d, %d | GYR[raw]: %d, %d, %d\n",
                   imu.accel_x, imu.accel_y, imu.accel_z,
                   imu.gyro_x, imu.gyro_y, imu.gyro_z);
        } else if (!mpu_read_error_reported) {
            printf("Falha ao ler dados do MPU\n");
            mpu_read_error_reported = true;
        }

        if (magnetometer_initialized) {
            Gy91::MagnetometerRawData magnetometer;
            if (gyroscope.readMagnetometerRaw(magnetometer)) {
                magnetometer_read_error_reported = false;
                printf("MAG[raw]: %d, %d, %d\n",
                       magnetometer.x, magnetometer.y, magnetometer.z);
            } else if (!magnetometer_read_error_reported) {
                printf("Falha ao ler dados do magnetometro AK8963\n");
                magnetometer_read_error_reported = true;
            }
        }

        Gy91::Bmp280RawData bmp;
        if (gyroscope.readBmp280Raw(bmp)) {
            bmp_read_error_reported = false;
            printf("BMP280[raw]: P=%ld, T=%ld\n",
                   static_cast<long>(bmp.pressure),
                   static_cast<long>(bmp.temperature));
        } else if (!bmp_read_error_reported) {
            printf("Falha ao ler dados do BMP280\n");
            bmp_read_error_reported = true;
        }

        sleep_ms(200);
    }
}
