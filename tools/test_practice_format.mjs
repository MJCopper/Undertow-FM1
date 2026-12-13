// SPDX-License-Identifier: GPL-3.0-only
import assert from 'node:assert/strict';
import { writeFileSync, readFileSync } from 'node:fs';
import { readMidi, midiTrackSeconds, convertMidi, encodeLesson, decodeLesson, MAX_BYTES, REST, TIE_IN, TIE_OUT, TRIPLET } from './practice_format.mjs';
const be = (n, k) => Array.from({ length: k }, (_, i) => n >>> ((k - i - 1) * 8) & 255);
const vlq = n => { const a = [n & 127]; while (n >>= 7) a.unshift((n & 127) | 128); return a; };
function track(events) { let at = 0; const a = []; for (const [tick, ...data] of events.sort((a, b) => a[0] - b[0])) { a.push(...vlq(tick - at), ...data); at = tick; } a.push(0, 255, 47, 0); return [...Buffer.from('MTrk'), ...be(a.length, 4), ...a]; }
function midi(tracks, division = 96) { return new Uint8Array([...Buffer.from('MThd'), 0, 0, 0, 6, ...be(tracks.length > 1 ? 1 : 0, 2), ...be(tracks.length, 2), ...be(division, 2), ...tracks.flatMap(track)]); }
const notes = (count, duration = 96) => Array.from({ length: count }, (_, i) => [[i * duration, 144, 60 + i % 5, 90], [(i + 1) * duration, 128, 60 + i % 5, 0]]).flat();
let checks = 0;
function check(name, fn) { fn(); checks++; console.log(`practice format: ${name} ok`); }
let randomState = 7;
const largeEvents = Array.from({ length: 4096 }, (_, i) => { randomState = (Math.imul(randomState, 1664525) + 1013904223) >>> 0; const pitch = 53 + randomState % 27; return [[i * 48, 144, pitch, 90], [(i + 1) * 48, 128, pitch, 0]]; }).flat();
const fullMidi = midi([[[0, 255, 81, 3, 7, 161, 32], [0, 255, 88, 4, 4, 2, 24, 8]], notes(300)]);
const parsed = readMidi(fullMidi), full = convertMidi(parsed, { track: 1, title: 'Long synthetic melody' }), file = encodeLesson(full);
check('complete 300-note, 75-bar melody exceeds the old byte counter safely', () => { assert.equal(midiTrackSeconds(parsed, 1), 150); assert.equal(full.notes.length, 300); assert.equal(full.bars.length, 75); assert.ok(file.length < 1000); assert.equal(decodeLesson(file).notes.length, 300); });
check('MIDI running status', () => { const m = midi([[[0, 144, 60, 90], [96, 60, 0], [96, 62, 90], [192, 62, 0]]]); assert.equal(readMidi(m).tracks[0].notes.length, 2); });
check('rests, cross-bar ties and exact end of melody', () => { const s = convertMidi(readMidi(midi([[[96, 144, 60, 80], [576, 128, 60, 0]]])), { title: 'Rest and tie' }); assert.equal(s.notes[0].pitch, REST); assert.ok(s.notes.some(n => n.flags & TIE_IN)); assert.ok(s.notes.some(n => n.flags & TIE_OUT)); assert.equal(decodeLesson(encodeLesson(s)).totalTicks, 576); });
check('straight held notes never acquire artificial triplets', () => {
  const s = convertMidi(readMidi(midi([[[0, 144, 67, 90], [264, 128, 67, 0], [264, 144, 69, 90], [384, 128, 69, 0]]])), { title: 'Straight held phrase', grid: 24 });
  assert.ok(s.notes.every(n => !(n.flags & TRIPLET)));
  assert.deepEqual(s.notes.filter(n => !(n.flags & TIE_IN)).map(n => n.pitch), [67, 69]);
  assert.equal(s.notes.filter(n => n.pitch === 67).reduce((sum, n) => sum + n.ticks, 0), 264);
  assert.equal(decodeLesson(encodeLesson(s)).totalTicks, 384);
});
check('triplet notation survives export/import', () => { const s = convertMidi(readMidi(midi([notes(3, 32)])), { title: 'Triplets' }); assert.ok(s.notes.every(n => n.flags & TRIPLET)); assert.equal(decodeLesson(encodeLesson(s)).notes.length, 3); });
check('pickup and explicit section markers', () => { const s = convertMidi(parsed, { track: 1, title: 'Pickup', pickup: 1, sections: [2, 5] }); assert.equal(s.bars[0].ticks, 96); assert.ok(s.bars[1].section); });
check('tempo, metre and key changes at a bar boundary', () => { const m = midi([[[0, 255, 88, 4, 4, 2, 24, 8], [384, 255, 88, 4, 3, 2, 24, 8], [384, 255, 89, 2, 255, 0], [384, 255, 81, 3, 10, 44, 42]], notes(7)]); const s = decodeLesson(encodeLesson(convertMidi(readMidi(m), { track: 1, title: 'Changes' }))); assert.equal(s.bars[1].numerator, 3); assert.equal(s.bars[1].key, -1); assert.equal(s.bars[1].tempo, 666666); });
check('ambiguous mid-bar changes are reported', () => { const m = midi([[[48, 255, 81, 3, 7, 161, 32]], notes(4)]); assert.throws(() => convertMidi(readMidi(m), { track: 1 }), /inside a bar/); });
check('overlaps require explicit highest-note extraction', () => { const m = readMidi(midi([[[0, 144, 60, 80], [0, 144, 64, 80], [96, 128, 60, 0], [96, 128, 64, 0]]])); assert.throws(() => convertMidi(m), /overlapping/); const s = convertMidi(m, { overlap: 'highest', title: 'Extracted' }); assert.equal(s.notes[0].pitch, 64); assert.ok(s.warnings.length); });
check('out-of-range notes require explicit transposition', () => { const m = readMidi(midi([[[0, 144, 48, 80], [96, 128, 48, 0]]])); assert.throws(() => convertMidi(m), /outside/); assert.equal(convertMidi(m, { transpose: 12 }).notes[0].pitch, 60); });
check('channel selection separates melody and accompaniment', () => { const m = readMidi(midi([[[0, 144, 60, 90], [0, 145, 40, 90], [96, 128, 60, 0], [96, 129, 40, 0]]])); assert.equal(convertMidi(m, { channel: 0 }).notes[0].pitch, 60); });
check('malformed/truncated MIDI, SMPTE and invalid duration rejected', () => { for (const n of [0, 3, 10, 24, fullMidi.length - 1]) assert.throws(() => readMidi(fullMidi.slice(0, n))); assert.throws(() => readMidi(midi([notes(1)], 0x8001)), /PPQN/); const bad = structuredClone(full); bad.notes[0].ticks = 0; assert.throws(() => encodeLesson(bad)); });
check('file checksums, counts, flags and titles validated', () => { const bad = file.slice(); bad[bad.length - 1] ^= 1; assert.throws(() => decodeLesson(bad), /checksum/); const s = structuredClone(full); s.notes[0].flags = TIE_IN; assert.throws(() => encodeLesson(s), /tie/); s.notes[0].flags = 0; s.title = ''; assert.throws(() => encodeLesson(s), /title/); });
check('complete large lessons now fit the built-in score format without truncation', () => { const s = convertMidi(readMidi(midi([largeEvents])), { title: 'Oversized' }); const f = encodeLesson(s); assert.ok(f.length < MAX_BYTES); assert.equal(decodeLesson(f).notes.length, 4096); });
const big = encodeLesson(convertMidi(readMidi(midi([largeEvents.slice(0, 3000)])), { title: 'Cross-sector synthetic' }));
if (process.argv[2]) {
 writeFileSync(process.argv[2], file);
 writeFileSync(process.argv[2] + '.mid', fullMidi);
 writeFileSync(process.argv[2] + '.large.mid', midi([largeEvents]));
 writeFileSync(process.argv[2] + '.h', `/* Synthetic MIDI fixtures. */\nstatic const unsigned char practice_fixture[] = {${Array.from(file).join(',')}};\nstatic const unsigned char practice_big_fixture[] = {${Array.from(big).join(',')}};\n`);
}
console.log(`practice format: ${checks} checks passed`);

process.exit(0);
