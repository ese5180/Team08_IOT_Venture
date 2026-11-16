# HIL Log: MAX32664 PPG bring-up

Board: nRF7002 DK (PCA10143, J-Link 1050758927), target `nrf7002dk/nrf5340/cpuapp`, NCS v3.4.0.
Logic analyzer: Saleae Logic 8 (D10922AE7BA96287), Logic 2 v2.4.48.

| # | Date | Step | Change | Measured | Result |
|---|---|---|---|---|---|
| 1 | 2026-11-16 | 0 | First flash: toggle MFIO (P1.10) at 1 kHz with `k_busy_wait(500)` | Saleae: 0 edges on CH0–CH7 in 1 s (all low). Over J-Link: CPU is running in the toggle loop (PC inside `k_busy_wait`, LR in `main`). P1 `DIR`=0x400, `PIN_CNF[10]`=0x3 (output), `OUT` bit 10 toggles between reads. | FAIL (measurement side). The firmware drives the pin; the Saleae is not seeing it. Suspect probe/ground wiring. |

## Notes

- On the nRF5340, the GPIO registers are `OUT`=+0x004, `DIR`=+0x014 and `PIN_CNF[n]`=+0x200+4n from the port base (P1 = 0x50842800). This differs from the nRF52 layout (`OUT`=+0x504).
- P1.04 and P1.05 (Arduino D2/D3) are owned by the network core on the nRF7002 DK (`nrf-gpio-forwarder`), so MFIO and RESET use P1.10 and P1.11 (D8/D9) instead.

## Iterations (continued)

