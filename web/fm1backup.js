import { crc32, pack7, formatMatches, validateSampleImage } from './fm1binary.js';
// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
// Local, complete musical archives. Requests name whitelisted objects, never flash addresses.
// Current musical objects. ID 8 stays empty to keep the wire IDs stable.
const BANK_IDS = Array.from({ length: 16 }, (_, i) => 16 + i);
const LEGACY_BACKUP_IDS = [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, ...BANK_IDS, 32, 33, 34];
const EXTENDED_BACKUP_IDS = [...LEGACY_BACKUP_IDS, 10, 11, 12, 13, 14, 15, ...Array.from({length:10},(_,i)=>35+i)];
const PREVIOUS_PATTERN_STORE_IDS=Array.from({length:58},(_,i)=>45+i);
const PATTERN_STORE_IDS=Array.from({length:62},(_,i)=>45+i);
const PREVIOUS_BACKUP_IDS=[...EXTENDED_BACKUP_IDS,...PREVIOUS_PATTERN_STORE_IDS];
export const BACKUP_IDS=[...EXTENDED_BACKUP_IDS,...PATTERN_STORE_IDS];
const backupIds=n=>n===LEGACY_BACKUP_IDS.length?LEGACY_BACKUP_IDS:n===EXTENDED_BACKUP_IDS.length?EXTENDED_BACKUP_IDS:
  n===PREVIOUS_BACKUP_IDS.length?PREVIOUS_BACKUP_IDS:BACKUP_IDS;
