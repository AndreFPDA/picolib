# Environment Preparation for Raspberry Pi Pico

## Examples

Each link opens the example directory, where GitHub displays its README and
files.

- [DL1416_HELLO](./examples/DL1416_HELLO/)
- [blink_simple](./examples/blink_simple/)
- [blink_simple_pwm](./examples/blink_simple_pwm/)
- [bluetooth_client_pico_server_pico](./examples/bluetooth_client_pico_server_pico/)
- [bluetooth_serial](./examples/bluetooth_serial/)
- [display_oledi2c](./examples/display_oledi2c/)
- [sd_card_txt](./examples/sd_card_txt/)
- [wifi_check_uart](./examples/wifi_check_uart/)
- [wifi_client_pico_server_pico](./examples/wifi_client_pico_server_pico/)
- [wifi_html_led](./examples/wifi_html_led/)
- [wifi_ap_tcp_html_led](./examples/wifi_ap_tcp_html_led/)
- [wifi_ap_tcp_serial](./examples/wifi_ap_tcp_serial/)

## 1. Prepare the environment

All references for environment configuration can be found in the following link:

https://www.raspberrypi.com/documentation/microcontrollers/c_sdk.html

### 1.1 Prepare the Linux environment - Summary

To prepare the development environment, follow these steps:

- Create the `~/pico` directory:

```
cd ~/
mkdir pico;
cd pico;
```

- Clone the SDK and examples:

```
git clone https://github.com/raspberrypi/pico-sdk.git --branch master;
cd pico-sdk;
git submodule update --init;
cd ..;
git clone https://github.com/raspberrypi/pico-examples.git --branch master;
```

- Install the Toolchain

```
sudo apt install cmake gcc-arm-none-eabi libnewlib-arm-none-eabi build-essential -y
```
## 2. Preparing the development board:

Follow the link for detailed information on the procedure for connecting the reset button:
https://embarcados.com.br/programacao-da-raspberry-pi-pico/

- To connect the reset button, connect the button terminals to the PIN30(RUN) and GND pins.

## 3. Setting up the development environment for this project - Summary:

To set up the development environment, follow these steps:

- Clone this project into the directory:

```
cd ~/pico;
git clone https://github.com/AndreFPDA/picolib.git
```

- For example, create a build directory for `blink_simple`:

```
cd ~/pico/picolib/examples/blink_simple/src/
mkdir -p build && cd build
```

- Set the following environment variable in each terminal used to build:

Point it to the location of the Pico SDK:
```
export PICO_SDK_PATH=~/pico/pico-sdk
```

```
cmake ..
```

### 3.1 Command to compile:
- Compile with one thread:
```
make
```

- Compile with 4 threads:
```
make -j4
```

- Clean compiled files:
```
make clean
```

### 3.2 Load code:

- Start the Raspberry Pi Pico in boot mode by holding BOOTSEL while connecting or resetting the board.

- Linux will recognize the board as a removable drive.

- Copy the `blink_simple.uf2` file to the board:

```
cp ~/pico/picolib/examples/blink_simple/src/build/blink_simple.uf2 /media/$USER/RPI-RP2/
```

For other examples, consult their READMEs for board options and UF2 names.
After moving or renaming an example, use a fresh build directory because CMake
build directories retain their original source paths.

### 3.3 Serial monitor:

- PuTTY - Recommended:

PuTTY can be used as a serial monitor and to test other types of communication.

It is available for Linux and Windows.

It can be downloaded from the following link: https://www.chiark.greenend.org.uk/~sgtatham/putty/latest.html
