#include "led_app.h"

#include <stdio.h>
#include <string.h>

#include "led_command.h"
#include "pico/cyw43_arch.h"
#include "pico/stdlib.h"

#define SERIAL_LINE_SIZE 16

static bool led_on;
static bool pending;
static uint32_t revision;
static char serial_line[SERIAL_LINE_SIZE];
static size_t serial_length;
static bool serial_overflow;
static bool serial_invalid;
static const char *board_role;
static void (*reconnect_peer)(void);

static void set_led(bool on, const char *source) {
    led_on = on;
    cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, on);
    printf("%s: onboard LED %s\n", source, on ? "ON" : "OFF");
}

void led_app_init(const char *role, void (*reconnect)(void)) {
    board_role = role;
    reconnect_peer = reconnect;
    set_led(false, "Startup");
    printf("USB serial commands: ON, OFF, TOGGLE, ??%s\n", reconnect ? ", rc" : "");
}

void led_app_queue_state(void) {
    pending = true;
    revision++;
}

void led_app_mark_sent(uint32_t sent_revision) {
    if (revision == sent_revision) pending = false;
}

bool led_app_has_pending(void) { return pending; }
bool led_app_is_on(void) { return led_on; }
uint32_t led_app_revision(void) { return revision; }

void led_app_receive(bool on) {
    set_led(on, "Bluetooth");
}

static void handle_serial_line(void) {
    serial_line[serial_length] = '\0';
    if (strcmp(serial_line, "??") == 0) {
        printf("I'm %s\n", board_role);
    } else if (reconnect_peer && strcmp(serial_line, "rc") == 0) {
        reconnect_peer();
    } else {
        led_command_t command = led_command_parse(serial_line);
        if (command == LED_COMMAND_INVALID) {
            printf("Invalid command. Use ON, OFF, or TOGGLE.\n");
            return;
        }
        bool on = command == LED_COMMAND_TOGGLE ? !led_on : command == LED_COMMAND_ON;
        set_led(on, "USB serial");
        led_app_queue_state();
    }
}

void led_app_poll_serial(void) {
    for (unsigned i = 0; i < 64; i++) {
        int character = getchar_timeout_us(0);
        if (character == PICO_ERROR_TIMEOUT) break;
        if (character == '\r') continue;
        if (character == '\n') {
            if (serial_overflow) {
                printf("Serial command is too long\n");
            } else if (serial_invalid) {
                printf("Invalid serial command\n");
            } else {
                handle_serial_line();
            }
            serial_length = 0;
            serial_overflow = false;
            serial_invalid = false;
        } else if (character == 0) {
            serial_invalid = true;
        } else if (!serial_overflow && !serial_invalid) {
            if (serial_length < sizeof(serial_line) - 1) {
                serial_line[serial_length++] = (char)character;
            } else {
                serial_overflow = true;
            }
        }
    }
}
