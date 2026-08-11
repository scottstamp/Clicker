# Native Nordic C SDK Bluetooth Remote Firmware

This directory contains the complete native Nordic C implementation of the Bluetooth Remote / Page Turner firmware for the **nRF52840** (Nice!Nano v2 / Feather nRF52840 layout).

It replaces the Arduino / PlatformIO framework dependencies with pure Nordic Semiconductor C SDK components (`nrfx`, `nrf_sdh`, SoftDevice S140, `ble_hids`, `ble_bas`, `ble_dis`, `app_timer`, `nrf_pwr_mgmt`).

---

## 📁 Directory Structure

```
nordic/
├── board_config.h       # Pinout definitions (P1.01 UP, P1.07 DOWN, P1.02 SELECT, P0.15 LED), keycodes, timeouts
├── sdk_config.h         # Nordic SDK configuration file (SoftDevice, BLE HIDS/BAS/DIS, SAADC, Timers)
├── battery_saadc.h/.c   # Battery SAADC sensing via VDDHDIV5 (0.6V ref, 1/6 gain, 0-100% calculation)
├── button_handler.h/.c  # Button GPIO debouncing, 5s long press, triple click, System OFF wake-up pin latching
├── ble_hid_remote.h/.c  # SoftDevice S140 setup, GAP, GATT, DIS, BAS, HID Keyboard report descriptor & transmission
├── main.c               # Application main loop, power management, connection LED state machine, inactivity timer
├── Makefile             # GNU Makefile for building with arm-none-eabi-gcc and nRF5 SDK v17.1.0
├── CMakeLists.txt       # CMake build file
└── README.md            # Building & flashing guide
```

---

## 🛠️ Prerequisites

1. **Toolchain**: `arm-none-eabi-gcc` (GNU Arm Embedded Toolchain v9.x or v10.x).
2. **Nordic SDK**: [nRF5 SDK v17.1.0](https://www.nordicsemi.com/Products/Development-software/nrf5-sdk/download#infotabs) extracted to `C:\nRF5_SDK_17.1.0` (or update `SDK_ROOT` in the `Makefile`/`CMakeLists.txt`).
3. **Flashing Tool**: `nrfjprog` (nRF Command Line Tools) or `uf2conv.py` / Adafruit nRF52 bootloader for USB flashing.

---

## 🚀 Building & Flashing

### Option A: Using GNU Make

```bash
cd nordic
make SDK_ROOT=C:/path/to/nRF5_SDK_17.1.0
```

This generates `_build/nrf52840_xxaa.hex`.

To flash via `nrfjprog`:

```bash
make flash SDK_ROOT=C:/path/to/nRF5_SDK_17.1.0
```

To flash via Adafruit nRF52 UF2 Bootloader (e.g. Nice!Nano v2):
Convert hex to uf2 using `uf2conv.py`:
```bash
python uf2conv.py _build/nrf52840_xxaa.hex -c -b 0x26000 -o flash.uf2
```
Then double-tap reset on Nice!Nano and drag-and-drop `flash.uf2` onto the `NICENANO` USB drive.

---

## 🔋 Key Features & Architecture

- **Bluetooth Low Energy (BLE)**:
  - Device Name: `NiceNano PageTurner`
  - GAP Appearance: `BLE_APPEARANCE_HID_KEYBOARD` (0x03C1)
  - HID Report: Sends UP Arrow (`0x52`), DOWN Arrow (`0x51`), and ENTER (`0x28`).
  - DIS Service: Manufacturer `"NiceKeyboards"`, Model `"NiceNano V2"`.
  - BAS Service: Reports battery level percentage via SAADC sampling.

- **Power Optimization**:
  - Enables nRF52840 internal DC/DC converter (`sd_power_dcdc_mode_set(NRF_POWER_DCDC_ENABLE)`), cutting active CPU & radio consumption by ~40%.
  - Configures optimized advertising intervals (100ms fast / 250ms slow).
  - Enters deep sleep (**System OFF**) after 30 seconds when disconnected, or 3 minutes when connected without button activity.

- **Button Gestures & Deep Sleep Wake-up**:
  - **Wake-up Key Queuing**: Pressing any button in System OFF wakes the device, latches the pin in `NRF_P0->LATCH`/`NRF_P1->LATCH`, and transmits the key report immediately upon reconnecting to the BLE host.
  - **5-second Long-Press on SELECT**: Enters deep sleep immediately.
  - **Triple-Click on SELECT**: Enters deep sleep immediately.

- **LED Visual Feedback**:
  - **Advertising**: 500ms toggle blink.
  - **Connection**: Flash LED N times corresponding to battery percentage (4 blinks >= 75%, 3 >= 50%, 2 >= 25%, 1 < 25%).
  - **Connected Active**: 50ms short pulse every 10 seconds.
  - **Low Battery (< 15%)**: Double pulse flash on key transmission.
