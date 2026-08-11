#ifndef BOARD_CONFIG_H__
#define BOARD_CONFIG_H__

#include <stdint.h>
#include <stdbool.h>
#include "nrf_gpio.h"

#ifdef __cplusplus
extern "C" {
#endif

// Board Pin Definitions (Nice!Nano v2 / nRF52840 Feather pinout layout)
// D9  -> P0.09
// D10 -> P0.10
// Pin 33 -> P1.01 (Up Button)
// Pin 34 -> P1.02 (Select Button)
// Pin 39 -> P1.07 (Down Button)
// Pin 15 -> P0.15 (Built-in Blue LED)
#define PIN_UP            NRF_GPIO_PIN_MAP(1, 1)
#define PIN_DOWN          NRF_GPIO_PIN_MAP(1, 7)
#define PIN_SELECT        NRF_GPIO_PIN_MAP(1, 2)
#define PIN_LED_BLUE      NRF_GPIO_PIN_MAP(0, 15)

// HID Keycodes (standard USB / TinyUSB HID spec)
#define KEY_UP_ARROW      0x52
#define KEY_DOWN_ARROW    0x51
#define KEY_ENTER         0x28

// Timing & Timeout parameters (in milliseconds)
#define CONNECTED_TIMEOUT_MS        180000UL  // 3 minutes inactivity timeout when connected
#define DISCONNECTED_TIMEOUT_MS     30000UL   // 30 seconds timeout when advertising/waiting
#define BATTERY_UPDATE_INTERVAL_MS  300000UL  // 5 minutes battery SAADC sampling interval
#define SELECT_LONG_PRESS_MS        5000UL    // 5 seconds hold on SELECT triggers deep sleep
#define TRIPLE_CLICK_WINDOW_MS      500UL     // 500ms multi-click window for SELECT triple-click

// Device GAP & DIS Information
#define DEVICE_NAME                 "NiceNano PageTurner"
#define MANUFACTURER_NAME           "NiceKeyboards"
#define MODEL_NUMBER                "NiceNano V2"

#ifdef __cplusplus
}
#endif

#endif // BOARD_CONFIG_H__
