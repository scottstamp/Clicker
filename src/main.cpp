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
BLEBas blebas; // BLE Battery Service

// Nice!Nano Physical Pin to Nordic Port Pin Mapping:
// D9  maps to P0.09 (Nordic Pin 9)
// D10 maps to P0.10 (Nordic Pin 10)
// Pin 34 maps to P1.02 (Nordic Pin 34 / Select Button)
// The blue built-in LED maps to P0.15 (Nordic Pin 15)
#define PIN_UP 33
#define PIN_DOWN 39
#define PIN_SELECT 34
#define PIN_LED_BLUE 15

// Sleep timeout configuration
#define CONNECTED_TIMEOUT_MS 180000    // 3 minutes inactivity timeout when connected to BLE host
#define DISCONNECTED_TIMEOUT_MS 30000  // 30 seconds timeout when waiting for BLE connection

// HID Keycodes from TinyUSB (hid.h)
// Up Arrow is 0x52, Down Arrow is 0x51, Return/Enter is 0x28
#define KEY_UP_ARROW 0x52
#define KEY_DOWN_ARROW 0x51
#define KEY_ENTER 0x28

struct Button {
  uint32_t pin;
  uint8_t keycode;
  bool last_state;
  const char *name;
};

Button buttons[] = {
    {PIN_UP, KEY_UP_ARROW, true, "UP"},
    {PIN_DOWN, KEY_DOWN_ARROW, true, "DOWN"},
    {PIN_SELECT, KEY_ENTER, true, "SELECT"}
};

uint32_t last_activity_time = 0;
uint8_t pending_wakeup_key = 0;

// Read battery/VDDH voltage in millivolts using Adafruit nRF52 core's built-in analogReadVDDHDIV5()
uint32_t getBatteryVoltageMv() {
  uint32_t raw_sum = 0;
  const int samples = 8;
  for (int i = 0; i < samples; i++) {
    raw_sum += analogReadVDDHDIV5();
    delay(2);
  }
  float raw = (float)raw_sum / (float)samples;

  // Adafruit nRF52 core SAADC uses 0.6V internal reference with 1/6 gain -> 3.6V full scale (1024 steps).
  // VDDHDIV5 divides VDDH by 5.
  // VDDH (volts) = (raw * 3.6f / 1024.0f) * 5.0f
  float vbat_volts = (raw * 3.6f / 1024.0f) * 5.0f;
  uint32_t vbat_mv = (uint32_t)(vbat_volts * 1000.0f);
  return vbat_mv;
}

// Convert battery voltage (mV) to State of Charge percentage (0 - 100%)
uint8_t getBatteryStateOfCharge() {
  uint32_t vbat_mv = getBatteryVoltageMv();
  int batPercent = map((int)vbat_mv / 10, 330, 420, 0, 100);
  batPercent = constrain(batPercent, 0, 100);
  return (uint8_t)batPercent;
}

// Helper to flash low-battery warning pulse when capacity drops below 15%
void checkLowBatteryPulse() {
  uint8_t soc = getBatteryStateOfCharge();
  if (soc < 15) {
    nrf_gpio_pin_write(PIN_LED_BLUE, 1);
    delay(30);
    nrf_gpio_pin_write(PIN_LED_BLUE, 0);
    delay(30);
    nrf_gpio_pin_write(PIN_LED_BLUE, 1);
    delay(30);
    nrf_gpio_pin_write(PIN_LED_BLUE, 0);
  }
}

