#!/usr/bin/env python3
"""Reject retired product branding outside documented compatibility/provenance."""
from pathlib import Path
import re
import argparse

parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--build',action='store_true',help='also check generated build filenames')
args=parser.parse_args()
ROOT=Path(__file__).resolve().parents[1]
OLD=re.compile(r'skiff|atlatl|felucca',re.I)
URL=re.compile(r'https?://[^\s<>"\x27`]+')
IGNORE={'.git','build','node_modules','__pycache__','.venv'}
# Real deployment/interop identifiers. They must not silently strand users'
# saved browser libraries, DAW sessions, archives or existing update loaders.
STABLE=('atlatl-dev','FELUCCA-LOADER-1','io.github.likst4.skiff-atlatl.fm1',
        'skiff-project','felucca-backup','felucca-library','felucca-patch',
        'felucca-editor-tab','felucca-editor','felucca.scrscale','skiff-sq-zoom',
        'skiff-screen-controls','skiff-emu-flash')
# USB names are only accepted as legacy aliases or in compatibility tests.
ALIASES={'web/editor.html','web/fm1ota.js','plugin/src/link.cpp',
         'plugin/src/capture.cpp','tools/fm1_install.py','tests/install_test.py'}
ARCHIVE_TESTS={'web/test_project.mjs','web/test_backup.mjs','web/test_web.mjs'}
errors=[]
for p in ROOT.rglob('*'):
    rel=p.relative_to(ROOT)
    if any(s in IGNORE for s in rel.parts) or not p.is_file(): continue
    name=rel.as_posix()
    if OLD.search(p.name): errors.append(f'{name}: retired filename')
    if name=='tools/check_branding.py':continue
    if name=='LICENSING.md' or 'LICENSES' in rel.parts or 'LICENSE' in p.name.upper() or 'ATTRIBUTION' in p.name.upper(): continue
    try:lines=p.read_text().splitlines()
    except UnicodeError:continue
    credits=False
    for i,line in enumerate(lines,1):
        if name=='README.md' and line.startswith('## Credits'):credits=True
        if credits or 'Copyright' in line:continue
        s=URL.sub('',line)
        for value in STABLE:s=s.replace(value,'')
        if name in ALIASES:
            s=re.sub(r'(?i)(?:felucca|skiff)(?=[|"\x27])','',s)
        # Source attribution in the Hub sound declaration and the MPL port header.
        if name == 'fmhub.json' and s.lstrip().startswith('"sounds":'):
            s=s.replace('Felucca drum voices','')
        if name == 'firmware/hal/fm1_usb_host.h' and s.startswith(' * Host PHY setup from '):
            s=s.replace('felucca-bsp','')
        if name == 'tests/usb_string_test.c':
            s=s.replace('Felucca Update','').replace('Felucca','')  # required USB flashing identity
        if name in ARCHIVE_TESTS:
            for tag in STABLE:s=s.replace(tag,'')
        # Explicit upstream credit requested for Undertow 1.2; product branding stays Undertow.
        if name in {'README.md','web/editor.html','web/index_pkg.html','firmware/src/ui_menu.c'} and 'skiff-atlatl' in s:
            s=s.replace('skiff-atlatl','')
        if OLD.search(s):errors.append(f'{name}:{i}: {line[:150]}')
if args.build:
    for p in (ROOT/'build').rglob('*'):
        if OLD.search(p.name):errors.append(f'{p.relative_to(ROOT)}: retired build filename')
if errors:raise SystemExit('\n'.join(errors))
print('Undertow branding audit: filenames and source clean; only documented legal, URL and compatibility exceptions remain')
if args.build:print('Build filenames: no retired product names remain')
