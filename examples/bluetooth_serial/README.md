# USB serial and Bluetooth LE serial

Example for **Raspberry Pi Pico W** and **Pico 2 W**. It receives commands
over USB serial or Bluetooth Low Energy (BLE), controls the onboard LED, and
sends the result to both interfaces. The LED starts off. Wi-Fi is not required.

Bluetooth uses **Nordic UART Service (NUS)** over GATT, not classic Bluetooth
SPP/RFCOMM. Therefore, **it does not automatically appear as a Bluetooth
serial COM/tty port**. A conventional serial monitor can only access BLE if
the other project implements a GATT client or uses an external NUS-compatible
bridge. BLE supports PCs and mobile phones, including iOS devices.

## Building and flashing

Pico SDK 2.0 or later is required, with the BTstack, CYW43, and TinyUSB
submodules initialized, as well as CMake, Python 3, and the Pico ARM compiler.
For example:

```bash
cd ~/pico/pico-sdk
git submodule update --init --recursive
export PICO_SDK_PATH=~/pico/pico-sdk
cd ~/pico/picolib/examples/bluetooth_serial/src

# Pico 2 W (default)
cmake -S . -B build_serial_pico2w -DPICO_BOARD=pico2_w
cmake --build build_serial_pico2w -j4

# Pico W
cmake -S . -B build_serial_picow -DPICO_BOARD=pico_w
cmake --build build_serial_picow -j4
```

Connect the board to USB while holding BOOTSEL and copy
`build_serial_pico2w/bluetooth_serial.uf2` or
`build_serial_picow/bluetooth_serial.uf2` to the USB drive that appears.
Use fresh, separate build directories for each board; old build directories
may retain the previous project path and firmware name.

## Testing

1. Open the Pico's USB CDC port in a serial monitor (115200 baud) and configure
   the line ending to send as **LF**, **CR**, or **CRLF**.
2. On a mobile phone, use a **BLE/Nordic UART** terminal app; on a PC, use a
   client that supports BLE GATT and NUS. Search for `Pico BLE UART` in the
   app and connect. You may need to grant the app Bluetooth and location
   permissions. Enable notifications on the TX characteristic if the app
   does not do so automatically.
3. Send `ON` and `OFF`, always with a line ending, through either interface.
   `ON` turns the LED on and `OFF` turns it off. Each valid command produces
   `LED ON` or `LED OFF`, respectively, on USB and a BLE notification when a
   client is subscribed.
4. Try sending through USB and observing the mobile phone, then sending through
   BLE and observing USB. When BLE disconnects, the board resumes advertising.

The device accepts one BLE client at a time. No authentication, mandatory
pairing, or encryption is configured; any nearby client can send commands.
Use this example only in a trusted environment.

## Integration contract for the other monitor

| Item | Value |
|---|---|
| Advertised name | `Pico BLE UART` |
| NUS service | `6E400001-B5A3-F393-E0A9-E50E24DCCA9E` |
| Pico RX (client writes) | `6E400002-B5A3-F393-E0A9-E50E24DCCA9E`, Write or Write Without Response |
| Pico TX (client receives) | `6E400003-B5A3-F393-E0A9-E50E24DCCA9E`, Notify |

In the other project, perform BLE discovery, connect to the device, discover
the service, and **subscribe to TX notifications before sending commands**.
Write the ASCII bytes `ON\n` or `OFF\n` to the RX characteristic. Display the
bytes received in TX notifications in the monitor; if working with lines,
accumulate bytes until `\n`, because BLE packets must not be treated as
message delimiters. Sending may also be split across writes. After a
disconnection, reconnect and subscribe again.

The protocol is case-sensitive: only `ON` and `OFF` are valid, without spaces.
CR and LF terminate a line; empty lines are ignored, including the second
character of CRLF. Each interface maintains its own partial line. Invalid
commands are discarded and reported over USB without changing the LED.
Responses are ASCII `LED ON\n` and `LED OFF\n` over BLE; on USB, the SDK may
convert LF to CRLF. Diagnostic messages also appear on USB.

BLE notifications are not buffered while no client is subscribed and do not
confirm delivery to the application. There is a queue of 32 responses for the
subscribed client: if it fills up, the command still changes the LED and
generates the USB response, but the BLE response is discarded and an error is
reported over USB. Pending responses are discarded when notifications are
disabled or the client disconnects. The state is not automatically
synchronized after reconnection; send a command to set and confirm the desired
state.

## Testing the parser on a computer

```bash
cd examples/bluetooth_serial
cc -std=c11 -Wall -Wextra -Werror src/command.c tests/command_test.c -o /tmp/pico-command-test
/tmp/pico-command-test
```
