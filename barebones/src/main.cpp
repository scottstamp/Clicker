#include <bluefruit.h>
#include <nrf_gpio.h>
#include <nrf_saadc.h>

// Build flag for Serial Debug output (set in platformio.ini or defaults to 0)
#ifndef ENABLE_SERIAL_DEBUG
#define ENABLE_SERIAL_DEBUG 0
#endif

#if ENABLE_SERIAL_DEBUG
#define DEBUG_PRINT(...) Serial.print(__VA_ARGS__)
#define DEBUG_PRINTLN(...) Serial.println(__VA_ARGS__)
#define DEBUG_FLUSH() Serial.flush()
#else
#define DEBUG_PRINT(...)
#define DEBUG_PRINTLN(...)
#define DEBUG_FLUSH()
#endif

// BLE Services
BLEDis bledis;
BLEHidAdafruit blehid;
BLEBas blebas;

// Nice!Nano Physical Pin Mapping
#define PIN_UP 33
#define PIN_DOWN 39
#define PIN_SELECT 34
#define PIN_LED_BLUE 15

#define CONNECTED_TIMEOUT_MS 180000
#define DISCONNECTED_TIMEOUT_MS 30000

#define KEY_UP_ARROW 0x52
#define KEY_DOWN_ARROW 0x51
#define KEY_ENTER 0x28

struct Button {
  uint32_t pin;
  uint8_t keycode;
  bool last_state;
  const char *name;
};

static struct Button buttons[] = {
    {PIN_UP, KEY_UP_ARROW, true, "UP"},
    {PIN_DOWN, KEY_DOWN_ARROW, true, "DOWN"},
    {PIN_SELECT, KEY_ENTER, true, "SELECT"}
};

static uint32_t last_activity_time = 0;
static uint8_t pending_wakeup_key = 0;

// Read battery voltage in millivolts using internal VDDHDIV5 ADC
uint32_t getBatteryVoltageMv(void) {
  uint32_t raw_sum = 0;
  const int samples = 8;
  for (int i = 0; i < samples; i++) {
    raw_sum += analogReadVDDHDIV5();
    delay(2);
  }
  float raw = (float)raw_sum / (float)samples;
  float vbat_volts = (raw * 3.6f / 1024.0f) * 5.0f;
  return (uint32_t)(vbat_volts * 1000.0f);
}

// Convert battery voltage (mV) to State of Charge percentage
uint8_t getBatteryStateOfCharge(void) {
  uint32_t vbat_mv = getBatteryVoltageMv();
  int batPercent = map((int)vbat_mv / 10, 330, 420, 0, 100);
  return (uint8_t)constrain(batPercent, 0, 100);
}

// Low battery visual warning pulse
void checkLowBatteryPulse(void) {
  if (getBatteryStateOfCharge() < 15) {
    nrf_gpio_pin_write(PIN_LED_BLUE, 1);
    delay(30);
    nrf_gpio_pin_write(PIN_LED_BLUE, 0);
    delay(30);
    nrf_gpio_pin_write(PIN_LED_BLUE, 1);
    delay(30);
    nrf_gpio_pin_write(PIN_LED_BLUE, 0);
  }
}

// System OFF Deep Sleep Entry
void enterSleep(void) {
  DEBUG_PRINTLN("Entering System OFF deep sleep...");
  DEBUG_FLUSH();
  delay(50);

  nrf_gpio_pin_write(PIN_LED_BLUE, 0);

  NRF_P0->LATCH = 0xFFFFFFFF;
  NRF_P1->LATCH = 0xFFFFFFFF;

  nrf_gpio_cfg_sense_input(PIN_UP, NRF_GPIO_PIN_PULLUP, NRF_GPIO_PIN_SENSE_LOW);
  nrf_gpio_cfg_sense_input(PIN_DOWN, NRF_GPIO_PIN_PULLUP, NRF_GPIO_PIN_SENSE_LOW);
  nrf_gpio_cfg_sense_input(PIN_SELECT, NRF_GPIO_PIN_PULLUP, NRF_GPIO_PIN_SENSE_LOW);

  uint8_t sd_en;
  (void)sd_softdevice_is_enabled(&sd_en);
  if (sd_en) {
    sd_power_system_off();
  } else {
    NRF_POWER->SYSTEMOFF = 1;
  }

  while (1) {
    delay(1000);
  }
}