const retired = id => id===33 || id===34;
const sample = id => id===32;
export const BACKUP_CMD = { LIST: 65, GET: 66, PUT: 67 };
const BACKUP_CHUNK = 256;
export const bkU32 = (n) => Array.from({ length: 5 }, (_, i) => (n >>> (i * 7)) & (i === 4 ? 15 : 127));
export const bkR32 = (a, off = 0) => {
  if (a.length < off + 5 || a[off + 4] > 15) throw new Error("Invalid archive number");
  return (a[off] | a[off + 1] << 7 | a[off + 2] << 14 | a[off + 3] << 21 | a[off + 4] << 28) >>> 0;
};
export const bkPack = pack7;
export function bkUnpack(a, size) {
  const out = new Uint8Array(size); let i = 0, j = 0;
  while (j < size) {
    const n = Math.min(7, size - j), mask = a[i++];
    if (mask == null || mask >>> n) throw new Error("Invalid archive bytes");
    for (let k = 0; k < n; k++) {
      if (a[i] == null || a[i] > 127) throw new Error("Short archive chunk");
      out[j++] = a[i++] | (mask >>> k & 1) << 7;
    }
  }
  if (i !== a.length) throw new Error("Trailing archive bytes");
  return out;
}
export const bkCrc = crc32;
function bkCheck(rc) {
  if (rc) throw new Error(({ 1: "Invalid archive object", 2: "Archive data failed validation", 3: "Stop playback first", 4: "Flash write failed", 5: "Start a fresh backup" })[rc] || `Archive error ${rc}`);
}
export function bkManifest(a) {
  if (a[0] !== 1 && a[0] !== 2 && a[0] !== 3 && a[0] !== 4 && a[0] !== 5) throw new Error("Unsupported archive protocol");
  bkCheck(a[1]);
  if (a[2] === 93 || a[2] === 108 || a[2] > BACKUP_IDS.length || (a[2] === 107 && a[0] !== 5) ||
      (a[0] === 5 && a[2] !== BACKUP_IDS.length) || (a[0] === 4 && a[2] !== PREVIOUS_BACKUP_IDS.length))
    throw new Error("This device uses a previous storage layout. Import portable project files instead.");
  if (a[0] !== 1 && a[2] !== BACKUP_IDS.length && a[2] !== PREVIOUS_BACKUP_IDS.length)
    throw new Error("Unsupported archive layout");
  const ids = backupIds(a[2]);
  if (a[2] !== ids.length || a.length !== 3 + a[2] * 11) throw new Error("Incomplete archive manifest");
  return ids.map((id, i) => {
    const p = 3 + i * 11;
    if (a[p] !== id) throw new Error("Unexpected archive object");
    const size = bkR32(a, p + 1), crc = bkR32(a, p + 6);
    if (size > (sample(id) ? 16128 : 3840) || (!size && crc)) throw new Error("Archive object too large");
    return { id, size, crc };
  });
}
const bkBase64 = (bytes) => { let s = ""; for (const b of bytes) s += String.fromCharCode(b); return btoa(s); };
function checkPatternArchive(objects) {
  const keys = new Set(), recordSize = 888, compactMax = 471;
  for (const object of objects) {
    if (!PATTERN_STORE_IDS.includes(object.id)) continue;
    const b = object.bytes;
    if (!b.length || b[0] !== 2) throw new Error("Invalid pattern archive sector");
    let at = 1, occupied = 0;
    while (at < b.length) {
      if (b.length - at < 8) throw new Error("Invalid pattern archive record");
      const packedKey = b[at] | b[at + 1] << 8, key = packedKey & 511, slot = packedKey >>> 9;
      const length = b[at + 2] | b[at + 3] << 8, units = length === recordSize ? 2 : 1;
      at += 8;
      const mask = ((1 << units) - 1) << slot;
      if ((packedKey & 0xf000) || !key || slot + units > 8 || !length ||
          (length > compactMax && length !== recordSize) || length > b.length - at ||
          (occupied & mask) || keys.has(key)) throw new Error("Invalid pattern archive record");
      occupied |= mask; keys.add(key);
      const record = new Uint8Array(recordSize);
      if (length === recordSize) record.set(b.subarray(at, at + length));
      else {
        let i = at, out = 0, end = at + length;
        while (i < end) {
          const token = b[i++], count = (token & 127) + 1;
          if (count > recordSize - out) throw new Error("Invalid pattern archive encoding");
          if (!(token & 128)) {
            if (count > end - i) throw new Error("Invalid pattern archive encoding");
            record.set(b.subarray(i, i + count), out); i += count;
          }
          out += count;
        }
        if (out !== recordSize) throw new Error("Invalid pattern archive encoding");
      }
      let i = 0, encoded = 0;
      while (i < recordSize && encoded <= compactMax) {
        let zeros = 0;
        while (zeros < 128 && i + zeros < recordSize && !record[i + zeros]) zeros++;
        if (zeros >= 2) { encoded++; i += zeros; continue; }
        const start = i++;
        while (i < recordSize && i - start < 128 && !(record[i] === 0 && i + 1 < recordSize && record[i + 1] === 0)) i++;
        encoded += 1 + i - start;
      }
      if ((encoded > compactMax) !== (length === recordSize))
        throw new Error("Invalid pattern archive encoding");
      at += length;
    }
  }
  for (const object of objects) {
    const id = object.id;
    if (!(id === 0 || (id >= 2 && id <= 5) || (id >= 10 && id <= 15) || (id >= 35 && id <= 44)) || !object.size) continue;
    const b = object.bytes;
    if (b.length !== 3072) throw new Error("Invalid project in archive");
    const view = new DataView(b.buffer, b.byteOffset, b.byteLength);
    let hash = 0x811c9dc5;
    for (let i = 0; i < 3068; i++) hash = Math.imul(hash ^ b[i], 16777619);
    if (view.getUint32(0, true) !== 0x534b4635 || view.getUint32(4, true) !== 3072 ||
        b[8] !== 1 || view.getUint32(3068, true) !== (hash >>> 0)) throw new Error("Invalid project in archive");
    if (b[2984] !== 0x53 || b[2985] !== 0x50 || b[2986] !== 0x4c || b[2987] !== 0x33)
      throw new Error("Invalid project pattern map in archive");
    for (let i = 0; i < 64; i++) {
      const key = b[2988 + i] | ((b[2976 + (i >> 3)] >> (i & 7)) & 1) << 8;
      if (key && !keys.has(key)) throw new Error("Missing pattern referenced by archive project");
    }
  }
}
function checkSoundArchive(objects) {
  for (const o of objects) {
    if (!o.size || (o.id !== 6 && o.id !== 7 && o.id !== 9)) continue;
    const b = o.bytes, v = new DataView(b.buffer, b.byteOffset, b.byteLength);
    if (o.id === 9) {
      if (b.length !== 3728 || v.getUint32(0, true) !== 0x36465055 ||
          v.getUint16(4, true) !== 1 || v.getUint16(6, true) !== 32)
        throw new Error("Invalid FM6 sound archive");
    } else if (b.length !== 3080 || v.getUint32(0, true) !== 0x31425055 ||
               v.getUint16(4, true) !== 192 || v.getUint16(6, true) !== 16)
      throw new Error("Invalid user sound archive");
  }
}
function checkSettingsArchive(object) {
  const b = object.bytes;
  if (b.length !== 656) throw new Error("Invalid settings in archive");
  const v = new DataView(b.buffer, b.byteOffset, b.byteLength);
  const palette = v.getUint32(4, true), lowcut = v.getUint32(8, true),
        leds = v.getUint32(12, true), hold = v.getUint32(16, true);
  if (v.getUint32(0, true) !== 0x534b5331 || palette < 128 || palette >= 134 || lowcut > 2 ||
      !(leds <= 1 || (leds & ~3) === 0x4c454400) ||
      !(hold <= 1 || (hold & ~3) === 0x484c4400) ||
      v.getUint32(20, true) !== 0x50414e35 || v.getUint32(536, true) > 1)
    throw new Error("Invalid settings in archive");
  const buttons = new Set(b.subarray(24, 38)), encoders = new Set(b.subarray(38, 45));
  if (buttons.size !== 14 || [...buttons].some(n => n >= 14) ||
      encoders.size !== 7 || [...encoders].some(n => n >= 7) ||
      [...b.subarray(45, 52)].some(n => n !== 1 && n !== 255))
    throw new Error("Invalid settings in archive");
}
export function readBackup(file) {
  if (typeof file === "string") file = JSON.parse(file);
  if (file?.objects?.length === 93 || file?.objects?.length === 108)
    throw new Error("This backup uses the previous storage layout. Import portable project files instead.");
  const ids = backupIds(file?.objects?.length);
  if (!file || !formatMatches(file.format, "backup") || file.version !== 1 || !Array.isArray(file.objects) || file.objects.length !== ids.length)
    throw new Error("Not a complete Undertow backup");
  if ((ids.length === BACKUP_IDS.length && file.layout !== "uts7") ||
      (ids.length === PREVIOUS_BACKUP_IDS.length && file.layout !== "uts6"))
    throw new Error("This backup uses the previous storage layout. Import portable project files instead.");
  const objects = file.objects.map((o, i) => {
    if (!o || o.id !== ids[i] || !Number.isInteger(o.size) || o.size < 0 || o.size > (sample(o.id) ? 16128 : 3840) ||
        !Number.isInteger(o.crc) || o.crc < 0 || o.crc > 0xffffffff || typeof o.data !== "string" ||
        o.data.length !== 4 * Math.ceil(o.size / 3) || !/^(?:[A-Za-z0-9+/]{4})*(?:[A-Za-z0-9+/]{2}==|[A-Za-z0-9+/]{3}=)?$/.test(o.data))
      throw new Error("Invalid backup object");
    const bytes = Uint8Array.from(atob(o.data), (c) => c.charCodeAt(0));
    if (bytes.length !== o.size || bkCrc(bytes) !== o.crc) throw new Error("Backup checksum mismatch");
    if (o.id === 8 && o.size) throw new Error("Reserved backup object must be empty");
    if (retired(o.id) && o.size) throw new Error("This device only supports sample bank USR1");
    if (sample(o.id) && o.size && o.size !== 16128) throw new Error("Sample bank exceeds the current storage layout");
    if (sample(o.id) && o.size) validateSampleImage(bytes);
    return { ...o, bytes };
  });
  if (!objects[0].size || !objects[1].size) throw new Error("Backup is missing the current music or settings");
  if (ids.length === BACKUP_IDS.length || ids.length === PREVIOUS_BACKUP_IDS.length) {
    checkPatternArchive(objects); checkSoundArchive(objects); checkSettingsArchive(objects[1]);
  }
  // Discard obsolete archive extensions.
  const {sharedStorage: obsoleteExtension, ...archive} = file;
  return { ...archive, objects };
}
export async function captureBackup(request, firmware, onProgress = () => {}) {
  const manifest = bkManifest(await request([BACKUP_CMD.LIST, []], { timeout: 3000, retries: 0 }));
  const objects = [], total = manifest.reduce((n, o) => n + o.size, 0); let done = 0;
  for (const o of manifest) {
    const bytes = new Uint8Array(o.size);
    for (let off = 0; off < o.size; off += BACKUP_CHUNK) {
      const size = Math.min(BACKUP_CHUNK, o.size - off);
      const a = await request([BACKUP_CMD.GET, [o.id, ...bkU32(off), size & 127, size >>> 7]], { timeout: 1000, retries: 1 });
      bkCheck(a[1]);
      if (a[0] !== o.id || bkR32(a, 2) !== off || (a[7] | a[8] << 7) !== size) throw new Error("Unexpected backup reply");
      bytes.set(bkUnpack(a.slice(9), size), off);
      done += size; onProgress(done, total);
    }
    if (bkCrc(bytes) !== o.crc) throw new Error("The device changed during backup. Try again while stopped.");
    objects.push({ ...o, data: bkBase64(bytes) });
  }
  const layout=manifest.length===BACKUP_IDS.length?"uts7":manifest.length===PREVIOUS_BACKUP_IDS.length?"uts6":null;
  const file = { format: "undertow-backup", version: 1, ...(layout?{layout}:{}), firmware, created: new Date().toISOString(), objects };
  readBackup(file); return file;
}
export async function restoreBackup(request, file, onProgress = () => {}) {
  const archive = readBackup(file); // Check checksums and supported structure before the first write.
  const target = bkManifest(await request([BACKUP_CMD.LIST, []], {timeout:3000,retries:0}));
  if(archive.objects.length!==BACKUP_IDS.length&&archive.objects.length!==PREVIOUS_BACKUP_IDS.length)
    throw new Error("This backup uses the previous storage layout. Import portable project files instead.");
  if (archive.objects.some(o=>!target.some(t=>t.id===o.id))) throw new Error("Backup needs firmware with project-owned pattern storage and 20 project slots");
  if (archive.objects.some(o=>sample(o.id)&&o.size)) {
    const info = await request([15, []], {timeout:3000,retries:0});
    if (!info[0]) throw new Error("This firmware cannot restore user samples. No backup objects were written.");
  }
  // An older complete archive predates E-T: restore those as empty, so their
  // references cannot point at unrelated patterns restored from the old archive.
  const included=new Set(archive.objects.map(o=>o.id));
  const missing=target.filter(t=>!included.has(t.id)).map(t=>{
    if(PATTERN_STORE_IDS.includes(t.id)){const bytes=Uint8Array.of(2);return{id:t.id,size:1,crc:bkCrc(bytes),bytes};}
    return{id:t.id,size:0,crc:0,bytes:new Uint8Array()};
  });
  const restoreObjects=[...archive.objects,...missing];
  const total = restoreObjects.reduce((n, o) => n + o.size, 0); let done = 0;
  const ask = async (r, o = {}) => request(r, { timeout: 4000, retries: 0, ...o });
  const put = async (args) => {
    const a = await ask([BACKUP_CMD.PUT, args]);
    if (a.length !== 3 || a[0] !== args[0] || a[1] !== args[1]) throw new Error("Unexpected backup write reply");
    bkCheck(a[2]); return a;
  };
  // Restore live music last. Other objects commit individually; a disconnect can leave a partial restore.
  const scoped=archive.objects.some(o=>PATTERN_STORE_IDS.includes(o.id));
  const first=scoped?restoreObjects.filter(o=>PATTERN_STORE_IDS.includes(o.id)):[];
  const rest=restoreObjects.slice(2).filter(o=>!PATTERN_STORE_IDS.includes(o.id)&&(!scoped||!BANK_IDS.includes(o.id)));
  for (const o of [...first,...rest,restoreObjects[1],restoreObjects[0]]) {
    if(retired(o.id))continue;
    {
      await put([0, o.id, ...bkU32(o.size), ...bkU32(o.crc)]);
      try {
        for (let off = 0; off < o.size; off += BACKUP_CHUNK) {
          const chunk = o.bytes.subarray(off, off + BACKUP_CHUNK);
          await put([1, o.id, ...bkU32(off), ...bkPack(chunk)]);
          done += chunk.length; onProgress(done, total);
        }
        await put([2, o.id]);
      } catch (e) { await put([3, o.id]).catch(() => {}); throw e; }
    }
  }
  return archive;
}

