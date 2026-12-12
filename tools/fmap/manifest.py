#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Checks tests/STATE_MANIFEST against the pinned source: every global, and
every field of SimSprite and SimView, is on exactly one line; what is hashed
is core state (docs/FUNCTION_MAP.md) and has the size its line gives; tables
are never written; everything left out has a reason; and the worked examples
of the hash are right.

Run in the container, after `make -C ref/build`:
  python3 tools/fmap/manifest.py [manifest]"""
import collections
import os
import re
import struct
import sys

import fmap

MANIFEST = os.path.join(fmap.ROOT, "tests", "STATE_MANIFEST")
HEADER = os.path.join(fmap.SRC, "headers", "view.h")
SIZE = {"u8": 1, "s16": 2, "s32": 4, "f32": 4, "place": 4}
CTYPE = {"char": "u8", "short": "s16", "int": "s32", "QUAD": "s32"}


def parse(path):
    """{"hash": [(type, name, dims)], "sprite"/"view": [(type, field)],
    "leave": {name: reason}, "table"/"platform": [(file, name)]}"""
    m = {"hash": [], "sprite": [], "view": [], "leave": {}, "table": [],
         "platform": [], "vector": [], "errors": []}
    for i, line in enumerate(open(path), 1):
        line = line.split("#")[0].strip()
        if not line:
            continue
        word, _, rest = line.partition(" ")
        a = re.match(r"^(\w+) (\w+)((?:\[\d+\])*)$", rest)
        if word in ("hash", "sprite", "view") and a and a.group(1) in SIZE \
                and (word == "hash" or not a.group(3)):
            dims = [int(d) for d in re.findall(r"\d+", a.group(3))]
            m[word].append((a.group(1), a.group(2)) +
                           ((dims,) if word == "hash" else ()))
        elif word == "vector" and "=" in rest:
            v, h = rest.split("=")
            m["vector"].append((v.split()[0], v.split()[1:], h.strip()))
        elif word == "leave" and ":" in rest:
            names, why = rest.split(":", 1)
            if not why.strip():
                m["errors"].append("line %d: no reason given" % i)
            for n in names.split():
                if n in m["leave"]:
                    m["errors"].append(n + " is left out twice")
                m["leave"][n] = why.strip()
        elif word in ("table", "platform") and ":" in rest:
            f, names = rest.split(":")
            m[word] += [(f, n) for n in names.split()]
        else:
            m["errors"].append("line %d: can't read: %s" % (i, line))
    return m


def words(ty, values):
    """The values of one array as 32-bit words, in canonical form."""
    if ty == "f32":
        b = b"".join(struct.pack(">f", float(v)) for v in values)
    else:
        n = SIZE[ty]
        b = b"".join((int(v) % (1 << 8 * n)).to_bytes(n, "big")
                     for v in values)
    b += b"\0" * (-len(b) % 4)
    return [int.from_bytes(b[i:i + 4], "big") for i in range(0, len(b), 4)]


def checksum(ws):
    h = 2166136261
    for w in ws:
        h = ((h << 5 | h >> 27) & 0xffffffff) ^ w
        h = h * 9225 & 0xffffffff
    return h


def fields(name):
    """{field: C type, or "*" for a pointer or an X11 or Tk type}"""
    src = open(HEADER, encoding="latin-1").read()
    body = re.search(r"typedef struct %s \{(.*?)\n\}" % name, src,
                     re.S).group(1)
    body = re.sub(r"/\*.*?\*/", "", body, flags=re.S)
    out = {}
    for decl in body.split(";"):
        a = re.match(r"^\s*((?:(?:struct|unsigned) )?\w+)\s+(.*)$", decl, re.S)
        if not a:
            continue
        for n in a.group(2).split(","):
            out[n.strip().lstrip("*")] = "*" if "*" in n else a.group(1)
    return out


def main():
    m = parse(sys.argv[1] if len(sys.argv) > 1 else MANIFEST)
    sys.argv = sys.argv[:1]
    t, funcs, data, cls, seam, use, gcls = fmap.build()
    bad = list(fmap.errors) + m["errors"]
    strip = lambda n: re.sub(r"\.\d+$", "", n)
    have = collections.Counter((g[0], strip(g[1])) for g in data)
    owner = collections.defaultdict(list)
    for g in data:
        owner[g[1]].append(g)
    listed = collections.Counter(m["table"] + m["platform"])

    def one(n):
        """The global a hash or leave line names; only core ones count."""
        g = [x for x in owner[n] if gcls[x] == "core"]
        if len(g) != 1:
            bad.append("%s: not the name of one core global" % n)
            return None
        listed[g[0][0], n] += 1
        return g[0]

    for ty, n, dims in m["hash"]:
        g = one(n)
        if not g:
            continue
        want = SIZE[ty]
        for d in dims:
            want *= d
        got = data[g]["size"]
        # An array behind a pointer, or behind a row of pointers: the
        # object file doesn't hold its size.
        if got != want and not (dims and got in (4, 4 * dims[0])
                                and got < want):
            bad.append("%s: the manifest gives %d bytes, the source %d"
                       % (n, want, got))
    for n in m["leave"]:
        if "." not in n:
            one(n)
    for kind, name in (("sprite", "SimSprite"), ("view", "SimView")):
        src = fields(name)
        seen = collections.Counter(f for ty, f in m[kind])
        seen.update(n.split(".")[1] for n in m["leave"]
                    if n.startswith(kind + "."))
        for ty, f in m[kind]:
            if f in src and CTYPE.get(src[f]) != ty:
                bad.append("%s.%s: the manifest says %s, the source %s"
                           % (kind, f, ty, src[f]))
        for f in sorted(set(src) | set(seen)):
            if f not in src:
                bad.append("%s.%s: no such field" % (kind, f))
            elif seen[f] != 1:
                bad.append("%s.%s is on %d lines" % (kind, f, seen[f]))
    for ty, v, h in m["vector"]:
        got = "%08x" % checksum(words(ty, v))
        if got != h:
            bad.append("vector %s %s hashes to %s" % (ty, " ".join(v), got))
    if not m["vector"]:
        bad.append("no vector lines")
    table, platform = set(m["table"]), set(m["platform"])
    for g in sorted(data):
        k = (g[0], strip(g[1]))
        if k in table and (use[g][0] or data[g]["kind"] not in "DR"):
            bad.append("%s %s is listed as a table but isn't constant" % k)
        if (k in platform) != (gcls[g] == "platform"):
            bad.append("%s %s is %s in the function map" % (k + (gcls[g],)))
    for k in sorted(set(have) | set(listed)):
        if have[k] != listed[k]:
            bad.append("%s %s: %d in the source, %d in the manifest"
                       % (k + (have[k], listed[k])))
    if bad:
        print("\n".join(bad))
        sys.exit("manifest: %d errors" % len(bad))
    print("manifest: %d globals: %d hashed, %d left out with a reason, "
          "%d constant tables, %d platform"
          % (len(data), len(m["hash"]),
             sum("." not in n for n in m["leave"]), len(m["table"]),
             len(m["platform"])))


if __name__ == "__main__":
    main()
