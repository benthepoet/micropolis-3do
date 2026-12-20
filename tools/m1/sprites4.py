#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Convert the original sprite pictures to 4-bit coded cel data for the 3DO.

Reads ref/micropolis-activity/images/obj<type>-<n>.xpm: the 8 sprite types
of w_sprite.c (1 train, 2 helicopter, 3 plane, 4 ship, 5 monster,
6 tornado, 7 explosion, 8 bus), frame n + 1 of each, 32 or 48 pixels
square, 12 colours and "None" for see-through. Writes:

  sprites.4bpp  every frame, type by type, each a coded 4-bit cel with its
                preamble in the CCB: rows of width / 2 bytes, the left
                pixel in the high nibble.
  sprites.plut  16 big-endian 16-bit entries. Entry 0 is 0, which the cel
                engine doesn't draw: see-through. The others are the
                colours, in order of first use, with tiles4.py's conversion.
  sprites.h     for C: the size of each type, how many frames it has, and
                where each frame starts in sprites.4bpp.

render.py reads the same files, so the PC render and the 3DO frame buffer
should agree bit for bit.

A colour that converts to 0 would be see-through too. Black does, so it is
written as BLACK: blue 1 of 31. CCB_NOBLK doesn't help, as it acts on what
is written, not on what is read.

Standard library only. Usage: sprites4.py IMAGEDIR OUTDIR
"""
import os
import re
import struct
import sys

TYPES = 8
BLACK = 0x0001


def read_xpm(path):
    """Return (size, pixels): pixels is a list of rows of colour specs,
    None for see-through."""
    text = open(path, encoding="ascii").read()
    strings = re.findall(r'"((?:[^"\\]|\\.)*)"', text)
    w, h, ncolors, cpp = (int(v) for v in strings[0].split()[:4])
    if w != h or w not in (32, 48):
        sys.exit("%s: unexpected size %dx%d" % (path, w, h))
    keys = {}
    for line in strings[1:1 + ncolors]:
        fields = line[cpp:].split()
        spec = fields[fields.index("c") + 1]
        if spec.lower() == "none":
            keys[line[:cpp]] = None
        elif re.fullmatch(r"#[0-9A-Fa-f]{12}", spec):
            keys[line[:cpp]] = spec.lower()
        else:
            sys.exit("%s: unexpected colour spec %r" % (path, spec))
    rows = strings[1 + ncolors:1 + ncolors + h]
    if len(rows) != h or any(len(r) != w * cpp for r in rows):
        sys.exit("%s: pixel rows do not match the header" % path)
    return w, [[keys[r[x * cpp:(x + 1) * cpp]] for x in range(w)]
               for r in rows]


def rgb555(spec):
    r, g, b = (int(spec[1 + 4 * i:5 + 4 * i], 16) >> 11 for i in range(3))
    v = (r << 10) | (g << 5) | b
    return v if v else BLACK


def frames(imagedir):
    """Return {type: [path, ...]} for frames 1 up, as the original names
    them."""
    out = {}
    for t in range(1, TYPES + 1):
        paths = []
        while os.path.exists(os.path.join(imagedir,
                                          "obj%d-%d.xpm" % (t, len(paths)))):
            paths.append(os.path.join(imagedir,
                                      "obj%d-%d.xpm" % (t, len(paths))))
        if not paths:
            sys.exit("no pictures for sprite type %d" % t)
        out[t] = paths
    return out


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    imagedir, outdir = sys.argv[1], sys.argv[2]
    colours = []                 # the PLUT, from entry 1
    data = bytearray()
    sizes, counts, starts = {}, {}, {}
    for t, paths in sorted(frames(imagedir).items()):
        counts[t] = len(paths)
        starts[t] = []
        for path in paths:
            size, pixels = read_xpm(path)
            if sizes.setdefault(t, size) != size:
                sys.exit("%s: not the size of its type's other frames" % path)
            starts[t].append(len(data))
            for row in pixels:
                index = []
                for spec in row:
                    if spec is None:
                        index.append(0)
                        continue
                    v = rgb555(spec)
                    if v not in colours:
                        colours.append(v)
                    index.append(1 + colours.index(v))
                data += bytes((index[x] << 4) | index[x + 1]
                              for x in range(0, size, 2))
    if len(colours) > 15:
        sys.exit("%d colours do not fit a 4-bit cel" % len(colours))
    plut = [0] + colours + [0] * (15 - len(colours))
    os.makedirs(outdir, exist_ok=True)
    open(os.path.join(outdir, "sprites.4bpp"), "wb").write(bytes(data))
    open(os.path.join(outdir, "sprites.plut"), "wb").write(
        struct.pack(">16H", *plut))
    most = max(counts.values())
    with open(os.path.join(outdir, "sprites.h"), "w") as h:
        h.write("/* Made by tools/m1/sprites4.py from the original's "
                "pictures. */\n")
        h.write("#define SPRITE_BYTES %dL\n" % len(data))
        h.write("#define SPRITE_FRAMES %d\n" % most)
        h.write("/* By type, 1 to %d. */\n" % TYPES)
        h.write("static const int sprite_size[%d] = { 0, %s };\n"
                % (TYPES + 1, ", ".join(str(sizes[t])
                                        for t in range(1, TYPES + 1))))
        h.write("static const int sprite_count[%d] = { 0, %s };\n"
                % (TYPES + 1, ", ".join(str(counts[t])
                                        for t in range(1, TYPES + 1))))
        h.write("/* Where frame f (from 1) of a type starts. */\n")
        h.write("static const long sprite_start[%d][%d] = {\n"
                % (TYPES + 1, most + 1))
        h.write("    { 0 },\n")
        for t in range(1, TYPES + 1):
            h.write("    { 0, %s },\n" % ", ".join(str(v) for v in starts[t]))
        h.write("};\n")


if __name__ == "__main__":
    main()
