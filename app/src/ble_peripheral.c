/**
 * @file ble_peripheral.c
 */

#include "ble_peripheral.h"

/**
 * Local variables
 */

// Flag indicating whether or not there is new data for LVGL to re-draw onto the LCD
bool new_data = false;

// restart_advertising flag to attempt BLE re-advertising
extern atomic_t restart_advertising;
extern atomic_t connected;

// + 1 for the null terminators
char ble_system_details[BLE_CUSTOM_CHARACTERISTIC_MAX_DATA_LENGTH + 1];
char ble_cpu_details[BLE_CUSTOM_CHARACTERISTIC_MAX_DATA_LENGTH + 1];
char ble_gpu_details[BLE_CUSTOM_CHARACTERISTIC_MAX_DATA_LENGTH + 1];

static const struct bt_uuid_128 ble_hardware_monitor_service_uuid = BT_UUID_INIT_128(BLE_HARDWARE_MONITOR_SERVICE_UUID);

static const struct bt_uuid_128 ble_cpu_gpu_scalar_metrics_characteristic_uuid =
    BT_UUID_INIT_128(BLE_CPU_GPU_SCALAR_METRICS_CHARACTERISTIC);

static const struct bt_uuid_128 ble_network_scalar_metrics_characteristic_uuid =
    BT_UUID_INIT_128(BLE_NETWORK_SCALAR_METRICS_CHARACTERISTIC);

static const struct bt_uuid_128 ble_cpu_gpu_ram_usage_metrics_characteristic_uuid =
    BT_UUID_INIT_128(BLE_CPU_GPU_RAM_USAGE_METRICS_CHARACTERISTIC);

static const struct bt_uuid_128 ble_system_details_characteristic_uuid =
    BT_UUID_INIT_128(BLE_SYSTEM_DETAILS_CHARACTERISTIC);

static const struct bt_uuid_128 ble_cpu_details_characteristic_uuid =
    BT_UUID_INIT_128(BLE_CPU_DETAILS_CHARACTERISTIC);

static const struct bt_uuid_128 ble_gpu_details_characteristic_uuid =
    BT_UUID_INIT_128(BLE_GPU_DETAILS_CHARACTERISTIC);

static const struct bt_uuid_128 ble_media_command_characteristic_uuid =
    BT_UUID_INIT_128(BLE_MEDIA_COMMAND_CHARACTERISTIC);

// Data actively advertised for GATT clients to see
const struct bt_data ble_advertising_data[] = {
    BT_DATA_BYTES(BT_DATA_FLAGS, (BT_LE_AD_GENERAL | BT_LE_AD_NO_BREDR)),
    BT_DATA_BYTES(BT_DATA_UUID128_ALL, BLE_HARDWARE_MONITOR_SERVICE_UUID),
};

// Data returned to a GATT client when our peripheral is scanned
const struct bt_data ble_scan_response_data[] = {
    BT_DATA(BT_DATA_NAME_COMPLETE, CONFIG_BT_DEVICE_NAME, sizeof(CONFIG_BT_DEVICE_NAME) - 1),
};

const size_t advertising_data_array_size = ARRAY_SIZE(ble_advertising_data);
const size_t scan_response_data_array_size = ARRAY_SIZE(ble_scan_response_data);

// Define structs that store the data written to our characteristics (we dont want them static as we need access to them in state machine)
cpu_gpu_scalar_metrics_t ble_cpu_gpu_scalar_metrics_characteristic_data;
network_scalar_metrics_t ble_network_scalar_metrics_characteristic_data;
cpu_gpu_ram_usage_metrics_t ble_cpu_gpu_ram_usage_metrics_characteristic_data;

/**
 * Prototypes
 */

// We only need a callback for when we're written to, as we don't ever return anything back to a connected GATT client
static ssize_t ble_cpu_gpu_scalar_metrics_write_cb(struct bt_conn* conn, const struct bt_gatt_attr* attr,
                                        const void* buf, uint16_t len, uint16_t offset,
                                        uint8_t flags);
                                        
static ssize_t ble_network_scalar_metrics_write_cb(struct bt_conn* conn, const struct bt_gatt_attr* attr,
                                        const void* buf, uint16_t len, uint16_t offset,
                                        uint8_t flags);

