cmake_minimum_required(VERSION 3.13)

if (NOT DEFINED PICO_BOARD)
    set(PICO_BOARD pico2_w)
endif()

include(pico_sdk_import.cmake)
project(bluetooth_uart C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
pico_sdk_init()

add_executable(bluetooth_uart main.c command.c)
target_include_directories(bluetooth_uart PRIVATE ${CMAKE_CURRENT_LIST_DIR})
target_compile_definitions(bluetooth_uart PRIVATE CYW43_LWIP=0)
target_link_libraries(bluetooth_uart
    pico_stdlib
    pico_cyw43_arch_poll
    pico_btstack_ble
    pico_btstack_cyw43
)
pico_btstack_make_gatt_header(bluetooth_uart PRIVATE ${CMAKE_CURRENT_LIST_DIR}/uart.gatt)
pico_enable_stdio_usb(bluetooth_uart 1)
pico_enable_stdio_uart(bluetooth_uart 0)
pico_add_extra_outputs(bluetooth_uart)
