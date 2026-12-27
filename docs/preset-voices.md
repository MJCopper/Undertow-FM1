# Factory preset voice modes

Factory melodic sounds default to POLY so overlapping keys play chords, within each engine's voice limit and the shared voice budget. This changes 133 of 377 selectable presets; 373 now default to POLY.

Four SYNTH presets retain LEGATO for their intentional single-note articulation:

| Preset | Reason |
| --- | --- |
| ACID LINE | Acid bass articulation |
| DRIVEN ACID | Acid bass articulation |
| OV ACID LINE | Acid bass articulation and glide |
| SOLO LEAD | Solo portamento lead |

The complete before/after audit is in `tools/preset-voice-audit.json`. Only factory voice-mode defaults changed; envelopes, oscillators, effects and glide settings are preserved. The imported SYNTH preset generator applies the same exceptions. FMINI defaults are maintained in `firmware/src/fmini/eng_fmini_presets.h`; the historical generator named in that header is absent from this repository.

Saved projects and user sounds retain their stored voice modes. Manual MONO, LEGATO and UNISON remain available. Preset loading continues to preserve the track's ARP settings.

Playing more simultaneous notes uses more processing time. Engine voice caps and the shared voice budget remain enforced, including voice stealing under load. FMINI supports four voices, FM6 six, PHYS three, SYNTH C four, and VOICE four; available voices also depend on the global budget and other tracks. Hardware listening and worst-case load testing remain useful before a release.

`tests/preset_poly_test.c` loads every selectable melodic factory preset through the real loader, checks overlapping notes and releases, verifies ARP preservation and saved voice modes, and exercises manual articulation modes and six-track voice stealing. The regular suite also covers MIDI sustain and note ownership. Portable project fingerprints include preset voice mode, filter envelope and effects so incompatible factory banks are detected.
