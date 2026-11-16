#!/usr/bin/env python3
"""
Render a captured serial log (plain text) as a terminal-window PNG for the
README. The text is the exact UART output; only the styling is added.

Capture + render (NCS toolchain Python has pyserial and Pillow):
    python3 tools/serial_capture.py 20 evidence/serial/finger_on.log
    python3 tools/serial_to_png.py evidence/serial/finger_on.log \
        evidence/serial/finger_on.png --title "Finger on sensor"
"""
import argparse

from PIL import Image, ImageDraw, ImageFont

FONT = "/System/Library/Fonts/Menlo.ttc"
BG, FG, BAR = (30, 30, 30), (220, 220, 220), (55, 55, 55)
LEVEL_COLOURS = {"<err>": (255, 95, 87), "<wrn>": (255, 189, 46), "<inf>": (140, 200, 255)}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("log")
    ap.add_argument("png")
    ap.add_argument("--title", default="Serial console")
    ap.add_argument("--port", default="/dev/tty.usbmodem0010507589273  115200 8N1")
    ap.add_argument("--max-lines", type=int, default=40)
    args = ap.parse_args()

    lines = [l.rstrip("\r") for l in open(args.log, encoding="utf-8").read().splitlines()]
    lines = [l for l in lines if l.strip()][-args.max_lines:]

    font = ImageFont.truetype(FONT, 15)
    title_font = ImageFont.truetype(FONT, 13)
    lh, pad, bar_h = 20, 14, 30
    width = max(760, int(max((font.getlength(l) for l in lines), default=0)) + 2 * pad)
    height = bar_h + pad * 2 + lh * len(lines)

    img = Image.new("RGB", (width, height), BG)
    d = ImageDraw.Draw(img)
    d.rectangle([0, 0, width, bar_h], fill=BAR)
    for i, c in enumerate([(255, 95, 87), (255, 189, 46), (40, 200, 64)]):
        d.ellipse([12 + i * 20, 9, 24 + i * 20, 21], fill=c)
    d.text((80, 8), f"{args.title}  -  {args.port}", font=title_font, fill=(200, 200, 200))

    y = bar_h + pad
    for line in lines:
        colour = next((c for k, c in LEVEL_COLOURS.items() if k in line), FG)
        d.text((pad, y), line, font=font, fill=colour)
        y += lh
    img.save(args.png)
    print(f"wrote {args.png} ({width}x{height}, {len(lines)} lines)")


if __name__ == "__main__":
    main()
