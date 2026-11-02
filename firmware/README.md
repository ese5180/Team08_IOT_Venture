# SmartCalf firmware

## Environment
- nRF Connect SDK and toolchain: v3.4.0
- Board: xiao_ble/nrf52840/sense
- SDK remains outside this repository; no SDK submodules.

## Features
- BLE device name: SmartCalf
- Custom read/notify characteristic for onboard accelerometer data.
- Payload acceleration units: mm/s^2.
- MCUmgr/SMP over BLE for firmware updates.
- MCUboot with ECDSA-P256 signatures.
- Secondary update slot in onboard external QSPI flash.
- Offset swap with test/confirmation support.

## Memory map
- Internal 0x00000–0x1ffff: MCUboot reservation, 128 KiB.
- Internal 0x20000–0xfffff: primary slot, 896 KiB.
- External 0x00000–0xe0fff: secondary slot, 900 KiB.
- Reservations are not measured executable sizes.

## Build
Run from the repository root in the v3.4.0 SDK terminal:

bash firmware/build.sh

Initial installation requires a compatible SWD programming route.
This layout replaces the factory USB UF2 boot arrangement.
Do not install it by copying an application UF2 to the factory drive.

## BLE inspection
Use nRF Connect for Mobile to connect to SmartCalf.
Read or subscribe to characteristic:
79f10002-7465-616d-3038-736d61727401

Use nRF Connect Device Manager for the SMP firmware update service.
If notifications do not appear, negotiate a larger MTU or read the value.

## Signing
The private key is generated locally under firmware/keys and ignored by Git.
All team devices must trust the same public key for shared updates.
Back up the private key securely and share it with teammates securely.
Do not regenerate the key when making firmware version 2.

## FOTA demonstration
1. Initially install MCUboot and version 1 using SWD.
2. Verify BLE accelerometer data and flash=OK.
3. Increment VERSION and change SAMPLE_INTERVAL_MS to 200.
4. Rebuild without changing the signing key or partition map.
5. Transfer the application's zephyr.signed.bin to the phone.
6. Upload using Device Manager and select Test & Confirm.
7. Verify version, changed LED timing, and continued IMU operation.

The application does not automatically confirm a test image.
An unconfirmed test image is eligible for rollback on a subsequent reset.
There is no watchdog or automatic faulty-firmware reset in this starter.

## Remaining hardware validation
- Compile and inspect generated partitions/configurations.
- Verify flash erase/write/read behavior in a reserved test area.
- Test valid-key, wrong-key, interrupted-transfer and rollback cases.
- Record actual bootloader/application sizes from build reports.
- Confirm each teammate can clone, build and flash.
- Actuators are not controlled by this application.

This is a classroom prototype. BLE management transport is not configured
for authenticated pairing; image signature checking is a separate feature.
