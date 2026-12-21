#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Links the original and the port into one comparison program.

Usage: build.py REFDIR OUT PORT.o... -- CASES.o... -- EXTRA.o...

REFDIR is a finished reference build (build/ref-gcc-O0). Every symbol the
reference defines gets the prefix ref_; its machine code is untouched.
EXTRA holds the engine and whatever the port needs to link.
"""
import glob
import os
import re
import shutil
import subprocess
import sys

DATA = 'BbDdGgSsCVv'
# Both sides allocate from the engine's two areas, not the C library's.
HEAP = ('malloc', 'calloc', 'free')
# Every UI call of the original goes through its Eval to this one.
UI = 'Tcl_Eval'
OTHER_HEAP = ('realloc', 'strdup', 'memalign', 'valloc')
# The kinds of line in pointers.txt that aren't a global's name.
KINDS = ('block', 'array', 'text')
# An array's place in cmp_addresses: every word (compare.c).
EVERY = 0xffffffff
POINTERS = os.environ.get('CMP_POINTERS') or \
    os.path.join(os.path.dirname(os.path.abspath(__file__)), 'pointers.txt')


def run(*cmd):
    subprocess.run(cmd, check=True)


def symbols(obj):
    """(name, type, size) of every symbol obj defines, by address."""
    out = subprocess.run(['nm', '-n', '-S', '--defined-only', obj], check=True,
                         capture_output=True, text=True).stdout
    found = []
    for line in out.splitlines():
        part = line.split()
        if len(part) == 4:
            found.append((part[3], part[2], int(part[1], 16)))
        elif len(part) == 3:
            found.append((part[2], part[1], 0))
    return found


def stem(obj):
    return os.path.splitext(os.path.basename(obj))[0]


def statics(obj):
    """File and function statics: {symbol: file__name}.

    Functions of one file may have statics of the same name. The second is
    file__name_2, and so on, in the order the compiler placed them."""
    names = {}
    for name, kind, size in symbols(obj):
        if kind.islower() and kind in DATA and size:
            base = new = stem(obj) + '__' + re.sub(r'\.\d+$', '', name)
            count = 1
            while new in names.values():
                count += 1
                new = f'{base}_{count}'
            names[name] = new
    return names


def static_functions(obj):
    """The file's static functions, by name."""
    return [name for name, kind, _ in symbols(obj) if kind == 't']


def convert(obj, new, rename, globalize):
    # Two steps: objcopy matches --globalize-symbols by the old name. It
    # rejects an empty list file.
    shutil.copy(obj, new)
    for option, lines in (('--globalize-symbols', list(globalize)),
                          ('--redefine-syms',
                           [f'{a} {b}' for a, b in rename.items()])):
        if lines:
            with open(new + '.list', 'w') as f:
                f.write('\n'.join(lines) + '\n')
            run('objcopy', f'{option}={new}.list', new)


def convert_case(obj, work, counted):
    new = f'{work}/case_{stem(obj)}.o'
    convert(obj, new, counted, {})
    return new


