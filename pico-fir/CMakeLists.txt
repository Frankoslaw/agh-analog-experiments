cmake_minimum_required(VERSION 3.13)

if(NOT DEFINED ENV{PICO_SDK_PATH})
    message(FATAL_ERROR "Set PICO_SDK_PATH to your Pico SDK directory")
endif()
include($ENV{PICO_SDK_PATH}/external/pico_sdk_import.cmake)

project(pico_fir C CXX ASM)
set(CMAKE_C_STANDARD 11)

pico_sdk_init()

add_executable(pico_fir main.c fir.c)
target_link_libraries(pico_fir pico_stdlib)
pico_enable_stdio_usb(pico_fir 1)
pico_enable_stdio_uart(pico_fir 0)
pico_add_extra_outputs(pico_fir)
