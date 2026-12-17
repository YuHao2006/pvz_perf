"""Final resource compiler pass: assign fixed emitter, field and curve ranges."""
import argparse
import math
import os
from pathlib import Path
import re
import struct
import tempfile
import zipfile


def scan(record, unique, starts):
    magic, _, _, emitters, _, _ = struct.unpack_from("<4s5I", record)
    if magic not in (b"PTC1", b"PTC2", b"PTC3", b"PTC4") or emitters > 1000:
        raise ValueError("Invalid particle header")
    offset = 24
    fields = 0

    def word():
        nonlocal offset
        value, = struct.unpack_from("<I", record, offset)
        offset += 4
        return value

    def tracks(number):
        nonlocal offset
        for _ in range(number):
            size = word()
            offset += 24 * size
            if size > 100000 or offset > len(record):
                raise ValueError("Invalid particle curve")
            if size:
                data = record[offset - 24 * size:offset]
                if data not in unique:
                    unique[data] = sum(len(curve) for curve in unique) // 24
                starts.append(unique[data])

    for _ in range(emitters):
        offset += 36
        tracks(22)
        for _ in range(2):
            count = word()
            if count > 4:
                raise ValueError("Invalid particle field count")
            fields += count
            for _ in range(count):
                word()
                tracks(2)
        tracks(16)
    return emitters, fields


def compile_layout(package, catalog):
    # Use the compiler's exact enum order, independent of ZIP and filesystem order.
    paths = re.findall(r'"(compiled/particle-runtime/[^"]+\.compiled)"', catalog)
    if not paths or len(set(paths)) != len(paths):
        raise ValueError("Empty or duplicate particle catalog")
    rows = []
    emitters = fields = 0
    unique = {}
    starts = []
    with zipfile.ZipFile(package) as archive:
        for path in paths:
            rows.append(f"    {{{emitters}, {fields}, {len(starts)}}}, // {Path(path).stem}")
            e, f = scan(archive.read(path), unique, starts)
            emitters += e
            fields += f
    if not 0 < emitters <= 32768 or max(fields, len(starts)) >= 2**32:
        raise ValueError("Particle storage exceeds the supported index range")
    rows.append(f"    {{{emitters}, {fields}, {len(starts)}}}")
    layout = "\n".join([
        "// Generated from ordered particle streams. Do not edit.",
        "#pragma once",
        "#include <cstdint>",
        "namespace ParticleLayout {",
        "struct Offset { std::uint32_t emitter, field, curve; };",
        "inline constexpr Offset offsets[] = {",
        *rows,
        "};",
        f"inline constexpr unsigned count = {len(paths)};",
        "inline constexpr auto totals = offsets[count];",
        "}", ""])


    values = []
    for curve in unique:
        for time, low, high, shape, dist in struct.iter_unpack("<dffii", curve):
            if not all(map(math.isfinite, (time, low, high))) or not (0 <= shape < 14 and 0 <= dist < 14):
                raise ValueError("Invalid particle curve node")
            # Hex literals preserve every bit, including the sign of zero.
            values.append(f"    {{{time.hex()}, {low.hex()}f, {high.hex()}f, {shape}, {dist}}},")
    index_type = "std::uint16_t" if len(values) <= 65536 else "std::uint32_t"
    curves = "\n".join([
        "// Generated immutable particle curves. Do not edit.",
        f"constexpr std::array<FloatParameterTrackNode, {len(values)}> catalogNodes{{{{",
        *values, "}};",
        f"constexpr std::array<{index_type}, {len(starts)}> curveStarts{{",
        *("    " + ", ".join(map(str, starts[i:i + 16])) + "," for i in range(0, len(starts), 16)),
        "};", "static_assert(curveStarts.size() == ParticleLayout::totals.curve);", ""])
    return layout, curves


def publish(target, text):
    data = text.encode("utf-8")
    if target.exists() and target.read_bytes() == data:
        return
    with tempfile.NamedTemporaryFile(dir=target.parent, delete=False) as output:
        output.write(data)
    try:
        os.replace(output.name, target)
    finally:
        Path(output.name).unlink(missing_ok=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("package", type=Path)
    parser.add_argument("generated", type=Path)
    args = parser.parse_args()
    catalog = (args.generated / "GeneratedDefinitions.cpp").read_text(encoding="utf-8")
    layout, curves = compile_layout(args.package, catalog)
    publish(args.generated / "ParticleLayout.h", layout)
    publish(args.generated / "ParticleCurves.inc", curves)


if __name__ == "__main__":
    main()
