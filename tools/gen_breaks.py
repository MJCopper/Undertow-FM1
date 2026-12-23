#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Render the original BREAK and FUNK loops from Undertow's drum synthesis."""
from pathlib import Path

import gen_waves as drums


def render(path, bpm, steps, tracks, voices):
    frames_per_step = drums.SR * 60 / (bpm * 4)
    output = [0.0] * round(steps * frames_per_step)
    for voice, hits in tracks.items():
        samples = voices[voice]
        for step, gain in hits:
            offset = round(step * frames_per_step)
            for i, sample in enumerate(samples):
                output[(offset + i) % len(output)] += sample * gain
    drums.write_wav(path, drums.norm(output), drums.SR)


def main():
    out = Path(__file__).resolve().parents[1] / "assets" / "breaks"
    drums.random.seed(173)
    voices = {
        "kick": drums.drum_kick(),
        "snare": drums.drum_snare(),
        "hat": drums.drum_hat(0.024),
        "open": drums.drum_hat(0.075),
    }
    render(out / "break.wav", 120, 16, {
        "kick": [(0, 1.0), (3, 0.65), (8, 0.9), (10, 0.72), (15, 0.55)],
        "snare": [(4, 0.82), (7, 0.19), (12, 0.9), (14, 0.24)],
        "hat": [(0, 0.23), (2, 0.13), (4, 0.16), (6, 0.22), (8, 0.2), (9, 0.1),
                (10, 0.18), (12, 0.16), (14, 0.22)],
        "open": [(11, 0.2)],
    }, voices)
    render(out / "funk.wav", 86.33, 8, {
        "kick": [(0, 1.0), (2.18, 0.64), (5.12, 0.75)],
        "snare": [(3.16, 0.2), (4.04, 0.88), (6.15, 0.25)],
        "hat": [(0, 0.22), (1.18, 0.15), (2, 0.22), (3.18, 0.13), (4, 0.2), (5.18, 0.14),
                (7.18, 0.17)],
        "open": [(6, 0.24)],
    }, voices)


if __name__ == "__main__":
    main()
