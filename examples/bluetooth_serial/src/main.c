#include <stdio.h>
#include <string.h>

#include "btstack.h"
#include "pico/cyw43_arch.h"
#include "pico/stdlib.h"

#include "command.h"
#include "uart.h"

#define RX_HANDLE ATT_CHARACTERISTIC_6E400002_B5A3_F393_E0A9_E50E24DCCA9E_01_VALUE_HANDLE
#define TX_HANDLE ATT_CHARACTERISTIC_6E400003_B5A3_F393_E0A9_E50E24DCCA9E_01_VALUE_HANDLE
#define TX_CCC_HANDLE ATT_CHARACTERISTIC_6E400003_B5A3_F393_E0A9_E50E24DCCA9E_01_CLIENT_CONFIGURATION_HANDLE
#define RESPONSE_QUEUE_SIZE 32

static uint8_t advertising_data[] = {
    2, BLUETOOTH_DATA_TYPE_FLAGS, 0x06,
    14, BLUETOOTH_DATA_TYPE_COMPLETE_LOCAL_NAME,
    'P', 'i', 'c', 'o', ' ', 'B', 'L', 'E', ' ', 'U', 'A', 'R', 'T'
};
static uint8_t scan_response[] = {
    17, BLUETOOTH_DATA_TYPE_COMPLETE_LIST_OF_128_BIT_SERVICE_CLASS_UUIDS,
    0x9e, 0xca, 0xdc, 0x24, 0x0e, 0xe5, 0xa9, 0xe0,
    0x93, 0xf3, 0xa3, 0xb5, 0x01, 0x00, 0x40, 0x6e
};
_Static_assert(sizeof(advertising_data) <= 31, "BLE advertising data is too long");
_Static_assert(sizeof(scan_response) <= 31, "BLE scan response is too long");

static command_parser_t usb_parser;
static command_parser_t ble_parser;
static hci_con_handle_t subscriber = HCI_CON_HANDLE_INVALID;
static bool responses[RESPONSE_QUEUE_SIZE];
static unsigned response_head;
static unsigned response_count;
static bool send_pending;
static btstack_packet_callback_registration_t hci_registration;
static btstack_context_callback_registration_t send_registration;

static void send_response(void *context);

static void request_send(void) {
    if (subscriber != HCI_CON_HANDLE_INVALID && response_count && !send_pending) {
        send_pending = true;
        send_registration.callback = send_response;
        int status = att_server_request_to_send_notification(&send_registration, subscriber);
        if (status != ERROR_CODE_SUCCESS) {
            send_pending = false;
            printf("ERROR: Bluetooth send request failed (%d)\n", status);
        }
    }
}

static void send_response(void *context) {
    (void)context;
    send_pending = false;
    if (subscriber == HCI_CON_HANDLE_INVALID || !response_count) return;
    const char *message = responses[response_head] ? "LED ON\n" : "LED OFF\n";
    int status = att_server_notify(subscriber, TX_HANDLE, (const uint8_t *)message, strlen(message));
    if (status != ERROR_CODE_SUCCESS) {
        printf("ERROR: Bluetooth notification failed (%d)\n", status);
    }
    response_head = (response_head + 1) % RESPONSE_QUEUE_SIZE;
    response_count--;
    request_send();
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
    if (subscriber != HCI_CON_HANDLE_INVALID) {
        if (response_count == RESPONSE_QUEUE_SIZE) {
            printf("ERROR: Bluetooth response queue full\n");
        } else {
            responses[(response_head + response_count) % RESPONSE_QUEUE_SIZE] = on;
            response_count++;
            request_send();
        }
    }
}

static uint16_t read_callback(hci_con_handle_t connection, uint16_t handle,
                              uint16_t offset, uint8_t *buffer, uint16_t size) {
    if (handle == TX_CCC_HANDLE) {
        uint16_t value = connection == subscriber ? GATT_CLIENT_CHARACTERISTICS_CONFIGURATION_NOTIFICATION : 0;
        return att_read_callback_handle_little_endian_16(value, offset, buffer, size);
    }
    return 0;
}

static int write_callback(hci_con_handle_t connection, uint16_t handle,
                          uint16_t transaction_mode, uint16_t offset,
                          uint8_t *buffer, uint16_t size) {
    if (transaction_mode != ATT_TRANSACTION_MODE_NONE || offset != 0) {
        return ATT_ERROR_REQUEST_NOT_SUPPORTED;
    }
    if (handle == RX_HANDLE) {
        for (uint16_t i = 0; i < size; i++) process_byte(&ble_parser, buffer[i]);
    } else if (handle == TX_CCC_HANDLE) {
        if (size != 2) return ATT_ERROR_INVALID_ATTRIBUTE_VALUE_LENGTH;
        uint16_t value = little_endian_read_16(buffer, 0);
        if (value != 0 && value != GATT_CLIENT_CHARACTERISTICS_CONFIGURATION_NOTIFICATION) {
            return ATT_ERROR_VALUE_NOT_ALLOWED;
        }
        subscriber = value ? connection : HCI_CON_HANDLE_INVALID;
        if (!value) {
            response_head = response_count = 0;
        } else {
            request_send();
        }
    }
    return 0;
}

static void packet_handler(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size) {
    (void)channel;
    (void)size;
    if (packet_type != HCI_EVENT_PACKET) return;

    switch (hci_event_packet_get_type(packet)) {
        case BTSTACK_EVENT_STATE:
            if (btstack_event_state_get_state(packet) == HCI_STATE_WORKING) {
                bd_addr_t address = {0};
                gap_advertisements_set_params(0x0030, 0x0030, 0, 0, address, 0x07, 0);
                gap_advertisements_set_data(sizeof(advertising_data), advertising_data);
                gap_scan_response_set_data(sizeof(scan_response), scan_response);
                gap_advertisements_enable(1);
                printf("Bluetooth ready: Pico BLE UART\n");
            }
            break;
        case HCI_EVENT_DISCONNECTION_COMPLETE:
            subscriber = HCI_CON_HANDLE_INVALID;
            response_head = response_count = 0;
            send_pending = false;
            memset(&ble_parser, 0, sizeof(ble_parser));
            printf("Bluetooth disconnected\n");
            break;
        default:
            break;
    }
}

int main(void) {
    stdio_init_all();
    if (cyw43_arch_init()) {
        printf("ERROR: CYW43 initialization failed\n");
        return 1;
    }
    cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, false);

    l2cap_init();
    sm_init();
    att_server_init(profile_data, read_callback, write_callback);
    hci_registration.callback = packet_handler;
    hci_add_event_handler(&hci_registration);

    int status = hci_power_control(HCI_POWER_ON);
    if (status != ERROR_CODE_SUCCESS) {
        printf("ERROR: Bluetooth initialization failed (%d)\n", status);
        cyw43_arch_deinit();
        return 1;
    }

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
