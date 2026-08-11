# Windows Build Environment Setup Guide

The reason MSYS causes compilation issues with `arm-none-eabi-gcc` is **POSIX vs. Windows Path Translation**. 

MSYS translates `C:\` into `/c/`. However, `arm-none-eabi-gcc.exe` is a native Windows binary expecting standard Windows paths (`C:\...` or `C:/...`). When MSYS passes `/c/nRF5_SDK_17.1.0` to the Windows ARM GCC compiler, path lookups fail or cause header resolution errors.

Here are the **two recommended native Windows setups** (no MSYS required).

---

## Method 1: Native Windows PowerShell / CMD + CMake & Ninja (Recommended)

This setup runs directly inside standard Windows PowerShell or Command Prompt without any MSYS layer.

### 1. Install Toolchain & Build Tools

1. **ARM GNU Toolchain**: Ensure `arm-none-eabi-gcc` is in your Windows PATH (you already have it at `C:\mingw-w64-x86_64-arm-none-eabi\bin`).
2. **CMake**: Download and install [CMake for Windows](https://cmake.org/download/) (add to System PATH during installation).
3. **Ninja Build Tool** (Fast native Windows build system):
   - Download `ninja-win.zip` from [Ninja Releases on GitHub](https://github.com/ninja-build/ninja/releases).
   - Extract `ninja.exe` into `C:\mingw-w64-x86_64-arm-none-eabi\bin` (or any folder in your PATH).

### 2. Extract Nordic nRF5 SDK

Download and extract [nRF5 SDK v17.1.0](https://www.nordicsemi.com/Products/Development-software/nrf5-sdk/download#infotabs) to `C:\nRF5_SDK_17.1.0`.

### 3. Build using PowerShell

Open standard **Windows PowerShell** (not MSYS) and run:

```powershell
# Navigate to the nordic directory
cd c:\Users\Scott\source\repos\Clicker\nordic

# Create a build directory
mkdir build
cd build

# Configure with CMake using Ninja
cmake -G "Ninja" -DSDK_ROOT="C:/nRF5_SDK_17.1.0" -DCMAKE_C_COMPILER="C:/mingw-w64-x86_64-arm-none-eabi/bin/arm-none-eabi-gcc.exe" ..

# Compile the firmware
ninja
```

This generates `build/clicker_remote_nrf52840.hex` natively on Windows.

---

## Method 2: SEGGER Embedded Studio (Free Official Nordic IDE)

Nordic Semiconductor provides a free license for **SEGGER Embedded Studio (SES)** for all nRF52 chips.

1. Download **SEGGER Embedded Studio for ARM** (Nordic Edition) from [Segger.com](https://www.segger.com/downloads/embedded-studio/).
2. Open SES, click **File > Open Solution...**, and select any of the pre-configured SES project files from `C:\nRF5_SDK_17.1.0\examples\ble_peripheral\ble_app_hids_keyboard\pca10056\s140\ses\`.
3. You can point the project source files to `main.c`, `battery_saadc.c`, `button_handler.c`, and `ble_hid_remote.c` in your `nordic/` folder.
4. Press **F7** to Build or **F5** to Debug & Flash directly to your device via RTT.

---

## Method 3: Windows Command Prompt (CMD) with `make`

If you prefer using `make` directly in standard Windows Command Prompt (cmd.exe):

1. Open **cmd.exe** (Windows Command Prompt).
2. Navigate to `cd C:\Users\Scott\source\repos\Clicker\nordic`.
3. Set `SDK_ROOT` using Windows paths:
   ```cmd
   set SDK_ROOT=C:/nRF5_SDK_17.1.0
   C:\mingw-w64-x86_64-arm-none-eabi\bin\arm-none-eabi-gcc --version
   ```
4. Run `make` using `mingw32-make` or `make`:
   ```cmd
   make SDK_ROOT=C:/nRF5_SDK_17.1.0 CROSS_COMPILE=C:/mingw-w64-x86_64-arm-none-eabi/bin/arm-none-eabi-
   ```

---

### Flash the Hex File to Board (Nice!Nano v2)

Once built:
1. Double-tap the **Reset button** on the Nice!Nano v2 to enter the UF2 bootloader drive (`NICENANO`).
2. Convert the generated `.hex` to `.uf2` using Python:
   ```powershell
   python uf2conv.py build/clicker_remote_nrf52840.hex -c -b 0x26000 -o FLASH.UF2
   ```
3. Copy `FLASH.UF2` to the `NICENANO` USB drive.