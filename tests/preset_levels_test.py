# SPDX-License-Identifier: GPL-3.0-only
"""Compare untrimmed and calibrated mixer probes at the same fader position."""
import sys
from pathlib import Path
from statistics import pstdev

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from preset_levels import read, score


def load(path):
    with open(path) as source:
        return dict(read(source))


before, after = map(load, sys.argv[1:])
assert len(before) == 417 and before.keys() == after.keys()
for drums in (False, True):
    def spread(rows):
        return pstdev(score(a) for (engine, slot), a in rows.items() if (engine == 10) == drums)

    initial, final = spread(before), spread(after)
    print("kits" if drums else "melodic", f"standard deviation {initial:.2f} -> {final:.2f} dB")
    assert final < initial * .9
for key, samples in after.items():
    for original, calibrated in zip(before[key], samples, strict=True):
        assert calibrated[2] < 32767, key
        assert original[2] < 100 or calibrated[2] > 0, key