static ssize_t ble_cpu_gpu_ram_usage_metrics_write_cb(struct bt_conn* conn, const struct bt_gatt_attr* attr,
                                        const void* buf, uint16_t len, uint16_t offset,
                                        uint8_t flags);

static ssize_t ble_system_details_write_cb(struct bt_conn* conn, const struct bt_gatt_attr* attr,
                                        const void* buf, uint16_t len, uint16_t offset,
                                        uint8_t flags);

static ssize_t ble_cpu_details_write_cb(struct bt_conn* conn, const struct bt_gatt_attr* attr,
                                        const void* buf, uint16_t len, uint16_t offset,
                                        uint8_t flags);
                                    
static ssize_t ble_gpu_details_write_cb(struct bt_conn* conn, const struct bt_gatt_attr* attr,
                                        const void* buf, uint16_t len, uint16_t offset,
                                        uint8_t flags);

// Connection lifecycle callbacks (logging only for now)
static void ble_connected_cb(struct bt_conn* conn, uint8_t err);
static void ble_disconnected_cb(struct bt_conn* conn, uint8_t reason);
static void ble_recycled_cb(void);

/**
 * Connection callback registration
 */

// Registers our connection callbacks with the Bluetooth stack at compile time (no runtime call needed)
BT_CONN_CB_DEFINE(ble_conn_callbacks) = {
    .connected = ble_connected_cb,
    .disconnected = ble_disconnected_cb,
    .recycled = ble_recycled_cb,
};

/**
 * BLE service setup
 */

BT_GATT_SERVICE_DEFINE(
    ble_hardware_monitor_service, // Name of the struct that will store the config for this service
    BT_GATT_PRIMARY_SERVICE(&ble_hardware_monitor_service_uuid), // Setting the service UUID

    // Now to define the characteristics:

    // FOR CPU AND GPU SCALAR METRICS
    BT_GATT_CHARACTERISTIC(
        &ble_cpu_gpu_scalar_metrics_characteristic_uuid.uuid, // Setting the characteristic UUID
        BT_GATT_CHRC_WRITE_WITHOUT_RESP, // A connected GATT client can write to this characteristic, and we don't need to reply with an ack
        BT_GATT_PERM_WRITE, // Permissions that connecting devices have
        NULL, // We don't need a callback for reading as a client doesn't read our characteristics
        ble_cpu_gpu_scalar_metrics_write_cb, // Callback for when this characteristic is written to
        &ble_cpu_gpu_scalar_metrics_characteristic_data // Address where we want data stored for this characteristic
        ),

    // FOR NETWORK SCALAR METRICS
    BT_GATT_CHARACTERISTIC(
        &ble_network_scalar_metrics_characteristic_uuid.uuid, // Setting the characteristic UUID
        BT_GATT_CHRC_WRITE_WITHOUT_RESP, // A connected GATT client can write to this characteristic, and we don't need to reply with an ack
        BT_GATT_PERM_WRITE, // Permissions that connecting devices have
        NULL, // We don't need a callback for reading as a client doesn't read our characteristics
        ble_network_scalar_metrics_write_cb, // Callback for when this characteristic is written to
        &ble_network_scalar_metrics_characteristic_data // Address where we want data stored for this characteristic
        ),

    // FOR CPU, GPU AND RAM USAGE METRICS
    BT_GATT_CHARACTERISTIC(
        &ble_cpu_gpu_ram_usage_metrics_characteristic_uuid.uuid, // Setting the characteristic UUID
        BT_GATT_CHRC_WRITE_WITHOUT_RESP, // A connected GATT client can write to this characteristic, and we don't need to reply with an ack
        BT_GATT_PERM_WRITE, // Permissions that connecting devices have
        NULL, // We don't need a callback for reading as a client doesn't read our characteristics
        ble_cpu_gpu_ram_usage_metrics_write_cb, // Callback for when this characteristic is written to
        &ble_cpu_gpu_ram_usage_metrics_characteristic_data // Address where we want data stored for this characteristic
        ),

    // FOR SYSTEM DETAILS
    BT_GATT_CHARACTERISTIC(
        &ble_system_details_characteristic_uuid.uuid, // Setting the characteristic UUID
        BT_GATT_CHRC_WRITE_WITHOUT_RESP, // A connected GATT client can write to this characteristic, and we don't need to reply with an ack
        BT_GATT_PERM_WRITE, // Permissions that connecting devices have
        NULL, // We don't need a callback for reading as a client doesn't read our characteristics
        ble_system_details_write_cb, // Callback for when this characteristic is written to
        &ble_system_details // Address where we want data stored for this characteristic
        ),

    // FOR CPU DETAILS
    BT_GATT_CHARACTERISTIC(
        &ble_cpu_details_characteristic_uuid.uuid, // Setting the characteristic UUID
        BT_GATT_CHRC_WRITE_WITHOUT_RESP, // A connected GATT client can write to this characteristic, and we don't need to reply with an ack
        BT_GATT_PERM_WRITE, // Permissions that connecting devices have
        NULL, // We don't need a callback for reading as a client doesn't read our characteristics
        ble_cpu_details_write_cb, // Callback for when this characteristic is written to
        &ble_cpu_details // Address where we want data stored for this characteristic
        ),

    // FOR GPU DETAILS
    BT_GATT_CHARACTERISTIC(
        &ble_gpu_details_characteristic_uuid.uuid, // Setting the characteristic UUID
        BT_GATT_CHRC_WRITE_WITHOUT_RESP, // A connected GATT client can write to this characteristic, and we don't need to reply with an ack
        BT_GATT_PERM_WRITE, // Permissions that connecting devices have
        NULL, // We don't need a callback for reading as a client doesn't read our characteristics
        ble_gpu_details_write_cb, // Callback for when this characteristic is written to
        &ble_gpu_details // Address where we want data stored for this characteristic
        ),

    // FOR MEDIA COMMANDS (board -> PC)
    BT_GATT_CHARACTERISTIC(
        &ble_media_command_characteristic_uuid.uuid,
        BT_GATT_CHRC_NOTIFY, 
        BT_GATT_PERM_NONE,   
        NULL, NULL, NULL   
        ),

    // add the media commands PC "subscribe" switch; this applies to the characteristic directly above
    BT_GATT_CCC(NULL, BT_GATT_PERM_READ | BT_GATT_PERM_WRITE), 
    // End of service definition
);

