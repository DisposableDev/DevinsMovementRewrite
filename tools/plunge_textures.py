"""Compile the entry trail's two RGBA16 materials from the existing particle texels."""
from pathlib import Path
import sys


def compile_texture(texels, lobes):
    output = bytearray(16 * 16 * 2)
    for left, top, size in lobes:
        for y in range(size):
            for x in range(size):
                src = 2 * (16 * (y * 16 // size) + x * 16 // size)
                if texels[src + 1] & 1:
                    dst = 2 * ((top + y) * 16 + left + x)
                    output[dst:dst + 2] = texels[src:src + 2]
    return ','.join(f'0x{byte:02x}' for byte in output)


def main(source, target):
    data = bytes(int(v, 0) for v in Path(source).read_text().split(',') if v.strip())
    if len(data) != 512:
        raise ValueError('Expected one 16x16 RGBA16 texture')
    pair = compile_texture(data, [(0, 0, 9), (7, 7, 9)])
    triple = compile_texture(data, [(0, 0, 8), (8, 4, 8), (2, 8, 8)])
    Path(target).write_text(
        f'ALIGNED8 static const Texture plunge_pair_texture[] = {{ {pair} }};\n'
        f'ALIGNED8 static const Texture plunge_triple_texture[] = {{ {triple} }};\n'
    )


if __name__ == '__main__':
    main(*sys.argv[1:])
