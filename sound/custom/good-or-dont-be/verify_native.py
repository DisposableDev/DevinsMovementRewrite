#!/usr/bin/env python3
"""Check the compiled Good, or Don't Be streams against their loop labels and timing."""
import argparse
import json
import os
import re
import subprocess
from pathlib import Path


# Only the commands emitted by convert.py, with operand sizes from seq_macros.inc.
SEQUENCE_ARGS = {0xD3: 1, 0xD5: 1, 0xD7: 2, 0xDB: 1, 0xDD: 1}
CHANNEL_ARGS = {0xC1: 1, 0xC4: 0, 0xD4: 1, 0xDD: 1, 0xDF: 1, 0xE0: 1}
LAYER_ARGS = {0xC2: 1}


def verify(data, labels, manifest):
    repeat = manifest['native_repeat_tick']
    end = manifest['native_end_tick']
    channels = manifest['channels']
    layers = sum(track['voices'] for track in manifest['tracks'])
    streams = sorted(
        (offset, name) for name, offset in labels.items()
        if re.fullmatch(r'sequence_start|channel_\d+|layer_\d+_\d+', name)
    )
    if (streams[:1] != [(0, 'sequence_start')] or len(streams) != 1 + channels + layers
            or sum(name.startswith('channel_') for _, name in streams) != channels):
        raise ValueError('stream count or sequence start disagrees with the conversion')
    started = {'sequence_start'}
    notes = 0
    for index, (start, name) in enumerate(streams):
        last = index + 1 == len(streams)
        limit = len(data) if last else streams[index + 1][0]
        sequence = name == 'sequence_start'
        layer = name.startswith('layer_')
        target = labels['sequence_repeat' if sequence else name + '_repeat']
        args = SEQUENCE_ARGS if sequence else CHANNEL_ARGS
        if layer:
            args = LAYER_ARGS
        pc, tick = start, 0
        repeat_tick = None

        def read(size=1):
            nonlocal pc
            if pc + size > limit or pc + size > len(data):
                raise ValueError(f'{name} at {pc:#x}: truncated command or missing jump')
            value = int.from_bytes(data[pc:pc + size], 'big')
            pc += size
            return value

        def duration():
            value = read()
            if value & 0x80:
                return (value & 0x7f) << 8 | read()
            return value

        # A jump pattern in the middle of a stream or inside an operand is not a valid ending.
        while True:
            if pc == target:
                repeat_tick = tick
            opcode = read()
            if opcode == 0xFB:
                if read(2) != target or (pc != limit and (not last or any(data[pc:]))):
                    raise ValueError(f'{name}: early jump, wrong target or unexpected trailing data')
                if repeat_tick != repeat or tick != end:
                    raise ValueError(f'{name}: repeat tick {repeat_tick}, end tick {tick}')
                break
            if opcode in args:
                read(args[opcode])
            elif opcode == (0xC0 if layer else 0xFD):
                tick += duration()
            elif layer and opcode < 64:
                length, velocity, gate = duration(), read(), read()
                if not length or not 0 < velocity <= 127 or gate or tick < repeat < tick + length:
                    raise ValueError(f'{name}: invalid note at tick {tick}')
                tick += length
                notes += 1
            elif not layer and 0x90 <= opcode < (0xA0 if sequence else 0x94):
                slot = opcode - 0x90
                channel = name.removeprefix('channel_')
                child = f'channel_{slot}' if sequence else f'layer_{channel}_{slot}'
                if read(2) != labels.get(child) or child in started or tick:
                    raise ValueError(f'{name}: invalid start for {child}')
                started.add(child)
            else:
                raise ValueError(f'{name} at {pc - 1:#x}: unexpected opcode {opcode:#x}')

    if started != {name for _, name in streams}:
        raise ValueError('unstarted channel or layer')
    if notes != sum(track['notes'] for track in manifest['tracks']):
        raise ValueError(f'note count {notes} disagrees with the conversion')
    return f'{notes} notes, {channels} channels, {layers} layers, loop from tick {end} to {repeat}'


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('binary', type=Path, help='compiled .m64 sequence')
    parser.add_argument('object', type=Path, help='corresponding .o with loop labels')
    args = parser.parse_args()
    local = Path.home() / '.local/n64-gcc-16.2/bin/mips64-elf-nm'
    prefix = os.environ.get('N64_TOOLCHAIN_PREFIX')
    if prefix:
        nm = prefix + 'nm'
    else:
        nm = local if local.is_file() else 'mips64-elf-nm'
    try:
        manifest = json.loads(Path(__file__).with_name('conversion.json').read_text())
        symbols = subprocess.check_output([nm, '-n', args.object], text=True)
        labels = {}
        for line in symbols.splitlines():
            fields = line.split()
            if len(fields) == 3:
                labels[fields[2]] = int(fields[0], 16)
        print('Native sequence:', verify(args.binary.read_bytes(), labels, manifest))
    except (OSError, subprocess.CalledProcessError, KeyError, ValueError) as error:
        parser.error(str(error))


if __name__ == '__main__':
    main()
