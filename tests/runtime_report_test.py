# SPDX-License-Identifier: GPL-3.0-only
import importlib.util
import json
from pathlib import Path
spec=importlib.util.spec_from_file_location('runtime_report',Path(__file__).resolve().parents[1]/'tools/runtime_report.py')
m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m)
capture='Undertow v1.4\r\naudio_max_us 2100\r\naudio_late 0\r\ncpu2 1\r\n'
r=m.report(capture)
assert r['two_cores_confirmed'] and r['zero_late_buffers'] and r['half_frames']==1024 and 9<r['peak_deadline_percent']<10
assert 12<m.report(capture,768)['peak_deadline_percent']<13
assert 72<m.report(json.dumps(r),128)['peak_deadline_percent']<73
assert not m.report('audio_max_us 3100\naudio_late 2')['zero_late_buffers']
try:m.report('desktop timing 100')
except ValueError:pass
else:raise AssertionError('Desktop data must not masquerade as device measurements')
print('Device runtime report: passed')

assert m.report(json.dumps(r))==r
values=[i*12345 for i in range(len(m.PROFILE_FIELDS))];payload=[0x7d,0x46,0x4c,91,1,len(m.PROFILE_FIELDS)]
for v in values:payload.extend((v>>(7*j))&127 for j in range(5))
assert list(m.decode_profile(payload).values())==values
for malformed in [payload[:-1], [0]*56]:
    try:m.decode_profile(malformed)
    except ValueError:pass
    else:raise AssertionError('Malformed profiling reply accepted')
print('Profiling MIDI payload and JSON round trip: passed')

track_values = [240, 4, 2] + [0] * 15
tracks = [0x7d, 0x46, 0x4c, 91, 2, len(track_values)]
for value in track_values:
    tracks.extend((value >> (7*j)) & 127 for j in range(5))
assert m.decode_profile(tracks, tracks=True)['t1_render_peak_us'] == 240
assert m.decode_profile(tracks, tracks=True)['t1_releasing_voices'] == 2
assert m.decode_profile(tracks, tracks=True)['t6_rendered_voices'] == 0
print('Per-track profiling reply: passed')
