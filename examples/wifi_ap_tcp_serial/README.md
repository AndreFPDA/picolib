# USB serial and Wi-Fi TCP

The Raspberry Pi Pico W or Pico 2 W creates a 2.4 GHz Wi-Fi access point.
Connect a monitor to it over TCP to control the onboard LED using the same
line-oriented commands as the USB serial interface. The LED starts off.
This is a **soft AP**, not the Wi-Fi Direct/P2P protocol. No router is
required, and the network does not provide internet access.

## Configuration and security

Set `AP_SSID` and `AP_PASSWORD` in `src/wifi_ap_config.h` before building.
The defaults are `Pico-WiFi-Serial` and `picowserial123`. Change the public example
password before use. The SSID must contain 1 to 32 bytes and the WPA2
password 8 to 63 characters.

The TCP connection itself is unencrypted and has no authentication; anyone
connected to the network can control the LED. Use only in a trusted
environment and do not reuse personal passwords.

## Building and flashing

Install Pico SDK 2.0 or later, its CYW43 and TinyUSB submodules, CMake and
the Pico ARM compiler. The DHCP server and lwIP configuration are local to
this example.

```bash
export PICO_SDK_PATH=~/pico/pico-sdk
cd examples/wifi_ap_tcp_serial/src

cmake -S . -B build_serial_pico2w -DPICO_BOARD=pico2_w
cmake --build build_serial_pico2w -j4

cmake -S . -B build_serial_picow -DPICO_BOARD=pico_w
cmake --build build_serial_picow -j4
```

Connect the board to USB while holding BOOTSEL and copy the corresponding
`build_serial_pico2w/wifi_ap_tcp_serial.uf2` or
`build_serial_picow/wifi_ap_tcp_serial.uf2` to the USB drive. Use fresh build
directories; the old `build_pico2w` and `build_picow` directories may refer
to the Bluetooth example. In particular, do not flash `bluetooth_uart.uf2`:
it advertises a Bluetooth device and does not create a Wi-Fi network. CMake
build directories retain their original source paths after a directory rename.

## Monitor integration contract

| Item | Value |
|---|---|
| Network | Configured SSID and WPA2 password; 2.4 GHz |
| Address assignment | IPv4 DHCP |
| Pico address | `192.168.4.1` |
| Transport | TCP client to port `4242` |
| Encoding | ASCII bytes, no HTTP or other handshake |
| Commands | `ON` or `OFF`, terminated by LF, CR, or CRLF |
| Responses | `LED ON\n` or `LED OFF\n` |

First connect the computer or phone to the Pico's Wi-Fi network; accept the
no-internet warning if necessary. Then connect a TCP socket to
`192.168.4.1:4242`, send for example `ON\n`, and read `LED ON\n`. TCP is a
byte stream: writes and reads can split or combine lines. Accumulate received
bytes until LF and do not use packet boundaries as message boundaries.

Commands are case-sensitive and cannot contain spaces. Empty lines are
ignored (including the second terminator of CRLF). Invalid or overly long
commands are discarded and reported on USB only. The USB and TCP interfaces
have independent partial-line parsers. Every valid command from either
interface changes the LED and prints its result on USB; when a TCP client is
connected, the result is also sent to it. USB diagnostics may appear among
the responses and USB stdio may convert LF to CRLF.

Only one TCP client is accepted at a time; further connections are rejected.
Responses are not saved while disconnected. Up to 32 responses awaiting TCP
buffer space are queued; on overflow the LED still changes, but that TCP
response is discarded and an error is printed on USB. Pending responses and
partial commands are discarded on disconnect. TCP delivery is not an
application-level acknowledgement: after reconnecting, send a command to
set and confirm the desired state.

## If the network does not appear

1. Build for the board you are using and flash the `wifi_ap_tcp_serial.uf2`
   file from the newly configured build directory above.
2. Look for the 2.4 GHz network `Pico-WiFi-Serial`, or the SSID configured in
   `src/wifi_ap_config.h`. Rebuild and flash again after changing it.
3. Open the USB CDC serial port at 115200 baud and restart the board. The
   firmware prints `Starting Wi-Fi UART firmware`,
   `Starting Wi-Fi access point: Pico-WiFi-Serial`, `DHCP server started`, and
   `TCP server: 192.168.4.1:4242`. These messages do not confirm that the
   network is being broadcast. Record any errors printed instead. Startup
   waits two seconds for the serial monitor; if messages are missed, connect
   the monitor and reset the board.

## Testing

Open the USB CDC port at 115200 baud. Connect to the Wi-Fi network, then use
a TCP client such as `nc 192.168.4.1 4242`. Send `ON` and `OFF` with line
endings through either interface and observe the LED and both outputs.
Disconnect and reconnect the TCP client to test recovery.

The command parser can also be tested on a computer:

```bash
cd examples/wifi_ap_tcp_serial
cc -std=c11 -Wall -Wextra -Werror src/command.c tests/command_test.c -o /tmp/pico-wifi-command-test
/tmp/pico-wifi-command-test

cc -std=c11 -Wall -Wextra -Werror -Itests/stubs -Isrc \
  src/command.c tests/tcp_test.c -o /tmp/pico-wifi-tcp-test
/tmp/pico-wifi-tcp-test
```
