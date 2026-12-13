#!/usr/bin/env node
// SPDX-License-Identifier: GPL-3.0-only
// Reproducible, local conversions of the user's supplied MIDI sources. No network retrieval.
import fs from 'node:fs';
import path from 'node:path';
import crypto from 'node:crypto';
import { fileURLToPath } from 'node:url';
import { readMidi, midiTrackSeconds, convertMidi, encodeLesson, decodeLesson, REST, TIE_IN } from './practice_format.mjs';
const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');
const out = path.resolve(root, process.argv[2] || 'build/practice-pop');
const plans = JSON.parse(fs.readFileSync(path.join(root, 'tools/practice-pop.json')));
fs.mkdirSync(out, { recursive: true });
const slug = title => title.toLowerCase().replace(/[^a-z0-9]+/g, '-').replace(/^-|-$/g, '');
const report = [];
function publish(plan, row, lesson) {
  const data = encodeLesson(lesson), decoded = decodeLesson(data);
  if (JSON.stringify(decoded.notes) !== JSON.stringify(lesson.notes)) throw new Error(`${plan.title}: round-trip mismatch`);
  const filename = (plan.status === 'converted' ? 'ready/' : 'review/') + slug(plan.title) + '.skl';
  fs.mkdirSync(path.dirname(path.join(out, filename)), { recursive: true });
  fs.writeFileSync(path.join(out, filename), data);
  const attacks = lesson.notes.filter(n => n.pitch !== REST && !(n.flags & TIE_IN));
  Object.assign(row, { file: filename, bytes: data.length, pages: Math.ceil(data.length / 256), bars: lesson.bars.length, events: lesson.notes.length, attacks: attacks.length, range: [Math.min(...attacks.map(n => n.pitch)), Math.max(...attacks.map(n => n.pitch))], transpose: plan.transpose || 0, warnings: lesson.warnings });
  report.push(row); console.log(plan.status.toUpperCase(), plan.title, `${row.bars} bars, ${row.attacks} attacks, ${row.bytes} bytes`);
}
// Theme arrangements hand their lead between instruments. Assemble those parts
// explicitly, preserving source bar lengths. SKL2 has bar-level tempo metadata;
// averaging automation within a bar preserves its elapsed duration.
function multipart(midi, plan) {
  const origin = plan.originBeat || 0, grid = plan.grid;
  const beat = tick => tick / midi.division;
  const snap = b => Math.round((b - origin) * 96 / grid) * grid;
  const grouped = new Map(), sections = [0];
  for (const part of plan.parts) {
    sections.push(Math.max(0, snap(part.fromBeat)));
    for (const n of midi.tracks[part.track].notes) {
      const begin = beat(n.tick);
      if (begin < part.fromBeat || begin >= part.toBeat || (part.excludePitches || []).includes(n.pitch)) continue;
      const start = Math.max(0, snap(begin)), end = Math.max(start + grid, snap(Math.min(beat(n.end), part.toBeat)));
      const pitch = n.pitch + (part.transpose || 0), previous = grouped.get(start);
      if (!previous || pitch > previous.pitch || pitch === previous.pitch && end > previous.end) grouped.set(start, { tick: start, end, pitch, channel: 0, velocity: 90 });
    }
  }
  const notes = [...grouped.values()].sort((a,b) => a.tick-b.tick);
  const finish = Math.max(...notes.map(n=>n.end)) / 96 + origin;
  const meters = midi.meta.filter(m=>m.type==='meter').map(m=>({ beat:beat(m.tick), value:m.value }));
  const tempos = midi.meta.filter(m=>m.type==='tempo').map(m=>({ beat:beat(m.tick), value:m.value }));
  const meta = []; let begin = origin, previous = {};
  while (begin < finish - 1e-8) {
    const meter = meters.filter(m=>m.beat<=begin+1e-8).at(-1)?.value || plan.meter;
    const end = begin + 4 * meter[0] / meter[1];
    if (meters.some(m=>m.beat>begin+1e-8&&m.beat<end-1e-8)) throw new Error(`${plan.title}: source meter changes within a bar`);
    let pos=begin, tempo=tempos.filter(m=>m.beat<=begin+1e-8).at(-1)?.value || 500000, integral=0;
    for(const change of tempos.filter(m=>m.beat>begin&&m.beat<end)){integral+=(change.beat-pos)*tempo;pos=change.beat;tempo=change.value;}
    integral+=(end-pos)*tempo;
    const average=Math.round(integral/(end-begin)),key=(plan.keyChanges||[]).filter(([b])=>b<=begin+1e-8).at(-1)?.[1]??plan.key;
    const tick=Math.round((begin-origin)*96);
    if(JSON.stringify(previous.meter)!==JSON.stringify(meter))meta.push({tick,type:'meter',value:meter});
    if(previous.tempo!==average)meta.push({tick,type:'tempo',value:average});
    if(previous.key!==key)meta.push({tick,type:'key',value:key});
    previous={meter,tempo:average,key};begin=end;
  }
  const prepared={division:96,warnings:[],meta,tracks:[{name:plan.title,notes,programs:new Map()}]};
  const lesson=convertMidi(prepared,{title:plan.title,track:0,transpose:plan.transpose||0,grid,overlap:'highest'});
  let tick=0, next=0;
  const starts=[...new Set(sections)].sort((a,b)=>a-b);
  for(const bar of lesson.bars){bar.section=next<starts.length&&tick>=starts[next];while(next<starts.length&&tick>=starts[next])next++;tick+=bar.ticks;}
  return lesson;
}
for (const plan of plans) {
  const source = fs.readFileSync(path.join(root, 'midi-source', plan.file));
  const row = { title: plan.title, source: plan.file, sha256: crypto.createHash('sha256').update(source).digest('hex'), status: plan.status, notes: plan.notes, ...(plan.category ? { category:plan.category } : {}) };
  const repaired = Uint8Array.from(source);
  if (plan.dataByteRepairs) {
    if (crypto.createHash('sha256').update(source).digest('hex') !== plan.repairHash) throw new Error(`${plan.title}: source changed; review the non-notational byte repairs`);
    for (const [offset, expected] of plan.dataByteRepairs) {
      if (repaired[offset] !== expected) throw new Error(`${plan.title}: repair byte mismatch`);
      repaired[offset] = 127;
    }
  }
  const midi = readMidi(repaired);
  row.tracks = midi.tracks.map((t, i) => ({ index: i, name: t.name, notes: t.notes.length, seconds: midiTrackSeconds(midi, i), range: t.notes.length ? [Math.min(...t.notes.map(n => n.pitch)), Math.max(...t.notes.map(n => n.pitch))] : null }));
  if (plan.status === 'needs-source') { report.push(row); console.log('NEEDS SOURCE:', plan.title); continue; }
  if (plan.mode === 'direct') {
    const meta = midi.meta.filter(m=>m.type!=='key'); meta.push({tick:0,type:'key',value:plan.key});
    const lesson=convertMidi({...midi,meta},{title:plan.title,track:plan.track,channel:plan.channel,grid:plan.grid,transpose:plan.transpose||0,pickup:plan.pickup||0});
    row.selection={track:plan.track,channel:plan.channel};publish(plan,row,lesson);continue;
  }
  if (plan.mode === 'multipart') {row.selection={parts:plan.parts};publish(plan,row,multipart(midi,plan));continue;}

  const tr = midi.tracks[plan.track], scale = plan.scale || 1, grid = plan.grid;
  const toBeat = tick => tick / midi.division;
  row.selection = { track: plan.track, ...(plan.channel == null ? {} : { channel: plan.channel }) };
  const selected = tr.notes.filter(n => (plan.channel == null || n.channel === plan.channel) && n.pitch >= (plan.minPitch ?? 0) && n.pitch <= (plan.maxPitch ?? 127) && toBeat(n.tick) >= (plan.startBeat || 0) && toBeat(n.tick) < (plan.endBeat ?? Infinity) && !(plan.excludeBeats || []).includes(toBeat(n.tick)));
  const sourceEnd = plan.endBeat ?? Math.max(...tr.notes.map(n => toBeat(n.end)));
  // Quantise attack groups before highest-note extraction, so near-simultaneous
  // piano chord attacks do not create spurious grace notes or collapsed durations.
  const snap = beat => Math.round(beat * scale * 96 / grid) * grid;
  const offset = plan.startBeat || 0;
  const phrases = plan.phrases || [[offset, sourceEnd]];
  let at = 0, notes = [], sections = [];
  for (const [begin, end] of phrases) {
    sections.push(at);
    const grouped = new Map();
    for (const n of selected.filter(n => toBeat(n.tick) >= begin && toBeat(n.tick) < end)) {
      const start = at + snap(toBeat(n.tick) - begin), stop = at + snap(Math.min(end, toBeat(n.end)) - begin);
      let pitch = n.pitch;
      if (plan.foldAfterBeat != null) {
        const ceiling = toBeat(n.tick) >= plan.foldAfterBeat ? plan.foldCeiling : plan.foldBeforeCeiling;
        while (pitch > ceiling) pitch -= 12;
      }
      const old = grouped.get(start);
      if (!old || old.pitch < pitch || old.pitch === pitch && old.end < stop) grouped.set(start, { start, end: Math.max(start + grid, stop), pitch });
    }
    const phrase = [...grouped.values()].sort((a, b) => a.start - b.start);
    if (!phrase.length) throw new Error(`${plan.title}: empty phrase`);
    for (let i = 0; i < phrase.length; i++) {
      if (plan.mode === 'onsets') phrase[i].end = phrase[i + 1]?.start ?? at + snap(end - begin);
      else phrase[i].end = Math.min(phrase[i].end, at + snap(end - begin));
    }
    notes.push(...phrase); at += snap(end - begin);
  }
  // Give the existing converter a clean PPQN-96 melody; it remains responsible
  // for notation splitting, bar boundaries, ties and SKL2 compression.
  const tempo = midi.meta.find(m => m.type === 'tempo')?.value || 500000;
  const prepared = { division: 96, warnings: [], meta: [
    { tick: 0, type: 'meter', value: plan.meter }, { tick: 0, type: 'key', value: plan.key },
    { tick: 0, type: 'tempo', value: Math.round(tempo / scale) }
  ], tracks: [{ name: plan.title, notes: notes.map(n => ({ tick: n.start, end: n.end, pitch: n.pitch, channel: 0, velocity: 90 })), programs: new Map() }] };
  const lesson = convertMidi(prepared, { title: plan.title, track: 0, transpose: plan.transpose || 0, grid, pickup: plan.pickup || 0, overlap: 'highest' });
  // Mark repeated verse/bridge starts for the FM-1 section control.
  let ticks = 0;
  for (const bar of lesson.bars) { bar.section = sections.includes(ticks); ticks += bar.ticks; }
  publish(plan, row, lesson);
}
report.sort((a,b)=>a.title.localeCompare(b.title,'en',{sensitivity:'base'}));
fs.writeFileSync(path.join(out, 'report.json'), JSON.stringify(report, null, 2) + '\n');
const ready = report.filter(r => r.status === 'converted');
fs.writeFileSync(path.join(out, 'README.txt'), 'Offline source-score conversions for built-in Practice songs. Uploaded lessons are not supported.\n' + report.map(r => `${r.title}: ${r.status}\n${r.notes}\n${r.file || 'No score generated.'}\n`).join('\n'));
