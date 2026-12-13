// SPDX-License-Identifier: GPL-3.0-only
// Shared checksums and MIDI-safe binary packing for projects and backups.
const fail = message => { throw new Error(message); };
export function crc32(input) {
  let c = 0xffffffff;
  for (const b of input) { c ^= b; for (let j = 0; j < 8; j++) c = (c >>> 1) ^ ((c & 1) ? 0xedb88320 : 0); }
  return (~c) >>> 0;
}
export function pack7(a) { const out = []; for (let p = 0; p < a.length; p += 7) { const part = a.slice(p, p + 7); out.push(part.reduce((m, b, i) => m | (b >> 7) << i, 0), ...Array.from(part, b => b & 127)); } return out; }
export function unpack7(a) { const out = []; for (let p = 0; p < a.length;) { const m = a[p++], k = Math.min(7, a.length - p); if (!k || m >> k) fail('Invalid packed data.'); for (let j = 0; j < k; j++) out.push(a[p++] | (m >> j & 1) << 7); } return new Uint8Array(out); }

// Legacy archive tags are read-only compatibility identifiers. New exports
// always carry the Undertow name; checksums and binary payloads are unchanged.
export const LEGACY_FORMATS = {project:'skiff-project',backup:'felucca-backup',library:'felucca-library',patch:'felucca-patch'};
export function formatMatches(format, kind) {
  return format === 'undertow-' + kind || format === LEGACY_FORMATS[kind];
}

// Keep the browser's existing library and preferences in place across rebrands.
export const STORAGE_KEYS = {library:'felucca-editor',tab:'felucca-editor-tab',zoom:'skiff-sq-zoom',screenScale:'felucca.scrscale',screenControls:'skiff-screen-controls'};

export function validateSampleImage(a) {
  if(a.length!==16128)fail('Sample bank exceeds the current storage layout.');
  const v=new DataView(a.buffer,a.byteOffset,a.length),len=v.getUint32(16,true),nz=a[6];
  if(v.getUint32(0,true)!==0x504d5346||v.getUint16(4,true)!==1||!nz||nz>16||!len||len>15616||crc32(a.subarray(512,512+len))!==v.getUint32(20,true))fail('Invalid sample bank or checksum.');
  for(let i=0;i<nz;i++) {
    const p=32+i*28,off=v.getUint32(p,true),n=v.getUint32(p+4,true),ls=v.getUint32(p+8,true),le=v.getUint32(p+12,true),rate=v.getUint32(p+16,true);
    if(!n||off>len||Math.ceil(n/2)>len-off||!rate||rate>262144||a[p+24]>88||ls>le||le>=n||a[p+25]>a[p+26]||a[p+26]>127)fail('Invalid sample zone.');
  }
  return a;
}