/**
 * Write callback definitions
 */

static ssize_t ble_cpu_gpu_scalar_metrics_write_cb(struct bt_conn* conn, const struct bt_gatt_attr* attr,
                                        const void* buf, uint16_t len, uint16_t offset,
                                        uint8_t flags) {
    /**
     * conn: pointer representing the BLE connection to the GATT client
     * attr: points to the characteristic being written to defined in BT_GATT_SERVICE_DEFINE, attr->user_data POINTS to the struct holding the actual data
     * buf: raw bytestream coming from GATT client
     * len: length of the bytestream coming from the GATT client
     * offset: only matters if incoming bytestream is greater than maximum per write (20 bytes), which we won't allow so we can ignore this
     * flags: indicates type of BLE write (in this case, Write Without Response), not important
     */

    // If data received is over the maximum we expect
    if (len != sizeof(cpu_gpu_scalar_metrics_t) || offset != 0) {
        printk("[BLE] ble_cpu_gpu_scalar_metrics_write_cb: Received oversized data.\n");
        return BT_GATT_ERR(BT_ATT_ERR_OUT_OF_RANGE);
    }

    // Since each incoming metric is packed in its own uint32_t with no need to consider padding, we can simply write all incoming bytes
    // directly into attr->user_data with one line of code which will store each metric into each struct attribute in Little-Endian order (LSB first)
    memcpy(attr->user_data, buf, len);
    printk("Received CPU and GPU scalar metrics from GATT client.\n");

    // Indicate to LVGL that new data is available to process
    new_data = true;

    return len;
};
                                        