// Put the MCU into System OFF (Deep Sleep)
void enterSleep() {
  DEBUG_PRINTLN("Entering deep sleep (System OFF) due to inactivity...");
  DEBUG_PRINTLN("Press any button to wake up.");
  DEBUG_FLUSH();
  delay(100); // Allow serial messages to be sent if enabled

  // Turn off connection status LED
  nrf_gpio_pin_write(PIN_LED_BLUE, 0);

  // Clear any existing GPIO LATCH bits before going to sleep
  NRF_P0->LATCH = 0xFFFFFFFF;
  NRF_P1->LATCH = 0xFFFFFFFF;

  // Configure all buttons to wake the device on low transition
  nrf_gpio_cfg_sense_input(PIN_UP, NRF_GPIO_PIN_PULLUP, NRF_GPIO_PIN_SENSE_LOW);
  nrf_gpio_cfg_sense_input(PIN_DOWN, NRF_GPIO_PIN_PULLUP, NRF_GPIO_PIN_SENSE_LOW);
  nrf_gpio_cfg_sense_input(PIN_SELECT, NRF_GPIO_PIN_PULLUP, NRF_GPIO_PIN_SENSE_LOW);

  // Shut down SoftDevice (if enabled) and enter System OFF
  uint8_t sd_en;
  (void)sd_softdevice_is_enabled(&sd_en);
  if (sd_en) {
    sd_power_system_off();
  } else {
    NRF_POWER->SYSTEMOFF = 1;
  }

  // Fallback if system off fails (e.g. if debugger is connected)
  while (1) {
    delay(1000);
  }
}

// Bluetooth Advertising initialization
void startAdv(void) {
  // Set advertising flags (General Discoverable Mode)
  Bluefruit.Advertising.addFlags(BLE_GAP_ADV_FLAGS_LE_ONLY_GENERAL_DISC_MODE);
  Bluefruit.Advertising.addTxPower();

  // Advertise BLE HID Keyboard and Battery services
  Bluefruit.Advertising.addService(blehid);
  Bluefruit.Advertising.addService(blebas);

  // Add device name to scan response
  Bluefruit.ScanResponse.addName();

  // Configure advertising intervals and behavior:
  // Fast interval: 100ms (160 * 0.625ms), Slow interval: 250ms (400 * 0.625ms)
  // Reduces advertising current by over 60% while maintaining fast reconnection.
  Bluefruit.Advertising.restartOnDisconnect(true);
  Bluefruit.Advertising.setInterval(160, 400);
  Bluefruit.Advertising.setFastTimeout(10); // Fast advertising mode lasts 10s
  Bluefruit.Advertising.start(0);           // 0 = Advertise until sleep timeout
}

void setup() {
#if ENABLE_SERIAL_DEBUG
  Serial.begin(115200);
#endif

  DEBUG_PRINTLN("Nice!Nano BLE Keyboard Page Turner Initializing...");

  // Initialize Built-in Blue LED as output (active high)
  nrf_gpio_cfg_output(PIN_LED_BLUE);
  nrf_gpio_pin_write(PIN_LED_BLUE, 0); // Start with LED OFF

  // Configure buttons as inputs with internal pull-ups and initialize state
  for (size_t i = 0; i < sizeof(buttons) / sizeof(buttons[0]); i++) {
    nrf_gpio_cfg_input(buttons[i].pin, NRF_GPIO_PIN_PULLUP);
    buttons[i].last_state = nrf_gpio_pin_read(buttons[i].pin);
  }

  // Check reset reason and LATCH registers to see if we woke from System OFF
  uint32_t reset_reason = NRF_POWER->RESETREAS;
  NRF_POWER->RESETREAS = reset_reason; // Clear reset reason bits

  if (reset_reason & POWER_RESETREAS_OFF_Msk) {
    uint32_t latch0 = NRF_P0->LATCH;
    uint32_t latch1 = NRF_P1->LATCH;

    // Clear latch registers
    NRF_P0->LATCH = latch0;
    NRF_P1->LATCH = latch1;

    for (size_t i = 0; i < sizeof(buttons) / sizeof(buttons[0]); i++) {
      uint32_t pin = buttons[i].pin;
      uint32_t port = pin >> 5;
      uint32_t bit = pin & 31;
      uint32_t latch = (port == 0) ? latch0 : latch1;

      // Check if pin latched a LOW transition or is currently pressed (LOW)
      if ((latch & (1UL << bit)) || (nrf_gpio_pin_read(pin) == 0)) {
        pending_wakeup_key = buttons[i].keycode;
        DEBUG_PRINT("Woke up from deep sleep by button ");
        DEBUG_PRINTLN(buttons[i].name);
        break;
      }
    }
  }

  // Initialize Bluefruit BLE Stack
  Bluefruit.begin();

  // Enable nRF52840 Internal DC/DC Switching Converter
  // Cuts active CPU and radio current consumption by ~40% compared to LDO mode
  sd_power_dcdc_mode_set(NRF_POWER_DCDC_ENABLE);

  // Set transmit power to -8 dBm (optimal for 3-5m range while cutting radio TX current down to 3.3mA)
  // Bluefruit.setTxPower(-8);
  Bluefruit.setName("NiceNano PageTurner");

  // Set connection interval (30ms - 60ms) for low power radio sleep between events
  Bluefruit.Periph.setConnInterval(24, 48);

  // Initialize Device Info Service (DIS)
  bledis.setManufacturer("NiceKeyboards");
  bledis.setModel("NiceNano V2");
  bledis.begin();

  // Initialize BLE HID Keyboard
  blehid.begin();

  // Initialize BLE Battery Service
  blebas.begin();
  uint8_t initial_soc = getBatteryStateOfCharge();
  blebas.write(initial_soc);
  DEBUG_PRINT("Battery Service initialized. State of Charge: ");
  DEBUG_PRINT(initial_soc);
  DEBUG_PRINT("% (");
  DEBUG_PRINT(getBatteryVoltageMv());
  DEBUG_PRINTLN(" mV)");

  // Start BLE Advertising
  startAdv();

  DEBUG_PRINTLN("Nice!Nano PageTurner initialized and advertising.");

  // Initialize inactivity timer
  last_activity_time = millis();
}

