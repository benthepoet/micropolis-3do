#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Every file in core/ carries its licence notices (docs/LICENSES.md).

A file named after one of the original's starts with that file's own
notice, word for word. Every file says that it is modified, and since when.
"""
import glob
import os
import sys

ROOT = os.path.dirname(os.path.abspath(__file__)) + '/../../'
SIM = ROOT + 'ref/micropolis-activity/src/sim/'
bad = 0
files = sorted(glob.glob(ROOT + 'core/*.[ch]'))
for path in files:
    name = os.path.basename(path)
    with open(path) as f:
        text = f.read()
    problems = []
    for original in (SIM + name, SIM + 'headers/' + name):
        if os.path.exists(original):
            with open(original, encoding='latin-1') as f:
                notice = f.read().split('*/')[0] + '*/'
            if not text.startswith(notice):
                problems.append("the original's notice is missing or changed")
            break
    else:
        if 'SPDX-License-Identifier: GPL-3.0-or-later' not in text:
            problems.append('no licence line')
        if 'additional terms apply' not in text:
            problems.append("doesn't say that EA's additional terms apply")
    if 'modified version of Micropolis' not in text or '2026' not in text:
        problems.append("doesn't say it is a modified version, with a date")
    for p in problems:
        print(f'core/{name}: {p}')
        bad = 1
if not files:
    sys.exit('notices: no files in core/')
if bad:
    sys.exit(1)
print(f'notices: OK, {len(files)} files')
