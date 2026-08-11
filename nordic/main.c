#include <stdint.h>
#include <stdbool.h>
#include <string.h>

#include "nrf_gpio.h"
#include "nrf_delay.h"
#include "nrf_pwr_mgmt.h"
#include "nrf_log.h"
#include "nrf_log_ctrl.h"
#include "nrf_log_default_backends.h"
#include "app_timer.h"

#include "board_config.h"
#include "battery_saadc.h"
#include "button_handler.h"
#include "ble_hid_remote.h"

static uint32_t m_last_activity_time = 0;
static uint32_t m_last_battery_update = 0;
static uint32_t m_system_time_ms = 0;
static bool     m_was_connected = false;

// Simple tick counter using nrf_delay for background timing in 10ms steps
static void increment_system_time(uint32_t step_ms)
{
    m_system_time_ms += step_ms;
}

static uint32_t get_system_time_ms(void)
{
    return m_system_time_ms;
}

static void log_init(void)
{
    ret_code_t err_code = NRF_LOG_INIT(NULL);
    APP_ERROR_CHECK(err_code);

    NRF_LOG_DEFAULT_BACKENDS_INIT();
}

static void power_management_init(void)
{
    ret_code_t err_code = nrf_pwr_mgmt_init();
    APP_ERROR_CHECK(err_code);
}

static void check_low_battery_pulse(void)
{
    uint8_t soc = battery_get_soc_percent();
    if (soc < 15) {
        nrf_gpio_pin_write(PIN_LED_BLUE, 1);
        nrf_delay_ms(30);
        nrf_gpio_pin_write(PIN_LED_BLUE, 0);
        nrf_delay_ms(30);
        nrf_gpio_pin_write(PIN_LED_BLUE, 1);
        nrf_delay_ms(30);
        nrf_gpio_pin_write(PIN_LED_BLUE, 0);
    }
}

static void blink_battery_soc_level(void)
{
    uint8_t soc = battery_get_soc_percent();
    uint8_t blinks = (soc >= 75) ? 4 : (soc >= 50) ? 3 : (soc >= 25) ? 2 : 1;

    NRF_LOG_INFO("BLE Host Connected! Battery: %d%% -> Blinking LED %d times.", soc, blinks);

    for (uint8_t b = 0; b < blinks; b++) {
        nrf_gpio_pin_write(PIN_LED_BLUE, 1);
        nrf_delay_ms(120);
        nrf_gpio_pin_write(PIN_LED_BLUE, 0);
        nrf_delay_ms(120);
    }
}

static void transmit_key(uint8_t keycode)
{
    if (ble_hid_remote_is_connected()) {
        ble_hid_remote_send_key(keycode);
        nrf_delay_ms(10);
        ble_hid_remote_send_release();
        NRF_LOG_INFO("Sent keycode 0x%02X over BLE HID", keycode);
        check_low_battery_pulse();
    } else {
        NRF_LOG_INFO("Not connected to BLE host. Queuing keycode 0x%02X", keycode);
    }
}

