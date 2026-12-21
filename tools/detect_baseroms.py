"""Find the original US ROM in the checkout or the shared ROM directory."""
from hashlib import sha1
import os
from pathlib import Path
import sys
import tempfile


XDG_DATA_DIR = os.environ.get("XDG_DATA_HOME") or "~/.local/share"
ROMS_DIR = os.path.expanduser(os.path.join(XDG_DATA_DIR, "HackerSM64"))
ROM_SIZE = 8 * 1024 * 1024

# The quality checker also reads the native SHA-1 table from its source snapshot.
sha1_LUT = {"us": "9bef1128717f958171a4afac3ed78ee2bb4e86ce"}
sha1_swapLUT = {"us": "1002dd7b56aa0a59a9103f1fb3d57d6b161f8da7"}


def convert_swapped(data: bytes) -> Path:
    """Publish only complete, verified big-endian input for extraction and patch creation."""
    output = Path("build/baserom.us.swapped.z64")
    output.parent.mkdir(exist_ok=True)
    native = bytearray(len(data))
    native[::2], native[1::2] = data[1::2], data[::2]
    with tempfile.TemporaryDirectory(prefix=".baserom-", dir=output.parent) as directory:
        candidate = Path(directory) / output.name
        candidate.write_bytes(native)
        if sha1(candidate.read_bytes()).hexdigest() != sha1_LUT["us"]:
            raise ValueError("converted US ROM checksum mismatch")
        candidate.replace(output)
    return output


def get_rom_candidates() -> dict[str, str]:
    """Prefer an already big-endian original, regardless of the file extension."""
    swapped = None
    for folder in (Path("."), Path(ROMS_DIR)):
        if not folder.is_dir():
            continue
        for path in folder.iterdir():
            try:
                if not path.is_file() or path.stat().st_size != ROM_SIZE:
                    continue
                data = path.read_bytes()
            except OSError:
                # A directory can also contain unrelated files we cannot read.
                continue
            digest = sha1(data).hexdigest()
            if digest == sha1_LUT["us"]:
                return {"us": str(path)}
            if digest == sha1_swapLUT["us"]:
                swapped = data
    if swapped is None:
        return {}
    return {"us": str(convert_swapped(swapped))}


if __name__ == "__main__":
    if len(sys.argv) != 2 or sys.argv[1] not in ("us", "list"):
        sys.exit(f"Usage: {sys.argv[0]} us|list")
    candidates = get_rom_candidates()
    if sys.argv[1] == "list":
        print(" ".join(candidates))
    elif "us" in candidates:
        print(candidates["us"])
