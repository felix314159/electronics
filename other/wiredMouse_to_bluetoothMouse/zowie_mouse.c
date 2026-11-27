// Pico 2 W: ZOWIE FK1+ on a PIO USB port -> Bluetooth LE HID mouse.
// Only PIO USB's frame timer runs in an interrupt. TinyUSB callbacks, BTstack
// callbacks and the motion queue all run on core 0 in the polling loop.
#include <stdint.h>
#include <stdbool.h>
#include <string.h>

#include "pico/stdlib.h"
#include "pico/cyw43_arch.h"
#include "hardware/clocks.h"
#include "hardware/dma.h"
#include "pio_usb.h"
#include "tusb.h"
#include "bluetooth_data_types.h"
#include "bluetooth_gatt.h"
#include "btstack_event.h"
#include "ble/att_server.h"
#include "ble/sm.h"
#include "l2cap.h"
#include "ble/att_db_util.h"

#define MOUSE_NAME "ZOWIE FK1+ BLE"
enum { ZOWIE_VID = 0x04a5, ZOWIE_PID = 0x8002, REPORT_BYTES = 6,
       INTERVAL_UNITS = 6, USB_PORT = 1, QUEUE_SIZE = 64 };

// USB interface 0 of 04a5:8002. One input report, no Report ID prefix.
// The BLE Report Reference therefore contains ID 0 and type Input (1).
static uint8_t report_map[] = {
    0x05,0x01, 0x09,0x02, 0xa1,0x01, 0x09,0x01, 0xa1,0x00, // Mouse / Pointer
    0x05,0x09, 0x19,0x01, 0x29,0x05, 0x15,0x00, 0x25,0x01,
    0x75,0x01, 0x95,0x05, 0x81,0x02, 0x75,0x01, 0x95,0x03, 0x81,0x01,
    0x05,0x01, 0x09,0x30, 0x09,0x31, 0x16,0x01,0x80, 0x26,0xff,0x7f,
    0x75,0x10, 0x95,0x02, 0x81,0x06, 0xc0,                  // relative X/Y
    0xa1,0x00, 0x05,0x01, 0x09,0x38, 0x15,0x81, 0x25,0x7f,
    0x75,0x08, 0x95,0x01, 0x81,0x06, 0xc0, 0xc0             // relative wheel
};

typedef struct {
    uint8_t buttons;
    int64_t x, y, wheel;
} motion_t;

static motion_t queue[QUEUE_SIZE];
static unsigned first, count;
static uint8_t buttons;        // physical state, tracked even while disconnected
static uint8_t mouse_addr, mouse_instance;
static bool receive_pending;
static hci_con_handle_t connection = HCI_CON_HANDLE_INVALID;
static uint16_t report_handle, control_handle;
static bool subscribed, suspended, ready;
static btstack_packet_callback_registration_t sm_events;

static void append_motion(uint8_t state, int x, int y, int wheel) {
    unsigned index = (first + count + QUEUE_SIZE - 1) % QUEUE_SIZE;
    if (!count || queue[index].buttons != state) {
        // A prolonged radio stall can exhaust the button-transition queue.
        // Retain earlier edges and replace the newest slot with current state,
        // so an overflow cannot permanently strand a button in the down state.
        if (count < QUEUE_SIZE) {
            index = (first + count++) % QUEUE_SIZE;
        }
        queue[index] = (motion_t){ .buttons = state };
    }
    queue[index].x += x;
    queue[index].y += y;
    queue[index].wheel += wheel;
}

static int limited_delta(int64_t value, int limit) {
    if (value < -limit) return -limit;
    if (value > limit) return limit;
    return (int)value;
}

