# main baking and alpha retirement

[Baking geometry](../../../docs/ASSETS.md#baked-ui) · [Original test report](https://github.com/YuHao2006/pvz_perf/blob/v6.0/docs/main-hd-baking-20261118.md)

On 2026-11-18, 33 unique PNGs covered 45 mask recipes. Vulkan and OpenGL reproduced their reference RGBA values exactly. The largest per-channel difference for the day and night Store checks was 0 with the door closed and 1 with it open. The browser smoke tests covered all three packaged runtimes. The Win7 target ran on Windows 11.

Local evidence: `out/verification/main-hd-baking-20261118/`.

- `pak-alpha-audit.json`: 199 image records; no external transparency recipes or automatic sidecar lookup.
- `test-vulkan.log`, `test-opengl.log`: native RGBA, Store states, aquatic Almanac and dialog checks.
- `browser-smoke.log`: three actual browser runtime startups, including scalar32 fallback and Memory64 WebGPU.
- `package-audit.json`: three runtime pairs, ZIP CRC and every manifest hash.
- `bake-jpeg.json`: opaque map JPEG encoding uses the original background's quantization and sampling.

Images and reference inputs remain local and are not added to Git. No FPS benchmark was run. Published v4.0.4 files were not overwritten.
