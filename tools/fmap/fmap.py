#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""docs/FUNCTION_MAP.md, from the reference's object files and classes.txt.

Usage, in the container, after `make -C ref/build`:
  fmap.py          write docs/FUNCTION_MAP.md
  fmap.py check [classes file]
                   fail if the committed map differs, or a rule is broken

The rules:
  1. every function has exactly one class, and no line names a function the
     source doesn't have;
  2. a core function calls only core and split functions and the string and
     character functions in LIBC;
  3. a split function reaches outside the core, and everything it reaches is
     covered by a named seam;
  4. a function that isn't ported writes no core global, unless a `writes`
     line says why that is harmless. Stores through other pointers (a
     sprite, a view, a row of the map held in a local) are not seen."""
import collections
import fnmatch
import os
import re
import sys

import extract

ROOT = os.path.normpath(os.path.join(os.path.dirname(__file__), "..", ".."))
OBJ = os.path.join(ROOT, "build", "ref-gcc-O0", "sim")
SRC = os.path.join(ROOT, "ref", "micropolis-activity", "src", "sim")
OUT = os.path.join(ROOT, "docs", "FUNCTION_MAP.md")
LIBC = {"strlen", "strcpy", "strcmp", "strncmp", "rindex", "sprintf",
        "tolower", "__ctype_b_loc"}
PORTED = ("core", "split")
UI = re.compile(r'"(UI[A-Z][A-Za-z]*|DoPendTool|DropFireBombs)')
STORE = re.compile(r"\b(\w+)(?:\s*\[[^\]]*\])+\s*"
                   r"(?:[-+|&^*/]|<<|>>)?=(?!=)")

errors = []


def err(*a):
    errors.append(" ".join(str(x) for x in a))


def load(path):
    t = {"file": {}, "class": [], "draw": {}, "note": {}, "seam": {},
         "writes": {}, "drop": {}, "inside": {}, "global": set(),
         "done": set(), "group": collections.OrderedDict()}
    for line in open(path):
        line = line.split("#")[0].strip()
        if not line:
            continue
        word, rest = line.split(None, 1)
        if word == "file":
            f, c, g = rest.split()
            t["file"][f] = (c, g)
        elif word == "group":
            k, title = rest.split(None, 1)
            t["group"][k] = title
        elif word in ("draw", "seam", "drop"):
            k, v = rest.split("=")
            if ":" in v:
                v, inside = v.split(":")
                t["inside"][k.strip()] = inside.split()
            t[word][k.strip()] = v.split()
        elif word in ("note", "writes"):
            k, v = rest.split(":", 1)
            t[word][k.strip()] = v.strip()
        elif word == "done":
            t["done"] |= set(rest.split())
        elif word == "global":
            t["global"] |= set(rest.split(":")[1].split())
        elif word in ("core", "split", "platform", "out"):
            g, names = rest.split(":")
            t["class"].append((word, g.strip(), names.split()))
        else:
            sys.exit("classes.txt: " + line)
    return t


def bodies(funcs):
    """The source text of each function, from its line to the next one's."""
    by = collections.defaultdict(list)
    for (f, n), r in funcs.items():
        if "line" in r:
            by[f].append((r["line"], n))
    out = {}
    for f, v in by.items():
        src = open(os.path.join(SRC, f), encoding="latin-1").read().split("\n")
        v.sort()
        for i, (line, n) in enumerate(v):
            end = v[i + 1][0] - 1 if i + 1 < len(v) else len(src)
            out[f, n] = "\n".join(src[line - 1:end])
    return out


def classify(funcs, t):
    """{(file, name): (class, group)}. Exact names beat patterns, and both
    beat the file's default."""
    names = collections.defaultdict(list)
    for f, n in funcs:
        names[n].append(f)
    cls, exact = {}, {}
    for c, g, pats in t["class"]:
        if g not in t["group"]:
            err("unknown group", g)
        for p in pats:
            if "*" in p:
                hit = [k for k in funcs if fnmatch.fnmatch(k[1], p)]
                if not hit:
                    err("classes.txt: no function matches", p)
                for k in hit:
                    cls.setdefault(k, (c, g))
                continue
            if p not in names:
                err("classes.txt: no function", p)
            for f in names[p]:
                if (f, p) in exact:
                    err(p, "is classified twice")
                exact[f, p] = (c, g)
    cls.update(exact)
    for f, n in funcs:
        if (f, n) not in cls:
            if f not in t["file"]:
                err(f, n, "has no class")
            cls[f, n] = t["file"].get(f, ("?", "?"))
    for n in t["done"]:
        if not any(cls[f, n][0] in PORTED for f in names[n]):
            err("classes.txt: done, but not a function to port:", n)
    for kind in ("draw", "note", "writes", "drop"):
        for n in t[kind]:
            if n not in names:
                err("classes.txt:", kind, "names no function:", n)
    return cls


