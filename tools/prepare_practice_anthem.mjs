#!/usr/bin/env node
// SPDX-License-Identifier: GPL-3.0-only
// Melody-only transcription of Australian Folk Music's McCormick score, G major.
// Quarter-note units; written pickup and shortened final bar are retained.
import fs from 'node:fs';
import { encodeLesson } from './practice_format.mjs';
const pitches = [
  [62], [67,62,59,62], [67,67,67,71], [69,67,66,67], [69,62],
  [67,62,59,55], [62,62,62,71], [69,67,66,64], [62,62],
  [64,66,67,64], [62,59,59,62], [64,67,72,71], [69,62],
  [64,66,67,64], [62,67,67,69], [71,67,69,66], [67,71],
  [72,71,69,67], [66,64,62,67], [71,67,69,66], [67],
];
const dotted = new Set([2,6,9,10,13,14]);
const held = new Set([4,8,12,16]);
const notes = [], bars = [];
for (const [i, ps] of pitches.entries()) {
  const durations = i === 0 ? [96] : i === 20 ? [288] : held.has(i) ? [288,96] :
    i === 15 || i === 19 ? [144,48,144,48] : dotted.has(i) ? [144,48,96,96] : [96,96,96,96];
  bars.push({first:notes.length,ticks:durations.reduce((a,b)=>a+b,0),numerator:4,denominator:4,key:1,tempo:600000,section:false});
  ps.forEach((pitch,j)=>notes.push({pitch,ticks:durations[j],flags:0}));
}
const cycle = {title:'Advance Australia Fair',transpose:0,totalTicks:7680,notes,bars,warnings:[]};
const data = encodeLesson({...cycle,totalTicks:15360,notes:[...notes,...notes],
  bars:[0,1].flatMap(v=>bars.map((b,i)=>({...b,first:b.first+v*notes.length,section:i===0})))});
const root = new URL('../', import.meta.url);
const file = new URL('firmware/practice/34-advance-australia-fair.skl',root);
// Write the complete portable two-verse lesson; factory packing retains one cycle.
if(process.argv.includes('--check')) {
  if(!fs.readFileSync(file).equals(data)) throw Error('Anthem lesson is stale');
} else fs.writeFileSync(file,data);
