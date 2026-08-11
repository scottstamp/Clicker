#include "battery_saadc.h"
#include "nrf_saadc.h"
#include "nrfx_saadc.h"
#include "nrf_delay.h"

#ifndef NRF_SAADC_INPUT_VDDH
#define NRF_SAADC_INPUT_VDDH ((nrf_saadc_input_t)13)
#endif

static bool m_saadc_initialized = false;

static void saadc_callback(nrfx_saadc_evt_t const * p_event)
{
    (void)p_event;
}

void battery_saadc_init(void)
{
    if (m_saadc_initialized) {
        return;
    }

    nrfx_saadc_config_t saadc_config = NRFX_SAADC_DEFAULT_CONFIG;
    saadc_config.resolution = NRF_SAADC_RESOLUTION_10BIT;

    ret_code_t err_code = nrfx_saadc_init(&saadc_config, saadc_callback);
    (void)err_code;

    nrf_saadc_channel_config_t channel_config = {
        .resistor_p = NRF_SAADC_RESISTOR_DISABLED,
        .resistor_n = NRF_SAADC_RESISTOR_DISABLED,
        .gain       = NRF_SAADC_GAIN1_6,
        .reference  = NRF_SAADC_REFERENCE_INTERNAL,
        .acq_time   = NRF_SAADC_ACQTIME_40US,
        .mode       = NRF_SAADC_MODE_SINGLE_ENDED,
        .burst      = NRF_SAADC_BURST_DISABLED,
        .pin_p      = NRF_SAADC_INPUT_VDDH,
        .pin_n      = NRF_SAADC_INPUT_DISABLED
    };

    err_code = nrfx_saadc_channel_init(0, &channel_config);
    (void)err_code;

    m_saadc_initialized = true;
}

uint32_t battery_get_voltage_mv(void)
{
    battery_saadc_init();

    const int samples = 8;
    int32_t sum = 0;

    for (int i = 0; i < samples; i++) {
        nrf_saadc_value_t value = 0;
        nrfx_saadc_sample_convert(0, &value);
        if (value < 0) {
            value = 0;
        }
        sum += value;
        nrf_delay_ms(2);
    }

    float raw_avg = (float)sum / (float)samples;

    // Full scale = 3.6V * 5 = 18.0V (18000 mV) over 1024 ADC counts
    float vbat_mv_float = (raw_avg * 18000.0f) / 1024.0f;
    return (uint32_t)vbat_mv_float;
}

uint8_t battery_get_soc_percent(void)
{
    uint32_t vbat_mv = battery_get_voltage_mv();

    // Map 3300 mV -> 0%, 4200 mV -> 100%
    int32_t val = (int32_t)(vbat_mv / 10);
    int32_t percent = ((val - 330) * 100) / (420 - 330);

    if (percent < 0) {
        percent = 0;
    } else if (percent > 100) {
        percent = 100;
    }

    return (uint8_t)percent;
}
