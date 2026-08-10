@echo off
rem Automated Build, 1200bps DFU Reset, & Flash Script
set COM_PORT=COM8

echo [1/3] Building Zephyr Firmware for Nice!Nano...
west build -b adafruit_feather_nrf52840

if %ERRORLEVEL% EQU 0 (
    echo.
    echo [2/3] Triggering 1200bps DFU Reset on %COM_PORT%...
    powershell -Command "$p = New-Object System.IO.Ports.SerialPort '%COM_PORT%', 1200; try { $p.Open(); Start-Sleep -m 100; $p.Close() } catch {}"
    
    echo Waiting for DFU bootloader to enumerate...
    timeout /t 2 /nobreak > NUL

    echo.
    echo [3/3] Uploading Firmware to Board...
    C:\Users\Scott\.platformio\packages\framework-arduinoadafruitnrf52\tools\adafruit-nrfutil\win32\adafruit-nrfutil.exe dfu genpkg --dev-type 0x0052 --application build\barebones\zephyr\zephyr.hex dfu-package.zip
    C:\Users\Scott\.platformio\packages\framework-arduinoadafruitnrf52\tools\adafruit-nrfutil\win32\adafruit-nrfutil.exe dfu serial -pkg dfu-package.zip -p %COM_PORT% -b 115200
    echo.
    echo Done!
) else (
    echo Build failed.
)
