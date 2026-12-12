#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Checks docs/FLOATS.md against the reference's gcc -O0 objects: the
functions its tables list are exactly the ported ones that use floating
point, and no ported function calls the C math library.

Run in the container, after `make -C ref/build`:
  python3 tools/fmap/floats.py [document [classes file]]"""
import os
import re
import sys

import extract
import fmap

# SSE scalar arithmetic, conversions and moves, and the x87 instructions.
# movups is left out: gcc copies structs with it.
FP = re.compile(r"^(?:(?:mov|add|sub|mul|div|sqrt|min|max|u?comi)s[sd]|"
                r"cvt\w+|f(?:ld|st|ild|ist|add|sub|mul|div|com|ucom)\w*)$")
MATH = {"sqrt", "sin", "cos", "tan", "asin", "acos", "atan", "atan2", "exp",
        "log", "log10", "pow", "floor", "ceil", "fabs", "fmod", "ldexp",
        "frexp", "modf", "sinh", "cosh", "tanh"}


def uses():
    """The (file, function) pairs with a floating-point instruction."""
    out = set()
    for o in sorted(os.listdir(fmap.OBJ)):
        if not o.endswith(".o"):
            continue
        cur = None
        for line in extract.run("objdump", "-d", "--no-show-raw-insn",
                                os.path.join(fmap.OBJ, o)).split("\n"):
            m = re.match(r"^[0-9a-f]+ <(\S+)>:$", line)
            if m:
                cur = (o[:-2] + ".c", m.group(1))
                continue
            m = re.match(r"^\s*[0-9a-f]+:\t(\S+)", line)
            if m and FP.match(m.group(1)):
                out.add(cur)
    return out


def main():
    doc = sys.argv[1] if len(sys.argv) > 1 else \
        os.path.join(fmap.ROOT, "docs", "FLOATS.md")
    t, funcs, data, cls, seam, use, gcls = fmap.build()
    bad = list(fmap.errors)
    ported = set(k for k in funcs if cls[k][0] in fmap.PORTED)
    want = set(n for f, n in uses() & ported)
    text = open(doc, encoding="utf-8").read()
    body = text[text.index("## The port's uses"):text.index("## Not ported")]
    listed = set()
    for line in body.split("\n"):
        if line.startswith("| `"):
            listed |= set(re.findall(r"`(\w+)`", line.split("|")[1]))
    listed |= set(re.findall(r"^`(\w+)` sets", body, re.M))
    for n in sorted(want - listed):
        bad.append(n + " uses floating point and isn't in the tables")
    for n in sorted(listed - want):
        bad.append(n + " is in the tables but isn't a ported function that "
                   "uses floating point")
    for k in sorted(ported):
        m = [n for f, n in funcs[k]["calls"] if f is None and n in MATH]
        if m:
            bad.append("%s calls %s" % (k[1], ", ".join(m)))
    if bad:
        print("\n".join(bad))
        sys.exit("floats: %d errors" % len(bad))
    print("floats: %d ported functions use floating point, all listed; "
          "none calls the math library" % len(want))


if __name__ == "__main__":
    main()