static void deliver_motion(void) {
    bool enabled = subscribed && !suspended && connection != HCI_CON_HANDLE_INVALID
                   && gap_encryption_key_size(connection) != 0;
    if (enabled != ready) {
        ready = enabled;
        count = 0;
        if (ready) append_motion(buttons, 0, 0, 0);
    }
    if (!ready || !count || !att_server_can_send_packet_now(connection)) return;

    motion_t *m = &queue[first];
    int x = limited_delta(m->x, 32767), y = limited_delta(m->y, 32767);
    int wheel = limited_delta(m->wheel, 127);
    uint8_t data[REPORT_BYTES] = { m->buttons };
    little_endian_store_16(data, 1, (uint16_t)x);
    little_endian_store_16(data, 3, (uint16_t)y);
    data[5] = (uint8_t)wheel;
    if (att_server_notify(connection, report_handle, data, sizeof(data)) != ERROR_CODE_SUCCESS) return;

    m->x -= x;
    m->y -= y;
    m->wheel -= wheel;
    if (!m->x && !m->y && !m->wheel) {
        first = (first + 1) % QUEUE_SIZE;
        count--;
    }
}

void tuh_hid_mount_cb(uint8_t addr, uint8_t instance, const uint8_t *desc, uint16_t len) {
    uint16_t vid, pid;
    if (!tuh_vid_pid_get(addr, &vid, &pid) || vid != ZOWIE_VID || pid != ZOWIE_PID) return;
    // The same composite device exposes keyboard and vendor interfaces.
    if (len != sizeof(report_map) || !desc || memcmp(desc, report_map, len) != 0) return;
    mouse_addr = addr;
    mouse_instance = instance;
    receive_pending = tuh_hid_receive_report(addr, instance);
}

void tuh_hid_umount_cb(uint8_t addr, uint8_t instance) {
    if (addr != mouse_addr || instance != mouse_instance) return;
    mouse_addr = 0;
    receive_pending = false;
    buttons = 0;
    count = 0;
    if (ready) append_motion(0, 0, 0, 0);
}

void tuh_hid_report_received_cb(uint8_t addr, uint8_t instance,
                                const uint8_t *data, uint16_t len) {
    if (addr != mouse_addr || instance != mouse_instance) return;
    if (len >= REPORT_BYTES) {
        uint8_t state = data[0] & 0x1f;
        int x = (int16_t)little_endian_read_16(data, 1);
        int y = (int16_t)little_endian_read_16(data, 3);
        int wheel = (int8_t)data[5];
        if (ready && (state != buttons || x || y || wheel)) append_motion(state, x, y, wheel);
        buttons = state;
    }
    receive_pending = tuh_hid_receive_report(addr, instance);
}

static uint16_t read_value(hci_con_handle_t handle, uint16_t attr, uint16_t offset,
                           uint8_t *buffer, uint16_t size) {
    (void)handle;
    if (attr == report_handle) {
        uint8_t snapshot[REPORT_BYTES] = { buttons };
        return att_read_callback_handle_blob(snapshot, sizeof(snapshot), offset, buffer, size);
    }
    if (attr == report_handle + 1)
        return att_read_callback_handle_little_endian_16(subscribed, offset, buffer, size);
    return 0;
}

static int write_value(hci_con_handle_t handle, uint16_t attr, uint16_t mode,
                       uint16_t offset, uint8_t *buffer, uint16_t size) {
    (void)handle;
    if (mode != ATT_TRANSACTION_MODE_NONE) return ATT_ERROR_REQUEST_NOT_SUPPORTED;
    if (offset) return ATT_ERROR_INVALID_OFFSET;
    if (attr == report_handle + 1) {
        if (size != 2) return ATT_ERROR_INVALID_ATTRIBUTE_VALUE_LENGTH;
        unsigned value = little_endian_read_16(buffer, 0);
        if (value > 1) return ATT_ERROR_VALUE_NOT_ALLOWED;
        subscribed = value == 1;
    } else if (attr == control_handle) {
        if (size != 1) return ATT_ERROR_INVALID_ATTRIBUTE_VALUE_LENGTH;
        if (buffer[0] > 1) return ATT_ERROR_VALUE_NOT_ALLOWED;
        suspended = buffer[0] == 0;
    }
    return 0;
}

static void add_read_value(uint16_t uuid, uint8_t *value, uint16_t length) {
    att_db_util_add_characteristic_uuid16(uuid, ATT_PROPERTY_READ, ATT_SECURITY_NONE,
                                         ATT_SECURITY_NONE, value, length);
}

