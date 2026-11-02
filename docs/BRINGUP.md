# XIAO nRF52840 Sense — Bring-up Checklist

Work through these in order on **each teammate's laptop and board** before building our app. Each step checks one more piece, so when something breaks you know exactly which piece it is. Adapted from the Seeed Studio wiki "XIAO nRF52840(sense) With Zephyr(RTOS)".

**Board target:** `xiao_ble/nrf52840/sense`
**SDK:** nRF Connect SDK **v3.4.x** (course requirement). The Seeed wiki uses a plain upstream Zephyr workspace (`~/zephyrproject`) — the commands are identical, just run them from inside your NCS v3.4.x install so the samples path below resolves (e.g. `cd ~/ncs/v3.4.x/zephyr`, or the nRF Connect terminal in VS Code).

**Flashing pattern (every step):** build → plug in USB-C → **double-tap RST** (a drive named like `XIAO-SENSE` mounts) → `west flash -r uf2` → open serial at 115200.

| OS | Serial port |
|---|---|
| Linux | `screen /dev/ttyACM0 115200` |
| macOS | `screen /dev/tty.usbmodem* 115200` |
| Windows | PuTTY / VS Code serial monitor on the new COMx port |

---

## Step 1 — Toolchain + flashing + serial: `hello_world`

```bash
west build -p always -b xiao_ble/nrf52840/sense samples/hello_world
west flash -r uf2
```

✅ Pass: serial shows `*** Booting ...` then `Hello World! xiao_ble/nrf52840/sense`
❌ No serial output? Re-open the port *after* the board re-enumerates (it resets after flashing).

## Step 2 — GPIO / devicetree: `blinky`

```bash
west build -p always -b xiao_ble/nrf52840/sense samples/basic/blinky
west flash -r uf2
```

✅ Pass: the red LED blinks. (`led0` → P0.26, active-low — our app uses the same alias for its "connected" light.)

## Step 3 — I2C sensor path: on-board IMU

```bash
west build -p always -b xiao_ble/nrf52840/sense samples/sensor/lsm6dsl
west flash -r uf2
```

✅ Pass: accel/gyro values stream; `z ≈ 9.8 m/s²` lying flat.

> 💡 The Sense board already has an IMU (LSM6DS3TR-C, on the internal I2C bus). Our block diagram lists a separate **LIS3DH** accelerometer for inactivity detection — the on-board IMU can do that job, so we can drop the LIS3DH from the diagram and the BOM. Update the README to match.

## Step 4 — BLE radio: `peripheral_hr`

The wiki demos `samples/bluetooth/observer` (scanning). For our product the phone connects *to* the wrap, so the heart-rate peripheral sample is the closer match — and a heart rate is literally one of our signals:

```bash
west build -p always -b xiao_ble/nrf52840/sense samples/bluetooth/peripheral_hr
west flash -r uf2
```

✅ Pass: in **nRF Connect for Mobile** (or nRF Toolbox → Heart Rate), the board shows up as `Zephyr Heartrate Sensor`; connect and you'll see simulated BPM updating.

## Step 5 — Our app (from our repo)

```bash
git clone git@github.com:ese5180/Baremetal.git && cd Baremetal
west build -p always -b xiao_ble/nrf52840/sense app
west flash -r uf2
```

✅ Pass: the board advertises as `CalfWrap`; follow the phone demo in `WIRELESS_DEMO.md`.

---

## Sign-off (needed for the 3.5.2 checkoff: "each member can pull, build, flash")

| Teammate | OS | NCS version | Steps 1–4 | Step 5 (our repo) |
|---|---|---|---|---|
| Amanda | | | ☐ | ☐ |
| Sofia | | | ☐ | ☐ |
| Jiwanshi | | | ☐ | ☐ |

## Before the FOTA section

UF2 flashing only works while the stock Adafruit UF2 bootloader is on the chip. Adding MCUboot (3.5.5) overwrites it, after which you flash over **SWD** (J-Link, or an nRF DK as a programmer, on the XIAO's bottom SWD pads — the Seeed expansion board also has an SWD header and spring contacts). Line up a programmer from Detkin before then. If you ever want UF2 back, it can be restored over SWD.