void loop() {
  // Determine applicable inactivity timeout: 30s if disconnected, 3 minutes if connected
  uint32_t timeout_duration = Bluefruit.connected() ? CONNECTED_TIMEOUT_MS : DISCONNECTED_TIMEOUT_MS;

  // Check for inactivity timeout
  if (millis() - last_activity_time >= timeout_duration) {
    if (!Bluefruit.connected()) {
      DEBUG_PRINTLN("No BLE connection established within 30 seconds. Entering sleep...");
    } else {
      DEBUG_PRINTLN("Inactivity timeout reached while connected. Entering sleep...");
    }
    enterSleep();
  }

  // Periodically update battery state of charge (every 5 minutes to avoid unnecessary ADC wakeups)
  static uint32_t last_battery_update = 0;
  if (millis() - last_battery_update >= 300000) {
    last_battery_update = millis();
    uint8_t soc = getBatteryStateOfCharge();
    uint32_t vbat_mv = getBatteryVoltageMv();
    (void)vbat_mv;
    blebas.write(soc);

    DEBUG_PRINT("Battery update -> Voltage: ");
    DEBUG_PRINT(vbat_mv);
    DEBUG_PRINT(" mV, State of Charge: ");
    DEBUG_PRINT(soc);
    DEBUG_PRINTLN("%");
  }

  // Handle status LED:
  // - On initial connection: blink battery level (4 blinks = 75-100%, 3 = 50-74%, 2 = 25-49%, 1 = <25%)
  // - Connected: 1 short 50ms flash every 10 seconds to conserve battery power
  // - Disconnected: slow blink (toggle every 500ms) while waiting for host
  static bool was_connected = false;
  uint32_t now = millis();

  if (Bluefruit.connected()) {
    // Initial connection event -> Blink LED to show battery State of Charge
    if (!was_connected) {
      was_connected = true;
      uint8_t soc = getBatteryStateOfCharge();
      uint8_t blinks = (soc >= 75) ? 4 : (soc >= 50) ? 3 : (soc >= 25) ? 2 : 1;

      DEBUG_PRINT("BLE Connected! Battery: ");
      DEBUG_PRINT(soc);
      DEBUG_PRINT("% -> Blinking LED ");
      DEBUG_PRINT(blinks);
      DEBUG_PRINTLN(" times.");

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

    // If a button woke the device or was pressed while connecting, send key now
    if (pending_wakeup_key != 0) {
      DEBUG_PRINT("Sending queued wake-up keycode: 0x");
      DEBUG_PRINTLN(pending_wakeup_key, HEX);

      delay(100); // Allow BLE HID service connection to settle

      uint8_t keycodes[6] = {pending_wakeup_key, 0, 0, 0, 0, 0};
      blehid.keyboardReport(0, keycodes);
      delay(10);
      blehid.keyRelease();

      DEBUG_PRINTLN("Queued wake-up keypress sent over BLE.");
      pending_wakeup_key = 0;
      last_activity_time = millis();
      checkLowBatteryPulse();
    }
  } else {
    was_connected = false;

    // Slow blink (every 500ms) when waiting for connection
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

  // Check if SELECT button is currently being held down for 5+ seconds
  if (select_is_pressed && !select_long_press_handled) {
    if (millis() - select_press_start_time >= 5000) {
      select_long_press_handled = true;
      DEBUG_PRINTLN("SELECT button held for 5+ seconds. Entering deep sleep...");
      enterSleep();
    }
  }

  // Scan and debounce button inputs
  for (size_t i = 0; i < sizeof(buttons) / sizeof(buttons[0]); i++) {
    bool current_reading = nrf_gpio_pin_read(buttons[i].pin);

    if (current_reading != buttons[i].last_state) {
      // Basic software debounce delay
      delay(20);
      current_reading = nrf_gpio_pin_read(buttons[i].pin);
      if (current_reading != buttons[i].last_state) {
        buttons[i].last_state = current_reading;

        // Reset inactivity sleep timer on any button state change
        last_activity_time = millis();

        // Button press detected (transitions from HIGH to LOW)
        if (current_reading == 0) {
          DEBUG_PRINT("Button ");
          DEBUG_PRINT(buttons[i].name);
          DEBUG_PRINTLN(" pressed!");

          if (buttons[i].pin == PIN_SELECT) {
            select_is_pressed = true;
            select_press_start_time = millis();
            select_long_press_handled = false;
          } else {
            // Immediate transmission for UP / DOWN buttons
            if (Bluefruit.connected()) {
              uint8_t keycodes[6] = {buttons[i].keycode, 0, 0, 0, 0, 0};
              blehid.keyboardReport(0, keycodes);
              delay(10);
              blehid.keyRelease();
              DEBUG_PRINTLN("Sent keypress over BLE.");
              checkLowBatteryPulse();
            } else {
              DEBUG_PRINTLN("Not connected to a BLE host. Queuing keypress for connection.");
              pending_wakeup_key = buttons[i].keycode;
            }
          }
        }
        // Button release detected (transitions from LOW to HIGH)
        else if (current_reading == 1) {
          if (buttons[i].pin == PIN_SELECT) {
            select_is_pressed = false;
            select_press_start_time = 0;

            // Send ENTER keypress on release if not long-pressed for sleep
            if (!select_long_press_handled) {
              // Check for triple-click SELECT gesture for rapid sleep
              uint32_t click_time = millis();
              if (click_time - last_select_click_time < 500) {
                select_click_count++;
              } else {
                select_click_count = 1;
              }
              last_select_click_time = click_time;

              if (select_click_count >= 3) {
                DEBUG_PRINTLN("SELECT triple-click detected! Entering deep sleep...");
                select_click_count = 0;
                enterSleep();
              }

              if (Bluefruit.connected()) {
                uint8_t keycodes[6] = {KEY_ENTER, 0, 0, 0, 0, 0};
                blehid.keyboardReport(0, keycodes);
                delay(10);
                blehid.keyRelease();
                DEBUG_PRINTLN("Sent ENTER keypress over BLE.");
                checkLowBatteryPulse();
              } else {
                DEBUG_PRINTLN("Not connected to a BLE host. Queuing ENTER keypress for connection.");
                pending_wakeup_key = KEY_ENTER;
              }
            }
          }
        }
      }
    }
  }

  // Small delay to allow low power mode entry/background tasks
  delay(10);
}
