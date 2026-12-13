#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Name firmware packages using their version, including ordinary local builds."""
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]

def firmware_version():
    source = (ROOT / 'firmware/src/undertow.c').read_text()
    match = re.search(r'^#define UNDERTOW_VERSION "v([^\"]+)"', source, re.M)
    if not match:
        raise ValueError('Firmware version was not found in undertow.c')
    return match[1]

def firmware_name(stem='undertow', version=None):
    version = version or firmware_version()
    if not re.fullmatch(r'\d+\.\d+(?:\.\d+){0,2}(?:-[A-Za-z0-9]+)?', version):
        raise ValueError('Invalid firmware version')
    return f'{stem}.{version}.fwsc'

if __name__ == '__main__':
    print('build/' + firmware_name())