static void make_profile(void) {
    uint8_t name[] = MOUSE_NAME, appearance[] = { 0xc2, 0x03 };
    uint8_t preferred[] = { INTERVAL_UNITS,0, INTERVAL_UNITS,0, 0,0, 0x90,0x01 };
    uint8_t hid_info[] = { 0x11,0x01, 0, 2 }; // HID 1.11, normally connectable
    uint8_t reference[] = { 0, 1 };
    uint8_t pnp_id[] = { 2, 0xa5,0x04, 0x02,0x80, 0x15,0x01 }; // proxied USB device
    uint8_t level = 100; // constant for this externally powered bridge

    att_db_util_init();
    att_db_util_add_service_uuid16(ORG_BLUETOOTH_SERVICE_GENERIC_ACCESS);
    add_read_value(GAP_DEVICE_NAME_UUID, name, sizeof(name) - 1);
    add_read_value(GAP_APPEARANCE_UUID, appearance, sizeof(appearance));
    add_read_value(GAP_PERIPHERAL_PREFERRED_CONNECTION_PARAMETERS_UUID, preferred, sizeof(preferred));
    att_db_util_add_service_uuid16(ORG_BLUETOOTH_SERVICE_GENERIC_ATTRIBUTE);
    att_db_util_add_service_uuid16(ORG_BLUETOOTH_SERVICE_DEVICE_INFORMATION);
    add_read_value(ORG_BLUETOOTH_CHARACTERISTIC_PNP_ID, pnp_id, sizeof(pnp_id));
    att_db_util_add_service_uuid16(ORG_BLUETOOTH_SERVICE_BATTERY_SERVICE);
    add_read_value(ORG_BLUETOOTH_CHARACTERISTIC_BATTERY_LEVEL, &level, 1);
    att_db_util_add_service_uuid16(ORG_BLUETOOTH_SERVICE_HUMAN_INTERFACE_DEVICE);
    add_read_value(ORG_BLUETOOTH_CHARACTERISTIC_HID_INFORMATION, hid_info, sizeof(hid_info));
    add_read_value(ORG_BLUETOOTH_CHARACTERISTIC_REPORT_MAP, report_map, sizeof(report_map));
    control_handle = att_db_util_add_characteristic_uuid16(ORG_BLUETOOTH_CHARACTERISTIC_HID_CONTROL_POINT,
        ATT_PROPERTY_WRITE_WITHOUT_RESPONSE | ATT_PROPERTY_DYNAMIC,
        ATT_SECURITY_NONE, ATT_SECURITY_ENCRYPTED, NULL, 0);
    report_handle = att_db_util_add_characteristic_uuid16(ORG_BLUETOOTH_CHARACTERISTIC_REPORT,
        ATT_PROPERTY_READ | ATT_PROPERTY_NOTIFY | ATT_PROPERTY_DYNAMIC,
        ATT_SECURITY_ENCRYPTED, ATT_SECURITY_ENCRYPTED, NULL, 0);
    att_db_util_add_descriptor_uuid16(ORG_BLUETOOTH_DESCRIPTOR_REPORT_REFERENCE,
        ATT_PROPERTY_READ, ATT_SECURITY_NONE, ATT_SECURITY_NONE, reference, sizeof(reference));
    att_server_init(att_db_util_get_address(), read_value, write_value);
}

