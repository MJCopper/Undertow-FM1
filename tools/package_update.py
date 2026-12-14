#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Bundle a built release, the offline device editor and refreshed groove downloads."""
import hashlib
import json
from pathlib import Path
import re
import shutil
import sys
import zipfile
from current_firmware import firmware_version

ROOT = Path(__file__).resolve().parents[1]

def main(version):
    if not re.fullmatch(r'\d+\.\d+(?:\.\d+)?', version):
        raise SystemExit('Use a numeric release version.')
    release = ROOT / 'build' / f'release-{version}'
    if not (release / f'undertow.{version}.fwsc').is_file():
        raise SystemExit('Build this release first with ./build.sh --release VERSION.')
    web = release / 'web'
    web.mkdir(exist_ok=True)
    for name in ('editor.html','fukiai.ttf','FUKIAI-LICENSE.txt','panel.js','fm1binary.js','fm1backup.js','fm1project.js'):
        shutil.copy2(ROOT / 'web' / name, web / name)
    shutil.copytree(ROOT / 'web/fonts', web / 'fonts', dirs_exist_ok=True)
    count = 0
    for sub in ('', 'dubstep-house-5'):
        folder = ROOT / 'build/projects' / sub
        manifest = json.loads((folder / 'manifest.json').read_text())
        if manifest.get('firmware') != 'v' + version:
            raise SystemExit('Refresh the groove compatibility metadata before packaging.')
        target = release / 'projects' / sub
        target.mkdir(parents=True, exist_ok=True)
        shutil.copy2(folder / 'manifest.json', target / 'manifest.json')
        for item in manifest['projects']:
            source = (folder / item['file']).resolve()
            if not source.is_relative_to(folder.resolve()):
                raise SystemExit('Project filename leaves its catalogue folder.')
            shutil.copy2(source, target / source.name)
            count += 1
    shutil.copy2(ROOT / 'docs/shared-storage.md', release / 'STORAGE.md')
    shutil.copy2(ROOT / 'build' / f'undertow-{version}-memory.json', release / 'MEMORY.json')
    (release / 'README.txt').write_text(f'''UNDERTOW {version} — Software/Firmware by MCopper
Based on upstream firmware by LIkst4: https://github.com/LIkst4/skiff-atlatl

Install undertow.{version}.fwsc with M-Flasher for the first move from 1.1.
The smaller application partition requires this initial install route.
FIRST BOOT CLEARS ALL PREVIOUS SHARED STORAGE. No migration is attempted.
Subsequent boots preserve data; 1.2-layout updates preserve samples.

20 project slots and project-owned patterns are retained.
USR1: one 16 KiB bank, up to 16 sounds sharing about 1.4 seconds of audio.
SAMPLE SET, GRAIN SOURCE and DRUM KIT can select USR1.
Open web/editor.html in a Web MIDI-capable browser and connect the FM-1.
File upload, recording and waveform trimming are available in Samples.
The optional Screen simulation requires separately built WebAssembly files;
live Mirror and device editing do not depend on that simulation.

Reimport the {count} supplied projects after installing. Musical bytes are
unchanged; their compatibility metadata has been refreshed for this release.

Build, memory, native storage/audio/UI and browser protocol checks passed.
Physical installation, playback audition and power interruption remain
hardware acceptance checks. See STORAGE.md and the licence files.
''')
    files = sorted(p for p in release.rglob('*') if p.is_file() and p.name != 'SHA256SUMS')
    (release / 'SHA256SUMS').write_text(''.join(hashlib.sha256(p.read_bytes()).hexdigest() + '  ' + p.relative_to(release).as_posix() + '\n' for p in files))
    output = ROOT / 'build' / f'undertow-{version}-update.zip'
    with zipfile.ZipFile(output, 'w', zipfile.ZIP_DEFLATED) as archive:
        for p in sorted(release.rglob('*')):
            if p.is_file():
                archive.write(p, p.relative_to(release))
    with zipfile.ZipFile(output) as archive:
        assert archive.testzip() is None
    shutil.copy2(output, ROOT / 'build/undertow-update.zip')
    print(f'{output}: {count} projects, device editor, firmware and licences; {output.stat().st_size} bytes')

if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else firmware_version())
