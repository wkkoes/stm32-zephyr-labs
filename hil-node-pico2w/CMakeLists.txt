cmake_minimum_required(VERSION 3.13)

set(PICO_BOARD pico2_w)
include(pico_sdk_import.cmake)

project(hil_node_pico2w C CXX ASM)
set(CMAKE_C_STANDARD 11)

pico_sdk_init()

add_executable(hil_node_pico2w
    src/main.c
    third_party/can2040/src/can2040.c
)

target_include_directories(hil_node_pico2w PRIVATE
    third_party/can2040/src
)

target_link_libraries(hil_node_pico2w
    pico_stdlib
    hardware_pio
    hardware_irq
    hardware_clocks
    cmsis_core
)

# Logi (printf) po kablu USB Pico zamiast UART
pico_enable_stdio_usb(hil_node_pico2w 1)
pico_enable_stdio_uart(hil_node_pico2w 0)

pico_add_extra_outputs(hil_node_pico2w)
