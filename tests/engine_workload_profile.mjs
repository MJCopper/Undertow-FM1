// SPDX-License-Identifier: GPL-3.0-only
import { createHash } from 'node:crypto';
import { mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { execFileSync } from 'node:child_process';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import assert from 'node:assert/strict';
import { readProjectFile } from '../web/fm1project.js';

const binary = process.argv[2];
const run = args => execFileSync(binary, args, { encoding: 'utf8' }).trim();
const presets = run([]).split('\n').map(line => {
  const match = /^preset (\d+) (\d+) (.+) ([\da-f]{16}) (\d+)$/.exec(line);
  assert.ok(match, line);
  const [, engine, preset, name, pcmHash, peak] = match;
  return { engine: Number(engine), preset: Number(preset), name, pcmHash, peakHostWindowNs: Number(peak) };
});
assert.equal(presets.length, 417);
// Preset labels are editable. Audio compatibility is keyed by engine and slot.
const pcm = presets.map(({ engine, preset, pcmHash }) => `${engine} ${preset} ${pcmHash}`).join('\n') + '\n';
assert.equal(createHash('sha256').update(pcm).digest('hex'),
  '0ed5a93330622e26f4fe37d184b2a474fe81cb0868dc16ccea7a69bc1e041741');
console.log('Repeated notes, chords and release PCM match across all 417 factory presets');
if (process.env.REPORT_PRESETS) {
  const rows = presets.map(({ engine, preset, name, peakHostWindowNs }) =>
    ({ engine, preset, name, peakHostWindowNs })).sort((a, b) => b.peakHostWindowNs - a.peakHostWindowNs);
  writeFileSync(process.env.REPORT_PRESETS, JSON.stringify(rows, null, 2) + '\n');
}

// Keep the original score and mix fixed for the pre-1.5 PCM regression.
const p = readProjectFile(readFileSync(new URL('./fixtures/neon-tides-engine-baseline.json', import.meta.url), 'utf8'));
assert.equal(p.live.length + p.users.size + p.factories.size + p.samples.length, 0);
const dir = mkdtempSync(join(tmpdir(), 'undertow-neon-'));
try {
  const input = join(dir, 'project.bin');
  writeFileSync(input, Buffer.concat([
    Buffer.from(p.project), Buffer.from([p.patterns.size]),
    ...Array.from(p.patterns, ([id, bytes]) => Buffer.concat([Buffer.from([id]), Buffer.from(bytes)])),
  ]));
  // Captured on the pre-1.5 engine paths. INIT SYNTH is a reproducible lighter reference.
  for (const [mode, hash] of Object.entries({
    original: 'df93dd707f60e93e', muted: '7f0056bfecff6a86', reference: 'a8253e51c626661c',
  })) {
    const line = run([input, mode]);
    assert.ok(line.startsWith(`loop ${mode} ${hash} passes 4 original_T4 15/59 `), line);
    console.log(line);
  }
} finally {
  rmSync(dir, { recursive: true, force: true });
}
