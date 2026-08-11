#ifndef BATTERY_SAADC_H__
#define BATTERY_SAADC_H__

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialize SAADC peripheral for battery VDDH sensing.
 */
void battery_saadc_init(void);

/**
 * @brief Read battery/VDDH voltage in millivolts.
 * @return Battery voltage in mV (e.g. 4150 for 4.15V)
 */
uint32_t battery_get_voltage_mv(void);

/**
 * @brief Calculate Battery State of Charge (SoC) percentage (0 - 100%).
 * @return Battery level in percent (0 to 100)
 */
uint8_t battery_get_soc_percent(void);

#ifdef __cplusplus
}
#endif

#endif // BATTERY_SAADC_H__
