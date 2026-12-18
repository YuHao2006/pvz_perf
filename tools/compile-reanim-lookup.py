"""Bake static playback ranges into reanimc's existing track lookup slots."""
from pathlib import Path
import re
import sys


def bake(directory: Path) -> None:
    ranges = {}
    catalog = (directory / "generated/ReanimActionData.h").read_text(encoding="utf-8")
    for type_id, row in re.findall(r"Layout(\d+)Tracks\[\]\s*=\s*\{([^;]*)\};", catalog):
        ranges[int(type_id)] = [
            (int(first), int(count)) for first, count in re.findall(r"\{(\d+),\s*(\d+)\}", row)
        ]

    header = directory / "ReanimTrackMphfGlobal.h"
    original = header.read_text(encoding="utf-8")
    start = original.index("    static constexpr MphfGlobalSlot kSlots[")
    end = original.index("\n    };", start)

    def add_range(match: re.Match) -> str:
        key, index = match.groups()
        if int(key, 16) == 0:
            return "{0x0ull, 0, 0, 0}"
        first, count = ranges[int(key, 16) >> 32][int(index)]
        # Oversized actions use the existing full-width keyframe scan.
        if first > 65535 or count > 65535:
            first = count = 0
        return f"{{{key}ull, {index}, {first}, {count}}}"

    slots, total = re.subn(
        r"\{(0x[\da-fA-F]+)ull,\s*(\d+)(?:,\s*\d+,\s*\d+)?\}",
        add_range, original[start:end])
    if total != int(re.search(r"kSlotCount\s*=\s*(\d+);", original)[1]):
        raise ValueError("Unexpected reanimc track slot format")

    # Keep the compiler's hash and displacement calculations verbatim.
    prefix = original.index("// keys=")
    lookup = original.index("\n", prefix) + 1
    buckets = original.index("    static constexpr std::uint32_t kBuckets", lookup)
    result = original.index("    return ", original.index("const MphfGlobalSlot& aEntry", end))
    tail = original.index("\ninline constexpr std::uint64_t kGlobalTypeBits", result)
    text = (original[:lookup] + """struct MphfGlobalSlot
{
    std::uint64_t key;
    std::uint16_t index;
    std::uint16_t first;
    std::uint16_t count;
};
static_assert(sizeof(MphfGlobalSlot) == 16);

inline constexpr const MphfGlobalSlot* LookupReanimTrack(std::uint32_t theType, std::uint32_t theTrackId)
{
""" + original[buckets:start] + slots + original[end:result] + """    return aKey && aEntry.key == aKey ? &aEntry : nullptr;
}

inline constexpr int MphfLookupGlobal(std::uint32_t type, std::uint32_t trackId)
{
    const auto* slot = LookupReanimTrack(type, trackId);
    return slot ? slot->index : -1;
}
""" + original[tail:])
    if text != original:
        header.write_text(text, encoding="utf-8")


if __name__ == "__main__":
    bake(Path(sys.argv[1]))
