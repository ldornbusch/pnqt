#!/bin/sh
# Renders the application icon pnqt.svg to the PNG sizes that are compiled
# into the program (:/icons/pnqt-<size>.png) and installed into the icon
# theme. Run after changing the SVG (needs rsvg-convert, package librsvg2-bin).
cd "$(dirname "$0")" || exit 1
for size in 16 24 32 48 64 128 256; do
    rsvg-convert -w "$size" -h "$size" pnqt.svg -o "pnqt-$size.png" || exit 1
done
# The Windows icon (data/windows/pnqt.ico): the same PNGs in one file.
python3 - <<'PY' || exit 1
import struct
sizes = [16, 24, 32, 48, 64, 128, 256]
images = [open(f"pnqt-{s}.png", "rb").read() for s in sizes]
head = struct.pack("<HHH", 0, 1, len(sizes))
offset = 6 + 16 * len(sizes)
for s, d in zip(sizes, images):
    head += struct.pack("<BBBBHHII", s % 256, s % 256, 0, 0, 1, 32, len(d), offset)
    offset += len(d)
open("../windows/pnqt.ico", "wb").write(head + b"".join(images))
PY
