#include <stdio.h>
#include <string.h>

#include "lwip/pbuf.h"
#include "lwip/tcp.h"
#include "pico/cyw43_arch.h"
#include "pico/stdlib.h"

#include "command.h"
#include "dhcp_server.h"
#include "wifi_ap_config.h"

#define TCP_PORT 4242
#define RESPONSE_QUEUE_SIZE 32

static command_parser_t usb_parser;
static command_parser_t wifi_parser;
static struct tcp_pcb *client;
static bool responses[RESPONSE_QUEUE_SIZE];
static unsigned response_head;
static unsigned response_count;

static void reset_client(void) {
    client = NULL;
    response_head = response_count = 0;
    memset(&wifi_parser, 0, sizeof(wifi_parser));
}

static void send_responses(void) {
    if (!client) return;
    while (response_count) {
        const char *message = responses[response_head] ? "LED ON\n" : "LED OFF\n";
        err_t err = tcp_write(client, message, (u16_t)strlen(message), TCP_WRITE_FLAG_COPY);
        if (err == ERR_MEM) break;
        if (err != ERR_OK) {
            printf("ERROR: TCP write failed (%d)\n", err);
            break;
        }
        response_head = (response_head + 1) % RESPONSE_QUEUE_SIZE;
        response_count--;
    }
    err_t err = tcp_output(client);
    if (err != ERR_OK) printf("ERROR: TCP output failed (%d)\n", err);
}

static void process_byte(command_parser_t *parser, uint8_t byte) {
    command_result_t command = command_feed(parser, byte);
    if (command == COMMAND_NONE) return;
    if (command == COMMAND_INVALID) {
        printf("ERROR: invalid command (use ON or OFF)\n");
        return;
    }

    bool on = command == COMMAND_ON;
    cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, on);
    printf("LED %s\n", on ? "ON" : "OFF");
    if (client) {
        if (response_count == RESPONSE_QUEUE_SIZE) {
            printf("ERROR: TCP response queue full\n");
        } else {
            responses[(response_head + response_count) % RESPONSE_QUEUE_SIZE] = on;
            response_count++;
            send_responses();
        }
    }
}

static err_t close_client(struct tcp_pcb *pcb) {
    tcp_arg(pcb, NULL);
    tcp_recv(pcb, NULL);
    tcp_sent(pcb, NULL);
    tcp_poll(pcb, NULL, 0);
    tcp_err(pcb, NULL);
    reset_client();
    err_t err = tcp_close(pcb);
    if (err != ERR_OK) {
        printf("ERROR: TCP close failed (%d)\n", err);
        tcp_abort(pcb);
        return ERR_ABRT;
    }
    printf("TCP client disconnected\n");
    return ERR_OK;
}

static void client_error(void *arg, err_t err) {
    (void)arg;
    reset_client();
    printf("ERROR: TCP connection failed (%d)\n", err);
}

static err_t client_recv(void *arg, struct tcp_pcb *pcb, struct pbuf *p, err_t err) {
    (void)arg;
    if (err != ERR_OK || !p) {
        if (p) pbuf_free(p);
        if (err != ERR_OK) printf("ERROR: TCP receive failed (%d)\n", err);
        return close_client(pcb);
    }

    for (struct pbuf *part = p; part; part = part->next) {
        const uint8_t *bytes = part->payload;
        for (u16_t i = 0; i < part->len; i++) process_byte(&wifi_parser, bytes[i]);
    }
    tcp_recved(pcb, p->tot_len);
    pbuf_free(p);
    return ERR_OK;
}

static err_t client_sent(void *arg, struct tcp_pcb *pcb, u16_t length) {
    (void)arg;
    (void)pcb;
    (void)length;
    send_responses();
    return ERR_OK;
}

static err_t client_poll(void *arg, struct tcp_pcb *pcb) {
    (void)arg;
    (void)pcb;
    send_responses();
    return ERR_OK;
}

static err_t accept_client(void *arg, struct tcp_pcb *pcb, err_t err) {
    (void)arg;
    if (err != ERR_OK || !pcb) {
        printf("ERROR: TCP accept failed (%d)\n", err);
        return err != ERR_OK ? err : ERR_VAL;
    }
    if (client) {
        printf("ERROR: TCP client already connected\n");
        tcp_abort(pcb);
        return ERR_ABRT;
    }
    client = pcb;
    tcp_recv(pcb, client_recv);
    tcp_sent(pcb, client_sent);
    tcp_poll(pcb, client_poll, 2);
    tcp_err(pcb, client_error);
    printf("TCP client connected\n");
    return ERR_OK;
}

static bool start_server(void) {
    struct tcp_pcb *pcb = tcp_new_ip_type(IPADDR_TYPE_V4);
    if (!pcb) {
        printf("ERROR: failed to create TCP server\n");
        return false;
    }
    err_t err = tcp_bind(pcb, IP_ANY_TYPE, TCP_PORT);
    if (err != ERR_OK) {
        printf("ERROR: TCP bind failed (%d)\n", err);
        tcp_abort(pcb);
        return false;
    }
    struct tcp_pcb *listener = tcp_listen(pcb);
    if (!listener) {
        printf("ERROR: failed to start TCP server\n");
        tcp_abort(pcb);
        return false;
    }
    tcp_accept(listener, accept_client);
    return true;
}

int main(void) {
    stdio_init_all();
    sleep_ms(2000);
    printf("Starting Wi-Fi UART firmware\n");
    if (cyw43_arch_init()) {
        printf("ERROR: CYW43 initialization failed\n");
        return 1;
    }
    if (strlen(AP_SSID) == 0 || strlen(AP_SSID) > 32 ||
        strlen(AP_PASSWORD) < 8 || strlen(AP_PASSWORD) > 63) {
        printf("ERROR: invalid AP name or WPA2 password\n");
        cyw43_arch_deinit();
        return 1;
    }

    cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, false);
    printf("Starting Wi-Fi access point: %s\n", AP_SSID);
    cyw43_arch_enable_ap_mode(AP_SSID, AP_PASSWORD, CYW43_AUTH_WPA2_AES_PSK);
    struct netif *ap = &cyw43_state.netif[CYW43_ITF_AP];
    ip4_addr_t address, netmask, gateway;
    IP4_ADDR(&address, 192, 168, 4, 1);
    IP4_ADDR(&netmask, 255, 255, 255, 0);
    IP4_ADDR(&gateway, 192, 168, 4, 1);
    netif_set_addr(ap, &address, &netmask, &gateway);
    if (!dhcp_server_start(ap)) {
        cyw43_arch_disable_ap_mode();
        cyw43_arch_deinit();
        return 1;
    }
    if (!start_server()) {
        dhcp_server_stop();
        cyw43_arch_disable_ap_mode();
        cyw43_arch_deinit();
        return 1;
    }
    printf("DHCP server started\nTCP server: 192.168.4.1:%d\n", TCP_PORT);

    while (true) {
        cyw43_arch_poll();
        for (unsigned i = 0; i < 64; i++) {
            int byte = getchar_timeout_us(0);
            if (byte == PICO_ERROR_TIMEOUT) break;
            process_byte(&usb_parser, (uint8_t)byte);
        }
        sleep_ms(1);
    }
}
