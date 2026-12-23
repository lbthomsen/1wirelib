# 1-Wire and DS18B20 library
#
# Plain C, no platform dependencies, so it can be used from any CMake
# project (Pico SDK, STM32 CMake, ...) with add_subdirectory().

add_library(onewire STATIC
    onewire.c
    ds18b20.c
)

target_include_directories(onewire PUBLIC ${CMAKE_CURRENT_LIST_DIR})
