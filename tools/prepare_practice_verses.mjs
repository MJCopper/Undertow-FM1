#!/usr/bin/env node
// SPDX-License-Identifier: GPL-3.0-only
// Expand audited melody cycles offline. The first cycle remains the canonical source.
import fs from 'node:fs';
import path from 'node:path';
import crypto from 'node:crypto';
import assert from 'node:assert/strict';
import { fileURLToPath } from 'node:url';
import { decodeLesson, encodeLesson } from './practice_format.mjs';
const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');
const plans = JSON.parse(fs.readFileSync(path.join(root, 'tools/practice-verses.json')));
const check = process.argv.includes('--check');
for (const plan of plans) {
  const file = path.join(root, 'firmware/practice', plan.file);
  const current = fs.readFileSync(file), lesson = decodeLesson(current);
  assert([plan.baseBars, plan.baseBars * plan.verses].includes(lesson.bars.length), `${plan.file}: unexpected form`);
  const end = lesson.bars[plan.baseBars]?.first ?? lesson.notes.length;
  const base = { ...lesson, notes: lesson.notes.slice(0, end),
    bars: lesson.bars.slice(0, plan.baseBars).map(b => ({ ...b, section: false })) };
  base.totalTicks = base.notes.reduce((n, note) => n + note.ticks, 0);
  assert.equal(crypto.createHash('sha256').update(encodeLesson(base)).digest('hex'), plan.baseSha256,
    `${plan.file}: audited source cycle changed; review score and source fingerprint`);
  const expanded = { ...base, notes: [], bars: [], totalTicks: base.totalTicks * plan.verses };
  for (let verse = 0; verse < plan.verses; verse++) {
    expanded.bars.push(...base.bars.map((b, i) => ({ ...b, first: b.first + verse * end,
      section: plan.verses > 1 && i === 0 })));
    expanded.notes.push(...base.notes.map(n => ({ ...n })));
  }
  const output = encodeLesson(expanded), decoded = decodeLesson(output);
  assert.deepEqual(decoded.notes, expanded.notes);
  assert.deepEqual(decoded.bars, expanded.bars);
  if (check) assert(current.equals(output), `${plan.file}: run node tools/prepare_practice_verses.mjs`);
  else if (!current.equals(output)) fs.writeFileSync(file, output);
  console.log(`${plan.file}: ${plan.verses} verse(s), ${decoded.bars.length} bars, ${output.length} bytes`);
}
