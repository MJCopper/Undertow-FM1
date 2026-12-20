#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Summarize a saved FM-1 console `status` response; never assumes host timing is target timing."""
import argparse
import json
from pathlib import Path

def report(text, half_frames=None):
    values=json.loads(text).get("device_counters",{}) if text.lstrip().startswith("{") else {}
    for line in text.splitlines():
        fields=line.strip().split()
        if len(fields)==2:
            try: values[fields[0]]=int(fields[1],0)
            except ValueError: pass
    missing={'audio_max_us','audio_late'}-values.keys()
    if missing: raise ValueError('Missing device counters: '+', '.join(sorted(missing)))
    half_frames=half_frames or (json.loads(text).get("half_frames") if text.lstrip().startswith("{") else None) or 1024
    deadline=half_frames*1_000_000/44100
    return {'device_counters':values,'half_frames':half_frames,'audio_half_deadline_us':round(deadline,2),
            'peak_deadline_percent':round(values.get('audio_elapsed_max_us',values['audio_max_us'])*100/deadline,2),
            'zero_late_buffers':values['audio_late']==0,
            'two_cores_confirmed':values.get('cpu2')==1}

PROFILE_FIELDS=('profile_samples','profile_prejoin_us','profile_join_us','profile_shared_us','audio_max_us','audio_late','voices_shed','cpu2','cpu2_wait_max_us','uptime_ms','profile_ui_irq_us','profile_ui_draw_us','audio_elapsed_max_us','uac_underruns','uac_overruns','uac_missed','uac_stalls')
TRACK_FIELDS = tuple(f't{k}_{field}' for k in range(1, 7)
                     for field in ('render_peak_us', 'rendered_voices', 'releasing_voices'))

def decode_profile(data, tracks=False):
    fields = TRACK_FIELDS if tracks else PROFILE_FIELDS
    counts = (len(fields),) if tracks else (12, len(fields))
    if (len(data) < 6 or list(data[:5]) != [0x7d, 0x46, 0x4c, 91, 2 if tracks else 1]
            or data[5] not in counts or len(data) != 6 + 5 * data[5]):
        raise ValueError('Not an Undertow profiling reply')
    values = {}
    for i, name in enumerate(fields[:data[5]]):
        word = data[6 + 5*i:11 + 5*i]
        if any(x < 0 or x > 127 for x in word) or word[4] > 15:
            raise ValueError('Invalid 32-bit counter')
        values[name] = sum(value << (7*j) for j, value in enumerate(word))
    return values

def read_device(port, reset, tracks=False):
    try:
        import mido
    except ImportError as error:
        raise ValueError('Install mido and python-rtmidi to read the FM-1') from error
    import time
    with mido.open_input(port) as inp, mido.open_output(port) as out:
        def read_operation(operation):
            out.send(mido.Message('sysex', data=[0x7d, 0x46, 0x4c, 91, operation]))
            deadline = time.monotonic() + 3
            while time.monotonic() < deadline:
                for message in inp.iter_pending():
                    if message.type == 'sysex' and list(message.data[:4]) == [0x7d, 0x46, 0x4c, 91]:
                        return decode_profile(message.data, tracks=operation == 2)
                time.sleep(.005)
            raise ValueError('No profiling reply: check the MIDI port and profiling firmware version')

        counters = read_operation(int(reset))
        if tracks:
            counters.update(read_operation(2))
        return counters

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('status',type=Path,nargs='?')
    parser.add_argument('--midi-port',help='Explicit input/output MIDI port of a profiling build')
    parser.add_argument('--reset',action='store_true',help='Reset diagnostic counters only (requires --midi-port)')
    parser.add_argument('--tracks', action='store_true', help='Include six per-track peaks from a 1.5 profiling build')
    parser.add_argument('--baseline',type=Path)
    parser.add_argument('--half-frames',type=int,choices=(128,256,384,448,512,768,1024),help='Select the half size for older captures')
    parser.add_argument('--baseline-half-frames',type=int,choices=(128,256,384,448,512,768,1024))
    args=parser.parse_args()
    try:
        if bool(args.status)==bool(args.midi_port):raise ValueError('Choose a status file or --midi-port')
        if (args.reset or args.tracks) and not args.midi_port:raise ValueError('--reset and --tracks require --midi-port')
        text=args.status.read_text() if args.status else json.dumps({'device_counters':read_device(args.midi_port,args.reset,args.tracks)})
        out=report(text,args.half_frames)
        if args.baseline:
            before=report(args.baseline.read_text(),args.baseline_half_frames)
            out['baseline']=before
            out['peak_change_us']=out['device_counters']['audio_max_us']-before['device_counters']['audio_max_us']
    except (ValueError,OSError,ImportError) as error: parser.exit(2,str(error)+'\n')
    print(json.dumps(out,indent=2))
if __name__=='__main__':main()
