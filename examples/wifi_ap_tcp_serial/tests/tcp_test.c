#include <assert.h>
#include <string.h>

#define main firmware_main
#include "../src/main.c"
#undef main

bool dhcp_server_start(struct netif *netif) { (void)netif; return true; }
void dhcp_server_stop(void) {}

static void receive(char *text) {
    struct pbuf p = {NULL, text, (u16_t)strlen(text), (u16_t)strlen(text)};
    assert(client_recv(NULL, &test_pcb, &p, ERR_OK) == ERR_OK);
}

int main(void) {
    struct tcp_pcb other;
    assert(accept_client(NULL, &test_pcb, ERR_OK) == ERR_OK);
    assert(accept_client(NULL, &other, ERR_OK) == ERR_ABRT);
    assert(test_aborts == 1);

    char first[] = "O";
    char second[] = "N\nOFF\r\n";
    struct pbuf tail = {NULL, second, sizeof(second) - 1, sizeof(second) - 1};
    struct pbuf head = {&tail, first, sizeof(first) - 1, sizeof(first) + sizeof(second) - 2};
    assert(client_recv(NULL, &test_pcb, &head, ERR_OK) == ERR_OK);
    assert(!test_led);
    assert(test_output_length == strlen("LED ON\nLED OFF\n"));
    assert(memcmp(test_output, "LED ON\nLED OFF\n", test_output_length) == 0);

    process_byte(&usb_parser, 'O');
    receive("O");
    process_byte(&usb_parser, 'N');
    process_byte(&usb_parser, '\n');
    receive("FF\n");
    assert(!test_led);
    assert(memcmp(test_output + strlen("LED ON\nLED OFF\n"), "LED ON\nLED OFF\n",
                  strlen("LED ON\nLED OFF\n")) == 0);

    test_write_error = ERR_MEM;
    for (unsigned i = 0; i < RESPONSE_QUEUE_SIZE + 1; i++) receive("ON\n");
    assert(response_count == RESPONSE_QUEUE_SIZE);
    unsigned before = test_output_length;
    test_write_error = ERR_OK;
    assert(client_sent(NULL, &test_pcb, 1) == ERR_OK);
    assert(response_count == 0);
    assert(test_output_length - before == RESPONSE_QUEUE_SIZE * strlen("LED ON\n"));

    receive("O");
    assert(client_recv(NULL, &test_pcb, NULL, ERR_OK) == ERR_OK);
    assert(accept_client(NULL, &test_pcb, ERR_OK) == ERR_OK);
    before = test_output_length;
    receive("N\n");
    assert(test_output_length == before);
    receive("OFF\n");
    assert(!test_led);
    assert(test_output_length == before + strlen("LED OFF\n"));
    return 0;
}