void startAdv(void) {
  Bluefruit.Advertising.addFlags(BLE_GAP_ADV_FLAGS_LE_ONLY_GENERAL_DISC_MODE);
  Bluefruit.Advertising.addTxPower();
  Bluefruit.Advertising.addService(blehid);
  Bluefruit.Advertising.addService(blebas);
  Bluefruit.ScanResponse.addName();
  Bluefruit.Advertising.restartOnDisconnect(true);
  Bluefruit.Advertising.setInterval(160, 400);
  Bluefruit.Advertising.setFastTimeout(10);
  Bluefruit.Advertising.start(0);
}

void setup(void) {
#if ENABLE_SERIAL_DEBUG
  Serial.begin(115200);
#endif

  DEBUG_PRINTLN("Nice!Nano BLE Page Turner Initializing...");

  nrf_gpio_cfg_output(PIN_LED_BLUE);
  nrf_gpio_pin_write(PIN_LED_BLUE, 0);

  for (size_t i = 0; i < sizeof(buttons) / sizeof(buttons[0]); i++) {
    nrf_gpio_cfg_input(buttons[i].pin, NRF_GPIO_PIN_PULLUP);
    buttons[i].last_state = nrf_gpio_pin_read(buttons[i].pin);
  }

  // Wake-up source inspection
  uint32_t reset_reason = NRF_POWER->RESETREAS;
  NRF_POWER->RESETREAS = reset_reason;

  if (reset_reason & POWER_RESETREAS_OFF_Msk) {
    uint32_t latch0 = NRF_P0->LATCH;
    uint32_t latch1 = NRF_P1->LATCH;
    NRF_P0->LATCH = latch0;
    NRF_P1->LATCH = latch1;

    for (size_t i = 0; i < sizeof(buttons) / sizeof(buttons[0]); i++) {
      uint32_t pin = buttons[i].pin;
      uint32_t port = pin >> 5;
      uint32_t bit = pin & 31;
      uint32_t latch = (port == 0) ? latch0 : latch1;

      if ((latch & (1UL << bit)) || (nrf_gpio_pin_read(pin) == 0)) {
        pending_wakeup_key = buttons[i].keycode;
        DEBUG_PRINT("Woke from sleep by button ");
        DEBUG_PRINTLN(buttons[i].name);
        break;
      }
    }
  }

  // Initialize BLE Stack BEFORE calling SoftDevice functions
  Bluefruit.begin();

  // Enable Internal DC/DC switching converter AFTER SoftDevice is active
  sd_power_dcdc_mode_set(NRF_POWER_DCDC_ENABLE);

  Bluefruit.setTxPower(-8);
  Bluefruit.setName("NiceNano PageTurner");
  Bluefruit.Periph.setConnInterval(24, 48);

  bledis.setManufacturer("NiceKeyboards");
  bledis.setModel("NiceNano V2");
  bledis.begin();

  blehid.begin();
  blebas.begin();
  blebas.write(getBatteryStateOfCharge());

  startAdv();

  last_activity_time = millis();
}

