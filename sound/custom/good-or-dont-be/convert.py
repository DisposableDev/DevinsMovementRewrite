"""Convert the supplied arrangement to SM64 sequence macros and a timing manifest."""
import collections
import hashlib
import json
import struct
from pathlib import Path


def native_tick(tick):
    return round(tick * 48 / ppq)


root = Path(__file__).resolve().parents[3]
b = (root / 'sound/custom/good-or-dont-be/arrangement.mid').read_bytes()
header, size, fmt, track_count, ppq = struct.unpack('>4sIHHH', b[:14])
if (header, size, fmt, ppq) != (b'MThd', 6, 1, 480):
    raise ValueError('expected a format-1 MIDI arrangement at 480 ticks per quarter note')
pos = 14
tracks = []
marker = None
tempo = None
total = 0
for t in range(track_count):
    n = int.from_bytes(b[pos + 4:pos + 8], 'big')
    if b[pos:pos + 4] != b'MTrk' or pos + 8 + n > len(b):
        raise ValueError(f'invalid MIDI track {t}')
    d = b[pos + 8:pos + 8 + n]
    pos += 8 + n
    i = 0
    tick = 0
    running = 0
    events = []
    notes = []
    active = {}
    name = ''
    program = None

    def vlq():
        global i
        n = 0
        while True:
            v = d[i]
            i += 1
            n = (n << 7) | (v & 127)
            if not v & 128:
                return n

    while i < len(d):
        tick += vlq()
        st = d[i]
        if st >= 128:
            i += 1
            running = st if st < 240 else running
        else:
            st = running
        if st == 255:
            typ = d[i]
            i += 1
            n = vlq()
            v = d[i:i + n]
            i += n
            if typ == 3:
                name = v.decode()
            if typ == 6 and v == b'Section 1':
                marker = tick
            if typ == 81:
                if tempo not in (None, int.from_bytes(v, 'big')):
                    raise ValueError('tempo changes are unsupported')
                tempo = int.from_bytes(v, 'big')
        elif st in (240, 247):
            n = vlq()
            i += n
        else:
            typ = st >> 4
            n = 1 if typ in (12, 13) else 2
            v = d[i:i + n]
            i += n
            if typ == 12:
                if program not in (None, v[0]):
                    raise ValueError(f'{name}: instrument changes are unsupported')
                program = v[0]
            if typ == 11:
                events.append((tick, v[0], v[1]))
            if typ == 9 and v[1]:
                active.setdefault(v[0], []).append((tick, v[1]))
            if typ == 8 or (typ == 9 and not v[1]):
                # Pair overlapping notes of the same pitch in onset order.
                start, vel = active[v[0]].pop(0)
                notes.append((start, tick, v[0], vel))
                if not active[v[0]]:
                    del active[v[0]]
    if active:
        raise ValueError(f'{name}: missing note-off events')
    total = max(total, tick)
    if notes:
        tracks.append((name, program, events, sorted(notes)))
if not tempo or marker != 72960 or total != 103680:
    raise ValueError('missing tempo or unexpected Section 1 timing')
if any(start < marker < end for _, _, _, notes in tracks for start, end, _, _ in notes):
    raise ValueError('a note spans the Section 1 loop boundary')