def seams(key, rec, cls, text, t):
    """(seams of a function, what it reaches that no seam covers)"""
    # A setter is called from the interface, so it needs no crossing.
    inside = set()
    found, loose, used = [], [], cls[key][1] == "settings"

    def add(s):
        for x in s:
            if x not in found:
                found.append(x)

    for f, n in rec["calls"] + rec["reads"] + rec["writes"] + rec["addr_of"]:
        if n == "Eval":
            ui = UI.findall(text)
            if not ui and cls[key][0] in PORTED:
                err(key[1], "calls Eval with no command found")
            add(ui)
        elif (f is None and n in LIBC) or n in t["drop"].get(key[1], []):
            continue
        elif f is not None and ((f, n) not in cls
                                or cls[f, n][0] in PORTED):
            continue
        elif (f, n) in cls and rec["calls"].count((f, n)) == 0 and \
                n not in t["seam"]:
            loose.append(n)
        elif key[1] in t["draw"] and n not in t["seam"]:
            used = True
            if f is not None:
                inside.add(n)
        elif key == ("s_sim.c", "RandomlySeedRand"):
            used = True
        elif n in t["seam"]:
            add(t["seam"][n])
        else:
            loose.append(n)
    if key[1] in t["draw"]:
        if not used:
            err(key[1], "has a draw line but reaches nothing that needs one")
        add(t["draw"][key[1]])
    listed = set(t["inside"].get(key[1], []))
    if inside != listed:
        err(key[1], "leaves to its seam:", " ".join(sorted(inside)) + ";",
            "classes.txt lists:", " ".join(sorted(listed)))
    return found, loose


def build():
    t = load(sys.argv[2] if len(sys.argv) > 2 else
             os.path.join(os.path.dirname(os.path.abspath(__file__)),
                          "classes.txt"))
    d = extract.extract(OBJ, SRC)
    funcs, data = d["functions"], d["globals"]
    data = {k: v for k, v in data.items()
            if not k[1].startswith("__PRETTY_FUNCTION__")}
    text = bodies(funcs)
    cls = classify(funcs, t)
    seam = {}
    for k, r in sorted(funcs.items()):
        c = cls[k][0]
        s, loose = seams(k, r, cls, text.get(k, ""), t)
        if c in PORTED and loose:
            err(k[0], k[1], "(%s) reaches" % c, " ".join(loose))
        if c == "core" and s:
            err(k[0], k[1], "is core but needs", " ".join(s))
        if c == "split" and not s:
            err(k[0], k[1], "is split but has no seam")
        seam[k] = s if c == "split" else []
    # A global is core if a ported function touches it.
    use = collections.defaultdict(lambda: ([], []))
    for k, r in sorted(funcs.items()):
        for g in r["writes"]:
            use[tuple(g)][0].append(k)
        for g in r["reads"] + r["addr_of"]:
            use[tuple(g)][1].append(k)
    gcls = {}
    for n in t["global"] - set(g[1] for g in data):
        err("classes.txt: no global", n)
    for g in data:
        w, rd = use[g]
        users = w + rd
        if users:
            ported = any(cls[k][0] in PORTED for k in users)
        else:
            ported = t["file"].get(g[0], ("?",))[0] in PORTED
        if g[1] in t["global"]:
            if not ported:
                err("classes.txt:", g[1], "is platform already")
            ported = False
        gcls[g] = "core" if ported else "platform"
        for k in w:
            if ported and cls[k][0] not in PORTED and \
                    k[1] not in t["writes"]:
                err(k[0], k[1], "isn't ported but writes", g[1])
    # Stores into arrays behind a pointer (Map) don't show in the objects.
    core = set(g[1] for g in data if gcls[g] == "core")
    for k in funcs:
        if cls[k][0] in PORTED or k[1] in t["writes"]:
            continue
        for n in STORE.findall(text.get(k, "")):
            if n in core:
                err(k[0], k[1], "isn't ported but stores into", n)
    return t, funcs, data, cls, seam, use, gcls


def names(keys):
    seen = []
    for k in keys:
        if k[1] not in seen:
            seen.append(k[1])
    if len(seen) > 4:
        return ", ".join(seen[:4]) + " and %d more" % (len(seen) - 4)
    return ", ".join(seen)