int main(void)
{
    log_init();
    power_management_init();

    NRF_LOG_INFO("Nice!Nano BLE Keyboard Page Turner Starting (Native Nordic SDK)...");

    // Initialize Blue built-in status LED
    nrf_gpio_cfg_output(PIN_LED_BLUE);
    nrf_gpio_pin_write(PIN_LED_BLUE, 0);

    // Initialize SAADC battery sensing and button inputs
    battery_saadc_init();
    button_handler_init();

    // Initialize BLE SoftDevice, Services, and Start Advertising
    ble_hid_remote_init();
    ble_hid_remote_advertising_start();

    // Initial battery read
    uint8_t initial_soc = battery_get_soc_percent();
    ble_hid_remote_update_battery(initial_soc);
    NRF_LOG_INFO("Battery Service initialized. SoC: %d%% (%d mV)", initial_soc, battery_get_voltage_mv());

    m_last_activity_time = get_system_time_ms();
    m_last_battery_update = get_system_time_ms();

    static uint32_t connected_blink_timer = 0;
    static uint32_t disconnected_blink_timer = 0;
    static bool disconnected_led_state = false;

    while (1) {
        NRF_LOG_PROCESS();
        nrf_delay_ms(10);
        increment_system_time(10);

        uint32_t now = get_system_time_ms();

        // 1. Inactivity Sleep Check
        bool is_connected = ble_hid_remote_is_connected();
        uint32_t timeout_duration = is_connected ? CONNECTED_TIMEOUT_MS : DISCONNECTED_TIMEOUT_MS;

        if (now - m_last_activity_time >= timeout_duration) {
            NRF_LOG_INFO("Inactivity timeout reached (%s). Entering System OFF...",
                         is_connected ? "Connected" : "Disconnected");
            NRF_LOG_FLUSH();
            nrf_gpio_pin_write(PIN_LED_BLUE, 0);
            button_enter_system_off();
        }

        // 2. Periodic Battery Update (Every 5 minutes)
        if (now - m_last_battery_update >= BATTERY_UPDATE_INTERVAL_MS) {
            m_last_battery_update = now;
            uint8_t soc = battery_get_soc_percent();
            ble_hid_remote_update_battery(soc);
            NRF_LOG_INFO("Periodic Battery Update: %d%% (%d mV)", soc, battery_get_voltage_mv());
        }

        // 3. Connection State Change & Status LED Management
        if (is_connected) {
            if (!m_was_connected) {
                m_was_connected = true;
                blink_battery_soc_level();

                // Send queued wake-up key if woken by button press
                uint8_t pending_key = button_get_pending_wakeup_key();
                if (pending_key != 0) {
                    NRF_LOG_INFO("Sending queued wake-up key: 0x%02X", pending_key);
                    nrf_delay_ms(100); // Allow connection to settle
                    transmit_key(pending_key);
                    button_clear_pending_wakeup_key();
                    m_last_activity_time = get_system_time_ms();
                }
            }

            // Short 50ms pulse every 10 seconds while connected
            if (now - connected_blink_timer >= 10000) {
                connected_blink_timer = now;
            }
            nrf_gpio_pin_write(PIN_LED_BLUE, (now - connected_blink_timer < 50) ? 1 : 0);

        } else {
            m_was_connected = false;

            // Slow 500ms toggle blink while waiting/advertising
            if (now - disconnected_blink_timer >= 500) {
                disconnected_blink_timer = now;
                disconnected_led_state = !disconnected_led_state;
                nrf_gpio_pin_write(PIN_LED_BLUE, disconnected_led_state ? 1 : 0);
            }
        }

        // 4. Poll Buttons and Gestures
        button_event_t event = button_handler_poll(now);
        if (event != BUTTON_EVENT_NONE) {
            m_last_activity_time = now;

            switch (event) {
                case BUTTON_EVENT_PRESS_UP:
                    NRF_LOG_INFO("UP Button Pressed");
                    transmit_key(KEY_UP_ARROW);
                    break;

                case BUTTON_EVENT_PRESS_DOWN:
                    NRF_LOG_INFO("DOWN Button Pressed");
                    transmit_key(KEY_DOWN_ARROW);
                    break;

                case BUTTON_EVENT_PRESS_SELECT:
                    NRF_LOG_INFO("SELECT Button Pressed");
                    transmit_key(KEY_ENTER);
                    break;

                case BUTTON_EVENT_ENTER_SLEEP_REQ:
                    NRF_LOG_INFO("Sleep gesture detected on SELECT button. Entering System OFF...");
                    NRF_LOG_FLUSH();
                    nrf_gpio_pin_write(PIN_LED_BLUE, 0);
                    button_enter_system_off();
                    break;

                default:
                    break;
            }
        }

        nrf_pwr_mgmt_run();
    }
}
