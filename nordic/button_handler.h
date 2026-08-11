#ifndef BUTTON_HANDLER_H__
#define BUTTON_HANDLER_H__

#include <stdint.h>
#include <stdbool.h>
#include "board_config.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    BUTTON_EVENT_NONE = 0,
    BUTTON_EVENT_PRESS_UP,
    BUTTON_EVENT_PRESS_DOWN,
    BUTTON_EVENT_PRESS_SELECT,
    BUTTON_EVENT_ENTER_SLEEP_REQ
} button_event_t;

typedef struct {
    uint32_t pin;
    uint8_t keycode;
    bool last_state;
    const char *name;
} button_config_t;

/**
 * @brief Initialize button GPIO pins and check System OFF wake-up reason.
 */
void button_handler_init(void);

/**
 * @brief Poll button states and debouncing. Call periodically in main loop.
 * @param current_time_ms Current system timestamp in milliseconds
 * @return Detected button_event_t (BUTTON_EVENT_NONE if no new press)
 */
button_event_t button_handler_poll(uint32_t current_time_ms);

/**
 * @brief Configure button pins for low sense wakeup and enter System OFF.
 */
void button_enter_system_off(void);

/**
 * @brief Get queued wake-up keycode if device woke from deep sleep via button press.
 * @return Keycode (0 if none)
 */
uint8_t button_get_pending_wakeup_key(void);

/**
 * @brief Clear the queued wake-up keycode once transmitted.
 */
void button_clear_pending_wakeup_key(void);

#ifdef __cplusplus
}
#endif

#endif // BUTTON_HANDLER_H__
