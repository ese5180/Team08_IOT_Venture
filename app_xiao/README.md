# Calf Wrap: XIAO nRF52840 Sense build (MCUboot + BLE FOTA)

This folder builds the **same firmware as `app/`** for the XIAO nRF52840 Sense. Source (`app/src`), `app/Kconfig` and `app/prj.conf` are shared, so a feature written once runs on both boards. Only the XIAO-specific parts live here:

| File | What it does |
|---|---|
| `CMakeLists.txt` | Pulls in `app/src/*.c`, `app/prj.conf`, Memfault config |
| `Kconfig` | Sources `app/Kconfig` |
| `app.overlay` + `dts/xiao_mcuboot_partitions.dtsi` | Flash layout (MCUboot, slot 0, slot 1, storage) |
| `sysbuild.conf` | MCUboot on, same signing key as the DK build, swap-using-move |
| `sysbuild/mcuboot.conf` / `.overlay` | Minimal MCUboot (~16.5 KB) and its partition |
| `sysbuild.cmake` + `tools/blank_hex.py` | Builds `build/usb-upgrade.uf2` for the first flash |

No debug probe is needed. MCUboot is chain-loaded by the XIAO's stock Adafruit UF2 bootloader, which is never overwritten, so double-tap reset always gets you back to the USB drive.

## Flash layout

| Address | Size | Contents |
|---|---|---|
| `0x00000` | 4 KB | MBR (UF2 bootloader's, untouched) |
| `0x01000` | 20 KB | MCUboot |
| `0x06000` | 460 KB | Slot 0: running image |
| `0x79000` | 460 KB | Slot 1: OTA download |
| `0xEC000` | 32 KB | Settings storage (BLE bonds) |
| `0xF4000` | 48 KB | Adafruit UF2 bootloader (untouched) |

MCUboot sits where the board's SoftDevice used to be. Zephyr's BLE stack doesn't use it, so the first flash overwrites it. Arduino/CircuitPython firmware won't run on the board afterwards.

## One-time setup

```
cp app/VERSION app_xiao/VERSION
```
Zephyr reads the version from the app folder being built. Bump both VERSION files together, or only this one when testing XIAO OTA.

## Build

From the repo root, in an NCS v3.4.0 terminal:
```
west build -p -b xiao_ble/nrf52840/sense -d build_xiao app_xiao
```
(Sysbuild is on by default. In the VS Code extension, add `app_xiao` as an application and create a build configuration for `xiao_ble/nrf52840/sense`.)

**Check the build log.** After `Generating usb-upgrade.uf2 (MCUboot + signed app)` there should be:
```
Converted to uf2, output size: ..., start address: 0x1000
```
(The app's own `zephyr.uf2` line earlier in the log shows `0x6000`. That's expected too: it's slot 0.)
- If those addresses match, the layout is right.
- If the build log says `Found partition manager static configuration` and the UF2 starts at `0x27000`, NCS is using its old partition manager instead of the layout above. Add `SB_CONFIG_PARTITION_MANAGER=n` to `sysbuild.conf` and rebuild with `-p`.

**Outputs:**

| File | Use |
|---|---|
| `build_xiao/usb-upgrade.uf2` | First flash: MCUboot + signed app |
| `build_xiao/dfu_application.zip` | OTA update package for nRF Connect Device Manager |
| `build_xiao/app_xiao/zephyr/zephyr.signed.bin` | OTA image (alternative to the zip) |

## First flash (USB)

1. Plug the XIAO into USB and **double-tap the reset button**. A drive named `XIAO-SENSE` mounts.
2. Copy `build_xiao/usb-upgrade.uf2` onto the drive. It ejects itself and reboots.
3. Open a serial terminal on the XIAO's USB port (115200). You should see the Calf Wrap boot log, e.g. `Calf Wrap firmware v1.0.0 starting` and `Advertising as "CalfWrap-v1.0.0"`.

## OTA update over BLE (3.5.5 demo)

1. Bump `app_xiao/VERSION` (e.g. 1.0.0 → 1.0.1) and rebuild (no `-p` needed).
2. Open **nRF Connect Device Manager** on the phone (not nRF Connect). Connect to `CalfWrap-v1.0.0` and pair if asked.
3. **Image → Upload** → pick `build_xiao/dfu_application.zip` (or `zephyr.signed.bin`) → mode **Test and Confirm**.
4. After the reset, the device advertises as `CalfWrap-v1.0.1`, and the log shows `New image v1.0.1 confirmed`.

The XIAO's swap is internal flash to internal flash, so the reboot takes a few seconds longer than a normal reset.

## Troubleshooting

- **Board doesn't boot after copying the UF2:** double-tap reset (the UF2 drive always comes back) and check the build log's start address (above).
- **`region 'FLASH' overflowed` / image too large for slot:** the app is over 460 KB. Check the size with `west build -d build_xiao -t rom_report`. First things to trim: `CONFIG_LOG_MODE_MINIMAL=y`, shell features. Larger fix: move slot 1 to the 2 MB QSPI flash (bigger MCUboot, needs a new layout).
- **`mcuboot` partition overflowed:** something re-enabled a peripheral in MCUboot. Check `sysbuild/mcuboot.conf` is being picked up (the build log lists it).
- **Phone won't pair / bonding errors after the first flash:** delete `CalfWrap` from the phone's Bluetooth settings and pair again. The storage partition may still hold bonds from firmware the XIAO ran before.
- **Signing key error:** the key path is `app/keys/calfwrap_signing_key.pem`, the same file the DK build uses.

## Credit

Flash layout, minimal MCUboot config and the UF2 packaging are adapted from [sperok/xiao-nrf52840-sense-plus](https://github.com/sperok/xiao-nrf52840-sense-plus) (MIT, Copyright (c) 2026 Spero Koulouras), which documents this exact flow as verified on hardware with NCS v3.4.2 and UF2 bootloader 0.6.1.
