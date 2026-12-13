#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Fails if a run that should have drawn the map left the screen blank.
Usage: notblank.py RATE SCREEN.rgb555 (big-endian 16-bit pixels)"""
import sys

data = open(sys.argv[2], "rb").read()
colours = len({data[i:i + 2] for i in range(0, len(data), 2)})
if sys.argv[1] != "0" and colours < 6:
    sys.exit("timeslice: the screen is blank (%d colours)" % colours)
