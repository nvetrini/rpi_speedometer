# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.20.0)

# Point Kconfig at the application root so custom options
# (DISPLAY_ENABLED, SD_CARD_ENABLED, BATTERY_ENABLED, APP_SIMULATION)
# are defined.
set(KCONFIG_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../../Kconfig)
set(APPLICATION_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../..)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(sim_shell_test)

# Build the full application so the pytest harness can interact with it
# via the serial shell on native_sim.
target_sources(app PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src/main.c
    ${APPLICATION_ROOT}/src/app.c
    ${APPLICATION_ROOT}/src/wheel_sensor.c
    ${APPLICATION_ROOT}/src/button.c
    ${APPLICATION_ROOT}/src/speed_calculator.c
    ${APPLICATION_ROOT}/src/display_output.c
    ${APPLICATION_ROOT}/src/console_output.c
    ${APPLICATION_ROOT}/src/storage.c
    ${APPLICATION_ROOT}/src/battery.c
    ${APPLICATION_ROOT}/src/sim_shell.c
)

target_include_directories(app PRIVATE
    ${APPLICATION_ROOT}/include
    ${APPLICATION_ROOT}/src
)