// Installer connection: no editor page or watcher owns this input simultaneously.
export class BackupConnection {
  constructor(input, output) {
    this.input = input; this.output = output; this.pending = null;
    input.onmidimessage = (e) => {
      const d = e.data;
      if (d.length < 6 || d[0] !== 240 || d[1] !== 125 || d[2] !== 70 || d[3] !== 76 || d.at(-1) !== 247) return;
      if (this.pending?.cmd === d[4]) { const p = this.pending; this.pending = null; clearTimeout(p.timer); p.resolve(Array.from(d.slice(5, -1))); }
    };
  }
  async request([cmd, args], opt = {}) {
    if (this.pending || this.closed || this.input.state === "disconnected" || this.output.state === "disconnected") throw new Error("Backup connection closed or busy");
    return new Promise((resolve, reject) => {
      const timer = setTimeout(() => { this.pending = null; reject(Object.assign(new Error("Backup timed out. Keep the FM-1 connected and stopped."), { code: "timeout" })); }, opt.timeout || 1200);
      this.pending = { cmd, timer, resolve, reject };
      try { this.output.send([240, 125, 70, 76, cmd, ...args, 247]); }
      catch (e) { clearTimeout(timer); this.pending = null; reject(e); }
    });
  }
  close() {
    this.closed = true; this.input.onmidimessage = null;
    if (this.pending) { const p = this.pending; this.pending = null; clearTimeout(p.timer); p.reject(new Error("Backup connection closed")); }
  }
}
