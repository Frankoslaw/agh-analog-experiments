cmake_minimum_required(VERSION 3.13)

if(NOT DEFINED ENV{PICO_SDK_PATH})
    message(FATAL_ERROR "Set PICO_SDK_PATH to your Pico SDK directory")
endif()
include($ENV{PICO_SDK_PATH}/external/pico_sdk_import.cmake)

project(pico_iq_demod C CXX ASM)
set(CMAKE_C_STANDARD 11)

pico_sdk_init()

if(PICO_PLATFORM STREQUAL "rp2040")
    set(CORE_ZIG_CPU cortex_m0plus)
elseif(PICO_PLATFORM MATCHES "^rp2350-arm")
    set(CORE_ZIG_CPU cortex_m33)
else()
    message(FATAL_ERROR "Unsupported Pico platform for Zig dsp-core: ${PICO_PLATFORM}")
endif()

find_program(ZIG_EXECUTABLE zig REQUIRED)
set(CORE_LIB_DIR ${CMAKE_CURRENT_LIST_DIR}/../dsp-core)
set(CORE_ARCHIVE ${CMAKE_CURRENT_BINARY_DIR}/libdsp_core.a)
add_custom_command(
    OUTPUT ${CORE_ARCHIVE}
    COMMAND ${ZIG_EXECUTABLE} build-lib ${CORE_LIB_DIR}/lib.zig
            -target thumb-freestanding-eabi -mcpu ${CORE_ZIG_CPU}
            -O ReleaseSmall -static -femit-bin=${CORE_ARCHIVE}
            --cache-dir ${CMAKE_CURRENT_BINARY_DIR}/zig-cache
            --global-cache-dir ${CMAKE_CURRENT_BINARY_DIR}/zig-global-cache
    DEPENDS ${CORE_LIB_DIR}/lib.zig ${CORE_LIB_DIR}/fir.zig
            ${CORE_LIB_DIR}/message.zig ${CORE_LIB_DIR}/demod.zig
    VERBATIM
)
add_custom_target(dsp_core_archive DEPENDS ${CORE_ARCHIVE})
add_library(dsp_core STATIC IMPORTED GLOBAL)
set_target_properties(dsp_core PROPERTIES IMPORTED_LOCATION ${CORE_ARCHIVE})
add_dependencies(dsp_core dsp_core_archive)

add_executable(pico_iq_demod pico_platform.c)
target_include_directories(pico_iq_demod PRIVATE ${CORE_LIB_DIR})
target_link_libraries(pico_iq_demod pico_stdlib dsp_core)
pico_enable_stdio_usb(pico_iq_demod 1)
pico_enable_stdio_uart(pico_iq_demod 0)
pico_add_extra_outputs(pico_iq_demod)
