# ESP-IDF project file. PlatformIO drives the build, but ESP-IDF (with Arduino as
# a component) needs this to configure components and generate sdkconfig.
cmake_minimum_required(VERSION 3.16.0)

set(PROJECT_VER "1.0")
set(PROJECT_VER_NUMBER 1)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)

# One component lockfile per chip, so building for one target does not rewrite
# the lock used by the others (dependencies.lock.esp32, .esp32c6, .esp32h2).
# IDF_TARGET is resolved by project.cmake, so this must come after the include.
idf_build_set_property(DEPENDENCIES_LOCK "${CMAKE_CURRENT_LIST_DIR}/dependencies.lock.${IDF_TARGET}")

project(smart-fan)

# CHIP_HAVE_CONFIG_H makes the CHIP headers include the ESP32 platform config.
# Without it, code that includes Matter headers fails with errors such as
# "CHIP_DEVICE_CONFIG_MAX_DISCOVERED_IP_ADDRESSES was not declared".
idf_build_set_property(CXX_COMPILE_OPTIONS "-std=gnu++2a;-Os;-DCHIP_HAVE_CONFIG_H" APPEND)
idf_build_set_property(C_COMPILE_OPTIONS "-Os" APPEND)
idf_build_set_property(COMPILE_OPTIONS "-Wno-format-nonliteral;-Wno-format-security" APPEND)
