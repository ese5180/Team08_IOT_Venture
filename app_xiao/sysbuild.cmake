# Produces build/usb-upgrade.uf2: MCUboot + the SIGNED app in one file, for
# the first flash by drag-and-drop onto the XIAO's UF2 drive (double-tap reset).
# The per-image zephyr.uf2 files are not enough: the app's is unsigned, so
# MCUboot would refuse to boot it.
#
# The file also blanks 0x77000-0x7a000 (end of slot 0, start of slot 1), where
# MCUboot keeps its swap notes, so leftovers from firmware the board ran
# before aren't mistaken for a pending update. The UF2 bootloader refuses
# writes from 0xea000 up, so slot 1's last page can't be cleared this way.
#
# Adapted from github.com/sperok/xiao-nrf52840-sense-plus (MIT,
# Copyright (c) 2026 Spero Koulouras).

set(usb_upgrade_hex   ${CMAKE_BINARY_DIR}/usb-upgrade.hex)
set(usb_upgrade_uf2   ${CMAKE_BINARY_DIR}/usb-upgrade.uf2)
set(usb_upgrade_blank ${CMAKE_BINARY_DIR}/usb-upgrade-blank.hex)

add_custom_target(usb_upgrade_uf2 ALL
  COMMAND ${PYTHON_EXECUTABLE} ${CMAKE_CURRENT_LIST_DIR}/tools/blank_hex.py
          ${usb_upgrade_blank} 0x77000:0x7a000
  COMMAND ${PYTHON_EXECUTABLE} ${ZEPHYR_BASE}/scripts/build/mergehex.py
          -o ${usb_upgrade_hex}
          ${CMAKE_BINARY_DIR}/mcuboot/zephyr/zephyr.hex
          ${CMAKE_BINARY_DIR}/${DEFAULT_IMAGE}/zephyr/zephyr.signed.hex
          ${usb_upgrade_blank}
  COMMAND ${PYTHON_EXECUTABLE} ${ZEPHYR_BASE}/scripts/build/uf2conv.py
          -c -f 0xada52840 -o ${usb_upgrade_uf2} ${usb_upgrade_hex}
  DEPENDS mcuboot ${DEFAULT_IMAGE}
  COMMENT "Generating usb-upgrade.uf2 (MCUboot + signed app)"
  VERBATIM
)
