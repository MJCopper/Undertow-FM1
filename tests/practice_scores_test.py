#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Compare all built-in lessons with independently transcribed melody references.

This is deliberately a tiny, strict score-fixture reader, not a general ABC importer.
References contain expanded bars, explicit ties, and no accompaniment or ornaments.
Run offline; the JSON records the sources used for the musical audit.
"""
import json
import re
import struct
import zlib
from fractions import Fraction
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
REFERENCES = ROOT / 'tests/practice_reference.json'
TOKEN = re.compile(r'([\^_=]?)([A-Ga-gz])([,\x27]*)(\d*(?:/+\d*)?)(-?)')
NATURAL = dict(zip('CDEFGAB', (0, 2, 4, 5, 7, 9, 11)))
FLAGS = {'PR_TIE_IN': 1, 'PR_TIE_OUT': 2, 'PR_TRIPLET': 4, 'PR_FLAT': 8, '0': 0}


def reference_notes(case):
    """Return pitch, flags, ticks tuples, checking every written bar and tie."""
    numerator, denominator = map(int, case['meter'].split('/'))
    bar_ticks = numerator * 384 // denominator
    key = {'C': {}, 'G': {'F': 1}, 'D': {'F': 1, 'C': 1}}[case['key']]
    bars = case['melody'].strip().split('|')
    assert bars.pop() == '', 'reference must end at a barline'
    notes = []
    tied_pitch = None
    for bar_index, bar in enumerate(bars):
        accidentals = {}
        total = 0
        pos = 0
        while pos < len(bar):
            if bar[pos].isspace():
                pos += 1
                continue
            match = TOKEN.match(bar, pos)
            assert match, f'unsupported reference notation: {bar[pos:]}'
            accidental, letter, octave, length, tie = match.groups()
            pos = match.end()
            length = length or '1'
            if '/' in length:
                top, bottom = length.split('/', 1)
                factor = Fraction(int(top or '1'), int(bottom) if bottom.isdigit() else 2 ** (1 + len(bottom)))
            else:
                factor = Fraction(int(length))
            ticks = factor * case['unit']
            assert ticks.denominator == 1 and ticks > 0, 'unrepresentable duration'
            ticks = int(ticks)
            if letter == 'z':
                assert not accidental and not octave and not tie
                pitch = 128
            else:
                base = 60 + NATURAL[letter.upper()] + (12 if letter.islower() else 0)
                base += 12 * (octave.count("'") - octave.count(','))
                if accidental:
                    accidentals[base] = {'^': 1, '_': -1, '=': 0}[accidental]
                pitch = base + accidentals.get(base, key.get(letter.upper(), 0)) + case['transpose']
                assert 53 <= pitch <= 79, f'outside FM-1 keyboard: {pitch}'
            flags = (1 if tied_pitch is not None else 0) | (2 if tie else 0)
            if accidental == '_' and pitch % 12 in (1, 3, 6, 8, 10):
                flags |= 8
            assert tied_pitch is None or pitch == tied_pitch, 'tie changes pitch'
            tied_pitch = pitch if tie else None
            notes.append((pitch, flags, ticks))
            total += ticks
        expected = bar_ticks
        if case['pickup']:
            if bar_index == 0:
                expected = case['pickup']
            elif bar_index == len(bars) - 1:
                expected -= case['pickup']
        assert total == expected, f'reference bar {bar_index + 1}: {total} ticks, expected {expected}'
    assert tied_pitch is None, 'unterminated tie'
    return notes


def firmware_songs():
    source = ROOT / 'firmware/practice'
    catalog = json.loads((source / 'catalog.json').read_text())
    assert len(catalog) == 36
    durations = [384,288,192,144,96,72,48,36,24,18,12,9,6,256,128,64,32,16,8,4]
    forms = {p['file']: p for p in json.loads((ROOT / 'tools/practice-verses.json').read_text())}
    arrays, metadata = {}, []
    for entry in catalog:
        data = (source / entry['file']).read_bytes()
        u16 = lambda off: struct.unpack_from('<H', data, off)[0]
        assert data[:4] == b'SKL2' and len(data) == struct.unpack_from('<I',data,56)[0]
        assert zlib.crc32(data[64:]) == struct.unpack_from('<I',data,60)[0]
        notes = []
        first_ticks = None
        form = forms.get(entry['file'])
        if form:
            assert u16(8) == form['baseBars'] * form['verses']
        for bar in range(u16(8)):
            index = u16(64 + bar * 4)
            assert u16(66 + bar * 4) == len(notes), 'incorrect bar event index'
            if form:
                assert bool(index & 32768) == (form['verses'] > 1 and bar % form['baseBars'] == 0), 'missing or misplaced verse boundary'
            pos = index & 32767
            count, ticks, flags = struct.unpack_from('<HHB',data,pos)
            if first_ticks is None: first_ticks = ticks
            pos += 5 + (2 if flags & 1 else 0) + (1 if flags & 2 else 0) + (3 if flags & 4 else 0)
            for i in range(count):
                word = u16(pos + i * 2); pitch = word & 31; code = word >> 5 & 31
                notes.append((128 if pitch == 27 else pitch + 53,
                              (word >> 10 & 3) | (4 if code >= 13 else 0) | (8 if word & 4096 else 0), durations[code]))
        assert len(notes) == u16(6)
        assert sum(n[2] for n in notes) == struct.unpack_from('<I', data, 12)[0], 'incorrect song duration'
        if 'symbol' in entry:
            arrays[entry['symbol']] = notes
            full = 384 * data[10] // data[11]
            metadata.append((entry['name'], entry['symbol'], hex(data[10]*16+data[11]), str(first_ticks if first_ticks < full else 0)))
    return arrays, metadata


def main():
    cases = json.loads(REFERENCES.read_text())
    arrays, metadata = firmware_songs()
    assert len(cases) == len(arrays) == len(metadata) == 24
    assert len({c['symbol'] for c in cases}) == 24
    assert {c['symbol'] for c in cases} == set(arrays)
    forms = {p['symbol']: p for p in json.loads((ROOT / 'tools/practice-verses.json').read_text())}
    assert len(forms) == 22
    failures = []
    for case, (title, symbol, meter, pickup) in zip(cases, metadata):
        assert case['symbol'] == symbol, 'built-in identifiers/order changed'
        num, den = map(int, case['meter'].split('/'))
        assert int(meter, 16) == num * 16 + den and int(pickup) == case['pickup']
        assert case['source'].startswith('https://')
        expected = reference_notes(case) * forms.get(symbol, {}).get('verses', 1)
        actual = arrays[symbol]
        if actual != expected:
            mismatch = next((i for i, pair in enumerate(zip(actual, expected)) if pair[0] != pair[1]), min(len(actual), len(expected)))
            failures.append(f'{title}: event {mismatch + 1}: firmware {actual[mismatch:mismatch+3]}, score {expected[mismatch:mismatch+3]} (counts {len(actual)}/{len(expected)})')
        else:
            print(f'PASS {title}: {len(expected)} events, {sum(n[2] for n in expected)} ticks')
    assert not failures, '\n' + '\n'.join(failures)
    print('All 24 built-in melodies match audited scores (pitches, durations, ties, rests, meter and pickups).')


if __name__ == '__main__':
    main()
