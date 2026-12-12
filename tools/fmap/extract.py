#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Every function and global of the pinned source, from the reference's own
object files (gcc -O0): where each is defined, and for each function what
it calls and which globals it writes, reads or takes the address of.

A store through a pointer (PopDensity, a sprite) shows as a read of the
pointer, so "writes" is a lower bound. Calls through function pointers
(the Tcl commands) show as an address taken, not a call.
Usage: as a module, or: extract.py OBJDIR SRCDIR   (prints JSON)"""
import collections
import json
import os
import re
import subprocess
import sys

# Instructions whose last operand is only read.
READS = re.compile(r"^(cmp|test|push|call|jmp|fld|fild|ucomi|comi|mul|imul|"
                   r"div|idiv|fadd|fmul|fsub|fdiv)")


def run(*a):
    return subprocess.run(a, stdout=subprocess.PIPE, check=True,
                          universal_newlines=True).stdout


def operands(s):
    out, depth, cur = [], 0, ""
    for ch in s:
        depth += {"(": 1, ")": -1}.get(ch, 0)
        if ch == "," and depth == 0:
            out.append(cur)
            cur = ""
        else:
            cur += ch
    return out + [cur] if cur else out


def extract(objdir, srcdir):
    """{"functions": {(file, name): {...}}, "globals": {(file, name): {...}}}"""
    funcs, data, owner = {}, {}, {}
    files = sorted(f[:-2] for f in os.listdir(objdir) if f.endswith(".o"))
    syms = {}
    for f in files:
        here = syms[f] = {}
        for line in run("nm", "-S", os.path.join(objdir, f + ".o")).split("\n"):
            m = re.match(r"^([0-9a-f]+) (?:([0-9a-f]+) )?([A-Za-z]) (\S+)$",
                         line)
            if not m or m.group(3) in "UNw":
                continue
            kind, name = m.group(3), m.group(4)
            if kind not in "TtDdBbCRr":
                continue
            size = int(m.group(2) or m.group(1), 16)
            rec = {"file": f + ".c", "static": kind.islower(), "size": size,
                   "addr": int(m.group(1), 16), "kind": kind.upper()}
            here[name] = rec
            (funcs if kind in "Tt" else data)[f + ".c", name] = rec
            if not kind.islower():
                owner[name] = f + ".c"
    for (f, name), rec in funcs.items():
        rec.update(calls=[], writes=[], reads=[], addr_of=[])
    for f in files:
        cur = insn = None
        # Statics may be referenced as section + offset.
        sect = collections.defaultdict(list)
        for name, rec in syms[f].items():
            s = {"D": ".data", "B": ".bss", "T": ".text",
                 "R": ".rodata"}.get(rec["kind"])
            if s:
                sect[s].append((rec["addr"], rec["size"], name))
        for line in run("objdump", "-dr", "--no-show-raw-insn",
                        os.path.join(objdir, f + ".o")).split("\n"):
            m = re.match(r"^[0-9a-f]+ <(\S+)>:$", line)
            if m:
                cur = funcs.get((f + ".c", m.group(1)))
                continue
            m = re.match(r"^\s*([0-9a-f]+):\s+R_386_(\S+)\s+(\S+)$", line)
            if not m:
                m = re.match(r"^\s*[0-9a-f]+:\t(.*)$", line)
                if m:
                    insn = m.group(1)
                continue
            if cur is None or insn is None:
                continue
            target = m.group(3)
            m2 = re.match(r"^(.+?)(?:[+-]0x([0-9a-f]+))?$", target)
            name = m2.group(1)
            parts = insn.split(None, 1)
            op = parts[0]
            args = operands(parts[1].split(" <")[0]) if len(parts) > 1 else []
            if name.startswith("."):
                # i386 keeps the addend in the instruction itself.
                nums = [int(v, 16) for v in
                        re.findall(r"\$?(?:0x)([0-9a-f]+)", insn)]
                hit = [n for a, z, n in sect.get(name, [])
                       if any(a <= v < a + max(z, 1) for v in nums or [0])]
                if not hit:
                    continue
                name = hit[0]
            if name in syms[f]:
                key = (f + ".c", name)
            elif name in owner:
                key = (owner[name], name)
            else:
                key = (None, name)           # C library, Tcl, Tk, X11
            if op.startswith("call") or (op.startswith("jmp")
                                         and m.group(2) == "PC32"):
                where = "calls"
            else:
                arg = [a for a in args if re.search(r"0x|^\d|^\$", a)]
                immediate = any(a.startswith("$") for a in arg) and not any(
                    not a.startswith("$") for a in arg)
                last = args[-1] if args else ""
                mem_last = last and not last.startswith(("%", "$"))
                if op.startswith("lea") or immediate:
                    where = "addr_of"
                elif mem_last and not READS.match(op):
                    where = "writes"
                else:
                    where = "reads"
                if key in funcs:
                    where = "addr_of"
            if key not in cur[where]:
                cur[where].append(key)
    # Lines, from ctags.
    out = run("ctags", "-x", "--c-kinds=fv", "--extras=+F",
              *[os.path.join(srcdir, f + ".c") for f in files])
    for line in out.split("\n"):
        m = re.match(r"^(\S+)\s+(function|variable)\s+(\d+)\s+(\S+)", line)
        if m:
            key = (os.path.basename(m.group(4)), m.group(1))
            rec = funcs.get(key) or data.get(key)
            if rec is not None and "line" not in rec:
                rec["line"] = int(m.group(3))
    return {"functions": funcs, "globals": data}


if __name__ == "__main__":
    d = extract(sys.argv[1], sys.argv[2])
    json.dump({k: [dict(r, name=n) for (f, n), r in sorted(v.items())]
               for k, v in d.items()}, sys.stdout, indent=1)
