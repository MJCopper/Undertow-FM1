#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Report actual target ELF memory budgets and largest allocations as JSON."""
import argparse,json,struct,sys
from pathlib import Path
from fm1pkg_make import APP_SLOT


def elf_symbols(path):
    raw=Path(path).read_bytes()
    if raw[:6]!=b'\x7fELF\x01\x01':raise ValueError('Expected little-endian ELF32')
    off=struct.unpack_from('<I',raw,32)[0];stride,count,strings=struct.unpack_from('<HHH',raw,46)
    sections=[struct.unpack_from('<10I',raw,off+i*stride) for i in range(count)]
    sec=sections[strings];names=raw[sec[4]:sec[4]+sec[5]]
    section_names=[names[s[0]:].split(b'\0',1)[0].decode() for s in sections]
    symbols={}
    for sec in sections:
        if sec[1]!=2:continue
        text=sections[sec[6]];names=raw[text[4]:text[4]+text[5]]
        for pos in range(sec[4],sec[4]+sec[5],sec[9]):
            name,address,size,info,_,index=struct.unpack_from('<IIIBBH',raw,pos)
            label=names[name:].split(b'\0',1)[0].decode()
            if index<len(sections) or index==0xfff1:symbols[label]={'address':address,'bytes':size,'section':section_names[index] if index<len(sections) else 'ABS','kind':info&15}
    return symbols


def report(path):
    s=elf_symbols(path);v=lambda n:s[n]['address']
    spans={'ram_code_and_data':('_rt_start','_ramx_end',0x7f00),
           'general_ram':('_data_start','_bss_end',89*1024),
           'buffer_pool':('_pool_start','_pool_end',0x58C00)}
    regions={k:{'used':v(b)-v(a),'capacity':cap,'free':cap-v(b)+v(a)} for k,(a,b,cap) in spans.items()}
    regions['ram_code_and_data']['code']=v('_rt_end')-v('_rt_start')
    regions['ram_code_and_data']['buffers']=v('_ramx_end')-v('_ramx_start')
    regions['flash_safe_code']={'used':v('_rt_hot')-v('_rt_start')}
    end=max(v('_etext'),v('_rt_load')+v('_rt_end')-v('_rt_start'),v('_data_load')+v('_data_end')-v('_data_start'))
    used=(end-0x02000120+3)&~3
    regions['flash_application']={'used':used,'capacity':APP_SLOT,'free':APP_SLOT-used}
    stacks={k:{'capacity':v(top)-v(lo),'guard_bytes':v(lo)-v(guard)} for k,lo,top,guard in
            [('main','_ustack_lo','_ustack_top','_guard0'),('interrupt','_sstack_lo','_sstack_top','_guard1')]}
    sections={name:sorted([dict(name=k,bytes=x['bytes']) for k,x in s.items() if x['section']==name and x['bytes']],key=lambda x:x['bytes'],reverse=True)[:12]
              for name in ['.ramx','.bss','.pool','.noinit','.ram_text']}
    protected={name:{k:s[name][k] for k in ['bytes','section']} for name in ['take_ev','undo_ring','drum_pv','drum_pv_v','dly_buf','cv_px','sl_buf']}
    return {'engine_state_bytes':sum(s[n]['bytes'] for n in ('eng_mem','eng_lite','phys_pool','phys_owner') if n in s),'regions':regions,'stacks':stacks,'largest_symbols':sections,'protected_allocations':protected}


def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('elf',nargs='?',default='build/undertow.elf');p.add_argument('--baseline');p.add_argument('--output');p.add_argument('--check',action='store_true');a=p.parse_args()
    r=report(a.elf)
    if a.baseline:
        old=report(a.baseline);assert r['stacks']==old['stacks'];r['baseline_regions']=old['regions'];r['used_delta']={k:r['regions'][k]['used']-v['used'] for k,v in old['regions'].items()}
        assert r['engine_state_bytes'] <= old['engine_state_bytes']
        # These optimizations must preserve recording, undo and effect capacities.
        for name,before in old['protected_allocations'].items():assert r['protected_allocations'][name]['bytes']==before['bytes'],name
    if a.check:
        for key,reserve in [('ram_code_and_data',2048),('general_ram',256),('buffer_pool',1536)]:
            assert r['regions'][key]['free']>=reserve,(key,r['regions'][key],reserve)
        assert r['regions']['flash_application']['free']>=0
        assert 0 < r['engine_state_bytes'] <= 43000
        assert r['protected_allocations']['take_ev']=={'bytes':2048,'section':'.pool'}
        assert r['protected_allocations']['drum_pv']['section']=='.pool'
        assert r['protected_allocations']['drum_pv_v']['section']=='.pool'
        assert r['stacks']['main']['guard_bytes']==r['stacks']['interrupt']['guard_bytes']==256
    text=json.dumps(r,indent=2)+'\n'
    if a.output:Path(a.output).write_text(text)
    else:print(text,end='')
    for name,data in r['regions'].items():
        if 'free' in data:print(f"{name}: {data['used']}/{data['capacity']} bytes; {data['free']} free",file=sys.stderr)

if __name__=='__main__':main()
