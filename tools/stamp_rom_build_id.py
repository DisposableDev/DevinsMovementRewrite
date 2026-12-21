#!/usr/bin/env python3
"""Stamp a stable 64-bit build ID into the reserved cartridge header words."""

import hashlib
from pathlib import Path
import sys


def stamp_build_id(rom):
    if len(rom) < 0x40 or rom[:4] != b"\x80\x37\x12\x40":
        raise ValueError("Expected a big-endian N64 ROM")
    # Hash the entire ROM, including assets outside the N64 boot checksum.
    rom[0x18:0x20] = bytes(8)
    digest = hashlib.sha256(rom).digest()
    rom[0x18:0x20] = digest[:8] if any(digest[:8]) else digest[8:16]


if __name__ == "__main__":
    path = Path(sys.argv[1])
    rom = bytearray(path.read_bytes())
    stamp_build_id(rom)
    with path.open("r+b") as output:
        output.seek(0x18)
        output.write(rom[0x18:0x20])