repeat_tick = native_tick(marker)
end_tick = native_tick(total)
asm = [
    '#include "seq_macros.inc"',
    '.section .rodata',
    '.align 0',
    'sequence_start:',
    'seq_setmutebhv 0x60',
    'seq_setmutescale 0',
    'seq_setvol 127',
    f'seq_settempo {round(60000000 / tempo)}',
    'seq_initchannels 0xffff',
]
parts = []
channel = 0
report = []
for name, program, events, notes in tracks:
    if program not in (4, 7, 8, 13):
        raise ValueError(f'{name}: no bank mapping for program {program}')
    # A native layer is monophonic. Each channel can play up to four layers.
    voices = []
    for note in notes:
        stream = next((v for v in voices if v[-1][1] <= note[0]), None)
        if stream is None:
            stream = []
            voices.append(stream)
        stream.append(note)
    report.append({'track': name, 'instrument': program, 'notes': len(notes), 'voices': len(voices)})
    for vi in range(0, len(voices), 4):
        ch = channel
        channel += 1
        if channel > 16:
            raise ValueError('arrangement needs more than 16 channels')
        asm.append(f'seq_startchannel {ch}, channel_{ch}')
        p = [
            f'channel_{ch}:',
            'chan_largenoteson',
            f'chan_setinstr {program}',
            'chan_setvol 127',
            'chan_setvolscale 127',
        ]
        for li, v in enumerate(voices[vi:vi + 4]):
            p.append(f'chan_setlayer {li}, layer_{ch}_{li}')
        ce = collections.defaultdict(list)
        for tick, cc, val in events:
            cmd = {
                7: 'chan_setvol',
                10: 'chan_setpan',
                11: 'chan_setvolscale',
                91: 'chan_setreverb',
            }.get(cc)
            if cmd:
                ce[native_tick(tick)].append(f'{cmd} {val}')
        # Emit both delays even if the boundary has no controller events.
        ce.setdefault(repeat_tick, [])
        ce.setdefault(end_tick, [])
        now = 0
        for tick, commands in sorted(ce.items()):
            if tick > now:
                p.append(f'chan_delay {tick - now}')
                now = tick
            if tick == repeat_tick:
                p.append(f'channel_{ch}_repeat:')
            p.extend(commands)
        p.append(f'chan_jump channel_{ch}_repeat')
        parts += p
        for li, v in enumerate(voices[vi:vi + 4]):
            transpose = max(0, max((n[2] for n in v)) - 84)
            p = [f'layer_{ch}_{li}:', f'layer_transpose {transpose}']
            now = 0
            for start, end, key, vel in v:
                start = native_tick(start)
                end = max(start + 1, native_tick(end))
                if start < now or start < repeat_tick < end or end > end_tick:
                    raise ValueError(f'{name}: invalid quantized note at tick {start}')
                if now <= repeat_tick <= start:
                    if repeat_tick > now:
                        p.append(f'layer_delay {repeat_tick - now}')
                    p.append(f'layer_{ch}_{li}_repeat:')
                    now = repeat_tick
                if start > now:
                    p.append(f'layer_delay {start - now}')
                pitch = key - 21 - transpose
                if not 0 <= pitch < 64:
                    raise ValueError(f'{name}: pitch {pitch} outside layer range')
                p.append(f'layer_note0 {pitch}, {end - start}, {vel}, 0')
                now = end
            # Each voice has notes after the repeat marker in this arrangement.
            if now <= repeat_tick:
                raise ValueError(f'{name}: no notes in the repeating section')
            if now < end_tick:
                p.append(f'layer_delay {end_tick - now}')
            p.append(f'layer_jump layer_{ch}_{li}_repeat')
            parts += p
asm += [
    f'seq_delay {repeat_tick}', 'sequence_repeat:',
    f'seq_delay {end_tick - repeat_tick}', 'seq_jump sequence_repeat',
] + parts
if sum(line.endswith('_repeat:') for line in asm) != 1 + channel + sum(x['voices'] for x in report):
    raise ValueError('expected one repeat label per stream')
(root / 'sound/sequences/24_custom_good_or_dont_be.s').write_text('\n'.join(asm) + '\n')
(root / 'sound/custom/good-or-dont-be/conversion.json').write_text(
    json.dumps({
        'midi_sha256': hashlib.sha256(b).hexdigest(),
        'tempo_bpm': round(60000000 / tempo),
        'native_repeat_tick': repeat_tick,
        'native_end_tick': end_tick,
        'intro_seconds': marker / ppq * tempo / 1e6,
        'repeat_seconds': (total - marker) / ppq * tempo / 1e6,
        'channels': channel,
        'tracks': report,
        'boundary_crossing_notes': 0,
    }, indent=2) + '\n'
)
print(report, 'channels', channel)
