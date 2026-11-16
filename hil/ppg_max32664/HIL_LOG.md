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
| 13 | 2026-11-16 | LP setup | PPK2 ampere-meter in series with the sensor supply (DK VDD → VIN, VOUT → sensor, only path). First 3 s reading. | Steady 9.5 mA avg (median 9.2 mA), as predicted. **Unexpected:** ~7 ms inrush up to 1.2 A when the PPK2 closed its switch; the DK reset (UART dropped, uptime restarted). When the script exited, the PPK2 opened the switch: sensor unpowered, bus 0.04 V, firmware retried hub init with -116 (timeout) as designed. | STOP, reported to team. Mitigation: switch on once per session, settle 8 s, then record. |
| 14 | 2026-11-16 | LP baseline | Baseline (continuous) build, PPK2 in series, 8 s settle + 30 s record, finger on. | (a) PPK2 data invalid: avg 6.5 A, peak 22 A (beyond the PPK2's range). First ~9 ms were 8–9 mA, then garbage: the Python read loop got ~19 of 100 kS/s, and dropped bytes break the 4-byte sample framing. (b) Hub never started: every `02 00` read returned status 0xFF for 30 s; firmware kept retrying. Without the PPK2 in line the hub always started. | FAIL. Reader switched to `PPK2_MP` (background thread). Hub issue reported to team. |
| 15 | 2026-11-16 | LP diagnostic | Fixed PPK2 reader (`PPK2_MP`), 15 s: PPK2 current + Saleae analog SDA/SCL + UART, no finger. | PPK2 now 100 kS/s valid: 14.4 mA steady after config (avg 13.8, p99 93 mA, peak 251 mA). UART: hub reached app mode and `configBpm` succeeded, then failed 6 ms after the LEDs turned on (`00 00` → 0xFF, then read -5) and never recovered. Saleae (bus idle level = sensor rail, since its pull-ups go to it): 1.78 V on 100 ms averages, but **short dips down to 1.647 V**, below the 1.7 V minimum, with no I2C activity nearby. | Root cause: series PPK2 shunt drop on a marginal 1.8 V rail during LED pulses. Plus firmware configured the hub only ~0.25 s after its power-up (library waits 1 s). Fix 1 (done): 1 s boot wait. Fix 2 (team decision): PPK2 source mode at 1.8 V. |
| 16 | 2026-11-16 | LP baseline | PPK2 source mode 1.8 V (VIN disconnected). Safety check 2.5 s, then 10 s settle + 30 s record, finger on. | Check: rail 1.789 V median, 1.886 V max. DK **no longer resets** at power-on. Hub up after one retry, no I2C errors for the whole run. Current avg 20.9 mA, median 8.2 mA, p99 184 mA, peak 195 mA. But the algorithm stayed in state 1 (not ready) for 9 s, then state 2 (object, not finger) for 27 s: **no valid BPM**. AGC drove the LEDs to maximum. | PARTIAL: power data valid, finger not recognized. |
| 17 | 2026-11-16 | LP baseline | Re-run, finger on. | The DK dropped off USB at the start (J-Link gone, no serial), so the firmware never configured the hub. PPK2 still recorded 30 s: **7.9 mA avg, 7.6 mA median, 40 mA peak**, the hub's own current while powered but unconfigured (LEDs off). | INVALID as baseline. Useful: hub idle floor ≈ 7.6 mA. |
| 18 | 2026-11-16 | LP baseline | Re-run after reseating DK USB. Baseline (continuous) build, source mode 1.8 V, finger on 30 s, then no finger 10 s. | Finger: avg **20.5 mA**, median 8.2, peak 193 mA; HR 59–61 BPM, conf 89–97 %. Saleae: 1,910 reads, 0 non-zero status, 0 NACKs. No finger: avg **8.75 mA**. | PASS (baseline) |
| 19 | 2026-11-16 | LP optimized | Low-power build (15 s window / 60 s), finger on, 125 s recording. | Window on: 17.5 mA; off: 7.64 mA. One full period with a valid reading (56.6 BPM, conf 95 %): **10.2 mA avg, −50.4 %** vs baseline. No I2C errors while powered (errors only before power-on and after the PPK2 switched off). ztest 7/7. | PASS |
| 20 | 2026-11-16 | 1 (regression) | Sensor back on DK VDD (no PPK2), continuous build, after a full chip erase and reflash. | Serial: the hub crashed within ~6 ms of the LEDs turning on (`00 00` → 0xFF, then write NACK -5) and the firmware's restart loop kicked in; with a finger on, the hub stayed at 0xFF for ~40 s. Saleae analog (bus idle level = sensor rail): 1.781 V idle, **dips to 1.665 V** during LED pulses, below the hub's 1.7 V minimum. With a finger, AGC drives the LED pulses up (~190 mA measured in iteration 16). | FAIL: 1.8 V rail too weak for AGC LED current. |
| 21 | 2026-11-16 | 1 (fix attempt) | RST soldered and wired to P1.11 (MFIO still not wired). `CONFIG_MAX32664_HW_RESET=y`: 10 ms RESET pulse at start-up and on every hub restart. `CONFIG_MAX32664_LED_PA=0x1F`: AGC off, LED1/LED2 fixed at ~6.2 mA via hub register writes (`40 03 0C/0D 1F`). | Hub reset → application mode at 1.37 s; LED PA read back as 0x1F; 2+ min with no errors and no finger. With a finger placed, the team's serial log still showed 0xFF from the hub, also right after a hardware reset. | PARTIAL / open. Suspects: finger touching exposed pads or the new RST joint; MFIO floating during reset (wire MFIO → P1.10). Board handed to a teammate, not re-tested. |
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
- The 20 s analog capture behind iteration 15 (`diag_poweron_bus.sal`, 30 MB) is kept off the repo to keep evidence small; its result (sensor rail dips to 1.647 V) is recorded above.
