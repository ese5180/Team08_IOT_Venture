# ESE5180: IoT Venture

[](https://github.com/ese5180/iot-venture-skeleton#ese5180-iot-venture)

**Team Number: 08**

**Team Name: Baremetal**

**Product Name: Smart Calf Recovery Wraps**

| Team Member Name   | Email Address                  |
| ------------------ | ------------------------------ |
| Amanda Garbellotto | amandatg@engineering.upenn.edu |
| Sofia Hedlund      | shedlund@engineering.upenn.edu |
| Jiwanshi Shah      | jiwanshi@engineering.upenn.edu |

**GitHub Repository URL: [github.com/ese5180/Team08_IOT_Venture](https://github.com/ese5180/Team08_IOT_Venture)**

## Concept Development

### Product Function

Many compression boots are expensive and ask users to choose fixed settings without showing how their body responds during a session. We propose an affordable, portable pair of calf wraps that uses optical and pressure sensors to measure a response and adjust later compression cycles within preset limits. A connected app would show session information, while we test whether sensor-guided compression improves comfort compared with fixed settings.

### Target Market & Demographics

### Who will be using your product?

Our primary users are U.S. adults who exercise regularly and want a convenient way to relax their calves after activity. We will initially focus on recreational runners, cyclists, and gym users, especially people who experience tired or sore calves and are interested in tracking their recovery.

In one study of recreational runners, the Achilles/calf area accounted for 28.2% of recorded running injuries. This establishes that the area matters to runners, though our product is intended for comfort rather than injury treatment.

### Who will be purchasing your product?

Individual consumers will purchase the wraps for personal use, primarily through direct online sales. Our proposed price is $149 for a pair, subject to testing with potential buyers and confirming production costs. Gyms and recovery studios could become secondary customers after we validate the consumer product.

### Where in the world (or space!) would you deploy your product?

We would launch in the United States for use at home or after exercise. The product would be a portable pair of calf wraps that provides adjustable air compression and sends session information wirelessly to a phone.

### How large is the market you're targeting, in US dollars?

We estimate an illustrative U.S. annual sales opportunity of approximately **$15 million–$149 million** at a $149 selling price. This is a scenario, not a published market size. The Sports & Fitness Industry Association (SFIA) reports that 250 million Americans participated in at least one sport, fitness, or leisure activity in 2025.

| Step                               | Assumption                                                | Result                                   |
| ---------------------------------- | --------------------------------------------------------- | ---------------------------------------- |
| Broad group                        | U.S. sport, fitness, or leisure participants (SFIA, 2025) | 250 million people                       |
| Interested in this type of product | 3%–10% of the broad group                                | 7.5–25 million people                   |
| Purchase a pair in a year          | 1%–3% of those interested                                | **75,000–750,000 pairs per year** |
| Annual sales at $149 per pair      | 75,000–750,000 pairs                                     | **≈ $11 million–$149 million**   |

Both percentages are assumptions that we need to test. The 250 million figure includes many people outside our initial customer group.

**Evidence of interest in recovery products**

There is evidence of interest in recovery products, though it cannot be converted directly into sales for our wraps:

* A survey of 322 triathletes found that 19% used compression garments during normal training weeks.
* Oura reported 5.0 million paid members in June 2026, up from 2.5 million a year earlier.
* WHOOP reported over 3 million members in July 2026.

These figures show interest in recovery tools and personal health data. They do not measure demand for pneumatic calf wraps.

### How much of that market do you expect to capture, in US dollars?

As an initial planning target, we would aim to sell  **500–2,000 pairs** , producing approximately **$74,500–$298,000** in gross sales at $149 per pair.

This is a proposed early sales goal, not a forecast supported by current purchase data. Interviews, price testing, manufacturing costs, and an initial launch would tell us whether it is realistic.

### What competitors are already in the space?

| Product                        | Price   | Type                                                                              |
| ------------------------------ | ------- | --------------------------------------------------------------------------------- |
| **Our wraps (proposed)** | $149    | Portable calf wraps with sensor-informed adjustment and wireless session feedback |
| Hyperice Normatec Go           | $379    | Portable calf compression (closest direct competitor)                             |
| Hyperice Normatec 3 Legs       | $899    | Full-leg compression                                                              |
| Therabody JetBoots Prime       | —      | Full-leg compression                                                              |
| RENPHO leg massager            | ≈ $120 | Lower-priced air compression                                                      |

Because lower-priced air compression products exist, a $149 price alone will not make ours the cheapest option. Our proposed distinction is the combination of a calf-focused portable design, sensor-informed adjustment, and wireless session feedback at a lower target price than Normatec Go. We still need to build and test those features before claiming they work better than competitors' devices.

### Stakeholders

| Stakeholder         | Role            | Contact                                                            |
| ------------------- | --------------- | ------------------------------------------------------------------ |
| Archita Padmanabhan | Medical student | [archita.padmanabhan@msom.org](mailto:archita.padmanabhan@msom.org) |

Additional stakeholders were participants of the Philadelphia Distance Run (5k and 13.1 Miles) on 20th September 2026.

Our idea started close to home: one of our teammates recently took part in a run and struggled with sore calves during practice. Around the same time, another teammate's father, who has run the Boston Marathon, described the same calf pain and stressed how important recovery is for runners. Hearing the same problem from a recent participant and a Boston Marathon veteran made us curious, so we spoke with a medical professional to learn how compression supports recovery. That conversation helped us decide to pursue the idea and build a calf wrap that makes recovery more affordable, portable, and responsive to the body.

### System-Level Diagrams

| Component         | Function                                                                                 |
| ----------------- | ---------------------------------------------------------------------------------------- |
| PPG sensor        | Measures the change in blood volume under the skin, translating it into a pulse waveform |
| Accelerometer     | Detects long periods of inactivity                                                       |
| Pneumatic bladder | Inflatable air bladder, inflated when poor circulation is detected                       |
| BLE connection    | Wireless link to a phone for monitoring                                                  |

**Legend:** 🟢 ready (in hand, Zephyr driver exists) · 🟡 needs verification · 🔴 custom work / higher risk

> More research will be done on the specific components. This initial list mostly guides the connections and power rails between our peripherals and our board.

Component list: [https://docs.google.com/spreadsheets/d/1dN79IvVthPERWGxr-x07CTsr9_imLA7XkvCaJqGR_kQ/edit?gid=0#gid=0](https://docs.google.com/spreadsheets/d/1dN79IvVthPERWGxr-x07CTsr9_imLA7XkvCaJqGR_kQ/edit?gid=0#gid=0)

### Communication Diagram

[](https://github.com/ese5180/f26-t08-smart-calf-recovery-wraps#communication-diagram)

This is a combined diagram for communication and power.

![1793686804530](image/README/1793686804530.png)

### Security Requirements Specification

| ID      | Description                                                                                  |
| ------- | -------------------------------------------------------------------------------------------- |
| SERS-01 | The device shall validate received information and reject out of range configuration values. |
| SERS-02 | Wireless communication shall be authenticated and encrypted.                                 |
| SERS-03 | Loss of connectivity shall not disable any safety controls or local monitoring.              |

### Hardware Requirements Specification

| ID     | Description                                                                                                                                                                      |
| ------ | -------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| HRS-01 | The system shall contain at least one physiological sensor capable of collecting a signal related to blood flow. The sensor shall be able to collect pressure around 1 psi.      |
| HRS-02 | The system shall contain a pressure sensor capable of sensing pressure during inflation/deflation.                                                                               |
| HRS-03 | The MCU shall control the pump and valves independently.                                                                                                                         |
| HRS-04 | The system shall support wireless communication to an external device for monitoring.                                                                                            |
| HRS-05 | The system will have a mechanical relief for preventing pressure above an established safety limit.                                                                              |
| HRS-06 | The device shall be charged by the own MCU module and higher voltage components will be connected to 4x AA NiMH batteries in series and to a boost converter rail rated for 6 V. |

### Software Requirements Specification

| ID     | Description                                                                                                                                             |
| ------ | ------------------------------------------------------------------------------------------------------------------------------------------------------- |
| SRS-01 | The system shall periodically sample sensor data to determine whether or not to activate.                                                               |
| SRS-02 | The system shall follow hard pressure and timing limits to ensure user safety.                                                                          |
| SRS-03 | The system shall reassess sensor measurements after compressing and return to only monitoring if there is no longer activation needed.                  |
| SRS-04 | The system shall transmit device status, measurements, and alerts over wireless without needing connectivity.                                           |
| SRS-05 | The system shall generate an alert if there are abnormal measurements after a specified number of compression attempts or if there is a hardware fault. |

### Firmware Security Implementation

Bootloading process diagram:

![1793761184232](image/README/1793761184232.png)

First, when we build a new version of the firmware (v2), the build tools sign it with our private key. They calculate a fingerprint of the image (a SHA-256 hash) and attach an ECDSA-P256 signature, producing a .bin file. Next, we send this file to the board from a phone over Bluetooth Low Energy using the nRF Connect Device Manager app. While this happens, the old firmware (v1) keeps running normally from slot 0 in the chip’s internal flash. The running application receives the image in small chunks and saves them into slot 1 on the board’s external SPI flash chip. When the upload is complete, it marks the new image as “test” and restarts the board. Then, on restart, the MCUboot bootloader runs first. It sees that an update is waiting, checks the hash to make sure the image wasn’t corrupted, and checks the signature to make sure it was signed with our key. If either check fails, MCUboot rejects the update and keeps running the old firmware. If both pass, it swaps the two slots, moving v2 into slot 0 and v1 into slot 1 as a backup, and then starts the application. Finally, the new firmware starts up, turns on Bluetooth, and confirms itself, which tells MCUboot to keep v2 permanently. If the new firmware crashes before it can confirm itself, the next restart makes MCUboot swap v1 back, so the device always ends up running working firmware.

* How large is your bootloader?

40,020 bytes, about 39 KB, using about 61% of its 64 KB partition.

* How large is your existing application code?

162,080 bytes, about 158 KB, using about 17% of its 928 KB slot. The signed file uploaded was 162,232 bytes. It’s slightly bigger because the build adds MCUboot’s header and signature.

* Does the bootloader or application code handle the firmware image download?

The application handles the firmware image download and runs the MCUmgr SMP server over BLE, receives the image and writes it to the secondary slot. MCUboot never touches the radio; it only verifies, swaps and boots images on reset. This keeps the bootloader small and its attack surface minimal.

* What wireless communication is used to download the images to your device?
  * If you have multiple wireless communications at your disposal, why did you choose this method?

Bluetooth Low Energy (MCUmgr SMP GATT service), from the nRF Connect Device Manager app on a phone. The nRF7002 DK also has Wi-Fi, but BLE is the only radio in our product design (the XIAO nRF52840 has no Wi-Fi). The phone is already the user's interface and gateway, so updates follow the same path as normal use. BLE also uses far less power than Wi-Fi and doesn't need network credentials or infrastructure where the wrap is used (home, clinic, training room).

* Where are the downloaded firmware images stored?

In the secondary slot (slot 1) on the DK's external 8 MB Macronix MX25R6435F SPI NOR flash (mx25r64). The running image stays in internal flash (slot 0). This frees internal flash and allows images up to 928 KB.

* What features have you enabled to handle firmware update failures?
  * Failures can include, but are not limited to, invalid signatures, faulty code with a valid signature, and corrupted firmware downloads.

We enabled several features to handle firmware update failures. For invalid or missing signatures, such as an image signed with the wrong key, an unsigned image, or one that was tampered with, MCUboot verifies the image’s ECDSA-P256 signature against our public key before installing it. If the check fails, the image is rejected and the device keeps running its current firmware. For corrupted downloads, caused by bit errors or a truncated upload, MCUboot also checks the image’s SHA-256 hash, so a corrupted image fails validation and is never installed. An upload that is interrupted partway through is never marked for testing, so the old image keeps running. For faulty code that still carries a valid signature, we use MCUboot’s swap-using-move mode with test-and-confirm. The new image first boots in test mode and only confirms itself once Bluetooth has started successfully. If it crashes or resets before confirming, MCUboot swaps the previous image back on the next boot. Finally, to protect against power loss during an update, swap-using-move records its progress in flash as it goes, so MCUboot resumes the swap on the next boot instead of leaving a half-written image.

## 3.7 Closed-Loop HIL: PPG Sensor

Firmware for the CalfWrap PPG sensor (SparkFun SEN-15219: MAX30101 optical sensor + MAX32664 biometric hub) was written, flashed and checked with real instruments in a **write → build → flash → measure → commit or revert** loop. Code, evidence and the full iteration log are in [`hil/ppg_max32664/`](hil/ppg_max32664/). The log, including failures, is in [`HIL_LOG.md`](hil/ppg_max32664/HIL_LOG.md).

The manual's closed-loop feature set has two parts, both done on the SparkFun SEN-15219 PPG sensor:

1. **Peripheral feature:** requirements-based driver, wiring, flash, and validation with the Saleae.
2. **Low-power feature:** an optimization validated with the PPK2, with before/after metrics.

### Feature 1: Peripheral feature (PPG sensor driver)

#### Prompt / requirements used

| ID         | Requirement                                                                                                     | How it was verified                                           |
| ---------- | --------------------------------------------------------------------------------------------------------------- | ------------------------------------------------------------- |
| REQ-PPG-01 | Firmware boots the hub into application mode within 1.5 s of power-up                                           | Timestamp of the first successful device-mode read (UART)     |
| REQ-PPG-02 | All I2C transactions return status 0x00 during a 60 s run                                                       | Saleae I2C decode, count of non-zero status bytes (must be 0) |
| REQ-PPG-03 | With a finger on the sensor, firmware reports finger detected and a heart rate within 40–180 BPM after ≤ 10 s | UART log + comparison with a phone/watch                      |
| REQ-PPG-04 | Without a finger, firmware reports no finger and does not output a BPM value as valid                           | UART log + unit test                                          |
| REQ-PPG-05 | Sample polling period is configurable via Kconfig (default 40 ms / 25 Hz)                                       | Saleae: period between read bursts                            |

#### Hardware and wiring

| Sensor pin | nRF7002 DK pin                | Saleae | Notes                                                                                                |
| ---------- | ----------------------------- | ------ | ---------------------------------------------------------------------------------------------------- |
| 3V3        | DK VDD (1.8 V)                | n/a    | Sensor runs at the DK's 1.8 V rail (team checked: hub supply range 1.7–3.0 V)                       |
| GND        | GND                           | GND    | All grounds common                                                                                   |
| SDA        | P1.02 (Arduino SDA, `i2c1`) | CH1    | Sensor board pull-ups, nRF internal pull-ups **off**                                           |
| SCL        | P1.03 (Arduino SCL, `i2c1`) | CH0    |                                                                                                      |
| MFIO       | P1.10 (D8), reserved          | n/a    | **Not wired yet**                                                                              |
| RESET      | P1.11 (D9)                    | n/a    | Wired: firmware pulses RESET low 10 ms at start-up and on hub restart (`CONFIG_MAX32664_HW_RESET`) |

![HIL setup: Saleae Logic 8, nRF7002 DK and SparkFun SEN-15219 on the breadboard](hil/ppg_max32664/evidence/setup_photo.jpg)

_HIL setup: Saleae Logic 8 (left) on the I2C lines, nRF7002 DK (center) connected to the Mac over its debugger USB port, SparkFun SEN-15219 PPG sensor (red board) on the breadboard (right)._

**Board choice.** The plan was the nRF5340 DK (3.0 V I/O). We used the **nRF7002 DK** instead, which has the same nRF5340 SoC as our product firmware and an onboard J-Link, so `west flash` runs without a human in the loop (our XIAO nRF52840 needs a double-tap reset to flash). Two differences mattered:

- **I/O voltage is 1.8 V.** The Saleae measured the bus idle-high at 1.77–1.79 V. Before connecting the sensor we checked that its pull-ups would not drive 3.3 V into 1.8 V pins: it is powered from the DK's 1.8 V rail, so its pull-ups also sit at 1.8 V (measured 1.79 V).
- **P1.04/P1.05 (Arduino D2/D3) belong to the network core** on this board (`nrf-gpio-forwarder`), so MFIO/RESET were moved to P1.10/P1.11.

#### Results

| Req        | Result | Measured                                                                                                                                                  | Evidence (`hil/ppg_max32664/evidence/`)                                                  |
| ---------- | ------ | --------------------------------------------------------------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------ |
| REQ-PPG-01 | PASS*  | Application mode confirmed 256 ms after nRF reset                                                                                                         | `serial/boot_no_finger.png`                                                              |
| REQ-PPG-02 | PASS   | 60 s: 4,490 reads, 0 non-zero status, 0 NACKs. With finger: 2,988 reads, 0 non-zero status                                                                | `req02_req05_60s_nofinger.sal`, `*_i2c.csv.gz`                                         |
| REQ-PPG-03 | PASS   | Finger detected with valid BPM 6.9 s after reset; steady 57–60 BPM at 99 % confidence, SpO2 98–99 %. Phone/watch reference during the test: ~58–60 BPM | `serial/finger_onset.png`, `serial/finger_steady.png`, `req03_req04_finger_test.sal` |
| REQ-PPG-04 | PASS   | Finger removed: BPM invalid on the next sample, `finger: no  HR ---`                                                                                    | `serial/finger_removed.png`, ztest                                                       |
| REQ-PPG-05 | PASS   | Poll period 40.06 ms mean (39.2–41.1 ms), set by `CONFIG_MAX32664_POLL_PERIOD_MS`                                                                      | `req02_req05_60s_nofinger.sal`                                                           |
| Unit tests | PASS   | 7/7 ztest cases on `qemu_cortex_m3`                                                                                                                     | `ztest_qemu_output.txt`                                                                  |

\* Measured from nRF reset; the hub stays powered across an nRF reset. A full power-cycle measurement is still to do.

Other measurements: hub firmware **10.1.0**; SCL 100.0 kHz; the hub needs no hardware reset in our setup because it boots into application mode at power-up.

##### Serial console

![Boot and no finger](hil/ppg_max32664/evidence/serial/boot_no_finger.png)
![Finger placed](hil/ppg_max32664/evidence/serial/finger_onset.png)
![Finger on, steady](hil/ppg_max32664/evidence/serial/finger_steady.png)
![Finger removed](hil/ppg_max32664/evidence/serial/finger_removed.png)

The images are the exact UART text captured with `tools/serial_capture.py` and drawn by `tools/serial_to_png.py`. The `.log` file next to each image is the raw capture.

##### One BPM read on the Saleae (finger on)

`one_bpm_read_finger_i2c.csv`: one 40 ms poll cycle.

| Step  | Bytes on the bus                               | Meaning                                                                                   |
| ----- | ---------------------------------------------- | ----------------------------------------------------------------------------------------- |
| Write | `55W 00 00` → read `00 00`                | Hub status: success, no error bits (bit 0 = sensor comm error)                            |
| Write | `55W 12 00` → read `00 01`                | 1 sample in the output FIFO                                                               |
| Write | `55W 12 01` → read `00 02 56 63 03 DA 03` | Status OK, HR 0x0256 = 59.8 BPM, conf 0x63 = 99 %, SpO2 0x03DA = 98.6 %, state 3 = finger |

#### How the driver works

- **Files.** `src/max32664_hub.c/.h` talks to the hardware (I2C and GPIO). `src/max32664_proto.c/.h` is pure logic (no hardware calls) so it can be unit-tested in QEMU. `src/main.c` is the app.
- **Command/response.** Every hub command is: write `[family][index][data…]`, wait (2 ms, or 45 ms for enable commands), then read `[status][data…]`. The write and read are separate I2C transactions because the hub needs that delay to prepare its answer. Values come from SparkFun's `SparkFun_Bio_Sensor_Hub_Library`, which we ported to Zephyr APIs.
- **Status byte.** The first byte of every read. `0x00` = success. `max32664_status_to_errno()` turns anything else into a Zephyr error code (e.g. `0x05` "busy" → `-EAGAIN`).
- **Start-up.** `max32664_init()` reads the device mode (family 0x02) and checks it is `0x00` (application) not `0x08` (bootloader). `max32664_config_bpm()` then sets output = algorithm data, FIFO threshold = 1, turns on automatic gain control, the MAX30101 LEDs and the heart-rate algorithm, and waits 1 s.
- **Reading.** Every 40 ms: read hub status, read how many samples are in the FIFO, then read them (6 bytes each: HR×10, confidence, SpO2×10, state) and report the newest.
- **Valid BPM.** Only when the state byte says *finger* (3) **and** confidence ≥ `CONFIG_MAX32664_MIN_CONFIDENCE` (50 %). Without a finger the HR field can still hold a number, so we never trust it alone (REQ-PPG-04).
- **Why MFIO matters.** The hub reads MFIO when RESET is released: high → application mode, low → bootloader. With RESET wired, `CONFIG_MAX32664_HW_RESET=y` runs that sequence (MFIO high, RESET low 10 ms, RESET high, wait 1 s). MFIO can later be a "data ready" interrupt, so the nRF can sleep instead of polling (low-power feature).
- **Recovery.** If start-up fails, the app retries every second. After 10 failed polls in a row it restarts the hub. It never goes silent.

#### What went wrong and how we fixed it

1. **Wrong board for the plan.** The task assumed the nRF5340 DK (3.0 V I/O); we had the nRF7002 DK (1.8 V). We measured the I/O rail and the sensor's pull-up voltage before connecting it to the bus.
2. **MFIO/RESET pins taken.** P1.04/P1.05 are forwarded to the network core on the nRF7002 DK; found in the board devicetree, moved to P1.10/P1.11.
3. **Step 0 GPIO toggle not seen by the Saleae.** We confirmed over J-Link that the firmware toggled P1.10 (register reads), so the problem was the probe wiring. Step 0 was deferred because MFIO isn't wired.
4. **Wrong GPIO register offsets while debugging.** We first read nRF52 offsets (`OUT` at +0x504). On the nRF5340 it is +0x004.
5. **Bus test without the sensor.** With no sensor there are no pull-ups and the bus stays at 0 V. A test-only overlay (`bus_test_pullups.overlay`) enabled the nRF internal pull-ups to check the 100 kHz clock and the 0x55 address byte.
6. **Command delay.** Our first test used 6 ms and wrongly called it the library value; the SparkFun library uses 2 ms. Corrected in the driver.
7. **Firmware went silent during the first finger test.** The DK was dropping off USB (seen as the J-Link disappearing mid-flash). The old `main()` returned on a failed start-up and stayed idle. Fixed by reseating USB directly to the Mac and by adding start-up retries and hub restart on repeated errors.

### Feature 2: Low-power feature (PPK2 before/after)

#### Goal

CalfWrap only needs a heart-rate reading every so often, not a continuous stream. So the low-power build runs the PPG sensor in **measurement windows**: sensor on for 15 s, report the last valid BPM, then LEDs + algorithm off until the next window, every 60 s (`CONFIG_PPG_DUTY_CYCLE`, `lowpower.conf`).

#### Why not just read less often?

The MAX30101 LEDs and the hub's algorithm run continuously inside the sensor no matter how often the nRF polls it. Polling less would barely change the sensor current. The saving comes from turning the sensor off (`max32664_stop_bpm()`: algorithm off, MAX30101 off, AGC off). It works without RESET/MFIO because the hub stays in application mode and keeps answering I2C.

#### Measurement setup

PPK2 in **source-meter mode at 1.8 V** powering only the sensor (PPK2 VOUT → sensor power, PPK2 GND → DK GND, VIN unused). 1.8 V matches the nRF7002 DK I/O rail, so the sensor's I2C pull-ups never exceed the nRF pin voltage. Measured with `tools/ppk2_measure.py` at 100 kS/s. The nRF5340 itself is not measured: on the nRF7002 DK that needs a solder-bridge change (cut SB16, solder SB17), which we did not do on a shared board.

#### Results: before / after

| Sensor current (1.8 V)   | Baseline: continuous     | Low-power: 15 s / 60 s window                                                         | Change             |
| ------------------------ | ------------------------ | ------------------------------------------------------------------------------------- | ------------------ |
| Average, finger on       | **20.5 mA** (30 s) | **10.2 mA** (one full 60 s period)                                              | **−50.4 %** |
| Average, no finger       | 8.75 mA                  | ≈ 7.9 mA (calculated: 15 s window at 8.7 mA measured + 45 s off at 7.64 mA measured) | ≈ −10 %          |
| While sensor on (window) | 20.5 mA                  | 17.5 mA                                                                               |                    |
| While sensor off         | n/a                      | **7.64 mA** (hub idle floor)                                                    |                    |
| Peak (100 kS/s sample)   | 193 mA (LED pulses)      | 193 mA (LED pulses)                                                                   | same               |

Evidence: `evidence/power/baseline_finger*`, `baseline_nofinger*`, `lowpower_finger*` (1 ms current CSVs, gzipped), `lowpower_period_summary.txt`.

##### Serial console during the PPK2 runs

![Baseline during the PPK2 run](hil/ppg_max32664/evidence/serial/baseline_finger_powerrun.png)
![Low-power duty cycle](hil/ppg_max32664/evidence/serial/lowpower_duty_cycle.png)

#### Re-checks after the change (nothing broke)

I2C during the baseline power run: 1,910 reads, 0 non-zero status bytes, 0 NACKs. Low-power run: no I2C errors while the sensor was powered; each window started the algorithm and turned it off again. The window with a finger reported **56.6 BPM at 95 % confidence**. ztest still 7/7.

#### Trade-offs

- One reading per minute instead of a continuous stream. A window can miss if the finger/limb is not in place at that moment (our first window had no finger, so it reported `finger: no`).
- Each window spends ~5 s of its 15 s waiting for the algorithm to lock on, so shorter windows risk no valid BPM.
- The floor is now the hub's own **7.6 mA** idle current (≈ 75 % of what is left). Getting below it needs the hub's shutdown mode, which needs RESET wired (P1.11) to wake the hub up. That is the next optimization.

#### What went wrong during the power work

1. *Two supply paths.* The sensor connector was still powered straight from DK VDD in parallel with the PPK2, so the PPK2 would have measured only part of the current. Fixed by making the PPK2 the only path.
2. *Inrush reset the DK.* In ammeter mode, closing the PPK2 switch pulled up to ~1.2 A for ~7 ms from the DK's 1.8 V rail and reset the DK.
3. *Corrupted current data.* The simple Python read loop dropped ~80 % of the PPK2 stream; dropped bytes shift the 4-byte sample framing and gave impossible values (22 A). Fixed with the library's threaded reader `PPK2_MP`.
4. *Hub failed with the PPK2 in series.* The PPK2's shunt dropped the sensor rail to **1.647 V** during LED pulses (Saleae analog), below the hub's 1.7 V minimum. Fixed by switching to source mode (regulated 1.8 V; the DK also stopped resetting). The firmware also now waits 1 s after power-up before the first hub command, like the SparkFun library.
5. *DK dropping off USB* (several times). Reseating the cable directly into the Mac fixed it.

### Build and run

```sh
cd hil/ppg_max32664
source tools/ncs-env.sh   # NCS v3.4.0 toolchain env (paths for this Mac)
west build -b nrf7002dk/nrf5340/cpuapp --no-sysbuild -d build .
west flash -d build --dev-id 1050758927
# low-power (duty-cycled) build:
west build -b nrf7002dk/nrf5340/cpuapp --no-sysbuild -d build_lowpower . -- -DEXTRA_CONF_FILE=lowpower.conf
# measure sensor current (PPK2 source mode, 1.8 V):
~/ppk2-venv/bin/python tools/ppk2_measure.py 30 out/run --source --settle 10
west build -b qemu_cortex_m3 --no-sysbuild -d build_tests tests && west build -d build_tests -t run
```

The console is on the DK's second VCOM port (`/dev/tty.usbmodem…3`, 115200 baud).

## 3.8 Concept Refinement

### 3.8.1 Concept Review & Refresh

#### Description

Smart Calf Recovery Wraps is a portable pair of inflatable calf wraps intended for adults seeking convenient calf compression after exercise. Each wrap combines pneumatic compression, pressure sensing, optical sensing, and Bluetooth Low Energy (BLE) connectivity.

Our refined design uses the Seeed Studio XIAO nRF52840 Sense as the intended product controller. The pneumatic system includes an inflatable bladder, air pump, electrically controlled release valve, pressure sensor, and independent mechanical pressure-relief valve. A connected phone interface will allow users to control sessions and view measurements and device status.

We will first implement and validate pressure-controlled compression. We will then evaluate whether optical measurements can provide useful feedback or inform later compression cycles. Improved recovery or circulation has not yet been demonstrated by our prototype.

#### Product Function

The user secures the wraps around their calves and starts a session through the phone interface. Each controller operates its pump and release valve to perform inflation, holding, and deflation cycles.

The pressure sensor measures bladder pressure and provides feedback for compression control. The optical sensor collects pulse-related measurements. Initially, optical measurements will be displayed and evaluated rather than used as a validated measure of recovery or an automatic trigger for increased compression.

The intended session sequence is:

1. **Idle:** Wait for a session command with the pump off and the bladder vented.
2. **Pre-session checks:** Check sensor communication and confirm that configuration values are within permitted limits.
3. **Inflation:** Run the pump while monitoring pressure and elapsed inflation time.
4. **Hold:** Maintain the programmed compression interval within pressure limits.
5. **Deflation:** Stop the pump and release air from the bladder.
6. **Repeat or finish:** Begin the next programmed cycle or return to idle.
7. **Fault handling:** Stop inflation, initiate pressure release, and report the fault.

Local pressure and timing limits will operate independently of the phone connection. The mechanical relief valve will provide an additional pressure-release path independent of firmware.

##### Current Development Status

| Area                           | Current status                                                                                             |
| ------------------------------ | ---------------------------------------------------------------------------------------------------------- |
| PPG sensor communication       | I2C communication and measurements documented on the nRF7002 DK                                            |
| Optical measurement validation | Finger-based readings documented; calf placement and performance during compression remain to be evaluated |
| PPG power optimization         | Sensor-only PPK2 measurements documented before and after duty cycling                                     |
| BLE application                | Communication and session-control code present in the repository                                           |
| Compression state machine      | Implemented using simulated pressure values                                                                |
| Physical pneumatic control     | Pressure sensor, pump, valve, and bladder integration remains to be completed                              |
| Final controller integration   | Migration and validation on the intended XIAO nRF52840 Sense remain to be completed                        |
| Complete wearable system       | Assembly, power-system validation, and end-to-end testing remain to be completed                           |

#### Target Market & Demographics

##### Who will use the product?

Our initial target users are U.S. adults who exercise regularly, particularly recreational runners, cyclists, and gym users seeking convenient calf compression after activity.

The initial use case is a seated, post-exercise session at home or in a similar stationary setting.

##### Who will purchase the product?

Individual consumers are the primary intended purchasers, initially through direct online sales. Gyms and recovery studios could become secondary customers after the consumer design has been validated.

##### Where will the product be deployed?

We propose an initial U.S. launch. The product will communicate directly with a phone over BLE, without requiring a dedicated gateway.

##### What differentiates the product?

Our proposed differentiation is the combination of:

- A portable, calf-focused form factor.
- Pressure-controlled pneumatic compression.
- Optical measurements with signal-validity feedback.
- Wireless session control and status monitoring.
- A target price intended to make the product accessible to recreational athletes.

The usefulness of optical feedback and the affordability of the complete design still require validation.

##### Pricing and Initial Sales Target

Our original target price is **$149 per pair**, subject to revision after completing the hardware BOM, operating-cost estimates, and financial model.

Our initial planning target is **500–2,000 pairs**, corresponding to **$74,500–$298,000 in gross sales** at $149 per pair. This is a planning scenario rather than a validated sales forecast.

The current retail-module BOM does not yet support the $149 target. Production-cost estimates and customer price feedback will determine whether we can retain this price.

#### Stakeholders

| Stakeholder                                               | Relationship to the project           | Input or relevance                                                                |
| --------------------------------------------------------- | ------------------------------------- | --------------------------------------------------------------------------------- |
| Recreational runners consulted during concept development | Potential users                       | Helped identify calf discomfort after running as a problem worth investigating    |
| A teammate's father with marathon experience              | Experienced runner and potential user | Shared experience of calf discomfort and interest in post-exercise recovery       |
| Archita Padmanabhan, medical student                      | Health-related stakeholder            | Provided an early discussion of compression and recovery considerations           |
| Team members                                              | Designers and prototype evaluators    | Contribute exercise experience and evaluate usability during development          |
| Course teaching team                                      | Technical reviewers                   | Provide feedback on implementation, component selection, and project requirements |

**Existing stakeholder contact:** Archita Padmanabhan — archita.padmanabhan@msom.org

Further stakeholder discussions will focus on:

- Wrap fit and comfort.
- Ease of putting on and removing the device.
- Pump noise and portability.
- Preferred session controls and feedback.
- Willingness to pay.
- Whether optical measurements are understandable and useful.

These are planned interview topics, not findings from completed interviews.

#### System-Level Diagrams

##### Device Architecture

The diagram below represents one wrap. The intended product consists of two wraps, each with its own sensing and pneumatic-control components.

```mermaid
flowchart TD
    Phone["Phone interface"] <-->|BLE| MCU["XIAO nRF52840 Sense"]

    subgraph Sensing["Sensing"]
        PPG["PPG sensor"]
        Pressure["Pressure sensor"]
    end

    subgraph Actuation["Pneumatic control"]
        Drivers["Pump and valve drivers"]
        Pump["Air pump"]
        Valve["Release valve"]
        Bladder["Inflatable bladder"]
        Relief["Mechanical relief valve"]
    end

    PPG -->|I2C| MCU
    Pressure -->|I2C| MCU
    MCU -->|Control signals| Drivers
    Drivers --> Pump
    Drivers --> Valve
    Pump -->|Air| Bladder
    Bladder -->|Pressure connection| Pressure
    Bladder -->|Air release| Valve
    Bladder -->|Independent relief path| Relief
```

##### Component Functions

| Component                             | Intended function                                                                     |
| ------------------------------------- | ------------------------------------------------------------------------------------- |
| XIAO nRF52840 Sense                   | Runs sensing, compression control, BLE communication, and local fault handling        |
| SparkFun SEN-15219 PPG sensor         | Collects optical pulse-related measurements; calf suitability remains to be evaluated |
| Pressure sensor                       | Measures bladder pressure for feedback and fault detection                            |
| Air pump                              | Inflates the bladder                                                                  |
| Driver circuitry                      | Switches actuator loads under MCU control                                             |
| Electrically controlled release valve | Releases air during deflation and fault handling                                      |
| Mechanical pressure-relief valve      | Provides an independent means of releasing excess pressure                            |
| Inflatable bladder and fabric wrap    | Apply compression and retain the wearable assembly                                    |
| Phone interface                       | Provides session controls, measurements, and device-status information                |
| Battery and power circuitry           | Supply the controller, sensors, and actuators                                         |

##### Pneumatic Connections

The pump supplies air to the bladder. Tubing branches connect the bladder pressure to the pressure sensor, release valve, and mechanical relief valve.

The mechanical relief valve will connect through a T-connector and compatible hose-barb adapter. Its opening pressure and airflow capacity must be verified in the assembled pneumatic system.

##### Power Architecture

The final battery and regulator arrangement remains under refinement. The completed power diagram will identify:

- Battery sources and capacities.
- Controller and sensor supply rails.
- Pump and valve supply rails.
- Regulators and driver circuitry.
- Ground connections.
- Charging arrangements, where applicable.

The power budget will account for actuator startup, operating duty cycles, and conversion losses.

#### Security Requirements

| ID      | Requirement                                                                                               |
| ------- | --------------------------------------------------------------------------------------------------------- |
| SERS-01 | The device shall reject malformed commands and configuration values outside permitted limits.             |
| SERS-02 | Configuration changes and session-control commands shall require an authorized, encrypted BLE connection. |
| SERS-03 | Loss of BLE connectivity shall not disable local pressure monitoring or fault handling.                   |
| SERS-04 | The bootloader shall verify firmware authenticity and integrity before installing an update.              |
| SERS-05 | Firmware updates shall be permitted only when compression is stopped and the bladder is vented.           |
| SERS-06 | Access to stored or transmitted session information shall be restricted to authorized users.              |
| SERS-07 | Loss of communication shall not cause an automatic increase in compression or restart a stopped session.  |

These requirements define the intended product behavior. Each must be verified on the integrated hardware before being marked complete.

#### Hardware Requirements

| ID     | Requirement                                                                                                                                 |
| ------ | ------------------------------------------------------------------------------------------------------------------------------------------- |
| HRS-01 | Each wrap shall include an optical sensor capable of collecting pulse-related measurements.                                                 |
| HRS-02 | Each wrap shall include a pressure sensor capable of measuring bladder pressure throughout inflation, holding, and deflation.               |
| HRS-03 | The controller shall operate the pump and release valve independently through appropriate driver circuitry.                                 |
| HRS-04 | Each wrap shall support BLE communication with a phone.                                                                                     |
| HRS-05 | Each bladder shall have a mechanical pressure-relief path independent of firmware.                                                          |
| HRS-06 | The power system shall support normal operation and actuator startup without controller resets.                                             |
| HRS-07 | The wearable assembly shall securely retain the bladder, sensors, tubing, and electronics.                                                  |
| HRS-08 | The device shall provide an accessible means to stop compression and release pressure.                                                      |
| HRS-09 | Electrical interfaces shall use compatible supply and logic voltages.                                                                       |
| HRS-10 | Pressure limits, relief-valve behavior, and pressure-release performance shall be documented and verified before on-body pneumatic testing. |

Bladder pressure and pressure applied to the user's calf are distinct quantities. The relationship between them must be evaluated for the assembled wrap.

#### Software Requirements

| ID     | Requirement                                                                                                                          |
| ------ | ------------------------------------------------------------------------------------------------------------------------------------ |
| SRS-01 | Firmware shall acquire pressure and optical measurements and identify invalid or stale readings.                                     |
| SRS-02 | Compression control shall use explicit idle, pre-session check, inflation, hold, deflation, and fault states.                        |
| SRS-03 | Firmware shall enforce pressure limits, inflation timeouts, and a maximum session duration.                                          |
| SRS-04 | A stop command or detected fault shall stop inflation and initiate pressure release.                                                 |
| SRS-05 | When connected, the device shall transmit measurements, session state, and fault information over BLE.                               |
| SRS-06 | Local monitoring and fault handling shall operate without a phone connection.                                                        |
| SRS-07 | Invalid optical measurements shall not cause increased compression.                                                                  |
| SRS-08 | Loss of valid pressure feedback during compression shall trigger fault handling.                                                     |
| SRS-09 | Configuration values shall be checked before use and rejected if outside permitted limits.                                           |
| SRS-10 | A firmware update shall be confirmed only after the required startup checks pass.                                                    |
| SRS-11 | Firmware shall distinguish measured sensor values from simulated development data.                                                   |
| SRS-12 | Following a reset or interrupted session, the device shall enter a defined startup state without automatically resuming compression. |

##### Remaining Validation

The next development steps are to integrate the physical pressure sensor and pneumatic actuators, replace simulated pressure with measured feedback, validate the power system, and test fault handling on the assembled prototype.

Optical measurements must also be evaluated at the intended calf location and during compression. Successful finger-based PPG measurements do not establish reliable calf measurements or demonstrate improved recovery.

BOM + Cost Model:
https://docs.google.com/spreadsheets/d/1qpeifdCgW64IRjV7au1DeEblvHV6KN1lhVHBQNWJcPg/edit?usp=sharing
https://docs.google.com/spreadsheets/d/163ul-XlbWDOzhd1iqnqvBothbX5ONBhmlMaQUleY14c/edit?usp=sharing

## 3.11.1 MVP Demo

### System diagram

```mermaid
flowchart LR
  PPG["SparkFun SEN-15219 PPG<br/>MAX30101 + MAX32664"] -->|I2C 0x55| MCU
  PRS["MPRLS pressure sensor"] -->|I2C 0x18| MCU
  MCU["XIAO nRF52840 Sense<br/>state machine + safety limits<br/>Memfault SDK · MCUboot"] -->|PWM pump, GPIO valve,<br/>enable, nFAULT| DRV["DRV8833 motor driver"]
  DRV --> PUMP["Air pump"] -->|air| BLAD["Bladder"]
  DRV --> VALVE["Release valve"]
  BLAD --> VALVE
  BLAD --> RELIEF["Mechanical relief valve (~1 psi)"]
  MCU <-->|BLE| PHONE["Phone: nRF Connect Device Manager"]
  PHONE <-->|HTTPS| CLOUD["nRF Cloud (Memfault)"]
```

### 1. Wireless protocol

- **BLE.** The phone is the user's interface and the internet gateway. It needs no network credentials or infrastructure, and draws far less power than Wi-Fi. The XIAO has no Wi-Fi anyway.
- The device is a BLE peripheral. It advertises as `CalfWrap-<ID>-v<version>` and allows 1 connection at a time.
- **GATT services:**

| Service                           | Use                                                                                                                                            |
| --------------------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------- |
| Calf Wrap (custom)                | **Session Data:** notify, 1 Hz**Config:** read/write (target mmHg, hold s, cycles)**Command:** `0x01` start, `0x00` stop |
| MCUmgr SMP                        | Firmware updates (FOTA)                                                                                                                        |
| Memfault Diagnostic Service (MDS) | Phone forwards Memfault data to nRF Cloud                                                                                                      |
| Battery Service (BAS)             | Battery level                                                                                                                                  |

### 2. Security

| Requirement                               | Implementation                                                                                                                                                                           |
| ----------------------------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| SERS-01: reject bad input                 | Config writes are checked for length and range (10–45 mmHg, 5–60 s, 1–20 cycles). Config is rejected while a session runs, and logged as a `config_rejected` event                  |
| SERS-02: authorized, encrypted control    | Config and Command characteristics need an encrypted link (`BT_GATT_PERM_WRITE_ENCRYPT`). Pairing and bonding use `CONFIG_BT_SMP`, with up to 4 bonds stored in flash                |
| SERS-03 / SERS-07: safe without the phone | The session state machine and safety limits run locally. A disconnect never increases compression or restarts a session                                                                  |
| SERS-04: authentic firmware               | MCUboot checks a SHA-256 hash and an ECDSA-P256 signature, using **our own key** (`calfwrap_signing_key.pem`, git-ignored)                                                       |
| SERS-06: restricted data                  | MDS only releases Memfault data over an encrypted link (security level ≥ 2)                                                                                                             |
| Physical safety                           | 45 mmHg firmware ceiling, 20-min session limit, 8 s maximum pump run time, DRV8833 nFAULT handling, safe state (pump off, valve venting) at boot, mechanical relief valve at about 1 psi |

**Open items:**

- The SMP update service is open (`CONFIG_MCUMGR_TRANSPORT_BT_PERM_RW`), because iOS couldn't reach it with encryption required. The signature check still blocks bad images.
- SERS-05 (updates only when vented) isn't enforced yet.
- Session Data notifications aren't encryption-gated.

### 3. Bootloading + OTA

**XIAO memory map (1 MB internal flash):**

| Address     | Size   | Contents                                |
| ----------- | ------ | --------------------------------------- |
| `0x00000` | 4 KB   | MBR (part of the UF2 bootloader)        |
| `0x01000` | 20 KB  | MCUboot (~16.5 KB)                      |
| `0x06000` | 460 KB | Slot 0: running image                   |
| `0x79000` | 460 KB | Slot 1: OTA download                    |
| `0xEC000` | 32 KB  | Settings (BLE bonds)                    |
| `0xF4000` | 48 KB  | Adafruit UF2 bootloader (never touched) |

**DK:** MCUboot 64 KB and slot 0 (928 KB) in internal flash. Slot 1 (928 KB) is on the external 8 MB mx25r64 SPI flash.

**Boot chain (XIAO):** UF2 bootloader → MCUboot → app. The first flash is `usb-upgrade.uf2` (MCUboot plus the signed app).

**OTA flow:**

1. Build a signed `dfu_application.zip`.
2. Device Manager uploads it over SMP into slot 1, while the old app keeps running.
3. The image is marked "test", and the board resets.
4. MCUboot checks the hash and signature, then swaps the slots (swap-using-move).
5. The new app confirms itself after Bluetooth starts.

**Failsafes:**

- Wrong key or unsigned image → rejected.
- Corrupted download → hash fails, image rejected.
- Interrupted upload → never marked "test".
- Signed but faulty image → not confirmed, so it reverts on the next reset.
- Power loss mid-swap → the swap resumes on the next boot.
- UF2 recovery: double-tap reset.

### 4. Closed-loop AI development

PPG sensor driver (SparkFun SEN-15219) loop: **write → build → flash → measure → commit or revert.** Verification used real instruments:

- Saleae (I2C decode)
- PPK2 (current)
- Serial logs
- ztest in QEMU

| Req                                  | Result                            |
| ------------------------------------ | --------------------------------- |
| REQ-PPG-01: app mode ≤ 1.5 s        | 256 ms                            |
| REQ-PPG-02: no I2C errors in 60 s    | 4,490 reads, 0 errors             |
| REQ-PPG-03: valid BPM ≤ 10 s        | 6.9 s, 57–60 BPM (watch: 58–60) |
| REQ-PPG-04: no finger → no BPM      | Pass                              |
| REQ-PPG-05: configurable poll period | 40.06 ms mean                     |

- **Low-power feature:** duty-cycled measurement windows, with before/after current measured on the PPK2.
- **Failures fixed during the loop:** 1.8 V I/O on the DK, sensor rail dropping below 1.7 V with the PPK2 in series, the DK dropping off USB, and corrupted PPK2 data.
- Full log: `hil/ppg_max32664/HIL_LOG.md`.

### 5. Fleet management (Memfault / nRF Cloud)

- **Device ID:** taken from the chip's hardware ID, so each board is a separate device.
- **Version:** read from the `VERSION` file, and matches the MCUboot image version.
- **OTA:** Device Manager's "Check for Updates" works through the Memfault MCUmgr group.
- **Coredumps:** collected by the Memfault SDK and decoded with `zephyr.elf`.
- **Reboot reasons:** FOTA resets are tagged as "Firmware Update".
- **Metrics:** Zephyr defaults, Bluetooth, battery SoC, `sessions_completed`, `therapy_time_ms`, `pulse_bpm`, `safety_events`.
- **Per-session metrics:** `target_mmhg`, `peak_mmhg`, `cycles_done`, `completed`.
- **Trace events:** `session_timeout`, `pressure_limit`, `config_rejected`, `driver_fault`, `inflate_timeout`.

### 6. Data collection and transmission

| Data                                    | How often                        | Path                               | Why                                      |
| --------------------------------------- | -------------------------------- | ---------------------------------- | ---------------------------------------- |
| Pressure, pulse, state, cycle, flags    | 1 Hz                             | BLE notify to phone                | Live session view                        |
| Pulse (PPG)                             | 30 s window, at least every 60 s | BLE + Memfault metric              | Body response; duty-cycled to save power |
| Heartbeat metrics                       | Every 15 min                     | MDS → phone → HTTPS → nRF Cloud | Device health, battery, usage            |
| Session metrics                         | End of each session              | Same                               | Therapy record per session               |
| Trace events, coredumps, reboot reasons | When they happen                 | Same                               | Safety and debugging                     |

Data is buffered on the device (4 KB of event storage) until a paired phone connects.

**Simulated for now:**

- Session pressure: the MPRLS driver works, but its readings aren't used in the control loop yet.
- Battery SoC: the DK runs on USB power.

## **Final Report**

**SRS Validation:**

* Based on your quantified system performance, comment on how you achieved or fell short of your expected software requirements.
* Validate at least three software requirements, showing how you tested and your proof of work (videos, images, logic analyzer/oscilloscope captures, etc.).

| ID     | Description                                                                                                                                                                                                                                                                                                                                                                                           |
| ------ | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| SRS-01 | Partially met. The system attempts to periodically use measurements from the PPG to determine the level of compression, however since obtaining accurate measurements from the sensor proved to be challenging, the system runs mostly on a default mode, to which we added the option for the user to customize their sessions (time compressing, frequency) according to their preferences as well. |
| SRS-02 | Achieved. We were able to measure the pressure within our compression wrap at all times and added safety limits to it.                                                                                                                                                                                                                                                                                |
| SRS-03 | Met. Full sessions on hardware confirmed the system re-reads cuff pressure after each compression and returns to idle monitoring when the session ends.                                                                                                                                                                                                                                               |
| SRS-04 | Met. Sensor data and wrap status are updated and controlled through a dashboard using BLE communication.                                                                                                                                                                                                                                                                                              |
| SRS-05 | Met, pressure sensor error,  motor power loss, and ppg each produced an alert in the log.                                                                                                                                                                                                                                                                                                          |

SRS-02 Serial terminal of cycle timing while maintaining pressure under 30 mmHG

![1797135653508](/image/README/1797135653508.png)![]()

SRS04- Wireless dashboard displaying calf wrap info

![1797137452604](image/README/1797137452604.png)





SRS05- Serial terminal alerts of PPG errors, and system refusing to start if pressure sensor is disconnected (safety concerns)

![]()![1797135670614](/image/README/1797135670614.png)

**HRS Validation**

* Based on your quantified system performance, comment on how you achieved or fell short of your expected hardware requirements.
* Validate at least three hardware requirements, showing how you tested and your proof of work (videos, images, logic analyzer/oscilloscope captures, etc.).

| ID     | Description                                                                                                                                                                                                              |
| ------ | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| HRS-01 | Partially met. Pressure sensor works well, while PPG is capable of recording readings but not constantly or at a high precision.                                                                                         |
| HRS-02 | Met.                                                                                                                                                                                                                     |
| HRS-03 | Done.                                                                                                                                                                                                                    |
| HRS-04 | Met. BLE communication to a laptop dashboard established with real time updates.                                                                                                                                         |
| HRS-05 | Met.                                                                                                                                                                                                                     |
| HRS-06 | NA. We changed our design to 2 Li-ion batteries, one powering the xiao and all its directly peripherals. While another was connected into a boost converter (5V going into the motor driver) which powered the air pump. |

HRS-02- Video of pressure sensor readings as calf wrap inflates/deflates: [https://drive.google.com/file/d/1pWTyKy1ejnqfGtMmDPkZKJ0-7ROa6ex0/view?usp=sharing](https://drive.google.com/file/d/1pWTyKy1ejnqfGtMmDPkZKJ0-7ROa6ex0/view?usp=sharing)

HRS-05 Mechanical relief valve and solenoid connected to the tubing system to let air out

![1797135692308](/image/README/1797135692308.png)

HRS-06 Image of batteries powering boost converter-> motor driver, and Xiao:

![1797135707203](/image/README/1797135707203.png)

* **What parts of your project would you consider a success? Why?**

The mechanical system and control proved to work out pretty well. We were able to buy a pharmacy pressure wrap and use an air pump to inflate it. The pump directly connected to the pressure sensor and  a solenoid, allowing us to deflate the compression as needed and keep track of our internal pressure at all times. The wireless communication via BLE and over the air updates also worked well. W e used BLE for  giving us real time status on our system and streaming sensor data, as well as allowing us to determine default and personalized settings, initiating and ending compression cycles through an interactive dashboard.

* **What parts of your project didn’t go well? Why?**

High voltage from the driver feedback into the xiao elevating sensors and actuators power rail.

PPG sensor not able to constantly detect heart rate, especially on the calf region. They are designed for only fingertips and already struggle there, especially in bright environments and cold hands for example.

* **If you had to do it again, how might you change your development approach given the finite time and money resources?**
* **Would you change your system design after this development cycle?**

Using BLE as our wireless communication system was probably the right choice for us. Our device didn’t require very long range reach, and thinking of scaling the product we would need many nodes sending and receiving data from their dashboard. But introducing features to recognize other devices, for example a family feature for example and having separate devices recognize and communicate with each other could be interesting as long as they were secure links and didn't interfere with the actual compression cycles. One of our main differentiators was also to design a portable product, so having an efficient communication system that allowed our batteries to last longer was also important.

For our sensors, we would definitely consider other models of PPG sensors, or other sensors to detect heart rate and blood flow accurately. Talking to one of the judges who mentioned to be working on a similar startup, he mentioned their system kept their heart rate sensor on fingertips and simply considered the delay taken for the blood to reach the calf region, since taking measurements on the leg proved challenging. So we would also more likely have to maintain a similar approach in order to increase sensor readings reliability.

We mostly tested our wrap on arms, which was easier to pass across different people and allowed our ppg sensor to stay close to people's fingertips, looking for measurements. In an actual commercialized version, we would require longer wraps , more adapted to the calves and would conduct more testing on synchronizing prototypes and/or allowing them to accept distinct personalizations.

In addition to these questions, include evidence of your product working.

* **Images of your final product hardware implementation**

![1797135741141](/image/README/1797135741141.png)

 A <=5 minute video demonstrating:

* A brief introduction to your product
* Your product’s hardware is operating as designed (sensors collect data, actuators perform operations, algorithms manipulate data, etc.)
* Memfault and/or AWS IoT integration features for device management and data collection
* And… anything else you think is critical!

[drive.google.com/file/d/1uzlygC8HGmeWPAApra0Hs5E2tPATKyle/view?usp=sharing](https://drive.google.com/file/d/1uzlygC8HGmeWPAApra0Hs5E2tPATKyle/view?usp=sharing)

Ensure your source code for all firmware and software is uploaded into this repository.

AI Disclosure: How did you leverage AI throughout this project?

We used AI mostly to help us while writing and testing different features, collecting instant data on their performance, as well as debugging, especially the wireless mechanism.

**
