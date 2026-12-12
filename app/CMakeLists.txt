cmake_minimum_required(VERSION 3.20.0)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(calf_wrap)

target_sources(app PRIVATE
  src/main.c
  src/fleet.c
  src/pneumatics.c
  src/mprls.c
  src/mprls_proto.c
  src/ppg_task.c
  src/max32664_hub.c
  src/max32664_proto.c
)

# Memfault user config: our custom metrics, trace reasons and platform overrides
zephyr_include_directories(memfault_config)