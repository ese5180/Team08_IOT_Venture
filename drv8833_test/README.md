# DRV8833 bench test (pump + valve)

Standalone Zephyr app that drives the Adafruit DRV8833 breakout from the nRF7002 DK through a TXB0104 level shifter. It's a separate app so the motor driver can be tested without BLE, MCUboot or Memfault. Once it works, the same overlay nodes and pin logic move into `app/`.

## Wiring

| From | Through | To | Signal |
|---|---|---|---|
| DK P1.13 (D11) | TXB0104 A1 → B1 | DRV8833 JP5 pin 8 (AIN1) | pump PWM |
| DK P1.14 (D12) | TXB0104 A2 → B2 | DRV8833 JP5 pin 4 (BIN1) | valve |
| DK P1.15 (D13) | TXB0104 A3 → B3 | DRV8833 JP5 pin 6 (SLEEP) | driver enable |
| DK P0.04 (A0) | direct (open drain) | DRV8833 JP5 pin 3 (NFAULT) | fault |
| DK VDD (1.8 V) | | TXB0104 VCCA and OE | |
| 5 V supply | | TXB0104 VCCB | |
| 5 V supply (+/−) | | DRV8833 J1 terminal block, 100 µF across it | motor power |
| GND | | DK GND, TXB0104 GND, A4, DRV8833 JP5 pin 2, supply − | common ground |

- 100 kΩ from each of TXB0104 A1, A2 and A3 to GND (pull-downs, keep everything off during reset).
- Leave JP5 pin 1 (VMOTOR), pin 5 (BIN2) and pin 7 (AIN2) unconnected.
- JP2 = pump (bridge A), JP3 = valve (bridge B).

## Build and flash

From the repo root, with the NCS v3.4.0 environment loaded:

```
west build -b nrf7002dk/nrf5340/cpuapp --no-sysbuild -d build_motor hil/drv8833_test
west flash -d build_motor
```

Open the DK's serial port at 115200 baud (same port as the PPG HIL console). You should see:

```
DRV8833 test ready: everything off. Type 'motor help'.
Pump PWM period 50000 ns (20 kHz)
```

Note: this replaces the firmware on the DK. Flash `app/` again afterwards to go back to the main application.

## Commands

| Command | Does |
|---|---|
| `motor wake` | SLEEP high: driver on (outputs still off) |
| `motor valve on` / `off` | BIN1 high/low → JP3 |
| `motor pump 50` | AIN1 PWM at 50 % → JP2. Auto-off after 10 s |
| `motor status` | Driver, valve, pump duty, NFAULT |
| `motor stop` | Everything off. **Button 1** on the DK does the same |
| `motor seq` | Guided test, holds each step 5 s so you can measure (`motor seq 8` for 8 s) |

## Where to probe

**Inputs: the level-shift chain (power on, nothing connected to JP2/JP3).** Put the multimeter's black lead on GND.

| Probe | `motor wake` + `motor valve on` + `motor pump 100` | All off |
|---|---|---|
| DK P1.13 / TXB A1 | ~1.8 V | 0 V |
| TXB B1 / DRV AIN1 | ~5 V | 0 V |
| DK P1.14 / TXB A2 | ~1.8 V | 0 V |
| TXB B2 / DRV BIN1 | ~5 V | 0 V |
| DK P1.15 / TXB A3 | ~1.8 V | 0 V |
| TXB B3 / DRV SLEEP | ~5 V | 0 V |
| DRV NFAULT | ~1.8 V (no fault) | ~1.8 V |

If an A pin is right but its B pin isn't, the problem is the shifter (VCCB, OE, GND). If the A pin is wrong, it's the DK wiring or the firmware.

**Outputs: across the two screw terminals (red lead on one, black on the other).**

| Probe | Expected |
|---|---|
| JP3 (valve), valve on | ~5 V |
| JP2 (pump), pump 100 % | ~5 V |
| JP2 (pump), pump 50 % | ~2.5 V average, **only with a load** |

With nothing connected, the DRV8833 leaves its outputs floating during the "off" part of each PWM cycle, so the meter reads nonsense at partial duty. 0 % and 100 % read fine without a load. For partial duty, put a **1 kΩ resistor across JP2** as a dummy load (5 mA), or connect the pump.

**Saleae (optional):** digital channels on P1.13 and TXB B1 show the 20 kHz PWM at 1.8 V and 5 V. The duty you set should match the measured duty.

## Test order

1. **No load.** `motor seq` and check each step with the multimeter.
2. **Valve on JP3.** `motor wake`, then `motor valve on` / `off`. It should click both times.
3. **Pump on JP2, outlet open to air.** `motor wake`, then `motor pump 30`, `60`, `100` for a few seconds each. Supply current should stay under ~600 mA. If airflow is weak, swap the pump wires.
4. **Reset test.** Run the pump, then press the DK's RESET button. The pump must stop and the valve must turn off. If not, check the 100 kΩ pull-downs.
5. **Stop test.** Run the pump, then press Button 1. Everything must stop.

## Troubleshooting

- **Nothing moves on the outputs:** run `motor status`. If the driver says asleep, run `motor wake`. Then check B3/SLEEP reads ~5 V.
- **NFAULT reads FAULT:** overcurrent (>~1 A with the onboard sense resistors) or overtemperature. Run `motor stop` and check for a short on JP2/JP3.
- **Build error about `zephyr,user` / `pwms`:** make sure the overlay file name is exactly `boards/nrf7002dk_nrf5340_cpuapp.overlay`.
