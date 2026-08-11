#include "button_handler.h"
#include "nrf_gpio.h"
#include "nrf_power.h"
#include "nrf_delay.h"

static button_config_t m_buttons[] = {
    {PIN_UP,     KEY_UP_ARROW,   true, "UP"},
    {PIN_DOWN,   KEY_DOWN_ARROW, true, "DOWN"},
    {PIN_SELECT, KEY_ENTER,      true, "SELECT"}
};

#define BUTTON_COUNT (sizeof(m_buttons) / sizeof(m_buttons[0]))

static uint8_t m_pending_wakeup_key = 0;
static uint32_t m_select_press_start_time = 0;
static bool m_select_is_pressed = false;
static bool m_select_long_press_handled = false;
static uint32_t m_select_click_count = 0;
static uint32_t m_last_select_click_time = 0;

void button_handler_init(void)
{
    // Configure button pins as inputs with internal pull-up resistors
    for (size_t i = 0; i < BUTTON_COUNT; i++) {
        nrf_gpio_cfg_input(m_buttons[i].pin, NRF_GPIO_PIN_PULLUP);
        m_buttons[i].last_state = nrf_gpio_pin_read(m_buttons[i].pin) ? true : false;
    }

    // Check reset reason to determine if we woke from System OFF
    uint32_t reset_reason = NRF_POWER->RESETREAS;
    NRF_POWER->RESETREAS = reset_reason; // Clear reset reason register

    if (reset_reason & POWER_RESETREAS_OFF_Msk) {
        uint32_t latch0 = NRF_P0->LATCH;
        uint32_t latch1 = NRF_P1->LATCH;

        // Clear GPIO latch registers
        NRF_P0->LATCH = latch0;
        NRF_P1->LATCH = latch1;

        for (size_t i = 0; i < BUTTON_COUNT; i++) {
            uint32_t pin = m_buttons[i].pin;
            uint32_t port = pin >> 5;
            uint32_t bit = pin & 31;
            uint32_t latch = (port == 0) ? latch0 : latch1;

            if ((latch & (1UL << bit)) || (nrf_gpio_pin_read(pin) == 0)) {
                m_pending_wakeup_key = m_buttons[i].keycode;
                break;
            }
        }
    }
}

uint8_t button_get_pending_wakeup_key(void)
{
    return m_pending_wakeup_key;
}

void button_clear_pending_wakeup_key(void)
{
    m_pending_wakeup_key = 0;
}

button_event_t button_handler_poll(uint32_t current_time_ms)
{
    // Check for SELECT button 5-second long press
    if (m_select_is_pressed && !m_select_long_press_handled) {
        if (current_time_ms - m_select_press_start_time >= SELECT_LONG_PRESS_MS) {
            m_select_long_press_handled = true;
            return BUTTON_EVENT_ENTER_SLEEP_REQ;
        }
    }

    for (size_t i = 0; i < BUTTON_COUNT; i++) {
        bool current_reading = nrf_gpio_pin_read(m_buttons[i].pin) ? true : false;

        if (current_reading != m_buttons[i].last_state) {
            nrf_delay_ms(20); // Debounce delay
            current_reading = nrf_gpio_pin_read(m_buttons[i].pin) ? true : false;

            if (current_reading != m_buttons[i].last_state) {
                m_buttons[i].last_state = current_reading;

                // Button press event (HIGH to LOW transition)
                if (!current_reading) {
                    if (m_buttons[i].pin == PIN_SELECT) {
                        m_select_is_pressed = true;
                        m_select_press_start_time = current_time_ms;
                        m_select_long_press_handled = false;
                    } else if (m_buttons[i].pin == PIN_UP) {
                        return BUTTON_EVENT_PRESS_UP;
                    } else if (m_buttons[i].pin == PIN_DOWN) {
                        return BUTTON_EVENT_PRESS_DOWN;
                    }
                }
                // Button release event (LOW to HIGH transition)
                else {
                    if (m_buttons[i].pin == PIN_SELECT) {
                        m_select_is_pressed = false;
                        m_select_press_start_time = 0;

                        if (!m_select_long_press_handled) {
                            // Check triple-click gesture
                            if (current_time_ms - m_last_select_click_time < TRIPLE_CLICK_WINDOW_MS) {
                                m_select_click_count++;
                            } else {
                                m_select_click_count = 1;
                            }
                            m_last_select_click_time = current_time_ms;

                            if (m_select_click_count >= 3) {
                                m_select_click_count = 0;
                                return BUTTON_EVENT_ENTER_SLEEP_REQ;
                            }

                            return BUTTON_EVENT_PRESS_SELECT;
                        }
                    }
                }
            }
        }
    }

    return BUTTON_EVENT_NONE;
}

void button_enter_system_off(void)
{
    // Clear latch registers
    NRF_P0->LATCH = 0xFFFFFFFF;
    NRF_P1->LATCH = 0xFFFFFFFF;

    // Configure all buttons to sense LOW to wake up from System OFF
    for (size_t i = 0; i < BUTTON_COUNT; i++) {
        nrf_gpio_cfg_sense_input(m_buttons[i].pin, NRF_GPIO_PIN_PULLUP, NRF_GPIO_PIN_SENSE_LOW);
    }

    // Trigger System OFF mode
    NRF_POWER->SYSTEMOFF = 1;

    while (1) {
        // Fallback loop if debugger is attached
    }
}