| # | Date | Step | Change | Measured | Result |
|---|---|---|---|---|---|
| 2 | 2026-11-16 | 0 | (none) | The team chose to wire only SDA/SCL for now; MFIO/RESET are not connected, so the Step 0 Saleae check is deferred. The firmware side was verified over J-Link in iteration 1. | DEFERRED |
| 3 | 2026-11-16 | 1 (no sensor) | Analog idle check, sensor unplugged, step-0 firmware | Saleae analog CH0/CH1 idle at 0.03 V: no pull-ups on the bus, as expected with no sensor. | INFO |
| 4 | 2026-11-16 | 1 (no sensor) | `i2c1` @ 100 kHz; write `0x02 0x00` (read device mode) to 0x55 every 100 ms. Test-only build with nRF internal pull-ups (`bus_test_pullups.overlay`). | Bus idle-high 1.77 V (nRF7002 DK I/O rail = 1.8 V). I2C decode: write to 0x55, NACK, STOP, 10× per s (period 100.3 ms). SCL 100.0 kHz (9.9–10.1 µs per clock). SCL rise 30–70 %: 1.2 µs median (10 MS/s analog), slightly above the 1.0 µs Standard-mode limit, which is expected with the weak (~13 kΩ) internal pull-ups. UART (VCOM1): `no response from 0x55 (err -5)` each poll. | PASS for the bus-side checks. ACK cannot be tested without the sensor. |
| 5 | 2026-11-16 | 1 (sensor) | Sensor connected (SDA/SCL, powered from the DK at ~1.8 V; team checked the datasheet: 1.7–3.0 V). Voltage check first, still on the bus-test build. | SDA/SCL idle at 1.79 V (sensor pull-ups go to the DK's 1.8 V rail). Safe for the nRF. | PASS (safe to proceed) |
| 6 | 2026-11-16 | 1 + 2 (sensor) | Normal build: nRF internal pull-ups OFF, sensor pull-ups only. Same `0x02 0x00` read-device-mode poll. | 2 s capture: 19 writes + 18 reads, **0 address NACKs**. Write `55W 02 00` all ACKed; every read `55R 00 00` = status 0x00 (success), mode 0x00 (**application mode**). Write→read delay 6.47 ms (≥ 6 ms command delay). SCL 100.0 kHz. Idle 1.79 V. UART: `status 0x00 mode 0x00` on every poll. | PASS: 0x55 ACKs; hub in application mode. RESET/MFIO are not wired; the hub booted into app mode by itself at power-up, so the RESET-pulse criterion is not tested yet. |
| 7 | 2026-11-16 | 2 + 3 | Driver `max32664_hub.c/.h` (port of SparkFun configBpm/readBpm) + pure parser `max32664_proto.c/.h`; Kconfig poll period 40 ms; HW reset off (RESET/MFIO not wired). | UART: app mode 256 ms after nRF reset (hub already powered), hub firmware **10.1.0**, algorithm started, `finger: no  HR ---` with no finger. | PASS |
| 8 | 2026-11-16 | 3 (REQ-02, REQ-05) | 60 s Saleae run, no finger. | 8,981 transactions: 4,490 reads, **0 non-zero status bytes**, 0 NACKs. Poll period 40.06 ms mean (39.18–41.05 ms). FIFO: 1 sample per poll (6 polls drained 2). Hub-status data byte reads 0x08 (bit 3 = data ready); bit 0 (sensor comm error) never set. | PASS REQ-PPG-02, REQ-PPG-05 |
| 9 | 2026-11-16 | 3 (ztest) | `tests/` suite for the parser and status handling on qemu_cortex_m3. | 7/7 tests pass. | PASS |
| 10 | 2026-11-16 | 3 (REQ-03/04) | First finger test | No UART, no I2C for 45 s. J-Link halt: CPU idle, `main` had returned. The DK then dropped off USB twice during flashing. | FAIL: USB connection unstable; firmware gave up after a failed start-up |
| 11 | 2026-11-16 | 3 | `main.c`: retry hub start every 1 s; restart hub after 10 consecutive poll errors. USB reseated directly to the Mac. | Flash OK, boots normally. | PASS |
| 12 | 2026-11-16 | 3 (REQ-03/04) | Finger test, 45 s, serial + Saleae | Finger detected with valid BPM at 6.9 s after reset (58.5 BPM). Steady 57.3–59.8 BPM, conf 99 %, SpO2 98.2–99.1 %. Finger removed at ~54.5 s: next sample invalid, `finger: no` at 55.1 s. Saleae: 2,988 reads, 0 non-zero status, 0 NACKs, poll 40.10 ms. Decoded read `00 02 56 63 03 DA 03` matches UART. | PASS. Reference from the tester's phone/watch: ~58–60 BPM, matching. |
Evidence: `evidence/step1_bustest.sal`, `evidence/step1_bustest_i2c.csv` (ASCII radix: `U` = 0x55), `evidence/step1_bustest_scl_analog_10MSps.sal`; with sensor: `evidence/step1_sensor_voltage_check.sal`, `evidence/step1_sensor.sal`, `evidence/step1_sensor_i2c.csv` (hex).
`evidence/step0_mfio_1khz.sal` is the empty capture from iteration 1 (probe not on P1.10).

## Sensor voltage on the nRF7002 DK (resolved)

Resolved in iteration 5: the sensor is powered from the DK at ~1.8 V (within its 1.7–3.0 V range per the team's datasheet check), so its pull-ups sit at 1.79 V. The note below applied only to a 3.3 V supply.

### Original concern

The nRF7002 DK I/O rail measures 1.77 V. The SparkFun SEN-15219 pull-ups go to its own 3V3 input. Connecting the sensor as-is would pull SDA/SCL to about 3.3 V on 1.8 V nRF pins, which is above the nRF5340's absolute maximum (VDD + 0.3 V). This needs a team decision before the sensor goes on the bus: an I2C level shifter (1.8 V to 3.3 V), or use the nRF5340 DK (3.0 V I/O).

## Console

The Zephyr console comes out on the **second** VCOM port (`/dev/tty.usbmodem…3`), 115200 baud.

## Corrections

- The Step 1 test firmware waited 6 ms between command and read, and its comment called that the SparkFun `CMD_DELAY`. The library actually uses **2 ms** (`CMD_DELAY 2`; enable commands use 45 ms). 6 ms was simply longer than needed. The driver uses the library values.
- REQ-PPG-01 is measured from nRF reset. The hub stays powered across an nRF reset, so a true power-up measurement needs a power cycle of the whole setup.
