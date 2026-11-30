# Calf Wrap firmware - XIAO nRF52840 Sense build.
#
# The source, Kconfig and prj.conf are SHARED with ../app (the nRF7002 DK
# build), so features only have to be written once. This folder only holds
# what is different on the XIAO: the flash layout, MCUboot setup and the
# first-flash UF2 file.
cmake_minimum_required(VERSION 3.20.0)

set(SHARED_APP_DIR ${CMAKE_CURRENT_LIST_DIR}/../app)

if(NOT DEFINED BOARD)
  set(BOARD xiao_ble/nrf52840/sense)
endif()

# Same Kconfig settings as the DK build
set(CONF_FILE ${SHARED_APP_DIR}/prj.conf)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(calf_wrap_xiao)

# Every .c file in app/src (main.c, fleet.c, and anything added later)
file(GLOB app_sources ${SHARED_APP_DIR}/src/*.c)
target_sources(app PRIVATE ${app_sources})
target_include_directories(app PRIVATE ${SHARED_APP_DIR}/src)

# Memfault custom metrics / trace reasons (memfault_config/*.def).
# Compare with app/CMakeLists.txt: anything else it adds belongs here too.
if(EXISTS ${SHARED_APP_DIR}/memfault_config)
  zephyr_include_directories(${SHARED_APP_DIR}/memfault_config)
endif()
