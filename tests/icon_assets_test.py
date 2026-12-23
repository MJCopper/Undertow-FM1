#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Compare two generated icon headers by ID, decoded pixels, and ink boxes."""
import re
import sys
from pathlib import Path


def huff_unpack(hc, data, count):
    pixels, pos = [], 0
    while len(pixels) < count:
        code = first = index = 0
        for length in range(15):
            code |= (data[pos >> 3] >> (7 - (pos & 7))) & 1
            pos += 1
            if code - first < hc[length]:
                break
            index += hc[length]
            first = (first + hc[length]) << 1
            code <<= 1
        symbol = hc[15 + index + code - first]
        pixels.extend([symbol & 15] * ((symbol >> 4) + 1))
    assert len(pixels) == count
    return pixels


def parse(path):
    source = Path(path).read_text()
    enum = re.search(r"enum \{(.*?)\};", source, re.S).group(1)
    names = re.findall(r"^\s*(\w+)\s*,", enum, re.M)
    arrays = {}
    for kind, name, body in re.findall(
            r"static const (uint8_t|uint16_t|uint32_t) (AI\w+)\[\d+\] = \{(.*?)\};", source, re.S):
        arrays[name] = (kind, [int(v, 0) for v in body.split(",") if v.strip()])
    sizes = sorted(int(s) for s in re.findall(r"#define AI(\d+)_N ", source))
    return names, arrays, sizes


def compare(before, after):
    old_names, old, sizes = parse(before)
    names, new, new_sizes = parse(after)
    assert names == old_names and sizes == new_sizes
    for size in sizes:
        prefix = f"AI{size}_"
        old_idx, idx = old[prefix + "IDX"][1], new[prefix + "IDX"][1]
        assert len(old_idx) == len(idx) == len(names)
        old_data, data = bytes(old[prefix + "DATA"][1]), bytes(new[prefix + "DATA"][1])
        for icon, (a, b) in enumerate(zip(old_idx, idx)):
            assert (a == 255) == (b == 255), (size, names[icon], "availability")
            if a == 255:
                continue
            assert old[prefix + "INK"][1][a] == new[prefix + "INK"][1][b], (size, names[icon], "ink")
            ao, bo = old[prefix + "OFF"][1][a], new[prefix + "OFF"][1][b]
            assert huff_unpack(old["AI_HC"][1], old_data[ao:], size * size) == \
                huff_unpack(new["AI_HC"][1], data[bo:], size * size), (size, names[icon], "pixels")
        costs = []
        for arrays in (old, new):
            costs.append(sum(len(values) * {"uint8_t": 1, "uint16_t": 2, "uint32_t": 4}[kind]
                             for name, (kind, values) in arrays.items() if name.startswith(prefix)))
        print(f"{size}px: all {len(idx)} IDs match; arrays {costs[0]} -> {costs[1]} bytes")


if __name__ == "__main__":
    if len(sys.argv) != 3:
        raise SystemExit("usage: icon_assets_test.py BEFORE.h AFTER.h")
    compare(*sys.argv[1:])
