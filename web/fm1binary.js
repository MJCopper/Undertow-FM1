// SPDX-License-Identifier: GPL-3.0-only
// Shared checksums and MIDI-safe binary packing for projects and backups.
const fail = message => { throw new Error(message); };
const CRC_TABLE = new Uint32Array([
  0x00000000, 0x1db71064, 0x3b6e20c8, 0x26d930ac,
  0x76dc4190, 0x6b6b51f4, 0x4db26158, 0x5005713c,
  0xedb88320, 0xf00f9344, 0xd6d6a3e8, 0xcb61b38c,
  0x9b64c2b0, 0x86d3d2d4, 0xa00ae278, 0xbdbdf21c
]);
export function crc32(input) {
  let c = 0xffffffff;
  for (const b of input) {
    c ^= b;
    c = (c >>> 4) ^ CRC_TABLE[c & 15];
    c = (c >>> 4) ^ CRC_TABLE[c & 15];
  }
  return (~c) >>> 0;
}
export function pack7(a) {
  const out = [];
  for (let p = 0; p < a.length; p += 7) {
    let mask = 0;
    const at = out.length;
    out.push(0);
    for (let i = 0; i < 7 && p + i < a.length; i++) {
      const b = a[p + i];
      mask |= (b >> 7) << i;
      out.push(b & 127);
    }
    out[at] = mask;
  }
  return out;
}
export function unpack7(a) {
  const out = new Uint8Array(a.length - Math.ceil(a.length / 8));
  let o = 0;
  for (let p = 0; p < a.length;) {
    const m = a[p++], k = Math.min(7, a.length - p);
    if (!k || m >> k) fail('Invalid packed data.');
    for (let j = 0; j < k; j++) out[o++] = a[p++] | (m >> j & 1) << 7;
  }
  return out;
}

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
