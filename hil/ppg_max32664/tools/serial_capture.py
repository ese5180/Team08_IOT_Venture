#!/usr/bin/env python3
"""
Capture the DK's Zephyr console to a text file (ANSI colours stripped).
    python3 tools/serial_capture.py <seconds> <outfile> [--reset]
--reset resets the nRF first (via nrfutil) so the log starts at boot.
"""
import re
import subprocess
import sys
import time

import serial

PORT = "/dev/tty.usbmodem0010507589273"  # nRF7002 DK: console is on the 2nd VCOM
SERIAL_NO = "1050758927"


def main():
    secs, out = float(sys.argv[1]), sys.argv[2]
    s = serial.Serial(PORT, 115200, timeout=0.2)
    s.reset_input_buffer()
    if "--reset" in sys.argv:
        subprocess.Popen(["nrfutil", "device", "reset", "--serial-number", SERIAL_NO],
                         stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    t, raw = time.time(), b""
    while time.time() - t < secs:
        raw += s.read(1024)
    text = re.sub(r"\x1b\[[0-9;]*m", "", raw.decode(errors="replace"))
    open(out, "w", encoding="utf-8").write(text)
    print(text)


if __name__ == "__main__":
    main()
