#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Compatibility entry point: all product branding derives from UndertowLogo.png."""
import runpy
from pathlib import Path
root = next(p for p in Path(__file__).resolve().parents if (p / 'UndertowLogo.png').exists())
runpy.run_path(str(root / 'tools/make_logo.py'), run_name='__main__')
