#ifndef LED_APP_H
#define LED_APP_H

#include <stdbool.h>
#include <stdint.h>

void led_app_init(const char *role, void (*reconnect)(void));
void led_app_poll_serial(void);
void led_app_receive(bool on);
bool led_app_is_on(void);
bool led_app_has_pending(void);
uint32_t led_app_revision(void);
void led_app_queue_state(void);
void led_app_mark_sent(uint32_t revision);

#endif
