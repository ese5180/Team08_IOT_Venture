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
