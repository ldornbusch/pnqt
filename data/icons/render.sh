#!/bin/sh
# Renders the application icon pnqt.svg to the PNG sizes that are compiled
# into the program (:/icons/pnqt-<size>.png) and installed into the icon
# theme. Run after changing the SVG (needs rsvg-convert, package librsvg2-bin).
cd "$(dirname "$0")" || exit 1
for size in 16 24 32 48 64 128 256; do
    rsvg-convert -w "$size" -h "$size" pnqt.svg -o "pnqt-$size.png" || exit 1
done
