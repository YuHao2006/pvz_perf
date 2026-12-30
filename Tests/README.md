# 无尽性能基准

基准的阵型来自原版 1073 的 `game3_13.dat`。原版模式 13 对应项目模式 58。原始输入摘要和历史转换参数保存在 [manifest.json](manifest.json)。主线使用已随仓库提供的 [DAT64 v6.11 基准档](../android/app/src/main/assets/bundled-saves/game1_58.dat64)。

当前基准来自用户将原版无尽推进到典型出怪组合后，
于 2026 年 10 月 17 日 22:37:54（Asia/Shanghai）落盘的最新存档，
已替换最初收集的旧存档。保存的 currentWave 字段为 0，
mainCounter 为 229196，nextSurvivalStageCounter 为 0。
原版和项目每轮均从本目录副本恢复相同状态，
统一手动恢复游戏和开始计时的操作，不混用推进后的存档。
观测只读游戏已有计数器和操作系统指标，不修改存档字段或写进程内存。

性能工具统一位于 [performance](performance/README.md)，不放入 tools。

[实测对照与复算](evidence/performance-20261230/README.md) · [优化原理](../docs/performance/README.md) · [早期总账](../docs/perf-fix-ledger.md)

## 生成独立的基准档副本

在项目根目录运行下列命令。[脚本](../tools/endless_checkpoint.py) 默认验证内置 v6.11 文件头、长度和版本，随后写到指定位置。命令行保留了历史转换器的位置参数，默认路径直接取内置档。

```powershell
python tools/endless_checkpoint.py out/x64-win32-vulkan/Release/data/pvz_dat64_converter.exe out/benchmark/game1_58.dat64
```
