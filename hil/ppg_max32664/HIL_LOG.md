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

Evidence: `evidence/step1_bustest.sal`, `evidence/step1_bustest_i2c.csv`, `evidence/step1_bustest_scl_analog_10MSps.sal`.
`evidence/step0_mfio_1khz.sal` is the empty capture from iteration 1 (probe not on P1.10).

## Open issue: sensor voltage on the nRF7002 DK

The nRF7002 DK I/O rail measures 1.77 V. The SparkFun SEN-15219 pull-ups go to its own 3V3 input. Connecting the sensor as-is would pull SDA/SCL to about 3.3 V on 1.8 V nRF pins, which is above the nRF5340's absolute maximum (VDD + 0.3 V). This needs a team decision before the sensor goes on the bus: an I2C level shifter (1.8 V to 3.3 V), or use the nRF5340 DK (3.0 V I/O).

## Console

The Zephyr console comes out on the **second** VCOM port (`/dev/tty.usbmodem…3`), 115200 baud.
