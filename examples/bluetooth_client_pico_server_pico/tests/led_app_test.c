#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "led_app.h"

static const char *input;
static size_t input_left;
static bool physical_led;
static unsigned reconnect_count;

int getchar_timeout_us(unsigned int timeout_us) {
    (void)timeout_us;
    if (!input_left) return -1;
    input_left--;
    return (unsigned char)*input++;
}

void cyw43_arch_gpio_put(unsigned int pin, bool value) {
    (void)pin;
    physical_led = value;
}

static void reconnect(void) { reconnect_count++; }

static void serial_bytes(const char *text, size_t length) {
    input = text;
    input_left = length;
    do {
        led_app_poll_serial();
    } while (input_left);
}

static void serial(const char *text) {
    serial_bytes(text, strlen(text));
}

int main(void) {
    led_app_init("CLIENT", reconnect);
    assert(!physical_led && !led_app_has_pending());

    serial("led on\r\n");
    assert(physical_led && led_app_is_on() && led_app_has_pending());
    uint32_t previous = led_app_revision();
    serial("TOGGLE\n");
    assert(!physical_led && led_app_has_pending());
    led_app_mark_sent(previous);
    assert(led_app_has_pending());
    led_app_mark_sent(led_app_revision());
    assert(!led_app_has_pending());

    led_app_receive(true);
    assert(physical_led && !led_app_has_pending());
    serial("bad\nthis-command-is-too-long\n");
    assert(physical_led && !led_app_has_pending());
    serial_bytes("OFF\0ON\n", 7);
    assert(physical_led && !led_app_has_pending());
    serial("off\n??\nrc\n");
    assert(!physical_led && led_app_has_pending() && reconnect_count == 1);
    led_app_mark_sent(led_app_revision());
    serial("O");
    assert(!led_app_has_pending());
    serial("N\n");
    assert(physical_led && led_app_has_pending());
    puts("LED application tests passed");
    return 0;
}
