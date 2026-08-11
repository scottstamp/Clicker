#ifndef BLE_HID_REMOTE_H__
#define BLE_HID_REMOTE_H__

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialize BLE SoftDevice, GAP, GATT, Peer Manager, DIS, BAS, and HID services.
 */
void ble_hid_remote_init(void);

/**
 * @brief Start BLE advertising.
 */
void ble_hid_remote_advertising_start(void);

/**
 * @brief Check if currently connected to a BLE host.
 * @return True if connected, false otherwise
 */
bool ble_hid_remote_is_connected(void);

/**
 * @brief Send HID keyboard report for a keypress.
 * @param keycode Standard USB HID keycode (e.g. 0x52 for UP, 0x51 for DOWN, 0x28 for ENTER)
 * @return 0 on success, error code otherwise
 */
uint32_t ble_hid_remote_send_key(uint8_t keycode);

/**
 * @brief Send HID keyboard report for key release (all keys 0).
 * @return 0 on success, error code otherwise
 */
uint32_t ble_hid_remote_send_release(void);

/**
 * @brief Update battery level characteristic in BLE Battery Service (BAS).
 * @param soc_percent Battery state of charge (0 to 100)
 */
void ble_hid_remote_update_battery(uint8_t soc_percent);

#ifdef __cplusplus
}
#endif

#endif // BLE_HID_REMOTE_H__