static ssize_t ble_network_scalar_metrics_write_cb(struct bt_conn* conn, const struct bt_gatt_attr* attr,
                                        const void* buf, uint16_t len, uint16_t offset,
                                        uint8_t flags) {
    /**
     * conn: pointer representing the BLE connection to the GATT client
     * attr: points to the characteristic being written to defined in BT_GATT_SERVICE_DEFINE, attr->user_data POINTS to the struct holding the actual data
     * buf: raw bytestream coming from GATT client
     * len: length of the bytestream coming from the GATT client
     * offset: only matters if incoming bytestream is greater than maximum per write (20 bytes), which we won't allow so we can ignore this
     * flags: indicates type of BLE write (in this case, Write Without Response), not important
     */

    // If data received is over the maximum we expect
    if (len != sizeof(network_scalar_metrics_t) || offset != 0) {
        printk("[BLE] ble_network_scalar_metrics_write_cb: Received oversized data.\n");
        return BT_GATT_ERR(BT_ATT_ERR_OUT_OF_RANGE);
    }

    // Since each incoming metric is packed in its own uint32_t with no need to consider padding, we can simply write all incoming bytes
    // directly into attr->user_data with one line of code which will store each metric into each struct attribute in Little-Endian order (LSB first)
    memcpy(attr->user_data, buf, len);
    printk("Received network scalar metrics from GATT client.\n");

    // Indicate to LVGL that new data is available to process
    new_data = true;

    return len;
};

static ssize_t ble_cpu_gpu_ram_usage_metrics_write_cb(struct bt_conn* conn, const struct bt_gatt_attr* attr,
                                        const void* buf, uint16_t len, uint16_t offset,
                                        uint8_t flags) {
    /**
     * conn: pointer representing the BLE connection to the GATT client
     * attr: points to the characteristic being written to defined in BT_GATT_SERVICE_DEFINE, attr->user_data POINTS to the struct holding the actual data
     * buf: raw bytestream coming from GATT client
     * len: length of the bytestream coming from the GATT client
     * offset: only matters if incoming bytestream is greater than maximum per write (20 bytes), which we won't allow so we can ignore this
     * flags: indicates type of BLE write (in this case, Write Without Response), not important
     */ 

    // If data received is over the maximum we expect
    if (len != sizeof(cpu_gpu_ram_usage_metrics_t) || offset != 0) {
        printk("[BLE] ble_cpu_gpu_ram_usage_metrics_write_cb: Received oversized data.\n");
        return BT_GATT_ERR(BT_ATT_ERR_OUT_OF_RANGE);
    }

    // Since each incoming metric is packed in its own uint32_t with no need to consider padding, we can simply write all incoming bytes
    // directly into attr->user_data with one line of code which will store each metric into each struct attribute in Little-Endian order (LSB first)
    memcpy(attr->user_data, buf, len);
    printk("Received CPU, GPU and RAM usage metrics from GATT client.\n");

    // Indicate to LVGL that new data is available to process
    new_data = true;
     
    return len;
};

static ssize_t ble_system_details_write_cb(struct bt_conn* conn, const struct bt_gatt_attr* attr,
                                        const void* buf, uint16_t len, uint16_t offset,
                                        uint8_t flags) {
    /**
     * conn: pointer representing the BLE connection to the GATT client
     * attr: points to the characteristic being written to defined in BT_GATT_SERVICE_DEFINE, attr->user_data POINTS to the struct holding the actual data
     * buf: raw bytestream coming from GATT client
     * len: length of the bytestream coming from the GATT client
     * offset: only matters if incoming bytestream is greater than maximum per write (20 bytes), which we won't allow so we can ignore this
     * flags: indicates type of BLE write (in this case, Write Without Response), not important
     */ 

    // If data received is over the maximum we can receive
    if(offset != 0 || len > BLE_CUSTOM_CHARACTERISTIC_MAX_DATA_LENGTH) {
        printk("[BLE] ble_system_details_write_cb: Received oversized data.\n");
        return BT_GATT_ERR(BT_ATT_ERR_OUT_OF_RANGE);
    }

    char* data = attr->user_data;

    // Copy and save received strings
    memcpy(data, buf, len);
    data[len] = 0; // null termination
    printk("Received system details from GATT client.\n");

    // Indicate to LVGL that new data is available to process
    new_data = true;

    return len;
}

