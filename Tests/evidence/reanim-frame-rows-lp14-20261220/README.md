# Reanim frame-major layout and zero-skew fast path

- Worktree: `experiment/reanim-perf`
- Game source base: `fe81e8bd`
- Resource compiler commit: `fe40364a413bab166c09d426f8abadef3c881cba`
- Machine: Windows x64, Intel LP14, thread affinity `0x4000`
- Build: MSVC Release, `/O2 /GL /LTCG`
- Native pair rule: 5 alternating pairs, 12 warm-up frames and 101 sampled frames
- Web rule: Edge headless WebGL, 24 alternating pairs, 9 warm-up rounds, 8 calls per probe

## Static layout

| Quantity | Before | After |
| --- | ---: | ---: |
| Numeric key, text, row and definition data | 16,478,952 B | 8,329,268 B |
| Difference |  | 8,149,684 B (7.77 MiB) |
| `Reanimation` | 240 B | 232 B |
| `ReanimatorTrackInstance` | 88 B | 88 B |

The compiler emitted 143 definitions, 1,989 tracks, 294,267 source cells and 13,377 frame rows.
The row verifier compared key values, image slots, text, fonts, hidden cells and root metadata.

## Native LP14

| Probe | Before | After | Change |
| --- | ---: | ---: | ---: |
| Board draw, fixed 40 plants + 90 zombies | 990.30 us | 543.65 us | -45.2% |
| Ordinary `UpdateAt` | 28.56 ns | 16.38 ns | -42.7% |
| Attached `UpdateAt` | 308.02 ns | 216.25 ns | -29.8% |
| Blend update | 158.18 ns | 28.92 ns | -81.8% |
| Blend start | 380.56 ns | 191.67 ns | -49.6% |
| Real 100 Hz update + draw, mixed 40 + 90 | 1,340.55 us | 873.60 us | -34.6% |
| Real 240 Hz update + draw, mixed 40 + 90 | 1,262.20 us | 821.75 us | -35.5% |

The real-board numbers record CPU update and draw submission. GPU wait and flush are outside the timed interval.

The zero-skew fast path was measured and then removed according to the animation
path constraint. Its local attachment benefit did not produce a stable whole-board
gain.

## WebGL

| Probe | Before | After |
| --- | ---: | ---: |
| Update | 49.60 ns | 37.20 ns |
| Blend update | 136.41 ns | 37.20 ns |
| Blend start | 173.61 ns | 130.21 ns |
| Draw 96 animations | 200.00 us | 100.00 us |

All 24 paired rounds were valid, with 19 candidate draw rounds faster. The decompressed Wasm module changed from 16.37 MiB to 11.89 MiB.

The same 231,078-byte active-blend save was read and written in both directions with zero byte differences. The legacy 1073 audit could not run because its external `tools/ghidra_output/reanim_draw_1073_exact.c` artifact is absent. The current-only render interval audit passed.

The current Android arm64 shared library and the separate WebGPU package both built.
The WebGPU package was opened in headless Edge with the WebGPU backend selected and
produced more than three frames without page errors. The shared-backend verifier is
not applicable to this backend-only package because it expects the combined
`auto/webgpu/webgl` option list.
