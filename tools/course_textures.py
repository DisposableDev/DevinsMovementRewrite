#!/usr/bin/env python3
"""Select the segment 9 texels referenced by a course's compiled asset banks."""

import argparse
from pathlib import Path
import re
import subprocess


def symbols(nm, mode, symbol_types, paths):
    output = subprocess.check_output([nm, "-P", "-g", mode, *paths], text=True)
    fields = (line.split() for line in output.splitlines())
    return {parts[0] for parts in fields if len(parts) >= 2 and parts[1] in symbol_types}


def pack(args):
    available = symbols(args.nm, "--defined-only", {"D", "R"}, [args.bank])
    if not available or any(not re.fullmatch(r"[A-Za-z_]\w*", name) for name in available):
        raise ValueError("expected a texture object with C identifiers")
    overlay_uses = symbols(args.nm, "--undefined-only", {"U", "w", "v"}, args.overlay)
    if direct := available & overlay_uses:
        raise ValueError("course scripts and geo layouts cannot reference private texture addresses: "
                         + ", ".join(sorted(direct)))

    referenced = symbols(args.nm, "--undefined-only", {"U", "w", "v"}, args.assets)
    selected = sorted(available & referenced)
    roots = "EXTERN(" + " ".join(selected) + ")\n" if selected else ""
    # The existing loader expects a nonempty payload even for a course with no segment 9 use.
    contents = "*(.data .data.* .rodata .rodata.*)" if selected else "BYTE(0); . = ALIGN(8);"
    layout = Path(f"{args.output}.ld")
    layout.write_text(
        roots + "SECTIONS { .data 0x09000000 : { " + contents + " }\n"
        "  .gnu.attributes : { KEEP(*(.gnu.attributes)) } }\n"
    )
    subprocess.run([args.ld, "-e", "0", "--gc-sections", "-T", layout, "-o", args.output, args.bank],
                   check=True)
    retained = symbols(args.nm, "--defined-only", {"D", "R"}, [args.output])
    if retained != set(selected):
        args.output.unlink()
        raise ValueError("texture bank did not retain exactly the referenced symbols "
                         "(compile the input with -fdata-sections)")


def strip(args):
    # Relocated display lists retain the exact addresses. Keep those course-local
    # symbol names out of the final game's global symbol table.
    names = sorted(symbols(args.nm, "--defined-only", {"D", "R"}, [args.bank]))
    if names:
        subprocess.run([args.objcopy, *(f"--strip-symbol={name}" for name in names), args.asset],
                       check=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--nm", required=True)
    actions = parser.add_subparsers(required=True)
    pick = actions.add_parser("pack")
    pick.set_defaults(run=pack)
    pick.add_argument("--ld", required=True)
    pick.add_argument("--bank", required=True)
    pick.add_argument("--overlay", action="append", required=True)
    pick.add_argument("--output", type=Path, required=True)
    pick.add_argument("assets", nargs="+")
    remove = actions.add_parser("strip")
    remove.set_defaults(run=strip)
    remove.add_argument("--objcopy", required=True)
    remove.add_argument("bank")
    remove.add_argument("asset")

    args = parser.parse_args()
    try:
        args.run(args)
    except ValueError as exc:
        parser.error(str(exc))


if __name__ == "__main__":
    main()
