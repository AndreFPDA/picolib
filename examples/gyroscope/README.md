# GY-91 (MPU-9250 / MPU-9255 + BMP280) on RP2040 and RP2350

C++ example for reading the **GY-91 (10-DOF)** sensor module over the **I2C** bus using the **Raspberry Pi Pico C/C++ SDK** on boards based on the **RP2040** (Pico/Pico W) and **RP2350** (Pico 2/Pico 2 W) microcontrollers.

## Implemented features
- Communication encapsulated in the `Gy91` class, available in `lib/gy_91/gy_91.hpp`.
- Instance configuration with the I2C port, SDA/SCL GPIO pins, and bus speed (default: **400 kHz**).
- Sensor identification checks (`WHO_AM_I` / `Chip ID`) on the bus:
  - **MPU-9250 (`0x71`) / MPU-9255 (`0x73`)** at address `0x68`.
  - **BMP280 (`0x58`)** at address `0x76`.
- Enables *I2C Bypass* mode (`INT_PIN_CFG = 0x02`) to expose the auxiliary **AK8963 (`0x0C`)** magnetometer directly on the main bus, initializes it, and reads its raw X/Y/Z values.
- Continuous output of raw accelerometer, gyroscope, magnetometer, pressure, and temperature readings over serial (USB/UART).

## Wiring (Pinout)

> **Warning:** The RP2040 and RP2350 use **3.3V** logic levels. Power the module from the `3V3` pin and **never** connect `5V` directly to the microcontroller's data pins.

| GY-91 Pin | Pico/Pico 2 Pin | Function |
| :--- | :--- | :--- |
| `VIN` / `3V3` | `3V3 (OUT)` | 3.3V power |
| `GND` | `GND` | Common ground |
| `SDA` | `GP4` (Pin 6) | I2C data (`i2c0`) |
| `SCL` | `GP5` (Pin 7) | I2C clock (`i2c0`) |

*(The pins above are used by this example. When creating a `Gy91` instance, you can choose a different I2C port and SDA/SCL GPIO pins. The other GY-91 pins, such as `NCS`, `SDO`, `AD0`, and `INT`, can be left unconnected for this setup.)*

## Using the library

Create an instance with the desired I2C port and GPIO pins. The bus speed parameter is optional:

```cpp
Gy91 gyroscope(i2c0, 4, 5); // i2c1 and other GPIO pins can also be used
gyroscope.initialize();
```

`initialize()` configures the bus and initializes the MPU. Use `readMpuId()`, `readBmp280Id()`, `readImuRaw()`, and `readBmp280Raw()` to access sensor data. Call `initializeMagnetometer()` to configure the AK8963 before using `readMagnetometerRaw()`. After detecting the BMP280, call `initializeBmp280()` to configure it. The magnetometer output is raw XYZ data, not a calibrated compass heading in degrees.

If the magnetometer cannot be initialized through I2C bypass, the example also probes its ID through the MPU's auxiliary I2C master. A successful response with ID `0x48` indicates that the AK8963 is present but unavailable through direct bypass.

## Prerequisites
- **Raspberry Pi Pico SDK** (version `2.0.0` or later).
- **CMake** (`>= 3.13`) and the `arm-none-eabi-gcc` toolchain.
- The `PICO_SDK_PATH` environment variable must be set.

## Building

Use a separate build directory for each board. Examples:

```bash
# RP2040: Raspberry Pi Pico
cmake -S src -B build-rp2040 -DPICO_BOARD=pico
cmake --build build-rp2040 -j$(nproc)

# RP2350: Raspberry Pi Pico 2
cmake -S src -B build-rp2350 -DPICO_BOARD=pico2
cmake --build build-rp2350 -j$(nproc)
```

For other variants, use `pico_w` or `pico2_w` for `PICO_BOARD`. CMake builds `gy_91_giroscope` as a static library and the example as `gy91`; the `gy91.uf2` file is generated in the selected build directory.

## Running
1. Hold down the board's **BOOTSEL** button while connecting it to the computer via USB.
2. Copy `gy91.uf2` from the corresponding build directory to the mounted storage drive.
3. Connect the Pico to the computer with a USB data cable and open its USB serial port (`/dev/ttyACM*` on Linux, `COM*` on Windows) using a monitor such as `minicom`, `picocom`, PuTTY, or the VS Code serial monitor. The program waits for this connection before starting and displaying readings; the terminal's baud rate does not affect USB CDC.

```text
MPU WHO_AM_I: 0x71
BMP280 Chip ID: 0x58
ACC[raw]: -412, 128, 16240 | GYR[raw]: 14, -22, 5
MAG[raw]: 120, -45, 870
BMP280[raw]: P=389412, T=519840
```

## Common troubleshooting
- **`WHO_AM_I` returns `0x70`:** The board may use an **MPU-6500** instead of the advertised **MPU-9250**. The MPU-6500 has an accelerometer and gyroscope but does not include the AK8963 magnetometer, so compass readings are not available.
- **`WHO_AM_I` returns `0x73`:** The board may use an **MPU-9255** instead of the original MPU-9250 (`0x71`). The accelerometer and gyroscope reading code works with both.
- **The BMP280 is not detected at `0x76`:** Some batches have the `SDO` pin pulled high, changing the I2C address to `0x77`. In this case, adjust `Gy91::Bmp280Address` in `lib/gy_91/gy_91.hpp`.

If you rename or move this directory, do not reuse the old build directories: the CMake cache stores the previous absolute path. Configure a new build directory, such as `build-rp2040-new` or `build-rp2350-new`.
