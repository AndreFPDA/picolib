#include <stdio.h>

#include "btstack.h"
#include "pico/cyw43_arch.h"
#include "pico/stdlib.h"

#include "led_app.h"
#include "peer.h"
#include "peer_protocol.h"

#define RX_HANDLE ATT_CHARACTERISTIC_8E12A002_61E4_4B93_8F8C_5E98592D2377_01_VALUE_HANDLE
#define TX_HANDLE ATT_CHARACTERISTIC_8E12A003_61E4_4B93_8F8C_5E98592D2377_01_VALUE_HANDLE
#define CCC_HANDLE ATT_CHARACTERISTIC_8E12A003_61E4_4B93_8F8C_5E98592D2377_01_CLIENT_CONFIGURATION_HANDLE

static uint8_t advertising_data[] = {
    2, BLUETOOTH_DATA_TYPE_FLAGS, 0x06,
    17, BLUETOOTH_DATA_TYPE_COMPLETE_LIST_OF_128_BIT_SERVICE_CLASS_UUIDS,
    0x77, 0x23, 0x2d, 0x59, 0x98, 0x5e, 0x8c, 0x8f,
    0x93, 0x4b, 0xe4, 0x61, 0x01, 0xa0, 0x12, 0x8e
};
static uint8_t scan_response[] = {
    16, BLUETOOTH_DATA_TYPE_COMPLETE_LOCAL_NAME,
    'P', 'i', 'c', 'o', ' ', 'L', 'E', 'D', ' ', 'S', 'e', 'r', 'v', 'e', 'r'
};
_Static_assert(sizeof(advertising_data) <= 31, "BLE advertising data is too long");
_Static_assert(sizeof(scan_response) <= 31, "BLE scan response is too long");

static hci_con_handle_t subscriber = HCI_CON_HANDLE_INVALID;
static bool peer_ready;
static bool send_pending;
static btstack_packet_callback_registration_t hci_registration;
static btstack_context_callback_registration_t send_registration;

static void disconnect_peer(void) {
    if (subscriber != HCI_CON_HANDLE_INVALID) {
        int status = gap_disconnect(subscriber);
        if (status != ERROR_CODE_SUCCESS) printf("Bluetooth disconnect failed: %d\n", status);
    }
}

static void send_state(void *context) {
    (void)context;
    send_pending = false;
    if (!peer_ready || subscriber == HCI_CON_HANDLE_INVALID || !led_app_has_pending()) return;

    uint8_t value = led_app_is_on() ? PEER_LED_ON : PEER_LED_OFF;
    uint32_t revision = led_app_revision();
    int status = att_server_notify(subscriber, TX_HANDLE, &value, sizeof(value));
    if (status != ERROR_CODE_SUCCESS) {
        printf("Bluetooth notification failed: %d\n", status);
        disconnect_peer();
        return;
    }
    led_app_mark_sent(revision);
    printf("Sent LED state %s to client\n", value ? "ON" : "OFF");
}

static void request_send(void) {
    if (!peer_ready || subscriber == HCI_CON_HANDLE_INVALID ||
        !led_app_has_pending() || send_pending) return;
    send_pending = true;
    send_registration.callback = send_state;
    int status = att_server_request_to_send_notification(&send_registration, subscriber);
    if (status != ERROR_CODE_SUCCESS) {
        send_pending = false;
        printf("Bluetooth send request failed: %d\n", status);
        disconnect_peer();
    }
}

static uint16_t read_callback(hci_con_handle_t connection, uint16_t handle,
                              uint16_t offset, uint8_t *buffer, uint16_t size) {
    if (handle == CCC_HANDLE) {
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
    if (handle == CCC_HANDLE) {
        if (size != 2) return ATT_ERROR_INVALID_ATTRIBUTE_VALUE_LENGTH;
        uint16_t value = little_endian_read_16(buffer, 0);
        if (value != 0 && value != GATT_CLIENT_CHARACTERISTICS_CONFIGURATION_NOTIFICATION) {
            return ATT_ERROR_VALUE_NOT_ALLOWED;
        }
        subscriber = value ? connection : HCI_CON_HANDLE_INVALID;
        peer_ready = false;
        return 0;
    }
    if (handle == RX_HANDLE) {
        if (connection != subscriber) return ATT_ERROR_WRITE_REQUEST_REJECTED;
        if (size != 1) return ATT_ERROR_INVALID_ATTRIBUTE_VALUE_LENGTH;
        if (buffer[0] > PEER_SYNC) return ATT_ERROR_VALUE_NOT_ALLOWED;
        if (buffer[0] != PEER_SYNC) led_app_receive(buffer[0] == PEER_LED_ON);
        if (!peer_ready) printf("Bluetooth client ready\n");
        peer_ready = true;
        led_app_queue_state();
    }
    return 0;
}

static void hci_event_handler(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size) {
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
                printf("Bluetooth server advertising: Pico LED Server\n");
            }
            break;
        case HCI_EVENT_DISCONNECTION_COMPLETE:
            subscriber = HCI_CON_HANDLE_INVALID;
            peer_ready = false;
            send_pending = false;
            printf("Bluetooth client disconnected\n");
            break;
        case HCI_EVENT_META_GAP:
            if (hci_event_gap_meta_get_subevent_code(packet) == GAP_SUBEVENT_LE_CONNECTION_COMPLETE &&
                gap_subevent_le_connection_complete_get_status(packet) == ERROR_CODE_SUCCESS) {
                printf("Bluetooth client connected\n");
            }
            break;
        default:
            break;
    }
}

int main(void) {
    stdio_init_all();
    if (cyw43_arch_init()) {
        printf("Failed to initialize the CYW43 driver\n");
        return 1;
    }
    led_app_init("SERVER", NULL);
    l2cap_init();
    sm_init();
    att_server_init(profile_data, read_callback, write_callback);
    hci_registration.callback = hci_event_handler;
    hci_add_event_handler(&hci_registration);
    int status = hci_power_control(HCI_POWER_ON);
    if (status != ERROR_CODE_SUCCESS) {
        printf("Failed to start Bluetooth: %d\n", status);
        cyw43_arch_deinit();
        return 1;
    }
    while (true) {
        cyw43_arch_poll();
        led_app_poll_serial();
        request_send();
        sleep_ms(5);
    }
}
