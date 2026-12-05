#!/usr/bin/env python3
"""Writes data/unicode/names.z, the character names for the character info
(View > Byte View, status bar), from Python's unicodedata.

The file is qCompress() data (4-byte big-endian length + zlib) of lines:
  "<hex code point> <NAME>"          one character
  "R <first> <last> <PREFIX>"        a range named PREFIX + the code point in hex
                                     (CJK UNIFIED IDEOGRAPH-4E00 ...)
Control characters get their common alias names.

Run: python3 data/unicode/generate.py  (after a Python update with a newer
Unicode version)."""
import os, re, struct, sys, unicodedata, zlib

CONTROLS = ["NULL", "START OF HEADING", "START OF TEXT", "END OF TEXT", "END OF TRANSMISSION", "ENQUIRY",
            "ACKNOWLEDGE", "BELL", "BACKSPACE", "CHARACTER TABULATION", "LINE FEED (LF)", "LINE TABULATION",
            "FORM FEED (FF)", "CARRIAGE RETURN (CR)", "SHIFT OUT", "SHIFT IN", "DATA LINK ESCAPE",
            "DEVICE CONTROL ONE", "DEVICE CONTROL TWO", "DEVICE CONTROL THREE", "DEVICE CONTROL FOUR",
            "NEGATIVE ACKNOWLEDGE", "SYNCHRONOUS IDLE", "END OF TRANSMISSION BLOCK", "CANCEL", "END OF MEDIUM",
            "SUBSTITUTE", "ESCAPE", "INFORMATION SEPARATOR FOUR", "INFORMATION SEPARATOR THREE",
            "INFORMATION SEPARATOR TWO", "INFORMATION SEPARATOR ONE"]
EXTRA = {0x7F: "DELETE", 0x85: "NEXT LINE (NEL)"}

lines = []
ranges = []   # [first, last, prefix]
for cp in range(0x110000):
    if cp < 0x20:
        name = CONTROLS[cp]
    elif cp in EXTRA:
        name = EXTRA[cp]
    else:
        name = unicodedata.name(chr(cp), "")
    if not name:
        continue
    m = re.fullmatch(r"(.*-)([0-9A-F]{4,6})", name)
    if m and int(m.group(2), 16) == cp:
        prefix = m.group(1)
        if ranges and ranges[-1][2] == prefix and ranges[-1][1] == cp - 1:
            ranges[-1][1] = cp
        else:
            ranges.append([cp, cp, prefix])
        continue
    lines.append("%X %s" % (cp, name))
text = "\n".join(["R %X %X %s" % (a, b, p) for a, b, p in ranges] + lines) + "\n"
data = text.encode("ascii")
out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "names.z")
with open(out, "wb") as f:
    f.write(struct.pack(">I", len(data)) + zlib.compress(data, 9))
print("Unicode", unicodedata.unidata_version, len(lines), "names,", len(ranges), "ranges,",
      len(data), "->", os.path.getsize(out), "bytes")
