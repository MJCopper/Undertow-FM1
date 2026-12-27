#!/usr/bin/env python3
"""Enforce source ownership and dependency direction in the firmware unity build."""
from pathlib import Path
from collections import defaultdict
import fnmatch
import re
import sys

from size_fns import definitions

ROOT = Path(__file__).resolve().parents[1] / "firmware"
# Explicit groups make a new subsystem an architectural decision.
GROUPS = {
    "hardware": "hal/* crt0.S",
    "platform": "src/libc.c src/crc32.h src/storage*.c src/project_slots.h src/user_journal.c src/usb.c src/usb_host.c src/usb_host_desc.h src/midi_uart.c src/lcd.c src/gfx.c src/ota*.c src/screen_mirror/*",
    "instrument": "src/core.h src/eng*.c src/fmini/* src/md/* src/*voice.c src/voice.c src/fm6_core.c src/synth*.h src/phys*.c src/retire.c src/dsp.c src/preset_levels.h src/audio.c src/scheduler.h src/runtime_profile.h src/seq.c src/transport* src/midi_clock.c src/midi_control.c src/mod.c src/motion.c src/chord.c src/click.c src/duck.c src/perform.c src/performance*.c src/generative.c src/arp_pattern.c src/throw.c src/launch.c src/follow.c src/flt* src/fx.c src/slicer.c src/take.c src/params.c src/sync_out.c src/step_edit.c",
    "application": "src/project_patterns* src/bank.c src/upreset.c src/up_fm6.c src/project.c src/project_codec.c src/project_save.c src/project_result.h src/project_runtime.c src/sound_change.c src/preset_sound.c src/undo_history.c src/arrangement.c src/project_transfer.c src/settings_persist.c src/sound_audition.c src/favorites.c src/master.c",
    "interface": "src/ui*.c src/panel.c src/icons.c src/menu_items.c src/editor*.c src/midi_learn.c src/console.c src/mirror.c src/cast.c src/smk_ui.c src/undertow_logo.h",
    "composition": "src/undertow.c src/main.c app.ld loader/*",
}
LEVEL = list(GROUPS)
SOURCE = re.compile(r'/\*.*?\*/|//[^\n]*|"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'', re.S)
INCLUDE = re.compile(r'^\s*#\s*include\s*"([^"]+)"', re.M)
# These components must also respect their boundary through symbol access:
# ordered .c includes alone cannot provide private visibility in a unity build.
ISOLATED = {
    "src/preset_sound.c", "src/step_edit.c", "src/arrangement.c", "src/undo_history.c",
    "src/sound_change.c", "src/performance_settings.c", "src/project_runtime.c", "src/performance_tail.c", "src/project_codec.c", "src/project_save.c", "src/project_transfer.c",
    "src/sound_audition.c", "src/performance_audio.c", "src/performance_mix.c",
    "src/performance_events.c", "src/transport_block.c", "src/arp_pattern.c",
    "src/engine_catalog.c", "src/storage.c", "src/user_journal.c",
}
UI_ACCESS = re.compile(r'\b(?:ui|pb|gn_ui|fm1_in)\s*\.|\b(?:ui_|lcd_|draw_|control_take\b)\w*\s*\(')

# Only known reverse calls may remain across the shared translation unit.
# A stale exception fails too, so removing a dependency removes its allowance.
EXCEPTIONS = Path(__file__).with_name("layer_exceptions.txt")


def reverse_calls(sources, owners):
    defined = defaultdict(set)
    for name, code in sources.items():
        for symbol in definitions(code):
            defined[symbol].add(owners[name])
    reverse = set()
    for name, code in sources.items():
        for symbol in set(re.findall(r"\b(\w+)\s*\(", code)):
            groups = defined.get(symbol, ())
            if len(groups) == 1 and LEVEL.index(owners[name]) < LEVEL.index(next(iter(groups))):
                reverse.add((name, symbol))
    return reverse


def check(root=ROOT, exceptions=EXCEPTIONS):
    errors = []
    owners = {}
    for path in sorted(root.rglob("*")):
        if path.suffix not in {".h", ".c", ".S", ".ld"}:
            continue
        name = path.relative_to(root).as_posix()
        groups = [group for group, patterns in GROUPS.items()
                  if any(fnmatch.fnmatchcase(name, pat) for pat in patterns.split())]
        if len(groups) != 1:
            errors.append(f"{name}: expected one owner, found {groups}")
        else:
            owners[name] = groups[0]
    sources = {}
    for name, owner in owners.items():
        path = root / name
        source = path.read_text()
        # Keep quoted include paths intact while dropping commented-out directives.
        directives = SOURCE.sub(lambda m: " " if m[0].startswith("/") else m[0], source)
        for include in INCLUDE.findall(directives):
            search = (path.parent, root / "hal", root / "src")
            target = next(((directory / include).resolve() for directory in search
                           if (directory / include).is_file()), None)
            if target is None or not target.is_relative_to(root):
                continue
            dest = target.relative_to(root).as_posix()
            if dest in owners and LEVEL.index(owners[dest]) > LEVEL.index(owner):
                errors.append(f"{name} includes higher layer {dest}")
        code = SOURCE.sub(" ", source)
        sources[name] = code
        if name in ISOLATED and (match := UI_ACCESS.search(code)):
            errors.append(f"{name}: presentation access {match.group()}")
        if name != "src/transport_request.h" and re.search(r'\btransport_req\b', code):
            errors.append(f"{name}: access transport through its request interface")
        if name != "src/sound_audition.c" and re.search(r"\b(?:pb_original|pb_fm6_patch|pb_fm6_own)\b", code):
            errors.append(f"{name}: reversible patch storage belongs to sound_audition")
        raw_encoder = re.search(r"\bfm1_enc_take\s*\(", code)
        if name.startswith("src/") and raw_encoder and name not in {"src/panel.c", "src/ui_calibration.c"}:
            errors.append(f"{name}: raw encoder access bypasses panel routing")
    allowed = set()
    for line in exceptions.read_text().splitlines():
        if line.strip() and not line.startswith("#"):
            name, *symbols = line.split()
            allowed.update((name, symbol) for symbol in symbols)
    observed = reverse_calls(sources, owners)
    errors.extend(f"{name}: upward call to {symbol}" for name, symbol in sorted(observed - allowed))
    errors.extend(f"{name}: remove unused exception for {symbol}" for name, symbol in sorted(allowed - observed))
    return errors

if __name__ == "__main__":
    errors = check()
    if errors:
        sys.exit("\n".join(errors))
    print("Firmware module ownership and dependency checks passed")
