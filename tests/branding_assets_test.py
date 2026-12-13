#!/usr/bin/env python3
"""Check product assets contain the owner's master and self-contained embeds."""
import base64
import io
import re
import sys
import runpy
import xml.etree.ElementTree as ET
from pathlib import Path
from PIL import Image, ImageChops, ImageOps

ROOT=Path(__file__).resolve().parents[1]
master=Image.open(ROOT/'UndertowLogo.png').convert('RGB')
ns={'s':'http://www.w3.org/2000/svg'}
for path in (ROOT/'docs/logo').glob('*.svg'):
    svg=ET.fromstring(path.read_text())
    assert svg.attrib.get('aria-label')=='Undertow',path
    imgs=svg.findall('s:image',ns); assert len(imgs)==1,path
    href=imgs[0].attrib['href']; assert href.startswith('data:image/png;base64,'),path
    actual=Image.open(io.BytesIO(base64.b64decode(href.split(',',1)[1]))).convert('RGB')
    expected=Image.new('RGB',actual.size,'black')
    margin=16 if actual.size==(512,512) else 0
    art=ImageOps.contain(master,(actual.width-2*margin,actual.height-2*margin),Image.Resampling.LANCZOS)
    expected.paste(art,((actual.width-art.width)//2,(actual.height-art.height)//2))
    assert ImageChops.difference(actual,expected).getbbox() is None,path
for name in ('web/editor.html','web/learn/index.html','web/emu/index.html','web/index_pkg.html','plugin/src/shim.js'):
    s=(ROOT/name).read_text()
    assert 'data:image/png;base64,' in s,name
    if name!='web/emu/index.html': assert 'aria-label="Undertow"' in s,name
    assert 'SPL_HOOK' not in s and 'aria-label="UNDERTOW"' not in s,name
assert ImageChops.difference(master,Image.open(ROOT/'docs/logo/undertow-logo-master.png').convert('RGB')).getbbox() is None
native=Path(sys.argv[1]) if len(sys.argv)>1 else None
if native is not None:
    assert ImageChops.difference(Image.open(native).convert('RGB'),Image.open(ROOT/'docs/logo/undertow-loading-240.png').convert('RGB')).getbbox() is None,'native boot differs from generated reference'
print('Undertow branding: master/compatibility assets, embedded website/plugin logos and boot reference passed')

source=(ROOT/'firmware/src/ui_menu.c').read_text()
url=re.search(r'/\* (https://[^,]+), QR version',source)[1]
qr=runpy.run_path(str(ROOT/'tools/gen_qr.py'))
actual=[int(v,16) for v in re.search(r'ABOUT_QR\[29\] = \{(.*?)\};',source,re.S)[1].replace('u','').replace(',',' ').split()]
assert actual==qr['words'](qr['encode'](url)[1]),'About QR source link differs from the generator'
print('About QR code matches the source repository URL')
