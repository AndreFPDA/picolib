#include <stdio.h>
#include <string.h>

#include "btstack.h"
#include "pico/cyw43_arch.h"
#include "pico/stdlib.h"

#include "led_app.h"
#include "peer_protocol.h"

typedef enum {
    CLIENT_STARTING, CLIENT_WAIT_SCAN, CLIENT_SCANNING, CLIENT_CONNECTING,
    CLIENT_SERVICE, CLIENT_RX, CLIENT_TX, CLIENT_SUBSCRIBE,
    CLIENT_READY, CLIENT_WRITING, CLIENT_DISCONNECTING
} client_state_t;

static const uint8_t service_uuid[] = {
    0x8e, 0x12, 0xa0, 0x01, 0x61, 0xe4, 0x4b, 0x93,
    0x8f, 0x8c, 0x5e, 0x98, 0x59, 0x2d, 0x23, 0x77
};
static const uint8_t rx_uuid[] = {
    0x8e, 0x12, 0xa0, 0x02, 0x61, 0xe4, 0x4b, 0x93,
    0x8f, 0x8c, 0x5e, 0x98, 0x59, 0x2d, 0x23, 0x77
};
static const uint8_t tx_uuid[] = {
    0x8e, 0x12, 0xa0, 0x03, 0x61, 0xe4, 0x4b, 0x93,
    0x8f, 0x8c, 0x5e, 0x98, 0x59, 0x2d, 0x23, 0x77
};

static client_state_t state = CLIENT_STARTING;
static hci_con_handle_t connection = HCI_CON_HANDLE_INVALID;
static gatt_client_service_t service;
static gatt_client_characteristic_t rx_characteristic;
static gatt_client_characteristic_t tx_characteristic;
static bool found;
static bool listener_registered;
static bool initial_sync;
static bool writing_state;
static bool cancel_requested;
static uint8_t write_value;
static uint32_t write_revision;
static absolute_time_t next_scan;
static absolute_time_t connect_deadline;
static btstack_packet_callback_registration_t hci_registration;
static gatt_client_notification_t notification_listener;

static void gatt_handler(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size);

static void schedule_scan(void) {
    connection = HCI_CON_HANDLE_INVALID;
    state = CLIENT_WAIT_SCAN;
    next_scan = make_timeout_time_ms(1000);
}

static void disconnect_peer(void) {
    if (connection == HCI_CON_HANDLE_INVALID) return;
    state = CLIENT_DISCONNECTING;
    int status = gap_disconnect(connection);
    if (status != ERROR_CODE_SUCCESS) {
        printf("Bluetooth disconnect failed: %d\n", status);
    }
}

static void failed(const char *operation, int status) {
    printf("Bluetooth %s failed: 0x%02x\n", operation, status);
    disconnect_peer();
}

static void cancel_connection(void) {
    if (cancel_requested) return;
    cancel_requested = true;
    int status = gap_connect_cancel();
    if (status != ERROR_CODE_SUCCESS) {
        cancel_requested = false;
        printf("Connection cancellation failed: %d\n", status);
    }
}

static void reconnect(void) {
    printf("Manual Bluetooth reconnection requested\n");
    led_app_queue_state();
    if (state == CLIENT_SCANNING) {
        gap_stop_scan();
        schedule_scan();
    } else if (state == CLIENT_CONNECTING) {
        cancel_connection();
    } else if (connection != HCI_CON_HANDLE_INVALID) {
        if (state != CLIENT_DISCONNECTING) disconnect_peer();
    } else if (state != CLIENT_STARTING) {
        schedule_scan();
    }
}

