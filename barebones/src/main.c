#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/adc.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/hci.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/uuid.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/bluetooth/services/bas.h>
#include <zephyr/bluetooth/services/dis.h>
#include <zephyr/sys/poweroff.h>

// Pin Definitions for Nice!Nano v2 (nRF52840)
#define PIN_UP_NUM 33
#define PIN_DOWN_NUM 39
#define PIN_SELECT_NUM 34
#define PIN_LED_NUM 15

// HID Keycodes
#define KEY_UP_ARROW 0x52
#define KEY_DOWN_ARROW 0x51
#define KEY_ENTER 0x28

static const struct bt_data ad[] = {
    BT_DATA_BYTES(BT_DATA_FLAGS, (BT_LE_AD_GENERAL | BT_LE_AD_NO_BREDR)),
    BT_DATA_BYTES(BT_DATA_UUID16_ALL,
                  BT_UUID_16_ENCODE(BT_UUID_HIDS_VAL),
                  BT_UUID_16_ENCODE(BT_UUID_BAS_VAL)),
};

// Define connectable advertising parameters for Zephyr 3.4+ / NCS v3.4.0
static const struct bt_le_adv_param adv_param = BT_LE_ADV_PARAM_INIT(
    BT_LE_ADV_OPT_NONE,
    BT_GAP_ADV_FAST_INT_MIN_1,
    BT_GAP_ADV_FAST_INT_MAX_1,
    NULL
);

static void bt_ready(int err) {
  if (err) {
    return;
  }
  // Start connectable advertising
  (void)bt_le_adv_start(&adv_param, ad, ARRAY_SIZE(ad), NULL, 0);
}

int main(void) {
  int err;

  // Initialize Zephyr Bluetooth Subsystem
  err = bt_enable(bt_ready);
  if (err) {
    return 0;
  }

  // Main low-power thread loop
  while (1) {
    k_sleep(K_MSEC(1000));
  }

  return 0;
}
