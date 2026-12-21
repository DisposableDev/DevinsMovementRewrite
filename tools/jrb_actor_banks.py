#!/usr/bin/env python3
"""Generate byte-identical JRB actor-bank prefixes and full shared banks."""

from pathlib import Path
import re
import sys

from course_actor_banks import partition_actor_includes, verify_prefix


ROOT = Path(__file__).resolve().parents[1]
SPLITS = {
    "group4": ("manta", "sushi"),
    # JRB's cyan fish groups and jetstream ring spawner use these retained assets.
    "group13": ("skeeter", "water_mine", "bub"),
    "common0": ("amp", "chuckya", "flyguy"),
}
COMMON0_ARENA_ACTORS = {
    "shared": ("goomba", "bobomb"),
    "amp": ("amp",),
}


def split_source(group: str, output: Path) -> tuple[Path, Path]:
    source_path = ROOT / "actors" / f"{group}.c"
    source = source_path.read_text()
    retained, moved = partition_actor_includes(source.splitlines(keepends=True), SPLITS[group])
    preamble = source.split('#include "make_const_nonconst.h"', 1)[0]
    preamble += '#include "make_const_nonconst.h"\n\n'
    base_path = output / f"{group}_base.c"
    extra_path = output / f"{group}_jrb_extra.c"
    if group == "common0":
        retained, shared = partition_actor_includes(retained, COMMON0_ARENA_ACTORS["shared"])
        moved, amp = partition_actor_includes(moved, COMMON0_ARENA_ACTORS["amp"])
        (output / "common0_arena_shared.c").write_text(preamble + "".join(shared))
        (output / "common0_arena_amp.c").write_text(preamble + "".join(amp))

    base_path.write_text("".join(retained))
    extra_path.write_text(preamble + "".join(moved))
    return base_path, extra_path


def generate(output: Path) -> None:
    output.mkdir(parents=True, exist_ok=True)
    for group in SPLITS:
        split_source(group, output)


def make_arena_window(bank: bytes, start: int, end: int, output: Path) -> None:
    """Write an offset-prefixed common0 window containing the arena actors."""
    if start < 0 or end <= start or end > len(bank):
        raise ValueError(f"invalid common0 arena window [{start:#x}, {end:#x}) for {len(bank):#x}-byte bank")
    output.write_bytes(start.to_bytes(4, "big") + bytes(12) + bank[start:end])


def make_arena_window_from_map(bank_path: Path, map_path: Path, output: Path) -> tuple[int, int]:
    """Find the contiguous Goomba/Bob-omb/Amp data range and emit its window."""
    sections = {}
    pattern = re.compile(
        r"^\s*\.data\s+(0x[0-9a-fA-F]+)\s+(0x[0-9a-fA-F]+)\s+.*"
        r"common0_arena_(shared|amp)\.o\s*$"
    )
    for line in map_path.read_text().splitlines():
        match = pattern.match(line)
        if match:
            address, size, name = match.groups()
            if name in sections:
                raise ValueError(f"multiple common0 arena {name} .data sections in linker map")
            sections[name] = (int(address, 16), int(size, 16))
    if set(sections) != {"shared", "amp"}:
        raise ValueError(f"linker map is missing arena actor data sections: {sorted(sections)}")

    base = 0x08000000
    start = sections["shared"][0] - base
    end = sections["amp"][0] + sections["amp"][1] - base
    if end > bank_path.stat().st_size:
        raise ValueError(f"arena range ends at {end:#x}, beyond common0 bank size")
    make_arena_window(bank_path.read_bytes(), start, end, output)
    return start, end


def main() -> int:
    if len(sys.argv) == 5 and sys.argv[1] == "arena-window":
        try:
            start, end = make_arena_window_from_map(Path(sys.argv[2]), Path(sys.argv[3]), Path(sys.argv[4]))
        except (OSError, ValueError) as exc:
            print(f"common0 arena window generation failed: {exc}", file=sys.stderr)
            return 1
        print(f"common0 arena window: {start:#x}..{end:#x} ({end - start} bytes)")
        return 0
    if len(sys.argv) == 4 and sys.argv[1] == "verify-prefix":
        return 0 if verify_prefix(Path(sys.argv[2]), Path(sys.argv[3])) else 1
    if len(sys.argv) != 3 or sys.argv[1] != "generate":
        print(
            "usage: jrb_actor_banks.py generate OUTPUT_DIR | "
            "arena-window COMMON0_BIN LINKER_MAP OUTPUT | verify-prefix PREFIX FULL",
            file=sys.stderr,
        )
        return 2
    try:
        generate(Path(sys.argv[2]))
    except (OSError, ValueError) as exc:
        print(f"JRB actor bank generation failed: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
