# ztest suite for the pure MAX32664 protocol logic (no hardware).
#   west build -b qemu_cortex_m3 hil/ppg_max32664/tests -t run
cmake_minimum_required(VERSION 3.20.0)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(max32664_proto_test)

target_include_directories(app PRIVATE ../src)
target_sources(app PRIVATE src/test_proto.c ../src/max32664_proto.c)
