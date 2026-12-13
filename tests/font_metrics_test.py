#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Check compact glyph metrics and sparse kerning in the target ELF."""
import re,struct
from pathlib import Path
raw=Path('build/undertow.elf').read_bytes()
assert raw[:6]==b'\x7fELF\x01\x01'
off=struct.unpack_from('<I',raw,32)[0];stride,count=struct.unpack_from('<HH',raw,46)
sections=[struct.unpack_from('<10I',raw,off+i*stride) for i in range(count)]
syms={}
for section in sections:
    if section[1]!=2:continue
    strings=sections[section[6]];names=raw[strings[4]:strings[4]+strings[5]]
    for pos in range(section[4],section[4]+section[5],section[9]):
        name,value,size,_,_,index=struct.unpack_from('<IIIBBH',raw,pos)
        text=names[name:].split(b'\0',1)[0].decode()
        if re.fullmatch(r'AF_[SMLV]_(G|KERN|KROW|KD)',text):
            sec=sections[index];start=sec[4]+value-sec[3];syms[text]=raw[start:start+size]
source=Path('build/gen/ui_fonts.h').read_text();total=0
for name,body in re.findall(r'static const aag_t (AF_._G)\[\d+\] = \{(.*?)\};',source,re.S):
    rows=[list(map(int,s.split(','))) for s in re.findall(r'\{([^{}]+)\}',body)]
    data=syms[name];assert len(data)==5*len(rows),(name,len(data))
    for i,want in enumerate(rows):
        word=int.from_bytes(data[5*i:5*i+5],'little');bx=(word>>22)&7
        got=[word&8191,(word>>13)&511,bx-8 if bx&4 else bx,(word>>25)&31,(word>>30)&31,(word>>35)&31]
        assert got==want,(name,i,got,want)
    total+=len(rows)
assert total>400
print(f'Fonts: all {total} compact target glyph metrics match generated values exactly')

arrays=0
for ctype,name,body in re.findall(r'static const (uint8_t|uint16_t|int8_t) (AF_[SMLV]_(?:KERN|KROW|KD))\[\d+\] = \{(.*?)\};',source,re.S):
    values=[int(v.strip(),0) for v in body.split(',') if v.strip()]
    code={'uint8_t':'B','uint16_t':'H','int8_t':'b'}[ctype]
    assert syms[name]==struct.pack('<'+code*len(values),*values),name
    arrays+=1
assert arrays==12
print('Fonts: all 12 target sparse kerning arrays match generated values exactly')