static ssize_t ble_cpu_details_write_cb(struct bt_conn* conn, const struct bt_gatt_attr* attr,
                                        const void* buf, uint16_t len, uint16_t offset,
                                        uint8_t flags) {
    /**
     * conn: pointer representing the BLE connection to the GATT client
     * attr: points to the characteristic being written to defined in BT_GATT_SERVICE_DEFINE, attr->user_data POINTS to the struct holding the actual data
     * buf: raw bytestream coming from GATT client
     * len: length of the bytestream coming from the GATT client
     * offset: only matters if incoming bytestream is greater than maximum per write (20 bytes), which we won't allow so we can ignore this
     * flags: indicates type of BLE write (in this case, Write Without Response), not important
     */ 

    // If data received is over the maximum we can receive
    if(offset != 0 || len > BLE_CUSTOM_CHARACTERISTIC_MAX_DATA_LENGTH) {
        printk("[BLE] ble_cpu_details_write_cb: Received oversized data.\n");
        return BT_GATT_ERR(BT_ATT_ERR_OUT_OF_RANGE);
    }

    char* data = attr->user_data;

    // Copy and save received strings
    memcpy(data, buf, len);
    data[len] = 0; // null termination
    printk("Received CPU details from GATT client.\n");

    // Indicate to LVGL that new data is available to process
    new_data = true;

    return len;
}
                                    
static ssize_t ble_gpu_details_write_cb(struct bt_conn* conn, const struct bt_gatt_attr* attr,
                                        const void* buf, uint16_t len, uint16_t offset,
                                        uint8_t flags) {
    /**
     * conn: pointer representing the BLE connection to the GATT client
     * attr: points to the characteristic being written to defined in BT_GATT_SERVICE_DEFINE, attr->user_data POINTS to the struct holding the actual data
     * buf: raw bytestream coming from GATT client
     * len: length of the bytestream coming from the GATT client
     * offset: only matters if incoming bytestream is greater than maximum per write (20 bytes), which we won't allow so we can ignore this
     * flags: indicates type of BLE write (in this case, Write Without Response), not important
     */ 

    // If data received is over the maximum we can receive
    if(offset != 0 || len > BLE_CUSTOM_CHARACTERISTIC_MAX_DATA_LENGTH) {
        printk("[BLE] ble_gpu_details_write_cb: Received oversized data.\n");
        return BT_GATT_ERR(BT_ATT_ERR_OUT_OF_RANGE);
    }

    char* data = attr->user_data;

    // Copy and save received strings
    memcpy(data, buf, len);
    data[len] = 0; // null termination
    printk("Received GPU details from GATT client.\n");

    // Indicate to LVGL that new data is available to process
    new_data = true;

    return len;
}

/**
 * Connection callback definitions
 */

// Called when a connection attempt completes. err == 0 means the connection succeeded.
static void ble_connected_cb(struct bt_conn* conn, uint8_t err) {
    char addr[BT_ADDR_LE_STR_LEN];
    bt_addr_le_to_str(bt_conn_get_dst(conn), addr, sizeof(addr));

    if (err) {
        printk("[BLE] Connection to %s failed (err 0x%02x)\n", addr, err);
        return;
    }

    atomic_set(&connected, true);
    printk("[BLE] Connected: %s\n", addr);
}

// Called when the link goes down. reason is a BT_HCI_ERR_* code (e.g. 0x13 = remote closed, 0x08 = timeout).
// NOTE: the stack still holds a reference to conn here, so the connection object is NOT free yet.
static void ble_disconnected_cb(struct bt_conn* conn, uint8_t reason) {
    char addr[BT_ADDR_LE_STR_LEN];
    bt_addr_le_to_str(bt_conn_get_dst(conn), addr, sizeof(addr));

    printk("[BLE] Disconnected: %s (reason 0x%02x)\n", addr, reason);
}

// Called when a connection object has been returned to the pool.
// NOTE: Zephyr says to treat this like an ISR -- do not call Bluetooth APIs from here.
static void ble_recycled_cb(void) {
    atomic_set(&connected, false);
    atomic_set(&restart_advertising, true);    
    printk("[BLE] Connection object recycled\n");
}

int ble_send_media_command(uint8_t command) {
    const struct bt_gatt_attr* attr = bt_gatt_find_by_uuid(ble_hardware_monitor_service.attrs,
    ble_hardware_monitor_service.attr_count, &ble_media_command_characteristic_uuid.uuid);

    // send to "NULL" -> all subscribed to the characteristic
    return bt_gatt_notify(NULL, attr, &command, sizeof(command));
}