static void link_event(uint8_t type, uint16_t channel, uint8_t *packet, uint16_t size) {
    (void)channel;
    (void)size;
    if (type != HCI_EVENT_PACKET) return;
    switch (hci_event_packet_get_type(packet)) {
    case ATT_EVENT_CONNECTED:
        connection = att_event_connected_get_handle(packet);
        break;
    case ATT_EVENT_DISCONNECTED:
        connection = HCI_CON_HANDLE_INVALID;
        ready = subscribed = suspended = false;
        count = 0;
        gap_advertisements_enable(1);
        break;
    case SM_EVENT_JUST_WORKS_REQUEST:
        sm_just_works_confirm(sm_event_just_works_request_get_handle(packet));
        break;
    case SM_EVENT_PAIRING_COMPLETE:
        if (sm_event_pairing_complete_get_status(packet) == ERROR_CODE_SUCCESS)
            gap_request_connection_parameter_update(connection, INTERVAL_UNITS, INTERVAL_UNITS, 0, 400);
        break;
    case SM_EVENT_REENCRYPTION_COMPLETE:
        if (sm_event_reencryption_complete_get_status(packet) == ERROR_CODE_SUCCESS) {
            gap_request_connection_parameter_update(connection, INTERVAL_UNITS, INTERVAL_UNITS, 0, 400);
        } else if (sm_event_reencryption_complete_get_status(packet) == ERROR_CODE_PIN_OR_KEY_MISSING) {
            bd_addr_t peer;
            sm_event_reencryption_complete_get_address(packet, peer);
            gap_delete_bonding(sm_event_reencryption_complete_get_addr_type(packet), peer);
            sm_request_pairing(connection);
        }
        break;
    default:
        break;
    }
}

static void start_bluetooth(void) {
    // First 13 bytes contain the advertising fields up to the name payload.
    static uint8_t adv[13 + sizeof(MOUSE_NAME) - 1] = {
        2, BLUETOOTH_DATA_TYPE_FLAGS, 6,
        3, BLUETOOTH_DATA_TYPE_COMPLETE_LIST_OF_16_BIT_SERVICE_CLASS_UUIDS, 0x12,0x18,
        3, BLUETOOTH_DATA_TYPE_APPEARANCE, 0xc2,0x03,
        sizeof(MOUSE_NAME), BLUETOOTH_DATA_TYPE_COMPLETE_LOCAL_NAME
    };
    memcpy(adv + 13, MOUSE_NAME, sizeof(MOUSE_NAME) - 1);
    bd_addr_t any = {0};
    l2cap_init();
    sm_init();
    sm_set_io_capabilities(IO_CAPABILITY_NO_INPUT_NO_OUTPUT);
    sm_set_authentication_requirements(SM_AUTHREQ_BONDING | SM_AUTHREQ_SECURE_CONNECTION);
    sm_set_request_security(true);
    sm_events.callback = link_event;
    sm_add_event_handler(&sm_events);
    make_profile();
    att_server_register_packet_handler(link_event);
    gap_advertisements_set_params(48, 48, 0, 0, any, 7, 0);
    gap_advertisements_set_data(sizeof(adv), adv);
    gap_advertisements_enable(1);
    if (hci_power_control(HCI_POWER_ON)) panic("Bluetooth power");
}

int main(void) {
    if (!set_sys_clock_khz(144000, true)) panic("USB clock");
    if (cyw43_arch_init()) panic("CYW43 init");
    pio_usb_configuration_t usb = PIO_USB_DEFAULT_CONFIG;
    usb.pin_dp = 0; // GP1 is D-. Reserve PIO1 for the USB driver.
    usb.pio_tx_num = usb.pio_rx_num = 1;
    int dma = dma_claim_unused_channel(true);
    dma_channel_unclaim(dma); // the PIO driver claims this channel in tuh_init
    usb.tx_ch = (uint8_t)dma;
    if (!tuh_configure(USB_PORT, TUH_CFGID_RPI_PIO_USB_CONFIGURATION, &usb)) panic("PIO USB config");
    tuh_hid_set_default_protocol(HID_PROTOCOL_REPORT);
    if (!tuh_init(USB_PORT)) panic("USB host init");
    start_bluetooth();

    bool led = false;
    for (;;) {
        tuh_task_ext(0, false);
        if (mouse_addr && !receive_pending && tuh_hid_receive_ready(mouse_addr, mouse_instance))
            receive_pending = tuh_hid_receive_report(mouse_addr, mouse_instance);
        cyw43_arch_poll();
        deliver_motion();
        bool show = ready || ((time_us_64() / 500000) & 1u);
        if (show != led) {
            led = show;
            cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, led);
        }
    }
}
