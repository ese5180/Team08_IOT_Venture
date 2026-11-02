#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/sensor.h>
#include <zephyr/drivers/flash.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/bluetooth/uuid.h>
#include <zephyr/mgmt/mcumgr/transport/smp_bt.h>
#include <app_version.h>

#include <stdio.h>
#include <string.h>

/* Change to 200 for the second firmware demonstration. */
#define SAMPLE_INTERVAL_MS 1000

#define CALF_SERVICE_UUID \
    BT_UUID_128_ENCODE(0x79f10001, 0x7465, 0x616d, 0x3038, 0x736d61727401)

#define CALF_DATA_UUID \
    BT_UUID_128_ENCODE(0x79f10002, 0x7465, 0x616d, 0x3038, 0x736d61727401)

static const struct device *const imu =
    DEVICE_DT_GET(DT_NODELABEL(lsm6ds3tr_c));

static const struct device *const ext_flash =
    DEVICE_DT_GET(DT_NODELABEL(p25q16h));

static const struct gpio_dt_spec led =
    GPIO_DT_SPEC_GET(DT_ALIAS(led0), gpios);

K_MUTEX_DEFINE(payload_lock);
static char payload[128] = "Starting";
static bool led_available;

static ssize_t read_data(struct bt_conn *conn,
                         const struct bt_gatt_attr *attr,
                         void *buf, uint16_t len, uint16_t offset)
{
    char snapshot[sizeof(payload)];

    k_mutex_lock(&payload_lock, K_FOREVER);
    memcpy(snapshot, payload, sizeof(snapshot));
    k_mutex_unlock(&payload_lock);

    return bt_gatt_attr_read(conn, attr, buf, len, offset,
                             snapshot, strlen(snapshot));
}

BT_GATT_SERVICE_DEFINE(calf_service,
    BT_GATT_PRIMARY_SERVICE(BT_UUID_DECLARE_128(CALF_SERVICE_UUID)),
    BT_GATT_CHARACTERISTIC(
        BT_UUID_DECLARE_128(CALF_DATA_UUID),
        BT_GATT_CHRC_READ | BT_GATT_CHRC_NOTIFY,
        BT_GATT_PERM_READ,
        read_data, NULL, NULL
    ),
    BT_GATT_CCC(NULL, BT_GATT_PERM_READ | BT_GATT_PERM_WRITE)
);

static const struct bt_data advertising[] = {
    BT_DATA_BYTES(BT_DATA_FLAGS,
                  BT_LE_AD_GENERAL | BT_LE_AD_NO_BREDR),
    BT_DATA_BYTES(BT_DATA_UUID128_ALL, SMP_BT_SVC_UUID_VAL),
};

static const struct bt_data scan_response[] = {
    BT_DATA(BT_DATA_NAME_COMPLETE,
            CONFIG_BT_DEVICE_NAME,
            sizeof(CONFIG_BT_DEVICE_NAME) - 1),
};

static void advertise_work_handler(struct k_work *work)
{
    (void)work;
    (void)bt_le_adv_start(BT_LE_ADV_CONN_FAST_1,
                          advertising, ARRAY_SIZE(advertising),
                          scan_response, ARRAY_SIZE(scan_response));
}

K_WORK_DELAYABLE_DEFINE(advertise_work, advertise_work_handler);

static void disconnected(struct bt_conn *conn, uint8_t reason)
{
    (void)conn;
    (void)reason;
    k_work_reschedule(&advertise_work, K_MSEC(250));
}

BT_CONN_CB_DEFINE(connection_callbacks) = {
    .disconnected = disconnected,
};

int main(void)
{
    int err;
    uint8_t flash_probe;
    bool imu_ready;
    bool flash_ready;

    led_available = gpio_is_ready_dt(&led);
    if (led_available) {
        led_available =
            gpio_pin_configure_dt(&led, GPIO_OUTPUT_INACTIVE) == 0;
    }

    imu_ready = device_is_ready(imu);

    /* Read-only probe: does not erase or alter the update slot. */
    flash_ready = device_is_ready(ext_flash);
    if (flash_ready) {
        flash_ready =
            flash_read(ext_flash, 0, &flash_probe, 1) == 0;
    }

    err = bt_enable(NULL);
    if (err) {
        return err;
    }

    err = bt_le_adv_start(BT_LE_ADV_CONN_FAST_1,
                          advertising, ARRAY_SIZE(advertising),
                          scan_response, ARRAY_SIZE(scan_response));
    if (err) {
        return err;
    }

    for (;;) {
        struct sensor_value accel[3];
        char update[sizeof(payload)];
        bool sample_ok = false;

        if (imu_ready &&
            sensor_sample_fetch(imu) == 0 &&
            sensor_channel_get(imu, SENSOR_CHAN_ACCEL_XYZ, accel) == 0) {
            sample_ok = true;
        }

        if (sample_ok) {
            /*
             * Acceleration in millimetres/second squared.
             * Integer output avoids floating-point printf overhead.
             */
            snprintf(update, sizeof(update),
                     "v=%s,a=%ld,%ld,%ld,flash=%s",
                     APP_VERSION_STRING,
                     (long)(sensor_value_to_micro(&accel[0]) / 1000),
                     (long)(sensor_value_to_micro(&accel[1]) / 1000),
                     (long)(sensor_value_to_micro(&accel[2]) / 1000),
                     flash_ready ? "OK" : "FAIL");
        } else {
            snprintf(update, sizeof(update),
                     "v=%s,imu=FAIL,flash=%s",
                     APP_VERSION_STRING,
                     flash_ready ? "OK" : "FAIL");
        }

        k_mutex_lock(&payload_lock, K_FOREVER);
        snprintf(payload, sizeof(payload), "%s", update);
        k_mutex_unlock(&payload_lock);

        /*
         * Notification can fail harmlessly if disconnected,
         * unsubscribed, or before a larger MTU is negotiated.
         * Reading the characteristic is also supported.
         */
        (void)bt_gatt_notify(NULL, &calf_service.attrs[2],
                             update, strlen(update));

        if (led_available) {
            gpio_pin_toggle_dt(&led);
        }

        /*
         * Intentionally no automatic image confirmation.
         * Use Device Manager's Test & Confirm flow initially.
         */
        k_sleep(K_MSEC(SAMPLE_INTERVAL_MS));
    }

    return 0;
}
