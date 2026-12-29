"""Final resource compiler pass: assign fixed emitter, field and curve ranges."""
import argparse
import math
import os
from pathlib import Path
import re
import struct
import tempfile
import zipfile


def scan(record, unique, starts, motions, weights):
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
        result = []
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
                result.append((unique[data], size))
            else:
                result.append((0, 0))
        return result

    for _ in range(emitters):
        offset += 36
        system = tracks(22)
        physics = []
        system_fields = []
        for section in range(2):
            count = word()
            if count > 4:
                raise ValueError("Invalid particle field count")
            fields += count
            for _ in range(count):
                kind = word()
                x, y = tracks(2)
                target = physics if section == 0 else system_fields
                target.append((kind, x, y))
        particle = tracks(16)
        # Particle colour and brightness occupy the first five particle tracks.
        angle, speed = particle[5:7]
        motions.append((angle, speed, tuple(physics)))
        # Match the enum order in TodParticle.h. Spin speed precedes angle in the RNG stream.
        particle[5], particle[6] = speed, angle
        weights.append(((particle, physics), (system[2:6] + [system[13]] + system[17:], system_fields)))
    return emitters, fields


def sample_layouts(weights, random_curves, role, name):
    rows = []
    for emitter in weights:
        tracks, fields = emitter[role]
        axes = [axis for _, x, y in fields for axis in (x, y)]
        # The old generator draws active field axes first, then every track.
        # Keep one-based draw positions. Zero denotes an unused cache lane.
        draws = []
        slots = [0] * (len(tracks) + 8)
        order = [len(tracks) + i for i in range(len(axes))] + list(range(len(tracks)))
        for draw, (logical, curve) in enumerate(zip(order, axes + tracks), 1):
            if curve in random_curves:
                slots[logical] = len(draws)
                draws.append(draw)
        rows.append((slots, draws))
    width = max(1, max(len(draws) for _, draws in rows))
    lines = [f"inline constexpr unsigned {name}Width = {width};",
             f"inline constexpr SampleLayout<{len(rows[0][0])}, {width}> {name}Samples[] = {{"]
    for slots, draws in rows:
        indices = ", ".join(map(str, slots))
        positions = ", ".join(map(str, draws))
        lines.append(f"    {{{{{indices}}}, {{{positions}}}}},")
    lines.append("};")
    return lines


def compile_layout(package, catalog):
    # Use the compiler's exact enum order, independent of ZIP and filesystem order.
    paths = re.findall(r'"(compiled/particle-runtime/[^"]+\.compiled)"', catalog)
    if not paths or len(set(paths)) != len(paths):
        raise ValueError("Empty or duplicate particle catalog")
    rows = []
    emitters = fields = 0
    unique = {}
    starts = []
    motions = []
    weights = []
    with zipfile.ZipFile(package) as archive:
        for path in paths:
            rows.append(f"    {{{emitters}, {fields}, {len(starts)}}}, // {Path(path).stem}")
            e, f = scan(archive.read(path), unique, starts, motions, weights)
            emitters += e
            fields += f
    if not 0 < emitters <= 65536 or max(fields, len(starts)) >= 2**32:
        raise ValueError("Particle storage exceeds the supported index range")
    rows.append(f"    {{{emitters}, {fields}, {len(starts)}}}")
    random_curves = {(start, len(data) // 24) for data, start in unique.items()
                     if any(low != high for _, low, high, _, _ in struct.iter_unpack("<dffii", data))}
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
        "template<unsigned Channels, unsigned Width> struct SampleLayout {",
        "    std::uint8_t slot[Channels];",
        "    std::uint8_t draw[Width];",
        "};",
        *sample_layouts(weights, random_curves, 0, "particle"),
        *sample_layouts(weights, random_curves, 1, "emitter"),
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
        f"inline constexpr std::array<FloatParameterTrackNode, {len(values)}> catalogNodes{{{{",
        *values, "}};",
        f"inline constexpr std::array<{index_type}, {len(starts)}> curveStarts{{",
        *("    " + ", ".join(map(str, starts[i:i + 16])) + "," for i in range(0, len(starts), 16)),
        "};", "static_assert(curveStarts.size() == ParticleLayout::totals.curve);", ""])
    def coords(ref):
        return "{%d, %d}" % ref

    steps = {}
    mapping = []
    for motion in motions:
        mapping.append(steps.setdefault(motion, len(steps)))

    # Movement plans share the immutable node pool and omit all appearance tracks.
    lines = """struct ParticleMotionCurve
{
    unsigned first, count;
};

struct ParticleMotionField
{
    unsigned kind;
    ParticleMotionCurve x, y;
};

struct ParticleMotionPlan
{
    ParticleMotionCurve angle, speed;
    unsigned count;
    ParticleMotionField fields[MAX_PARTICLE_FIELDS];
};

inline constexpr ParticleMotionPlan motionPlans[] = {""".splitlines()
    for angle, speed, forces in steps:
        fields = ", ".join("{%d, %s, %s}" % (k, coords(x), coords(y)) for k, x, y in forces)
        lines.append(f"    {{{coords(angle)}, {coords(speed)}, {len(forces)}, {{{fields}}}}},")
    plan_index_type = "std::uint8_t" if len(steps) <= 256 else "std::uint16_t"
    lines += ["};", f"inline constexpr {plan_index_type} motionIndex[] = {{"]
    lines.extend("    " + ", ".join(map(str, mapping[i:i + 16])) + "," for i in range(0, len(mapping), 16))
    lines += ["};", "static_assert(std::size(motionIndex) == ParticleLayout::totals.emitter);", ""]
    return layout, curves + "\n" + "\n".join(lines)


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
