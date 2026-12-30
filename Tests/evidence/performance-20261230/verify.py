"""Recalculate the offline report from the archived Perf measurements."""

import argparse
import csv
import hashlib
import json
import math
import statistics
from pathlib import Path


ROOT = Path(__file__).resolve().parent
PAGE = ROOT.parents[2] / "docs" / "performance" / "benchmarks.html"


def rows(name):
    with (ROOT / name).open(encoding="utf-8-sig", newline="") as source:
        return list(csv.DictReader(source))


def check(actual, expected, label, tolerance=1e-6):
    if not math.isclose(actual, float(expected), abs_tol=tolerance):
        raise ValueError(f"{label}: {actual} != {expected}")


def summarize(samples):
    intervals = [float(row["interval_s"]) for row in samples]
    seconds = sum(intervals)
    frames = sum(round(float(row["draw_fps"]) * dt) for row, dt in zip(samples, intervals))
    cpu_s = sum(float(row["cpu_percent"]) * dt / 100 for row, dt in zip(samples, intervals))
    return seconds, frames, cpu_s


def windows():
    inputs = json.loads((ROOT / "windows.json").read_text(encoding="utf-8"))
    builds = []
    for run in inputs["runs"]:
        name = run["source"]
        text = (ROOT / name).read_text(encoding="utf-8-sig")
        if hashlib.sha256(text.encode()).hexdigest() != run["sha256_lf"]:
            raise ValueError(f"Unexpected sample file: {name}")
        valid = [row for row in rows(name) if row["valid"] == "1" and row["segment"] == "game"
                 and row["foreground"] == "1" and row["scene"] == "3"]
        seconds, frames, cpu_s = summarize(valid)
        per_second = sorted(float(row["draw_fps"]) for row in valid)
        stats = {
            "valid_samples": len(valid),
            "seconds": seconds,
            "draw_frames": frames,
            "cpu_seconds": cpu_s,
            "cpu_ms_per_draw_frame": cpu_s * 1000 / frames,
            "cpu_percent": cpu_s * 100 / seconds,
            "fps_mean": frames / seconds,
            "fps_p10": per_second[(len(valid) - 1) // 10],
        }
        for field, value in stats.items():
            check(value, run[field], f"{name} / {field}")
        waves = []
        for wave in range(inputs["initial"]["waves"] + 1):
            samples = [row for row in valid if int(row["wave"]) == wave]
            time, count, cpu = summarize(samples)
            waves.append(dict(fps=round(count / time, 6), cpu=round(1000 * cpu / count, 6),
                              frames=count, seconds=round(time, 2)))
        check(sum(w["frames"] for w in waves), frames, name)
        builds.append(dict(name=run["label"], waves=waves, fps=round(stats["fps_mean"], 6),
                           cpu=round(stats["cpu_ms_per_draw_frame"], 6), frames=frames,
                           p10=round(stats["fps_p10"], 6), load=round(stats["cpu_percent"], 4)))
    return builds


def android():
    by_wave = rows("adreno-waves.csv")
    builds = []
    metrics = {
        "cpu": ("thread_recording_ms", "recording_thread_us"),
        "scene": ("scene_gpu_ms", "scene_gpu_us"),
        "output": ("output_gpu_ms", "output_gpu_us"),
        "gpu": ("total_gpu_ms", "total_gpu_us"),
    }
    for run in rows("adreno.csv"):
        name = run["version"]
        waves = []
        for row in by_wave:
            if row["version"] == name:
                check(len(waves), row["wave"], name)
                entry = {key: float(row[col]) for key, (col, _) in metrics.items()}
                entry["frames"] = int(row["frames"])
                waves.append(entry)
        frames = sum(w["frames"] for w in waves)
        check(frames, run["frames"], name)
        build = dict(name=name, waves=waves, frames=frames)
        for key, (_, total) in metrics.items():
            build[key] = float(run[total]) / 1000
            mean = sum(w[key] * w["frames"] for w in waves) / frames
            check(mean, build[key], f"{name} / {key}")
        builds.append(build)
    return builds


def submissions():
    counts = rows("rectangle-counts.csv")
    scenes = []
    for base in counts:
        if base["variant"] != "plaintrack":
            continue
        scene = base["scene"]
        variants = {row["variant"]: row for row in counts if row["scene"] == scene}
        for row in variants.values():
            for column in ("frames", "draws", "rectangles", "digest"):
                if row[column] != base[column] or row["identical"] != "True":
                    raise ValueError(f"Inconsistent rectangle stream: {scene} / {column}")
        check(int(variants["rstore"]["calls"]), variants["main-vk-stream"]["calls"], scene)
        scenes.append(dict(name=scene, frames=int(base["frames"]), draws=int(base["draws"]),
                           rectangles=int(base["rectangles"]), before=int(base["calls"]),
                           tracks=int(variants["rstore"]["calls"]), direct=int(variants["rect3-vk"]["calls"])))
    rounds = rows("rectangle-rounds.csv")
    timings = []
    for case in rows("rectangle-draw.csv"):
        backend, scene = case["backend"], case["profile"]
        data = [r for r in rounds if r["backend"] == backend and r["profile"] == scene]
        check(len(data), case["rounds"], backend)
        for raw, summary in (("draw_ref", "cpuDrawReferenceUs"), ("draw_out", "cpuDrawDirectUs"),
                             ("draw_pct", "pairedChangePercent"), ("total_pct", "pairedUpdateAndDrawChangePercent")):
            value = statistics.median(float(r[raw]) for r in data)
            check(value, case[summary], f"{backend} / {scene} / {raw}", 0.00001)
        timings.append(dict(name=backend, scene=scene, before=float(case["cpuDrawReferenceUs"]),
                            after=float(case["cpuDrawDirectUs"]), change=float(case["pairedChangePercent"]),
                            total=float(case["pairedUpdateAndDrawChangePercent"])))
    return dict(counts=scenes, timings=timings)


def verify_layers():
    windows = rows("draw-windows.csv")
    for case in rows("draw-order.csv"):
        scene = case["scene"]
        pairs = [w for w in windows if w["scene"] == scene]
        check(len(pairs), case["pairs"], scene)
        delta = [float(w["after_us"]) - float(w["before_us"]) for w in pairs]
        percent = [d * 100 / float(w["before_us"]) for w, d in zip(pairs, delta)]
        check(statistics.median(delta), case["change"], scene)
        check(statistics.median(percent), case["percent"], scene, 0.000051)
    for row in rows("draw-memory.csv"):
        before = int(row["base"]) + int(row["oldReserved"])
        after = int(row["current"]) + int(row["newReserved"]) + int(row["extraParticlePool"])
        check(after - before, row["net"], row["scene"])


def save_times():
    records = rows("save-runs.csv")
    result = {}
    for case in rows("save-metrics.csv"):
        group, field = case["group"], case["measurement"]
        key = f"{group}.{field}"
        times = {"n": int(case["rounds_per_build"])}
        for build in ("alpha5", "optimized"):
            values = [float(r[field]) for r in records if r["version"] == build and r["group"] == group]
            check(len(values), times["n"], key)
            percentiles = statistics.quantiles(values, n=100, method="inclusive")
            for p in (50, 90, 95):
                check(percentiles[p - 1], case[f"{build}_p{p}_ms"], key)
            check(max(values), case[f"{build}_max_ms"], key)
            times[build] = [round(percentiles[p - 1], 7) for p in (50, 95)]
        result[key] = times
    published = [max(int(r["level_end"]), int(r["user_end"])) / 1e6 for r in rows("save-publish-ns.csv")]
    result["publish"] = [statistics.median(published), statistics.quantiles(published, n=100, method="inclusive")[94]]
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--refresh", action="store_true", help="update the bundled data after verification")
    args = parser.parse_args()
    verify_layers()
    data = dict(windows=windows(), android=android(), submit=submissions(), save=save_times())
    page = PAGE.read_text(encoding="utf-8")
    header, marker, rest = page.partition('<script id="measurements" type="application/json">')
    old_data, end, footer = rest.partition("</script>")
    if not marker or not end:
        raise ValueError(f"Missing measurements element in {PAGE}")
    payload = json.dumps(data, ensure_ascii=False, separators=(",", ":"), allow_nan=False)
    if args.refresh:
        page = header + marker + "\n" + payload.replace("<", r"\u003c") + "\n" + end + footer
        PAGE.write_text(page, encoding="utf-8")
    elif json.loads(old_data) != data:
        raise ValueError("Report data differs from measurement files. Check the inputs before --refresh.")
    for run in data["windows"]:
        print(f"{run['name']:>12}  {run['frames']:6} frames  {run['fps']:7.3f} FPS  {run['cpu']:.3f} ms CPU/frame")
    print("Verified Windows, Adreno, rectangle submissions, draw order, and save timings.")


if __name__ == "__main__":
    main()
