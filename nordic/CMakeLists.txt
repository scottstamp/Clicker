cmake_minimum_required(VERSION 3.14)

project(clicker_remote_nrf52840 C ASM)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)

# Configure nRF5 SDK Path
if(NOT DEFINED SDK_ROOT)
    set(SDK_ROOT "C:/nRF5_SDK_17.1.0" CACHE PATH "Path to nRF5 SDK v17.1.0")
endif()

# Compiler and MCU definitions
add_compile_definitions(
    NRF52840_XXAA
    SOFTDEVICE_PRESENT
    S140
    NRF_SDH_BLE_TOTAL_LINK_COUNT=1
    BOARD_CUSTOM
)

# Project Sources
set(PROJECT_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/main.c
    ${CMAKE_CURRENT_SOURCE_DIR}/battery_saadc.c
    ${CMAKE_CURRENT_SOURCE_DIR}/button_handler.c
    ${CMAKE_CURRENT_SOURCE_DIR}/ble_hid_remote.c
)

# SDK Sources
set(SDK_SOURCES
    ${SDK_ROOT}/modules/nrfx/mdk/system_nrf52840.c
    ${SDK_ROOT}/components/libraries/util/app_error.c
    ${SDK_ROOT}/components/libraries/util/app_error_handler_gcc.c
    ${SDK_ROOT}/components/libraries/util/app_error_weak.c
    ${SDK_ROOT}/components/libraries/util/app_util_platform.c
    ${SDK_ROOT}/components/libraries/pwr_mgmt/nrf_pwr_mgmt.c
    ${SDK_ROOT}/components/libraries/balloc/nrf_balloc.c
    ${SDK_ROOT}/components/libraries/memobj/nrf_memobj.c
    ${SDK_ROOT}/components/libraries/ringbuf/nrf_ringbuf.c
    ${SDK_ROOT}/components/libraries/atomic/nrf_atomic.c
    ${SDK_ROOT}/components/libraries/timer/app_timer2.c
    ${SDK_ROOT}/components/libraries/timer/drv_rtc.c
    ${SDK_ROOT}/components/softdevice/common/nrf_sdh.c
    ${SDK_ROOT}/components/softdevice/common/nrf_sdh_ble.c
    ${SDK_ROOT}/components/softdevice/common/nrf_sdh_soc.c
    ${SDK_ROOT}/components/ble/common/ble_advdata.c
    ${SDK_ROOT}/components/ble/common/ble_srv_common.c
    ${SDK_ROOT}/components/ble/ble_advertising/ble_advertising.c
    ${SDK_ROOT}/components/ble/nrf_ble_gatt/nrf_ble_gatt.c
    ${SDK_ROOT}/components/ble/nrf_ble_qwr/nrf_ble_qwr.c
    ${SDK_ROOT}/components/ble/ble_services/ble_bas/ble_bas.c
    ${SDK_ROOT}/components/ble/ble_services/ble_dis/ble_dis.c
    ${SDK_ROOT}/components/ble/ble_services/ble_hids/ble_hids.c
    ${SDK_ROOT}/modules/nrfx/drivers/src/nrfx_saadc.c
    ${SDK_ROOT}/modules/nrfx/drivers/src/nrfx_gpiote.c
    ${SDK_ROOT}/modules/nrfx/drivers/src/nrfx_clock.c
)

add_executable(${PROJECT_NAME} ${PROJECT_SOURCES} ${SDK_SOURCES})

target_include_directories(${PROJECT_NAME} PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${SDK_ROOT}/components/ble/nrf_ble_qwr
    ${SDK_ROOT}/components/ble/ble_link_ctx_manager
    ${SDK_ROOT}/components/softdevice/s140/headers
    ${SDK_ROOT}/components/softdevice/s140/headers/nrf52
    ${SDK_ROOT}/components/libraries/util
    ${SDK_ROOT}/components/libraries/balloc
    ${SDK_ROOT}/components/libraries/ringbuf
    ${SDK_ROOT}/components/libraries/log
    ${SDK_ROOT}/components/libraries/log/src
    ${SDK_ROOT}/components/libraries/memobj
    ${SDK_ROOT}/components/libraries/atomic
    ${SDK_ROOT}/components/libraries/atomic_fifo
    ${SDK_ROOT}/components/libraries/atomic_flags
    ${SDK_ROOT}/components/libraries/fds
    ${SDK_ROOT}/components/libraries/fstorage
    ${SDK_ROOT}/components/libraries/sortlist
    ${SDK_ROOT}/components/libraries/pwr_mgmt
    ${SDK_ROOT}/components/libraries/timer
    ${SDK_ROOT}/components/softdevice/common
    ${SDK_ROOT}/components/ble/ble_services/ble_bas
    ${SDK_ROOT}/components/ble/ble_services/ble_dis
    ${SDK_ROOT}/components/ble/ble_services/ble_hids
    ${SDK_ROOT}/components/ble/ble_advertising
    ${SDK_ROOT}/components/ble/common
    ${SDK_ROOT}/components/ble/nrf_ble_gatt
    ${SDK_ROOT}/components/ble/peer_manager
    ${SDK_ROOT}/integration/nrfx
    ${SDK_ROOT}/integration/nrfx/legacy
    ${SDK_ROOT}/modules/nrfx
    ${SDK_ROOT}/modules/nrfx/hal
    ${SDK_ROOT}/modules/nrfx/drivers/include
    ${SDK_ROOT}/modules/nrfx/mdk
    ${SDK_ROOT}/components/libraries/experimental_section_vars
    ${SDK_ROOT}/components/libraries/delay
    ${SDK_ROOT}/components/libraries/scheduler
    ${SDK_ROOT}/components/libraries/mutex
    ${SDK_ROOT}/external/fprintf
    ${SDK_ROOT}/external/segger_rtt
    ${SDK_ROOT}/components/toolchain/cmsis/include
)

target_compile_options(${PROJECT_NAME} PRIVATE
    -mcpu=cortex-m4
    -mthumb
    -mabi=aapcs
    -mfloat-abi=hard
    -mfpu=fpv4-sp-d16
    -Wall
    -O3
)