static bool has_service(const uint8_t *packet) {
    ad_context_t iterator;
    const uint8_t *data = gap_event_advertising_report_get_data(packet);
    uint8_t length = gap_event_advertising_report_get_data_length(packet);
    for (ad_iterator_init(&iterator, length, data); ad_iterator_has_more(&iterator); ad_iterator_next(&iterator)) {
        uint8_t type = ad_iterator_get_data_type(&iterator);
        if (type != BLUETOOTH_DATA_TYPE_COMPLETE_LIST_OF_128_BIT_SERVICE_CLASS_UUIDS &&
            type != BLUETOOTH_DATA_TYPE_INCOMPLETE_LIST_OF_128_BIT_SERVICE_CLASS_UUIDS) continue;
        const uint8_t *uuid = ad_iterator_get_data(&iterator);
        size_t data_len = ad_iterator_get_data_len(&iterator);
        for (size_t offset = 0; offset + 16 <= data_len; offset += 16) {
            bool matches = true;
            for (size_t i = 0; i < 16; i++) {
                if (uuid[offset + i] != service_uuid[15 - i]) {
                    matches = false;
                    break;
                }
            }
            if (matches) return true;
        }
    }
    return false;
}

static void send_state(void) {
    if (state != CLIENT_READY || (!initial_sync && !led_app_has_pending())) return;
    writing_state = led_app_has_pending();
    write_value = writing_state ? (led_app_is_on() ? PEER_LED_ON : PEER_LED_OFF) : PEER_SYNC;
    write_revision = led_app_revision();
    state = CLIENT_WRITING;
    int status = gatt_client_write_value_of_characteristic(gatt_handler, connection,
                                                            rx_characteristic.value_handle, 1, &write_value);
    if (status != ERROR_CODE_SUCCESS) failed("write request", status);
}

static void gatt_handler(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size) {
    (void)channel;
    (void)size;
    if (packet_type != HCI_EVENT_PACKET) return;
    uint8_t event = hci_event_packet_get_type(packet);
    if (event == GATT_EVENT_NOTIFICATION) {
        if (gatt_event_notification_get_handle(packet) != connection) return;
        const uint8_t *value = gatt_event_notification_get_value(packet);
        if (gatt_event_notification_get_value_length(packet) != 1 || value[0] > PEER_LED_ON) {
            printf("Invalid Bluetooth LED state received\n");
        } else if (!led_app_has_pending()) {
            led_app_receive(value[0] == PEER_LED_ON);
        }
        return;
    }
    if (event == GATT_EVENT_SERVICE_QUERY_RESULT && state == CLIENT_SERVICE) {
        gatt_event_service_query_result_get_service(packet, &service);
        found = true;
        return;
    }
    if (event == GATT_EVENT_CHARACTERISTIC_QUERY_RESULT && (state == CLIENT_RX || state == CLIENT_TX)) {
        gatt_event_characteristic_query_result_get_characteristic(packet,
            state == CLIENT_RX ? &rx_characteristic : &tx_characteristic);
        found = true;
        return;
    }
    if (event != GATT_EVENT_QUERY_COMPLETE || state == CLIENT_DISCONNECTING ||
        gatt_event_query_complete_get_handle(packet) != connection) return;
    int status = gatt_event_query_complete_get_att_status(packet);
    if (status != ATT_ERROR_SUCCESS) {
        failed("GATT operation", status);
        return;
    }
    switch (state) {
        case CLIENT_SERVICE:
            if (!found) { failed("service discovery", ATT_ERROR_ATTRIBUTE_NOT_FOUND); return; }
            found = false;
            state = CLIENT_RX;
            status = gatt_client_discover_characteristics_for_service_by_uuid128(gatt_handler, connection, &service, rx_uuid);
            break;
        case CLIENT_RX:
            if (!found || !(rx_characteristic.properties & ATT_PROPERTY_WRITE)) {
                failed("RX discovery", ATT_ERROR_ATTRIBUTE_NOT_FOUND); return;
            }
            found = false;
            state = CLIENT_TX;
            status = gatt_client_discover_characteristics_for_service_by_uuid128(gatt_handler, connection, &service, tx_uuid);
            break;
        case CLIENT_TX:
            if (!found || !(tx_characteristic.properties & ATT_PROPERTY_NOTIFY)) {
                failed("TX discovery", ATT_ERROR_ATTRIBUTE_NOT_FOUND); return;
            }
            gatt_client_listen_for_characteristic_value_updates(&notification_listener, gatt_handler,
                                                                 connection, &tx_characteristic);
            listener_registered = true;
            state = CLIENT_SUBSCRIBE;
            status = gatt_client_write_client_characteristic_configuration(gatt_handler, connection,
                &tx_characteristic, GATT_CLIENT_CHARACTERISTICS_CONFIGURATION_NOTIFICATION);
            break;
        case CLIENT_SUBSCRIBE:
            printf("Bluetooth peer ready\n");
            initial_sync = true;
            state = CLIENT_READY;
            break;
        case CLIENT_WRITING:
            if (writing_state) {
                led_app_mark_sent(write_revision);
                printf("Sent LED state %s to server\n", write_value == PEER_LED_ON ? "ON" : "OFF");
            }
            initial_sync = false;
            state = CLIENT_READY;
            break;
        default:
            return;
    }
    if (status != ERROR_CODE_SUCCESS) failed("GATT request", status);
}

