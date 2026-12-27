#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""YIN pitch of hostsim renders (4000 samples from 0.25 s, the held note).

  tests/pitch.py build/host/render.wav ...
"""
import sys
from pathlib import Path

import wave
import struct
from operator import sub


def read_any_wav(path):
    with wave.open(str(path), "rb") as f:
        if f.getsampwidth() != 2:
            raise ValueError("Expected 16-bit PCM hostsim output")
        data = f.readframes(f.getnframes())
        return f.getframerate(), struct.unpack("<%dh" % (len(data)//2), data)[::f.getnchannels()]


def _diff(w, W, hi):
    """d[tau] = sum((w[i] - w[i + tau]) ** 2 for i in range(W)), tau = 1..hi+1"""
    head, two = w[:W], [2] * W
    return [0.0] + [sum(map(pow, map(sub, head, w[tau:tau + W]), two)) for tau in range(1, hi + 2)]


def yin(w, sr, fmax=2000, fmin=30, threshold=0.15, interpolate=True):
    """YIN (cumulative-mean-normalised difference) over the window w: the first dip under
    the threshold between the periods of fmax and fmin, else the deepest -> Hz"""
    W = len(w) // 2
    lo, hi = max(2, int(sr / fmax)), min(W - 1, int(sr / fmin))
    d = _diff(w, W, hi)
    cm, run = [1.0] * (hi + 2), 0.0
    for tau in range(1, hi + 2):
        run += d[tau]
        cm[tau] = d[tau] * tau / run if run else 1.0
    tau = next((t for t in range(lo, hi) if cm[t] < threshold and cm[t] <= cm[t + 1]), None)
    if tau is None:
        tau = min(range(lo, hi), key=lambda t: cm[t])
    if interpolate and 1 <= tau < hi:
        y0, y1, y2 = cm[tau - 1], cm[tau], cm[tau + 1]
        den = y0 - 2 * y1 + y2
        tau = tau + (0.5 * (y0 - y2) / den if den else 0)
    return sr / tau

for f in sys.argv[1:]:
    sr, x = read_any_wav(Path(f))
    a = int(0.25 * sr)
    print(f"{f}: {yin(x[a:a + 4000], sr, interpolate=False):.1f} Hz")
