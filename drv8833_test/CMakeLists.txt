# DRV8833 motor-driver bench test (pump + valve) for the nRF7002 DK.
cmake_minimum_required(VERSION 3.20.0)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(drv8833_test)

target_sources(app PRIVATE src/main.c)
