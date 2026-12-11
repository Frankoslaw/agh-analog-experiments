cmake_minimum_required(VERSION 3.13)

if(NOT DEFINED ENV{PICO_SDK_PATH})
    message(FATAL_ERROR "Set PICO_SDK_PATH to your Pico SDK directory")
endif()
include($ENV{PICO_SDK_PATH}/external/pico_sdk_import.cmake)

project(pico_iq_demod C CXX ASM)
set(CMAKE_C_STANDARD 11)

pico_sdk_init()

add_executable(pico_iq_demod
    main.c
    ${CMAKE_CURRENT_LIST_DIR}/../pico-fir/fir.c
)
target_include_directories(pico_iq_demod PRIVATE ${CMAKE_CURRENT_LIST_DIR}/../pico-fir)
target_link_libraries(pico_iq_demod pico_stdlib)
pico_enable_stdio_usb(pico_iq_demod 1)
pico_enable_stdio_uart(pico_iq_demod 0)
pico_add_extra_outputs(pico_iq_demod)