static void hci_event_handler(uint8_t packet_type, uint16_t channel, uint8_t *packet, uint16_t size) {
    (void)channel;
    (void)size;
    if (packet_type != HCI_EVENT_PACKET) return;
    switch (hci_event_packet_get_type(packet)) {
        case BTSTACK_EVENT_STATE:
            if (btstack_event_state_get_state(packet) == HCI_STATE_WORKING) schedule_scan();
            break;
        case GAP_EVENT_ADVERTISING_REPORT:
            if (state == CLIENT_SCANNING && has_service(packet)) {
                bd_addr_t address;
                gap_event_advertising_report_get_address(packet, address);
                bd_addr_type_t address_type = gap_event_advertising_report_get_address_type(packet);
                gap_stop_scan();
                state = CLIENT_CONNECTING;
                cancel_requested = false;
                connect_deadline = make_timeout_time_ms(15000);
                printf("Connecting to Bluetooth server %s\n", bd_addr_to_str(address));
                int status = gap_connect(address, address_type);
                if (status != ERROR_CODE_SUCCESS) {
                    printf("Bluetooth connection request failed: %d\n", status);
                    schedule_scan();
                }
            }
            break;
        case HCI_EVENT_META_GAP:
            if (hci_event_gap_meta_get_subevent_code(packet) != GAP_SUBEVENT_LE_CONNECTION_COMPLETE ||
                state != CLIENT_CONNECTING) break;
            if (gap_subevent_le_connection_complete_get_status(packet) != ERROR_CODE_SUCCESS) {
                printf("Bluetooth connection failed: %d\n", gap_subevent_le_connection_complete_get_status(packet));
                schedule_scan();
                break;
            }
            connection = gap_subevent_le_connection_complete_get_connection_handle(packet);
            if (cancel_requested) {
                disconnect_peer();
                break;
            }
            printf("Bluetooth connected; discovering service\n");
            found = false;
            state = CLIENT_SERVICE;
            {
                int status = gatt_client_discover_primary_services_by_uuid128(gatt_handler, connection, service_uuid);
                if (status != ERROR_CODE_SUCCESS) failed("service request", status);
            }
            break;
        case HCI_EVENT_DISCONNECTION_COMPLETE:
            if (hci_event_disconnection_complete_get_connection_handle(packet) != connection) break;
            if (listener_registered) {
                gatt_client_stop_listening_for_characteristic_value_updates(&notification_listener);
                listener_registered = false;
            }
            printf("Bluetooth server disconnected; retrying\n");
            led_app_queue_state();
            schedule_scan();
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
    led_app_init("CLIENT", reconnect);
    l2cap_init();
    sm_init();
    att_server_init(NULL, NULL, NULL);
    gatt_client_init();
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
        if (state == CLIENT_WAIT_SCAN && time_reached(next_scan)) {
            state = CLIENT_SCANNING;
            gap_set_scan_parameters(0, 0x0030, 0x0030);
            gap_start_scan();
            printf("Scanning for Bluetooth server\n");
        }
        if (state == CLIENT_CONNECTING && !cancel_requested && time_reached(connect_deadline)) {
            printf("Bluetooth connection timed out; retrying\n");
            cancel_connection();
        }
        send_state();
        sleep_ms(5);
    }
}
