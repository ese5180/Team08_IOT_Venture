# Wireless Demo (3.5.2) — BLE Peripheral

Target: **Seeed XIAO nRF52840 Sense** (per the approved BOM), nRF Connect SDK **v3.4.x** (LTS, as required).

> ⚠️ The block diagram / README still says **nRF5340 DK**. The BOM was revised to the XIAO BLE Sense — update the diagram and HRS so they match the hardware you're demoing.

## What it does

The board advertises as **`CalfWrap`** and exposes a custom GATT service. Sensor values are **simulated** for now so the wireless link can be demoed before the MPRLS / MAX30101 drivers exist (those come in the TDD section). A full inflate → hold → deflate cycle runs on the device and streams to the phone.

| Characteristic | UUID | Props | Format |
|---|---|---|---|
| Service | `7f1a0001-8c3e-4b5a-9e21-0c5a1f0b2e01` | — | — |
| Session Data | `7f1a0002-…` | Notify (1 Hz) | `u32 uptime_ms, u16 pressure (0.01 mmHg), u8 pulse_bpm, u8 state, u8 cycle, u8 flags` (10 bytes, LE) |
| Config | `7f1a0003-…` | Read / Write (**encrypted**) | `u8 target_mmHg (10–45), u8 hold_s (5–60), u8 cycles (1–20)` |
| Command | `7f1a0004-…` | Write (**encrypted**) | `0x01` start, `0x00` stop (vents) |

States: `0` idle, `1` inflate, `2` hold, `3` deflate, `4` fault.

### Requirement traceability
- **SERS-01** — config writes with wrong length or out-of-range values are rejected (`Value Not Allowed`), and config can't change mid-session.
- **SERS-02** — writes to Config/Command require an encrypted link, which triggers pairing; bonds persist in flash.
- **SERS-03** — the session and safety limits run on the device; disconnecting the phone does not stop or disable them.
- **SRS-02** — firmware ceiling of 45 mmHg sits below the ~1 psi (~52 mmHg) mechanical relief valve; 20-minute session timeout; "stop" always vents.

## Build & flash (every teammate must do this — required for checkoff)

```bash
# from the repo root, inside your NCS v3.4.x environment
west build -p -b xiao_ble/nrf52840/sense app
```

**Flashing (for now):** double-tap the RST button (a USB drive appears), then:

```bash
west flash -r uf2
```

Logs come out over the XIAO's USB serial port at 115200 (e.g. `screen /dev/ttyACM0 115200` on Linux, `/dev/tty.usbmodem*` on macOS).

New to the board? Do the steps in `BRINGUP.md` first.

## Demo with a phone (nRF Connect for Mobile)

1. Scan → connect to **CalfWrap**. The on-board LED lights on connection.
2. Expand the custom service, enable notifications on `…0002` — packets arrive every second.
3. Write `1E0A03` to Config (`…0003`) → phone prompts to pair → accept. (30 mmHg, 10 s, 3 cycles)
4. Write `01` to Command (`…0004`) → watch pressure ramp / hold / deflate in the notifications.
5. Try `FF0A03` to Config → it's rejected (SERS-01 demo).
6. Disconnect mid-session, reconnect → the cycle kept going (SERS-03 demo).

## Heads-up for the FOTA part (3.5.5)

- **You'll need an SWD programmer.** Adding MCUboot replaces the UF2 bootloader, so after that you flash with `west flash` via a J-Link (or an nRF DK used as a programmer) on the XIAO's bottom SWD pads. Ask Detkin early.
- **External flash is already on the board:** the XIAO nRF52840 Sense has a 2 MB QSPI flash (P25Q16H) — that's where the MCUboot secondary slot goes to satisfy "store the image in external flash."
- **FOTA path:** BLE via MCUmgr SMP (Nordic Dev Academy Exercise 5). This GATT service and the SMP service can coexist on the same connection.