def main():
    args = ' '.join(sys.argv[1:]).split(' -- ')
    refdir, out, *port = args[0].split()
    cases, extra = args[1].split(), args[2].split()
    work = out + '.d'
    os.makedirs(work, exist_ok=True)

    sim = sorted(glob.glob(refdir + '/sim/*.o'))
    rest = [refdir + '/tcl/libtcl.o'] + sorted(
        glob.glob(refdir + '/hl/*.o') + glob.glob(refdir + '/hn/*.o'))
    if not sim:
        sys.exit(f'{refdir}: no reference build')

    prefix = {}
    for obj in sim + rest:
        for name, kind, size in symbols(obj):
            if kind.isupper():
                prefix[name] = 'ref_' + name
    # ld finds these two by name (ref/patches/README.md).
    prefix['__wrap_gettimeofday'] = '__wrap_gettimeofday'
    prefix['__wrap_RandomlySeedRand'] = '__wrap_ref_RandomlySeedRand'
    # The reference build already renamed rand.c's static `next`.
    prefix['ref_rand_next'] = 'ref_rand__next'

    # The original's static functions are made visible too, as ref_name. The
    # port drops the word static, so its function has the plain name. The
    # new name is given only in the function's own file: elsewhere the same
    # name could be a C library function's.
    ref_functions = set(prefix)
    ref_globals, linked = {}, []
    for obj in sim + rest:
        names = statics(obj) if obj != rest[0] else {}
        rename = dict(prefix)
        rename.update({a: 'ref_' + b for a, b in names.items()})
        if obj in sim:
            for name in static_functions(obj):
                if name in ref_functions:
                    sys.exit(f'compare: {name}: two functions of the '
                             'original have this name')
                ref_functions.add(name)
                names[name] = rename[name] = 'ref_' + name
        if obj in sim:
            rename.update({a: 'cmp_ref_' + a for a in HEAP + (UI,)})
        new = f'{work}/ref_{stem(obj)}.o'
        convert(obj, new, rename, names)
        linked.append(new)
        if obj in sim:
            for name, kind, size in symbols(new):
                if kind in DATA and size:
                    ref_globals[name[4:]] = size

    port_globals, functions = {}, []
    for obj in port:
        used = subprocess.run(['nm', '-u', obj], check=True,
                              capture_output=True, text=True).stdout.split()
        for name in OTHER_HEAP:
            if name in used:
                sys.exit(f'compare: {stem(obj)}.c uses {name}, which the '
                         'engine does not follow')
        names = statics(obj)
        new = f'{work}/port_{stem(obj)}.o'
        convert(obj, new, {**names, **{a: 'cmp_port_' + a for a in HEAP}},
                names)
        linked.append(new)
        for name, kind, size in symbols(new):
            if kind in DATA and size:
                port_globals[name] = size
            elif kind in 'Tt':
                functions.append(name)
            elif kind in 'Rr' and size:
                sys.exit(f'compare: {name}: const in the port, so it would '
                         'not be compared. The original has no const tables')
    for name, size in port_globals.items():
        if name not in ref_globals:
            sys.exit(f'compare: {name}: the original has no such global')
        if size != ref_globals[name]:
            sys.exit(f'compare: {name}: {size} bytes in the port, '
                     f'{ref_globals[name]} in the original')

    with open(POINTERS) as f:
        lines = [line.split() for line in f if line[:1] not in '#\n']
    pointers = {line[0] for line in lines if line[0] not in KINDS}
    # A global whose every word is the address of constant text, such as
    # dateStr: compared by the text, since each side has its own copy.
    texts = {line[1] for line in lines if line[0] == 'text'}
    for name in texts:
        if name not in ref_globals:
            sys.exit(f'compare: {name}: in pointers.txt, but the original '
                     'has no such global')
        if ref_globals[name] % 4:
            sys.exit(f'compare: {name}: in pointers.txt, but its size is not '
                     'a whole number of addresses')
        if name in pointers:
            sys.exit(f'compare: {name}: in pointers.txt twice')
    blocks = [(line[1], *map(int, line[2:])) for line in lines
              if line[0] == 'block']
    for name, size, *places in blocks:
        if not places or any(p % 4 or p + 4 > size for p in places):
            sys.exit(f'compare: {name}: in pointers.txt, but its addresses '
                     'are not whole words inside the block')
    # An array: blocks of these sizes hold an address in every whole word.
    arrays = [(line[1], int(size)) for line in lines if line[0] == 'array'
              for size in line[2:]]
    for name, size in arrays:
        if size < 4 or size % 4:
            sys.exit(f'compare: {name}: in pointers.txt, but {size} bytes '
                     'is not a whole number of addresses')
    sizes = [b[1] for b in blocks] + [a[1] for a in arrays]
    for size in sizes:
        if sizes.count(size) > 1:
            sys.exit(f'compare: pointers.txt gives two kinds of block '
                     f'{size} bytes')
    for name in pointers:
        if ref_globals.get(name, 1) % 4:
            sys.exit(f'compare: {name}: in pointers.txt, but its size is not '
                     'a whole number of addresses')
        if name not in ref_globals:
            sys.exit(f'compare: {name}: in pointers.txt, but the original '
                     'has no such global')

    # The cases call each ported function, and its original, through a
    # counter, so the engine knows that a case really calls both.
    counted = {}
    for name in functions:
        if name not in ref_functions:
            sys.exit(f'compare: {name}: the original has no such function')
        counted[name] = 'cmp_count_' + name
        counted['ref_' + name] = 'cmp_count_ref_' + name
    cases = [convert_case(obj, work, counted) for obj in cases]

    with open(work + '/tables.s', 'w') as f:
        text = []

        def string(s):
            text.append(s)
            return f'.Ls{len(text) - 1}'
        f.write('.section .rodata\n.align 4\n.globl cmp_globals\n'
                'cmp_globals:\n')
        for name, size in sorted(ref_globals.items()):
            here = name if name in port_globals else '0'
            kind = 2 if name in texts else int(name in pointers)
            f.write(f'.long {string(name)}, {here}, ref_{name}, {size}, '
                    f'{kind}\n')
        f.write('.long 0, 0, 0, 0, 0\n.globl cmp_addresses\n'
                'cmp_addresses:\n')
        for name, size, *places in blocks:
            for place in places:
                f.write(f'.long {string(name)}, {size}, {place}\n')
        for name, size in arrays:
            f.write(f'.long {string(name)}, {size}, {EVERY}\n')
        f.write('.long 0, 0, 0\n.globl cmp_functions\ncmp_functions:\n')
        for name in functions:
            f.write(f'.long {string(name)}, .Lport_{name}, .Lref_{name}\n')
        f.write('.long 0, 0, 0\n.globl cmp_cases\ncmp_cases:\n')
        for obj in cases:
            f.write(f'.long cases_{stem(obj)[5:]}\n')
        f.write('.long 0\n')
        for i, s in enumerate(text):
            f.write(f'.Ls{i}: .string "{s}"\n')
        for name in functions:
            for side, target in (('port', name), ('ref', 'ref_' + name)):
                f.write(f'.bss\n.align 4\n.L{side}_{name}: .skip 4\n.text\n'
                        f'.globl {counted[target]}\n{counted[target]}:\n'
                        f'incl .L{side}_{name}\njmp {target}\n')
        f.write('.section .note.GNU-stack,"",@progbits\n')
    run('gcc', '-m32', '-c', work + '/tables.s', '-o', work + '/tables.o')
    run('gcc', '-m32', '-no-pie', '-Wl,--wrap=gettimeofday',
        '-Wl,--wrap=ref_RandomlySeedRand', '-o', out, work + '/tables.o',
        *cases, *extra, *linked, '-lm')


main()