def render(t, funcs, data, cls, seam, use, gcls):
    intro = open(os.path.join(os.path.dirname(os.path.abspath(__file__)),
                              "intro.md")).read()
    n = collections.Counter(c for c, g in cls.values())
    o = [intro.rstrip(), "", "## Totals", "",
         "| Class | Functions |", "| --- | --- |"]
    for c in ("core", "split", "platform", "out"):
        o.append("| %s | %d |" % (c, n[c]))
    gn = collections.Counter(gcls.values())
    o += ["", "%d globals and static tables: %d core, %d platform."
          % (len(data), gn["core"], gn["platform"]), "",
          "## Seams", "",
          "Every function `core/platform_api.h` needs, and the split "
          "functions that call it.", "",
          "| Seam | Called from |", "| --- | --- |"]
    by = collections.defaultdict(list)
    for k, v in sorted(seam.items()):
        for s in v:
            by[s].append(k[1])
    for s in sorted(by):
        o.append("| `%s` | %s |" % (s, ", ".join(by[s])))
    o += ["", "## Checklist: functions to port", "",
          "A row is ticked (a `done` line in `classes.txt`) when its "
          "function is in `core/` and passes the function-level "
          "comparison.", ""]
    for g, title in t["group"].items():
        rows = sorted(k for k in funcs
                      if cls[k][0] in PORTED and cls[k][1] == g)
        if not rows:
            continue
        o += ["### %s" % title, "",
              "| Done | Function | Where | Class | Seams | Note |",
              "| --- | --- | --- | --- | --- | --- |"]
        rows.sort(key=lambda k: (k[0], funcs[k].get("line", 0)))
        for k in rows:
            o.append("| %s | `%s` | %s | %s | %s | %s |" % (
                "[x]" if k[1] in t["done"] else "[ ]",
                k[1], where(k, funcs), cls[k][0],
                ", ".join("`%s`" % s for s in seam[k]),
                "; ".join(x for x in (
                    t["note"].get(k[1], ""),
                    "the seam replaces " + ", ".join(t["inside"][k[1]])
                    if k[1] in t["inside"] else "") if x)))
        o.append("")
    o += ["## Functions not ported", "",
          "| Function | Where | Class | Group | Note |",
          "| --- | --- | --- | --- | --- |"]
    for k in sorted((k for k in funcs if cls[k][0] not in PORTED),
                    key=lambda k: (k[0], funcs[k].get("line", 0), k[1])):
        note = t["note"].get(k[1], "")
        w = t["writes"].get(k[1])
        if w and w not in note:
            note = (note + "; " if note else "") + "writes core state: " + w
        o.append("| `%s` | %s | %s | %s | %s |" % (
            k[1], where(k, funcs), cls[k][0], cls[k][1], note))
    o += ["", "## Globals and static tables", "",
          "A global is core when a ported function touches it. Statics "
          "inside a function are named with that function.", "",
          "| Global | Where | Bytes | Class | Written by | Read by |",
          "| --- | --- | --- | --- | --- | --- |"]
    for g in sorted(data, key=lambda g: (g[0], data[g].get("line", 10**6),
                                         g[1])):
        w, rd = use[g]
        nm = re.sub(r"\.\d+$", "", g[1])
        if nm != g[1]:
            nm += " (in %s)" % names(rd or w) if rd or w else " (unused)"
        o.append("| %s | %s | %d | %s | %s | %s |" % (
            "`%s`%s" % (nm.split(" ")[0], nm[len(nm.split(" ")[0]):]),
            where(g, data), data[g]["size"], gcls[g], names(w), names(rd)))
    return "\n".join(o) + "\n"


def where(k, recs):
    line = recs[k].get("line")
    return k[0] + (":%d" % line if line else "")


def main():
    parts = build()
    if errors:
        print("\n".join(errors))
        sys.exit("fmap: %d errors" % len(errors))
    text = render(*parts)
    if sys.argv[1:2] == ["check"]:
        if not os.path.exists(OUT) or open(OUT).read() != text:
            sys.exit("fmap: docs/FUNCTION_MAP.md is not what "
                     "tools/fmap/fmap.py writes; run it and commit")
        print("fmap: %d functions and %d globals, map is current"
              % (len(parts[1]), len(parts[2])))
    else:
        open(OUT, "w").write(text)
        print("fmap: wrote docs/FUNCTION_MAP.md")


if __name__ == "__main__":
    main()