void loop(void) {
  uint32_t timeout_duration = Bluefruit.connected() ? CONNECTED_TIMEOUT_MS : DISCONNECTED_TIMEOUT_MS;

  if (millis() - last_activity_time >= timeout_duration) {
    enterSleep();
  }

  static uint32_t last_battery_update = 0;
  if (millis() - last_battery_update >= 300000) {
    last_battery_update = millis();
    blebas.write(getBatteryStateOfCharge());
  }

  static bool was_connected = false;
  uint32_t now = millis();

  if (Bluefruit.connected()) {
    if (!was_connected) {
      was_connected = true;
      uint8_t soc = getBatteryStateOfCharge();
      uint8_t blinks = (soc >= 75) ? 4 : (soc >= 50) ? 3 : (soc >= 25) ? 2 : 1;
      for (uint8_t b = 0; b < blinks; b++) {
        nrf_gpio_pin_write(PIN_LED_BLUE, 1);
        delay(120);
        nrf_gpio_pin_write(PIN_LED_BLUE, 0);
        delay(120);
      }
    }

    static uint32_t connected_blink_time = 0;
    if (now - connected_blink_time >= 10000) {
      connected_blink_time = now;
    }
    nrf_gpio_pin_write(PIN_LED_BLUE, (now - connected_blink_time < 50) ? 1 : 0);

    if (pending_wakeup_key != 0) {
      delay(100);
      uint8_t keycodes[6] = {pending_wakeup_key, 0, 0, 0, 0, 0};
      blehid.keyboardReport(0, keycodes);
      delay(10);
      blehid.keyRelease();
      pending_wakeup_key = 0;
      last_activity_time = millis();
      checkLowBatteryPulse();
    }
  } else {
    was_connected = false;
    static uint32_t disconnected_blink_time = 0;
    static bool led_state = false;
    if (now - disconnected_blink_time >= 500) {
      disconnected_blink_time = now;
      led_state = !led_state;
      nrf_gpio_pin_write(PIN_LED_BLUE, led_state ? 1 : 0);
    }
  }

  static uint32_t select_press_start_time = 0;
  static bool select_is_pressed = false;
  static bool select_long_press_handled = false;
  static uint32_t select_click_count = 0;
  static uint32_t last_select_click_time = 0;

  if (select_is_pressed && !select_long_press_handled) {
    if (millis() - select_press_start_time >= 5000) {
      select_long_press_handled = true;
      enterSleep();
    }
  }

  for (size_t i = 0; i < sizeof(buttons) / sizeof(buttons[0]); i++) {
    bool current_reading = nrf_gpio_pin_read(buttons[i].pin);

    if (current_reading != buttons[i].last_state) {
      delay(20);
      current_reading = nrf_gpio_pin_read(buttons[i].pin);
      if (current_reading != buttons[i].last_state) {
        buttons[i].last_state = current_reading;
        last_activity_time = millis();

        if (current_reading == 0) {
          if (buttons[i].pin == PIN_SELECT) {
            select_is_pressed = true;
            select_press_start_time = millis();
            select_long_press_handled = false;
          } else {
            if (Bluefruit.connected()) {
              uint8_t keycodes[6] = {buttons[i].keycode, 0, 0, 0, 0, 0};
              blehid.keyboardReport(0, keycodes);
              delay(10);
              blehid.keyRelease();
              checkLowBatteryPulse();
            } else {
              pending_wakeup_key = buttons[i].keycode;
            }
          }
        } else if (current_reading == 1) {
          if (buttons[i].pin == PIN_SELECT) {
            select_is_pressed = false;
            select_press_start_time = 0;

            if (!select_long_press_handled) {
              uint32_t click_time = millis();
              if (click_time - last_select_click_time < 500) {
                select_click_count++;
              } else {
                select_click_count = 1;
              }
              last_select_click_time = click_time;

              if (select_click_count >= 3) {
                select_click_count = 0;
                enterSleep();
              }

              if (Bluefruit.connected()) {
                uint8_t keycodes[6] = {KEY_ENTER, 0, 0, 0, 0, 0};
                blehid.keyboardReport(0, keycodes);
                delay(10);
                blehid.keyRelease();
                checkLowBatteryPulse();
              } else {
                pending_wakeup_key = KEY_ENTER;
              }
            }
          }
        }
      }
    }
  }

  delay(10);
}
