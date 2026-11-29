cmake_minimum_required(VERSION 3.13)

if (NOT DEFINED PICO_BOARD)
    set(PICO_BOARD pico2_w)
endif()

include(pico_sdk_import.cmake)
project(bluetooth_serial C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
pico_sdk_init()

add_executable(bluetooth_serial main.c command.c)
target_include_directories(bluetooth_serial PRIVATE ${CMAKE_CURRENT_LIST_DIR})
target_compile_definitions(bluetooth_serial PRIVATE CYW43_LWIP=0)
target_link_libraries(bluetooth_serial
    pico_stdlib
    pico_cyw43_arch_poll
    pico_btstack_ble
    pico_btstack_cyw43
)
pico_btstack_make_gatt_header(bluetooth_serial PRIVATE ${CMAKE_CURRENT_LIST_DIR}/uart.gatt)
pico_enable_stdio_usb(bluetooth_serial 1)
pico_enable_stdio_uart(bluetooth_serial 0)
pico_add_extra_outputs(bluetooth_serial)
