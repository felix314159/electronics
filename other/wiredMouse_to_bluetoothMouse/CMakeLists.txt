cmake_minimum_required(VERSION 3.24)
set(PICO_BOARD pico2_w)
if(NOT PICO_SDK_PATH)
    set(PICO_SDK_PATH "$ENV{PICO_SDK_PATH}")
endif()
include("${PICO_SDK_PATH}/pico_sdk_init.cmake")
project(zowie_mouse C CXX ASM)
pico_sdk_init()

# Use the same RP2350 PIO driver and SDK configuration as the tested bridge.
include(FetchContent)
FetchContent_Declare(bridge_driver
    URL https://codeload.github.com/shiomachisoft/pico_usb_ble_hid_bridge/tar.gz/222a89ff8462f551b6d7ba8f809a8ebc9aaf7836
    URL_HASH SHA256=5afac3871a83bb5a5e8560c3e467c672b70a7d3dd2c7f6b4f74372cf46f4d501
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_MakeAvailable(bridge_driver)
set(driver "${bridge_driver_SOURCE_DIR}/src/Pico-PIO-USB/src")

add_executable(zowie_mouse zowie_mouse.c
    "${driver}/pio_usb.c" "${driver}/pio_usb_host.c"
    "${driver}/pio_usb_device.c" "${driver}/usb_crc.c"
    "${PICO_TINYUSB_PATH}/src/portable/raspberrypi/pio_usb/hcd_pio_usb.c")
target_include_directories(zowie_mouse PRIVATE "${driver}" "${bridge_driver_SOURCE_DIR}/src")
target_compile_definitions(zowie_mouse PRIVATE CYW43_LWIP=0 CFG_TUSB_DEBUG=0)
target_link_libraries(zowie_mouse PRIVATE pico_stdlib hardware_dma hardware_pio
    tinyusb_host pico_cyw43_arch_poll pico_btstack_ble pico_btstack_cyw43 pico_btstack_flash_bank)
pico_enable_stdio_uart(zowie_mouse 0)
pico_enable_stdio_usb(zowie_mouse 0)
pico_add_extra_outputs(zowie_mouse)
