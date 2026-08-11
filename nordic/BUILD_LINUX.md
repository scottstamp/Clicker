Edited compile.md
Viewed sdk_config.h:338-351
Edited Makefile

# Ubuntu / Linux Build Setup Guide

Building Nordic nRF52 firmware on **Ubuntu** (or **WSL2**) is clean and fast because native GCC ARM cross-compilers, `make`, `cmake`, and `ninja` work out of the box without any path conversion issues.

---

## 1. Install Toolchain & Build Tools

Open your terminal and run:

```bash
sudo apt update
sudo apt install -y \
  build-essential \
  gcc-arm-none-eabi \
  libnewlib-arm-none-eabi \
  cmake \
  ninja-build \
  python3-pip \
  python3-setuptools \
  wget \
  unzip
```

---

## 2. Download Nordic nRF5 SDK v17.1.0

Run the following commands to download and extract the SDK into your home directory:

```bash
mkdir -p ~/nrf5
cd ~/nrf5
wget https://nrf5-sdk.s3.eu-central-1.amazonaws.com/nRF5_SDK_17.1.0_ddde590.zip -O nRF5_SDK_17.1.0.zip
unzip nRF5_SDK_17.1.0.zip -d nRF5_SDK_17.1.0
```

This installs the SDK to `~/nrf5/nRF5_SDK_17.1.0`.

---

## 3. Build the Firmware

Navigate to your `Clicker/nordic` directory and run either `make` or `cmake`.

### Option A: Using `make` (Direct)

```bash
cd /path/to/Clicker/nordic

# Run make specifying SDK_ROOT
make SDK_ROOT=$HOME/nrf5/nRF5_SDK_17.1.0
```

The output binary will be generated at: `_build/nrf52840_xxaa.hex`.

---

### Option B: Using `cmake` + `ninja`

```bash
cd /path/to/Clicker/nordic

# Create and enter build directory
mkdir -p build && cd build

# Configure CMake
cmake -G Ninja -DSDK_ROOT=$HOME/nrf5/nRF5_SDK_17.1.0 ..

# Build firmware
ninja
```

The output binary will be generated at: `build/clicker_remote_nrf52840.hex`.

---

## 4. Flash to Nice!Nano v2 Board

### Flashing via UF2 USB Bootloader

1. Double-tap the **Reset button** on your Nice!Nano v2 board to enter the UF2 bootloader (the LED will pulse and a USB drive named `NICENANO` will appear).
2. Install `uf2conv`:
   ```bash
   pip3 install uf2conv
   ```
3. Convert the `.hex` file to `.uf2`:
   ```bash
   uf2conv _build/nrf52840_xxaa.hex -c -b 0x26000 -o FLASH.UF2
   ```
4. Copy `FLASH.UF2` to the mounted `NICENANO` drive:
   ```bash
   cp FLASH.UF2 /media/$USER/NICENANO/
   ```

### Optional: Flashing via SEGGER J-Link / `nrfjprog`

If you have a SEGGER J-Link debugger attached:
```bash
sudo apt install -y nrf-command-line-tools
make flash SDK_ROOT=$HOME/nrf5/nRF5_SDK_17.1.0
```