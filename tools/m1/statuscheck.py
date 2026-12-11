#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Check a screen with M1's status lines shown against the PC render of
the same position, for tools/m1/fbcheck.sh.

The status is a cel drawn over the map (platform/m1/main.c, st_init):
4 rows of up to 36 characters, 8 x 10 pixels each, from (16, 16). Its
text can't be rendered on the PC (the font is the 3DO's), so this checks
what can be checked exactly:

- every pixel outside the status box equals the PC render;
- every pixel inside it is either the PC render's (the cel's transparent
  background) or one of the overlay's two colours (COLOURS);
- each of the 4 rows has drawn at least MIN_ROW pixels of overlay.

Usage: statuscheck.py SHOT.rgb555 PC.rgb555
Both are 320x240 big-endian 0RRRRRGGGGGBBBBB, as oprun and render.py
write them.
"""
import sys

W, H = 320, 240
X0, Y0, ROW_H, ROWS, COLS = 16, 16, 10, 4, 36
X1, Y1 = X0 + COLS * 8, Y0 + ROWS * ROW_H
MIN_ROW = 300   # the shortest row, "Map ... MATCH", draws over 1000


def rgb(r, g, b):
    return (r << 10) | (g << 5) | b


# The overlay's colours. Portfolio's DrawText8 with the system font draws
# light grey text on a dark grey box whatever the GrafCon's pens say: so
# in Opera, and in the owner's FZ-1 photos of M1 (PR #13), where no row
# is yellow or green either.
COLOURS = {rgb(24, 24, 24), rgb(6, 6, 6)}


def pixels(path):
    data = open(path, "rb").read()
    if len(data) != W * H * 2:
        sys.exit(f"{path}: {len(data)} bytes, not {W * H * 2}")
    return [(data[i] << 8) | data[i + 1] for i in range(0, len(data), 2)]


def main():
    shot, pc = pixels(sys.argv[1]), pixels(sys.argv[2])
    outside = foreign = 0
    rows = [0] * ROWS
    for y in range(H):
        for x in range(W):
            s, p = shot[y * W + x], pc[y * W + x]
            inside = X0 <= x < X1 and Y0 <= y < Y1
            if not inside:
                if s != p:
                    outside += 1
            elif s != p or s in COLOURS:
                if s in COLOURS:
                    rows[(y - Y0) // ROW_H] += 1
                else:
                    foreign += 1
    ok = outside == 0 and foreign == 0 and min(rows) >= MIN_ROW
    print(f"status shown: {'identical outside the box, overlay inside' if ok else 'DIFFERENT'}"
          f" (outside differ {outside}, foreign colours {foreign},"
          f" overlay pixels by row {rows})")
    sys.exit(0 if ok else 1)


main()
