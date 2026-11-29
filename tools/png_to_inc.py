#!/usr/bin/env python3
"""Turn a PNG into a C++ include with its raw RGBA pixels.

Usage: python3 tools/png_to_inc.py art/loot_bags.png src/game/loot_bags.inc kLootBags
Needs Pillow (pip install pillow). Rerun after editing the PNG.
"""
import sys

from PIL import Image

src, dst, name = sys.argv[1], sys.argv[2], sys.argv[3]
im = Image.open(src).convert("RGBA")
w, h = im.size
data = im.tobytes()
with open(dst, "w") as f:
    f.write(f"// Generated from {src} by tools/png_to_inc.py. Do not edit by hand.\n")
    f.write(f"constexpr int {name}W = {w}, {name}H = {h};\n")
    f.write(f"const unsigned char {name}[{w} * {h} * 4] = {{\n")
    for i in range(0, len(data), 32):
        f.write("    " + ",".join(str(b) for b in data[i:i + 32]) + ",\n")
    f.write("};\n")
