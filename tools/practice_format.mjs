// SPDX-License-Identifier: GPL-3.0-only
// Offline build tools for the bundled SKL2 scores. Not shipped in the web utility.
export const PPQN = 96, MAX_BYTES = 32768, REST = 128;
export const TIE_IN = 1, TIE_OUT = 2, TRIPLET = 4, FLAT = 8;
const fail = message => { throw new Error(message); };
const bytes = input => input instanceof Uint8Array ? input : new Uint8Array(input);
export function crc32(input) {
  let c = 0xffffffff;
  for (const b of input) { c ^= b; for (let j = 0; j < 8; j++) c = (c >>> 1) ^ ((c & 1) ? 0xedb88320 : 0); }
  return (~c) >>> 0;
}
export function readMidi(input) {
  const a = bytes(input);
  if (a.length > 2 * 1024 * 1024) fail('MIDI exceeds 2 MiB.');
  let p = 0, events = 0;
  const need = n => { if (p + n > a.length) fail('Truncated MIDI file.'); };
  const u8 = () => { need(1); return a[p++]; };
  const u16 = () => u8() * 256 + u8();
  const u32 = () => u16() * 65536 + u16();
  const text = n => { need(n); const s = new TextDecoder().decode(a.subarray(p, p + n)); p += n; return s; };
  const vlq = () => { let v = 0; for (let i = 0; i < 4; i++) { const b = u8(); v = v * 128 + (b & 127); if (!(b & 128)) return v; } fail('Invalid MIDI variable-length value.'); };
  if (text(4) !== 'MThd') fail('Expected a Standard MIDI file (.mid).');
  const hlen = u32(), hend = p + hlen;
  if (hlen < 6) fail('Invalid MIDI header.');
  const format = u16(), ntracks = u16(), division = u16();
  if (format > 1 || !ntracks || ntracks > 256 || !division || division & 0x8000) fail('Use MIDI type 0 or 1 with musical (PPQN) timing.');
  if (format === 0 && ntracks !== 1) fail('Type 0 MIDI must have one track.');
  if (hend > a.length) fail('Truncated MIDI header.');
  p = hend;
  const tracks = [], meta = [], warnings = [];
  for (let tr = 0; tr < ntracks; tr++) {
    if (text(4) !== 'MTrk') fail('Missing MIDI track.');
    const len = u32(), end = p + len;
    if (end > a.length) fail('Truncated MIDI track.');
    let tick = 0, running = 0, name = `Track ${tr + 1}`, ended = false;
    const held = new Map(), notes = [], programs = new Map();
    while (p < end) {
      if (++events > 150000) fail('MIDI contains too many events.');
      tick += vlq();
      if (tick > division * 60 * 60 * 4) fail('MIDI timeline exceeds the supported duration.');
      let status = u8();
      if (status < 128) { p--; status = running; if (!status) fail('Invalid MIDI running status.'); }
      if (status === 255) {
        running = 0;
        const type = u8(), n = vlq();
        if (p + n > end) fail('Truncated MIDI metadata.');
        const data = Array.from(a.subarray(p, p + n));
        if (type === 3) name = new TextDecoder().decode(a.subarray(p, p + n));
        if (type === 0x51 && n === 3) meta.push({ tick, type: 'tempo', value: data[0] * 65536 + data[1] * 256 + data[2] });
        if (type === 0x58 && n === 4) meta.push({ tick, type: 'meter', value: [data[0], 2 ** data[1]] });
        if (type === 0x59 && n === 2) meta.push({ tick, type: 'key', value: data[0] > 127 ? data[0] - 256 : data[0] });
        if (type === 6) meta.push({ tick, type: 'marker', value: new TextDecoder().decode(a.subarray(p, p + n)) });
        p += n;
        if (type === 0x2f) { if (n) fail('Invalid end-of-track event.'); ended = true; p = end; }
      } else if (status === 0xf0 || status === 0xf7) {
        running = 0; const n = vlq(); if (p + n > end) fail('Truncated MIDI SysEx.'); p += n;
      } else {
        if (status < 0x80 || status >= 0xf0) fail('Unsupported MIDI status.');
        running = status;
        const kind = status >> 4, channel = status & 15, b = u8(), c = kind === 12 || kind === 13 ? 0 : u8();
        if (b > 127 || c > 127) fail('Invalid MIDI data byte.');
        if (kind === 12) programs.set(channel, b);
        const key = channel * 128 + b;
        if (kind === 9 && c) { if (!held.has(key)) held.set(key, []); held.get(key).push({ tick, channel, pitch: b, velocity: c }); }
        else if (kind === 8 || kind === 9 && !c) {
          const q = held.get(key);
          if (q?.length) { const note = q.shift(); if (tick > note.tick) notes.push({ ...note, end: tick }); }
        }
      }
      if (p > end) fail('MIDI event exceeds its track.');
    }
    if (!ended) warnings.push(`${name}: no end-of-track event.`);
    for (const q of held.values()) for (const n of q) {
      warnings.push(`${name}: missing note-off for MIDI note ${n.pitch}; closed at track end.`);
      if (tick > n.tick) notes.push({ ...n, end: tick });
    }
    tracks.push({ name, notes: notes.sort((x, y) => x.tick - y.tick || x.pitch - y.pitch), programs, end: tick });
  }
  return { format, division, tracks, meta: meta.sort((x, y) => x.tick - y.tick), warnings };
}
export function midiTrackSeconds(midi, trackIndex) {
  const end = midi.tracks[trackIndex]?.end ?? 0;
  let tick = 0, seconds = 0, tempo = 500000;
  for (const m of midi.meta) if (m.type === 'tempo' && m.tick <= end) {
    seconds += (m.tick - tick) / midi.division * tempo / 1000000; tick = m.tick; tempo = m.value;
  }
  return seconds + (end - tick) / midi.division * tempo / 1000000;
}
const normal = [384, 288, 192, 144, 96, 72, 48, 36, 24, 18, 12, 9, 6];
const tuplets = [256, 128, 64, 32, 16, 8, 4];
const durations = [...normal, ...tuplets].sort((a, b) => b - a);
export function noteStyle(ticks) {
  const triplet = tuplets.includes(ticks), scaled = triplet ? ticks * 3 / 2 : ticks;
  const base = [384, 192, 96, 48, 24, 12, 6].find(v => scaled === v || scaled === v * 1.5);
  if (!base) fail(`Unsupported notation duration: ${ticks}.`);
  return { base, dotted: scaled !== base, triplet };
}
export function convertMidi(midi, opt = {}) {
  const tr = midi.tracks[opt.track ?? 0];
  if (!tr) fail('Choose a MIDI track.');
  const transpose = Number(opt.transpose || 0), warnings = [...midi.warnings];
  if (!Number.isInteger(transpose) || Math.abs(transpose) > 48) fail('Transpose must be an integer from -48 to +48.');
  let source = tr.notes.filter(n => opt.channel == null || n.channel === Number(opt.channel));
  if (!source.length) fail('This track/channel contains no notes.');
  if (source.length > 10000) fail('Choose a smaller melody track (at most 10,000 source notes).');
  const scale = t => t * PPQN / midi.division;
  let grid = Number(opt.grid || 0);
  if (!grid) grid = [48, 32, 24, 16, 12, 8, 6, 4].find(g => source.every(n => [n.tick, n.end].every(t => Math.abs(Math.round(scale(t) / g) * g - scale(t)) <= 2))) || 4;
  if (![48, 32, 24, 16, 12, 8, 6, 4].includes(grid)) fail('Unsupported quantisation grid.');
  let changed = 0, maxError = 0;
  const q = t => { const v = Math.round(scale(t) / grid) * grid, error = Math.abs(v - scale(t)); if (error > 0.01) changed++; maxError = Math.max(maxError, error); return v; };
  source = source.map(n => ({ start: q(n.tick), end: q(n.end), pitch: n.pitch + transpose }));
  for (const n of source) {
    if (n.pitch < 53 || n.pitch > 79) fail(`Note ${n.pitch} is outside the FM-1 range F3–G5. Change transposition or the selected melody.`);
    if (n.end <= n.start) fail('Quantisation collapses a note. Choose a finer grid.');
  }
  source.sort((a, b) => a.start - b.start || b.pitch - a.pitch);
  let overlap = false, latestEnd = 0;
  for (const n of source) { if (n.start < latestEnd) overlap = true; latestEnd = Math.max(latestEnd, n.end); }
  if (overlap && opt.overlap !== 'highest') fail('The selected part has overlapping notes/chords. Select a melody channel or explicitly choose “Highest sounding note”.');
  const spans = [];
  if (overlap) {
    warnings.push('Highest sounding note extraction was applied to overlapping notes. Review the melody preview.');
    const boundaries = [...new Set(source.flatMap(n => [n.start, n.end]))].sort((a, b) => a - b);
    for (let i = 0; i + 1 < boundaries.length; i++) {
      const start = boundaries[i], end = boundaries[i + 1], active = source.filter(n => n.start <= start && n.end > start).sort((a, b) => b.pitch - a.pitch);
      const pitch = active[0]?.pitch ?? REST, previous = spans.at(-1);
      if (previous && previous.pitch === pitch && previous.end === start && !active.some(n => n.start === start && n.pitch === pitch)) previous.end = end;
      else spans.push({ start, end, pitch });
    }
  } else spans.push(...source);
  if (changed) warnings.push(`${changed} note boundaries quantised; maximum adjustment ${maxError.toFixed(2)}/${PPQN} of a quarter note.`);
  const pickup = Number(opt.pickup || 0) * PPQN;
  if (!Number.isInteger(pickup) || pickup < 0 || pickup > 1536) fail('Invalid pickup length.');
  const offset = pickup ? spans[0].start : 0;
  for (const span of spans) { span.start -= offset; span.end -= offset; }
  let end = spans.at(-1).end;
  if (end > PPQN * 4 * 512) fail('Lesson exceeds 512 bars of 4/4.');
  let meta = midi.meta.filter(m => m.type !== 'marker').map(m => ({ ...m, at: Math.max(0, Math.round(scale(m.tick) - offset)) }));
  const state = { meter: [4, 4], key: 0, tempo: 500000 };
  const bars = [], notes = [];
  let at = 0, spanAt = 0;
  while (at < end) {
    for (const m of meta.filter(m => m.at <= at)) state[m.type] = m.value;
    meta = meta.filter(m => m.at > at);
    const [numerator, denominator] = state.meter;
    if (!Number.isInteger(numerator) || numerator < 1 || numerator > 32 || ![1, 2, 4, 8, 16, 32].includes(denominator) || Math.abs(state.key) > 7 || state.tempo < 100000 || state.tempo > 6000000) fail('Unsupported time signature, key signature or tempo.');
    const full = PPQN * 4 * numerator / denominator;
    if (!bars.length && pickup >= full) fail('Pickup must be shorter than a full bar.');
    const length = Math.min(!bars.length && pickup ? pickup : full, end - at), barEnd = at + length;
    if (meta.some(m => m.at < barEnd)) fail('Tempo/key/metre changes inside a bar need a notation edit before import.');
    const bar = { first: notes.length, ticks: length, numerator, denominator, key: state.key, tempo: state.tempo, section: (opt.sections || []).includes(bars.length + 1) };
    while (at < barEnd) {
      while (spanAt < spans.length && spans[spanAt].end <= at) spanAt++;
      const span = spans[spanAt], sounding = span && span.start <= at;
      const stop = Math.min(barEnd, sounding ? span.end : span?.start ?? barEnd), pitch = sounding ? span.pitch : REST;
      let remaining = stop - at;
      if (!Number.isInteger(remaining) || remaining <= 0) fail('Invalid melody timing.');
      while (remaining) {
        // Straight durations should stay straight: e.g. 264 ticks is a tied
        // half + dotted eighth, not a 256-tick triplet plus an 8-tick triplet.
        const values = remaining % 6 === 0 ? normal : durations;
        const duration = values.find(v => v <= remaining && (remaining - v === 0 || remaining - v >= 4));
        if (!duration) fail(`A ${remaining}-tick value cannot be notated. Choose another quantisation grid.`);
        let flags = tuplets.includes(duration) ? TRIPLET : 0;
        if (state.key < 0 && pitch !== REST) flags |= FLAT;
        if (pitch !== REST && at > span.start) flags |= TIE_IN;
        if (pitch !== REST && at + duration < span.end) flags |= TIE_OUT;
        notes.push({ pitch, ticks: duration, flags }); at += duration; remaining -= duration;
      }
    }
    bars.push(bar);
  }
  if ((opt.sections || []).some(n => n > bars.length)) fail('A section starts beyond the final bar.');
  if (!notes.some(n => n.pitch !== REST && !(n.flags & TIE_IN))) fail('Lesson has no playable notes.');
  const lesson = { title: opt.title || tr.name, notes, bars, totalTicks: end, transpose, warnings, grid };
  const size = encodeLesson(lesson).length;
  if (size > MAX_BYTES) warnings.push(`This complete score needs ${size} bytes; the shared library holds ${MAX_BYTES}. Export it, or import shorter MIDI sections as separate lessons.`);
  return lesson;
}
function validateLesson(s) {
  if (!s.bars.length || s.bars.length > 512 || !s.notes.length || s.notes.length > 8192) fail('Invalid lesson counts.');
  if (!/^[\x20-\x7e]{1,31}$/.test(s.title) || !s.title.trim()) fail('Use a title of 1–31 printable ASCII characters.');
  let total = 0, lastPitch = REST, tied = false, attacks = 0;
  for (let b = 0; b < s.bars.length; b++) {
    const bar = s.bars[b], end = s.bars[b + 1]?.first ?? s.notes.length;
    if ((b === 0 && bar.first !== 0) || end <= bar.first || end > s.notes.length || !Number.isInteger(bar.ticks) || bar.ticks < 1 || bar.ticks > 12288 || bar.numerator < 1 || bar.numerator > 32 || ![1, 2, 4, 8, 16, 32].includes(bar.denominator) || bar.ticks > PPQN * 4 * bar.numerator / bar.denominator || !Number.isInteger(bar.key) || Math.abs(bar.key) > 7 || bar.tempo < 100000 || bar.tempo > 6000000) fail('Invalid lesson bar.');
    let sum = 0;
    for (let i = bar.first; i < end; i++) {
      const n = s.notes[i];
      if (!(n.pitch === REST || n.pitch >= 53 && n.pitch <= 79) || !Number.isInteger(n.pitch) || !Number.isInteger(n.ticks) || n.ticks <= 0 || n.flags & ~15) fail('Invalid lesson note.');
      const style = noteStyle(n.ticks);
      if (style.triplet !== !!(n.flags & TRIPLET)) fail('Invalid triplet flag.');
      if (n.pitch === REST && (n.flags & (TIE_IN | TIE_OUT)) || !!(n.flags & TIE_IN) !== tied || tied && n.pitch !== lastPitch) fail('Invalid note tie.');
      if (n.pitch !== REST && !(n.flags & TIE_IN)) attacks++;
      tied = !!(n.flags & TIE_OUT); lastPitch = n.pitch; sum += n.ticks;
    }
    if (sum !== bar.ticks) fail('Note values do not fill their bar.');
    total += sum;
  }
  if (total !== s.totalTicks || tied || !attacks) fail('Invalid lesson duration or final tie.');
}
// SKL2: two-byte events, sparse metadata relative to defaults, references to identical bars.
const durationCodes = [...normal, ...tuplets];
export function encodeLesson(s) {
  validateLesson(s);
  const defaults = s.bars[0], blocks = [], offsets = [], seen = new Map();
  let size = 64 + s.bars.length * 4;
  for (let i = 0; i < s.bars.length; i++) {
    const b = s.bars[i], end = s.bars[i + 1]?.first ?? s.notes.length;
    const flags = +(b.numerator !== defaults.numerator || b.denominator !== defaults.denominator) |
      (b.key !== defaults.key ? 2 : 0) | (b.tempo !== defaults.tempo ? 4 : 0);
    const a = [end - b.first & 255, (end - b.first) >> 8, b.ticks & 255, b.ticks >> 8, flags];
    if (flags & 1) a.push(b.numerator, b.denominator);
    if (flags & 2) a.push(b.key & 255);
    if (flags & 4) a.push(b.tempo & 255, b.tempo >> 8 & 255, b.tempo >> 16 & 255);
    for (let j = b.first; j < end; j++) {
      const e = s.notes[j], code = durationCodes.indexOf(e.ticks);
      if (code < 0) fail('Unsupported duration code.');
      const word = (e.pitch === REST ? 27 : e.pitch - 53) | code << 5 | (e.flags & 3) << 10 | (e.flags & FLAT ? 1 << 12 : 0);
      a.push(word & 255, word >> 8);
    }
    const key = a.join(',');
    if (!seen.has(key)) { seen.set(key, size); blocks.push(new Uint8Array(a)); size += a.length; }
    offsets.push(seen.get(key));
  }
  if (size > 32768) fail('Compressed lesson exceeds 32 KiB.');
  const a = new Uint8Array(size), v = new DataView(a.buffer);
  a.set([83, 75, 76, 50, 2, PPQN]); v.setUint16(6, s.notes.length, true); v.setUint16(8, s.bars.length, true);
  a[10] = defaults.numerator; a[11] = defaults.denominator; v.setUint32(12, s.totalTicks, true);
  a.set(new TextEncoder().encode(s.title), 16); v.setUint32(48, defaults.tempo, true);
  a[52] = (s.transpose || 0) & 255; a[53] = defaults.key & 255; v.setUint32(56, size, true);
  s.bars.forEach((b, i) => { v.setUint16(64 + i * 4, offsets[i] | (b.section ? 32768 : 0), true); v.setUint16(66 + i * 4, b.first, true); });
  let at = 64 + s.bars.length * 4; for (const b of blocks) { a.set(b, at); at += b.length; }
  v.setUint32(60, crc32(a.subarray(64)), true); return a;
}
export function decodeLesson(input) {
  const a = bytes(input);
  if (a.length < 64 || a.length > 32768 || String.fromCharCode(...a.subarray(0, 4)) !== 'SKL2' || a[4] !== 2 || a[5] !== PPQN) fail('Unsupported practice lesson file.');
  const v = new DataView(a.buffer, a.byteOffset, a.byteLength), count = v.getUint16(6, true), nbars = v.getUint16(8, true);
  if (!count || count > 8192 || !nbars || nbars > 512 || 64 + nbars * 4 > a.length || a[47] || a[54] || a[55] || v.getUint32(56, true) !== a.length || crc32(a.subarray(64)) !== v.getUint32(60, true)) fail('Invalid compressed lesson header/checksum.');
  const titleEnd = a.indexOf(0, 16); if (titleEnd < 17 || titleEnd > 47) fail('Invalid lesson title.');
  const signed = n => n > 127 ? n - 256 : n;
  const s = { title: new TextDecoder().decode(a.subarray(16, titleEnd)), totalTicks: v.getUint32(12, true), transpose: signed(a[52]), notes: [], bars: [], warnings: [] };
  for (let i = 0; i < nbars; i++) {
    const ref = v.getUint16(64 + i * 4, true); let p = ref & 32767;
    if (p < 64 + nbars * 4 || p + 5 > a.length || v.getUint16(66 + i * 4, true) !== s.notes.length) fail('Invalid bar reference.');
    const n = v.getUint16(p, true), ticks = v.getUint16(p + 2, true), flags = a[p + 4]; p += 5;
    const extra = (flags & 1 ? 2 : 0) + (flags & 2 ? 1 : 0) + (flags & 4 ? 3 : 0);
    if (!n || flags & ~7 || p + extra + n * 2 > a.length || s.notes.length + n > count) fail('Invalid compressed bar.');
    let numerator = a[10], denominator = a[11], key = signed(a[53]), tempo = v.getUint32(48, true);
    if (flags & 1) { numerator = a[p++]; denominator = a[p++]; }
    if (flags & 2) key = signed(a[p++]);
    if (flags & 4) { tempo = a[p] | a[p + 1] << 8 | a[p + 2] << 16; p += 3; }
    s.bars.push({ first: s.notes.length, ticks, numerator, denominator, key, tempo, section: !!(ref & 32768) });
    for (let j = 0; j < n; j++, p += 2) {
      const word = v.getUint16(p, true), pitch = word & 31, code = word >> 5 & 31;
      if (word & 0xe000 || pitch > 27 || code >= durationCodes.length) fail('Invalid compressed note.');
      s.notes.push({ pitch: pitch === 27 ? REST : pitch + 53, ticks: durationCodes[code], flags: (word >> 10 & 3) | (code >= normal.length ? TRIPLET : 0) | (word & 4096 ? FLAT : 0) });
    }
  }
  if (s.notes.length !== count) fail('Invalid event count.');
  validateLesson(s); return s;
}
