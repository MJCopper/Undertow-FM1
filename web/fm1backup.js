import { crc32, pack7, formatMatches, validateSampleImage } from './fm1binary.js';
// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
// Local, complete musical archives. Requests name whitelisted objects, never flash addresses.
// Current musical objects. ID 8 stays empty to keep the wire IDs stable.
const BANK_IDS = Array.from({ length: 16 }, (_, i) => 16 + i);
const LEGACY_BACKUP_IDS = [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, ...BANK_IDS, 32, 33, 34];
const EXTENDED_BACKUP_IDS = [...LEGACY_BACKUP_IDS, 10, 11, 12, 13, 14, 15, ...Array.from({length:10},(_,i)=>35+i)];
const PATTERN_STORE_IDS=Array.from({length:63},(_,i)=>45+i);
export const BACKUP_IDS=[...EXTENDED_BACKUP_IDS,...PATTERN_STORE_IDS];
const backupIds=n=>n===LEGACY_BACKUP_IDS.length?LEGACY_BACKUP_IDS:n===EXTENDED_BACKUP_IDS.length?EXTENDED_BACKUP_IDS:BACKUP_IDS;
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
  if (a[0] !== 1) throw new Error("Unsupported archive protocol");
  bkCheck(a[1]);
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
export function readBackup(file) {
  if (typeof file === "string") file = JSON.parse(file);
  if (file?.objects?.length === 93)
    throw new Error("This backup uses the previous storage layout. Import portable project files instead.");
  const ids = backupIds(file?.objects?.length);
  if (!file || !formatMatches(file.format, "backup") || file.version !== 1 || !Array.isArray(file.objects) || file.objects.length !== ids.length)
    throw new Error("Not a complete Undertow backup");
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
  const file = { format: "undertow-backup", version: 1, firmware, created: new Date().toISOString(), objects };
  readBackup(file); return file;
}
export async function restoreBackup(request, file, onProgress = () => {}) {
  const archive = readBackup(file); // Validate every byte before the first destructive request.
  const target = bkManifest(await request([BACKUP_CMD.LIST, []], {timeout:3000,retries:0}));
  if (target.length === BACKUP_IDS.length && archive.objects.length !== BACKUP_IDS.length)
    throw new Error("This backup uses the previous storage layout. Import portable project files instead.");
  if (archive.objects.some(o=>!target.some(t=>t.id===o.id))) throw new Error("Backup needs firmware with project-owned pattern storage and 20 project slots");
  if (archive.objects.some(o=>sample(o.id)&&o.size)) {
    const info = await request([15, []], {timeout:3000,retries:0});
    if (!info[0]) throw new Error("This firmware cannot restore user samples. No backup objects were written.");
  }
  // An older complete archive predates E-T: restore those as empty, so their
  // references cannot point at unrelated patterns restored from the old archive.
  const restoreObjects = [...archive.objects, ...target.filter(t=>!PATTERN_STORE_IDS.includes(t.id)&&!archive.objects.some(o=>o.id===t.id)).map(t=>({id:t.id,size:0,crc:0,bytes:new Uint8Array()}))];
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
