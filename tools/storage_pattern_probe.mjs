// SPDX-License-Identifier: GPL-3.0-only
// Measure the zero-run codec and 512-byte allocation used by the pattern store.
import assert from 'node:assert/strict';
import { readdirSync, readFileSync } from 'node:fs';
import { join } from 'node:path';
import { readProjectFile } from '../web/fm1project.js';

function pack(input) {
  const out = [];
  for (let i = 0; i < input.length;) {
    let zeros = 0;
    while (zeros < 128 && i + zeros < input.length && input[i + zeros] === 0) zeros++;
    if (zeros >= 2) {
      out.push(0x80 | (zeros - 1));
      i += zeros;
      continue;
    }
    const start = i++;
    while (i < input.length && i - start < 128 &&
           !(input[i] === 0 && i + 1 < input.length && input[i + 1] === 0)) i++;
    out.push(i - start - 1, ...input.subarray(start, i));
  }
  return Uint8Array.from(out);
}

function unpack(input, length) {
  const out = new Uint8Array(length);
  let pos = 0;
  for (let i = 0; i < input.length;) {
    const token = input[i++], count = (token & 127) + 1;
    assert.ok(pos + count <= length);
    if (!(token & 128)) {
      assert.ok(i + count <= input.length);
      out.set(input.subarray(i, i + count), pos);
      i += count;
    }
    pos += count;
  }
  assert.equal(pos, length);
  return out;
}

const dir = process.argv[2] || 'projects';
const files = readdirSync(dir).filter(name => name.endsWith('.undertow-project.json')).sort();
assert.ok(files.length, `No portable projects in ${dir}`);
const unique = new Map();
let total = 0;
for (const name of files) {
  const project = readProjectFile(readFileSync(join(dir, name), 'utf8'));
  for (const record of project.patterns.values()) {
    assert.equal(record.length, 888);
    unique.set(Buffer.from(record).toString('base64'), record);
    total++;
  }
}
const dense = Uint8Array.from({ length: 888 }, (_, i) => (i % 255) + 1);
for (const record of [...unique.values(), dense, new Uint8Array(888)]) {
  assert.deepEqual(unpack(pack(record), record.length), record);
}
const lengths = [...unique.values()].map(record => Math.min(record.length, pack(record).length)).sort((a, b) => a - b);
const compact = lengths.filter(n => n <= 471).length;
const units = compact + 2 * (lengths.length - compact);
console.log(JSON.stringify({
  projects: files.length,
  patternReferences: total,
  distinctPatterns: lengths.length,
  uncompressedBytes: 888,
  compressedBytes: { min: lengths[0], median: lengths[Math.floor(lengths.length / 2)], max: lengths.at(-1) },
  compactRecords: compact,
  denseRecords: lengths.length - compact,
  estimatedDataSectors: Math.ceil(units / 8),
  currentIdLimit: 511,
  note: 'The sector estimate excludes the reserved cleanup sector and fragmentation from edits.',
}, null, 2));
