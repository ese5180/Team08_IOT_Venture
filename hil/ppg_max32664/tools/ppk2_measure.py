#!/usr/bin/env python3
"""
Measure sensor current with a Nordic PPK2 in AMPERE METER mode.

Wiring (README 3.7, low-power): DK VDD -> PPK2 VIN, PPK2 VOUT -> sensor
power (the only path), PPK2 GND -> DK GND. The DK powers the sensor; the
PPK2 only measures. Turning "DUT power" on closes the PPK2's internal
switch between VIN and VOUT, so the sensor is unpowered until then.

    ~/ppk2-venv/bin/python tools/ppk2_measure.py <seconds> <out_prefix> [--settle S]

Known behaviour (HIL_LOG): closing the switch causes a ~7 ms inrush of up
to ~1.2 A into the sensor's capacitors, which resets the DK. So the script
switches power on ONCE, waits --settle seconds (default 8) for the DK to
reboot and the firmware to bring the hub up, and only then records.
The PPK2 opens the switch again when the script exits.

Writes <out_prefix>.csv (1 ms averages) and <out_prefix>_summary.txt.
"""
import statistics
import sys
import time

from ppk2_api.ppk2_api import PPK2_API, PPK2_MP

VOLTAGE_MV = 1800  # = DK I/O rail. Never raise: sensor pull-ups connect to 1.8 V nRF pins


def main():
    secs, prefix = float(sys.argv[1]), sys.argv[2]
    settle = float(sys.argv[sys.argv.index("--settle") + 1]) if "--settle" in sys.argv else 8.0
    # --source: PPK2 POWERS the sensor at VOLTAGE_MV (source meter) instead of
    # measuring in series with the DK supply. Regulated output, no shunt
    # burden drop on the sensor rail, and inrush comes from the PPK2, not the DK.
    source = "--source" in sys.argv

    ports = PPK2_API.list_devices()
    if not ports:
        sys.exit("no PPK2 found")
    # PPK2_MP reads the serial port in a background thread. The plain
    # PPK2_API loop dropped bytes (~19 of 100 kS/s) and every dropped byte
    # shifts the 4-byte sample framing, producing impossible (>1 A) values.
    ppk = PPK2_MP(ports[0], buffer_max_size_seconds=5, buffer_chunk_seconds=0.05,
                  timeout=1, write_timeout=1, exclusive=True)
    ppk.get_modifiers()
    ppk.set_source_voltage(VOLTAGE_MV)  # set BEFORE enabling the output
    if source:
        ppk.use_source_meter()
    else:
        ppk.use_ampere_meter()
    ppk.toggle_DUT_power("ON")
    ppk.start_measuring()
    # Discard the inrush + DK reboot. Parse (not just drop) the bytes so the
    # 4-byte sample framing stays aligned for the real measurement.
    t_settle = time.time() + settle
    while time.time() < t_settle:
        data = ppk.get_data()
        if data:
            ppk.get_samples(data)
        time.sleep(0.01)

    samples = []  # uA, ~100 kS/s
    t_end = time.time() + secs
    while time.time() < t_end:
        data = ppk.get_data()
        if data:
            s, _ = ppk.get_samples(data)
            samples.extend(s)
        time.sleep(0.01)
    ppk.stop_measuring()
    ppk.toggle_DUT_power("OFF")

    if not samples:
        sys.exit("no samples received")
    rate = len(samples) / secs
    # 1 ms averages for the CSV and for a robust peak
    per_ms = max(1, int(rate / 1000))
    ms = [statistics.fmean(samples[i:i + per_ms]) for i in range(0, len(samples), per_ms)]
    with open(prefix + ".csv", "w") as f:
        f.write("t_ms,current_uA\n")
        for i, v in enumerate(ms):
            f.write(f"{i},{v:.2f}\n")

    s_sorted = sorted(samples)
    n = len(s_sorted)
    summary = (
        f"duration_s={secs}\nsamples={n} (~{rate/1000:.1f} kS/s)\n"
        f"avg_uA={statistics.fmean(samples):.1f}\n"
        f"peak_uA={s_sorted[-1]:.1f}\npeak_1ms_avg_uA={max(ms):.1f}\n"
        f"min_uA={s_sorted[0]:.1f}\np01_uA={s_sorted[n // 100]:.1f}\n"
        f"median_uA={s_sorted[n // 2]:.1f}\np99_uA={s_sorted[n * 99 // 100]:.1f}\n"
    )
    open(prefix + "_summary.txt", "w").write(summary)
    print(summary)


if __name__ == "__main__":
    main()
