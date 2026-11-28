cmake_minimum_required(VERSION 3.13)

if (NOT DEFINED PICO_BOARD)
    set(PICO_BOARD pico2_w)
endif()

include(pico_sdk_import.cmake)
project(wifi_direct_uart C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
pico_sdk_init()

add_executable(wifi_direct_uart main.c command.c dhcp_server.c)
target_include_directories(wifi_direct_uart PRIVATE ${CMAKE_CURRENT_LIST_DIR})
target_link_libraries(wifi_direct_uart
    pico_stdlib
    pico_cyw43_arch_lwip_poll
)
pico_enable_stdio_usb(wifi_direct_uart 1)
pico_enable_stdio_uart(wifi_direct_uart 0)
pico_add_extra_outputs(wifi_direct_uart)
