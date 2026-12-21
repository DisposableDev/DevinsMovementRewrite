"""Repack animation channels from local extracted assets without changing sampled poses."""
import re
import sys
from pathlib import Path


def animation_words(root, initializer):
    include = re.search(r'#include "([^"]+)"', initializer)
    source = (root / include[1]).read_text() if include else initializer
    return [int(word, 16) for word in re.findall(r"0x[0-9A-Fa-f]+", source)]


def compact_animation(values, indexes):
    assert indexes and len(indexes) % 6 == 0
    channels = list(zip(indexes[::2], indexes[1::2]))
    streams = []
    for count, offset in channels:
        assert count and offset + count <= len(values)
        end = offset + count
        while end > offset + 1 and values[end - 1] == values[end - 2]:
            end -= 1
        # Retain the preceding sample as well for a frame positioned at -1.
        first = max(0, offset - 1)
        streams.append((first != offset, tuple(values[first:end])))

    # Keep offset-zero channels at offset zero. Install longer streams first
    # so that shorter joints can reuse a matching range within them.
    packed = list(max((samples for has_prefix, samples in streams if not has_prefix),
                      key=len, default=()))
    ranges = {}
    for has_prefix, samples in sorted(set(streams), key=lambda stream: (-len(stream[1]), stream)):
        prefix = int(has_prefix)
        if not has_prefix:
            ranges[has_prefix, samples] = len(samples), 0
            continue
        length = len(samples)
        position = next((i for i in range(len(packed) - length + 1)
                         if tuple(packed[i:i + length]) == samples), None)
        if position is None:
            overlap = min(len(packed), length - 1)
            while overlap > 0 and tuple(packed[-overlap:]) != samples[:overlap]:
                overlap -= 1
            position = len(packed) - overlap
            packed.extend(samples[overlap:])
        ranges[has_prefix, samples] = length - prefix, position + prefix

    output = []
    for (count, offset), stream in zip(channels, streams):
        new_count, new_offset = ranges[stream]
        output.extend((new_count, new_offset))
        # The renderer clamps frames at the last sample. Verify each distinct
        # source lookup and the retained negative initializer sample.
        for frame in range(-int(offset > 0), count + 1):
            assert values[offset + min(frame, count - 1)] == packed[
                new_offset + min(frame, new_count - 1)]
    return packed, output


def main(source, output):
    text = source.read_text()
    array = re.compile(r'^static const (s16|u16) \w+\[\] = \{(?P<words>.*?)^\};', re.M | re.S)
    values, indexes = array.finditer(text)
    assert (values[1], indexes[1]) == ("s16", "u16")
    packed, offsets = compact_animation(animation_words(Path.cwd(), values["words"]),
                                        animation_words(Path.cwd(), indexes["words"]))
    for match, words in ((indexes, offsets), (values, packed)):
        rows = ["    " + ", ".join(f"0x{word:04X}" for word in words[i:i + 8]) + ","
                for i in range(0, len(words), 8)]
        text = text[:match.start("words")] + "\n" + "\n".join(rows) + "\n" + text[match.end("words"):]
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(text)


if __name__ == "__main__":
    main(Path(sys.argv[1]), Path(sys.argv[2]))
