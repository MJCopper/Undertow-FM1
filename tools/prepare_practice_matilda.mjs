#!/usr/bin/env node
// SPDX-License-Identifier: GPL-3.0-only
// Melody staff of VFMC's Cowan C-major score, excluding the instrumental introduction.
import fs from 'node:fs';
import crypto from 'node:crypto';
import { encodeLesson } from './practice_format.mjs';
const a = [[64,4],[64,3],[64,1],[62,4],[62,4]];
const b = [[60,3],[62,1],[64,3],[60,1],[57,3],[59,1],[60,4]];
const c = [[55,4],[60,3],[64,1],[67,4],[67,3],[67,1]];
const d = [[67,4],[67,3],[67,1],[67,4],[60,3],[62,1]];
const e = [[55,4],[60,3],[64,1],[67,4],[65,3],[64,1]];
const f = [[62,4],[62,3],[62,1],[62,4],[60,3],[128,1]];
const melody = [a,b,c,d,a,b,e,f,
  [[67,4],[67,3],[69,1],[67,4],[64,4]],
  [[72,4],[72,3],[72,1],[71,4],[69,4]],
  [[67,4],[67,3],[67,1],[69,4],[67,3],[67,1]],
  [[67,4],[65,3],[64,1],[62,4],[60,3],[62,1]],
  a,b,e,[[62,4],[62,4],[60,8]]];
const notes=[], bars=[];
for(const bar of melody) {
  bars.push({first:notes.length,ticks:384,numerator:4,denominator:4,key:0,tempo:545455,section:false});
  notes.push(...bar.map(([pitch,d])=>({pitch,ticks:d*24,flags:0})));
}
const cycle={title:'Waltzing Matilda',transpose:0,totalTicks:6144,notes,bars,warnings:[]};
const base=encodeLesson(cycle);
const root=new URL('../',import.meta.url);
const plan=JSON.parse(fs.readFileSync(new URL('tools/practice-verses.json',root))).find(p=>p.symbol==='PRACTICE_MATILDA');
if(plan && crypto.createHash('sha256').update(base).digest('hex')!==plan.baseSha256) throw Error('Matilda source cycle changed');
const data=encodeLesson({...cycle,totalTicks:24576,
  notes:Array.from({length:4},()=>notes).flat(),
  bars:Array.from({length:4},(_,v)=>bars.map((b,i)=>({...b,first:b.first+v*notes.length,section:i===0}))).flat()});
const file=new URL('firmware/practice/35-waltzing-matilda.skl',root);
if(process.argv.includes('--base-hash')) console.log(crypto.createHash('sha256').update(base).digest('hex'));
else if(process.argv.includes('--check')) {
  if(!fs.readFileSync(file).equals(data)) throw Error('Waltzing Matilda lesson is stale');
} else fs.writeFileSync(file,data);
