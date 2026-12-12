cmake_minimum_required(VERSION 3.13)
include(pico_sdk_import.cmake)

project(gy91 C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

pico_sdk_init()

get_filename_component(PICOLIB_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)

add_library(gy_91_giroscope STATIC
    ${PICOLIB_ROOT}/lib/gy_91/gy_91.cpp
)
target_include_directories(gy_91_giroscope PUBLIC ${PICOLIB_ROOT})
target_link_libraries(gy_91_giroscope
    PUBLIC
        hardware_gpio
        hardware_i2c
        pico_stdlib
)

add_executable(gy91 main.cpp)

target_link_libraries(gy91
    gy_91_giroscope
    pico_stdlib
)

pico_enable_stdio_usb(gy91 1)
pico_enable_stdio_uart(gy91 0)

pico_add_extra_outputs(gy91)
