#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Flash-busy LED kernel: RAM code/data placement and resolved RAM-only calls."""
import ast,re,struct
from pathlib import Path
source=ast.parse(Path('tools/build.py').read_text())
fn=next(n for n in source.body if isinstance(n,ast.FunctionDef) and n.name=='flash_ram_call_target')
ns={'re':re};exec(compile(ast.Module(body=[fn],type_ignores=[]),'build-call-check','exec'),ns)
target=ns['flash_ram_call_target']
assert target(0x1c0050c,'call -1296')==0x1c00000
assert target(0x1c00b18,'call -1626 <fl_wait_ready : 1c004c2 >')==0x1c004c2
assert target(0x1c00000,'call 18')==0x1c00016
assert target(0x1c00000,'call r4') is None
assert target(0x1c00000,'call -4 <wrong : 2000000 >') is None
raw=Path('build/undertow.elf').read_bytes();assert raw[:6]==b'\x7fELF\x01\x01'
off=struct.unpack_from('<I',raw,32)[0];stride,count=struct.unpack_from('<HH',raw,46)
sections=[struct.unpack_from('<10I',raw,off+i*stride) for i in range(count)]
syms={}
for sec in sections:
    if sec[1]!=2:continue
    st=sections[sec[6]];names=raw[st[4]:st[4]+st[5]]
    for pos in range(sec[4],sec[4]+sec[5],sec[9]):
        name,value,size,_,_,index=struct.unpack_from('<IIIBBH',raw,pos)
        syms[names[name:].split(b'\0',1)[0].decode()]=(value,size,index)
lo=syms['_rt_start'][0];hi=syms['_rt_hot'][0]
for name in ['fm1_led_scan_tick','fl_wait_ready']:
    address,size,index=syms[name];assert lo<=address<address+size<=hi,name
address,size,index=syms['FM1__BR_K'];sec=sections[index]
assert sec[2]&1 and syms['_data_start'][0]<=address<address+size<=syms['_data_end'][0]
assert size==32
calls=0
for line in Path('build/undertow.dis').read_text().splitlines():
    m=re.match(r'\s*([0-9a-f]+):',line)
    if not m:continue
    address=int(m[1],16)
    if lo<=address<hi and re.search(r'\bcall\b',line):
        dest=target(address,line);assert dest is not None and lo<=dest<hi,line;calls+=1
assert calls>=3
print(f'Flash LED target: kernel and PWM constants in RAM; {calls} resolved RAM-only calls; unsafe call rejection verified')
