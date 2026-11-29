#ifndef TEST_SDK_H
#define TEST_SDK_H

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

typedef int err_t;
typedef uint16_t u16_t;
typedef struct { int unused; } ip4_addr_t;
struct netif { int unused; };
struct pbuf {
    struct pbuf *next;
    void *payload;
    u16_t len;
    u16_t tot_len;
};
struct tcp_pcb { int unused; };

#define ERR_OK 0
#define ERR_MEM -1
#define ERR_ABRT -2
#define ERR_VAL -3
#define IPADDR_TYPE_V4 0
#define IP_ANY_TYPE NULL
#define TCP_WRITE_FLAG_COPY 1
#define CYW43_WL_GPIO_LED_PIN 0
#define CYW43_AUTH_WPA2_AES_PSK 0
#define CYW43_ITF_AP 0
#define PICO_ERROR_TIMEOUT -1
#define IP4_ADDR(addr, a, b, c, d) ((void)(addr))

static struct { struct netif netif[1]; } cyw43_state;
static struct tcp_pcb test_pcb;
static err_t test_write_error;
static char test_output[4096];
static unsigned test_output_length;
static bool test_led;
static unsigned test_aborts;

static inline err_t tcp_write(struct tcp_pcb *pcb, const void *data, u16_t len, int flags) {
    (void)pcb;
    (void)flags;
    if (test_write_error) return test_write_error;
    memcpy(test_output + test_output_length, data, len);
    test_output_length += len;
    return ERR_OK;
}
static inline err_t tcp_output(struct tcp_pcb *pcb) { (void)pcb; return ERR_OK; }
static inline void tcp_arg(struct tcp_pcb *pcb, void *arg) { (void)pcb; (void)arg; }
static inline void tcp_recv(struct tcp_pcb *pcb, err_t (*fn)(void *, struct tcp_pcb *, struct pbuf *, err_t)) { (void)pcb; (void)fn; }
static inline void tcp_sent(struct tcp_pcb *pcb, err_t (*fn)(void *, struct tcp_pcb *, u16_t)) { (void)pcb; (void)fn; }
static inline void tcp_poll(struct tcp_pcb *pcb, err_t (*fn)(void *, struct tcp_pcb *), int interval) { (void)pcb; (void)fn; (void)interval; }
static inline void tcp_err(struct tcp_pcb *pcb, void (*fn)(void *, err_t)) { (void)pcb; (void)fn; }
static inline err_t tcp_close(struct tcp_pcb *pcb) { (void)pcb; return ERR_OK; }
static inline void tcp_abort(struct tcp_pcb *pcb) { (void)pcb; test_aborts++; }
static inline void tcp_recved(struct tcp_pcb *pcb, u16_t len) { (void)pcb; (void)len; }
static inline void pbuf_free(struct pbuf *p) { (void)p; }
static inline struct tcp_pcb *tcp_new_ip_type(int type) { (void)type; return &test_pcb; }
static inline err_t tcp_bind(struct tcp_pcb *pcb, void *ip, int port) { (void)pcb; (void)ip; (void)port; return ERR_OK; }
static inline struct tcp_pcb *tcp_listen(struct tcp_pcb *pcb) { return pcb; }
static inline void tcp_accept(struct tcp_pcb *pcb, err_t (*fn)(void *, struct tcp_pcb *, err_t)) { (void)pcb; (void)fn; }
static inline void netif_set_addr(struct netif *netif, const ip4_addr_t *ip, const ip4_addr_t *mask, const ip4_addr_t *gateway) { (void)netif; (void)ip; (void)mask; (void)gateway; }
static inline void cyw43_arch_gpio_put(int pin, bool on) { (void)pin; test_led = on; }
static inline int cyw43_arch_init(void) { return 0; }
static inline void cyw43_arch_deinit(void) {}
static inline void cyw43_arch_enable_ap_mode(const char *ssid, const char *password, int auth) { (void)ssid; (void)password; (void)auth; }
static inline void cyw43_arch_disable_ap_mode(void) {}
static inline void cyw43_arch_poll(void) {}
static inline void stdio_init_all(void) {}
static inline int getchar_timeout_us(int timeout) { (void)timeout; return PICO_ERROR_TIMEOUT; }
static inline void sleep_ms(int ms) { (void)ms; }

#endif
