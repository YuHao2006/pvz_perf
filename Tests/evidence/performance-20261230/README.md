# 性能对照的测量范围和复算方法

[按优化原理阅读](../../../docs/performance/README.md) · [离线交互页](../../../docs/performance/benchmarks.html) · [上一期性能总账](../../../docs/perf-fix-ledger.md)

本目录整理截至 2026-12-30 的既有采集。文件名中的日期是整理日期。不同试验使用各自的基线、场景和计时边界。构建名中的 alpha 表示对应的开发构建。

## 从样本核对

在仓库根目录用 Python 3.9 或更高版本运行。只用标准库，读取已有样本和网页。

```sh
python Tests/evidence/performance-20261230/verify.py
```

[复算脚本](verify.py) 检查四局 Windows CSV 的摘要、整局统计、按波分组、手机分段加权、矩形一致性、直写第二轮配对数据、绘制桶配对差和换轮分位数。默认只读。核对数据来源后，附加 `--refresh` 可把相同结果写进网页的 `measurements` 数据块。整个页面可以下载后直接打开，移动到其他目录会影响指向仓库文档的相对链接。

## 整局实战

### Windows

- [构建、输入与测量条件](windows.json) 收录进程亲和性、EXE 与 PAK 摘要、音量和初始关卡状态。样本为 [4.0.13beta](../windows-vulkan-lp14-240-20261206/samples.csv)、[6.0alpha1](windows-alpha1.csv)、[6.0alpha4](windows-alpha4.csv)、[6.0alpha5](windows-alpha5.csv)。旧样本继续引用原目录。文件摘要 `sha256_lf` 按 UTF-8 无 BOM、换行 LF 复算。
- 正式 4.0.13 的代码起点是 `8576f64b`。桌面实测起点为 `c469d327` 加本地改动，程序显示 4.0.12。alpha1 的配置取当时启动目录，EXE 摘要和采集记录一致。alpha4、alpha5 取各自会话记录。四局绑定 LP14，音量和自动检测配置见 JSON。频率没有逐局核实。alpha4 当时另有背景负载。
- 区间须同时满足 `valid=1`、`segment=game`、`scene=3`、`foreground=1`。有效帧数按每行 `round(draw_fps × interval_s)` 累加。有效 CPU 秒数按 `cpu_percent × interval_s / 100` 累加。总帧数除以总秒数为平均 FPS，总 CPU 毫秒除以总帧数为每绘制帧的 CPU 时间，100% 为一个逻辑核。
- 按行末波号归组后重算同样的比值。第 0 波是开战到首波这一段。跨波的一秒只能归入其末尾的波号。逐秒 P10 取排序后从零开始的 `floor((n − 1) × 0.1)` 项。绘制帧数取游戏自身计数，系统合成与实际显示间隔未采集。[无尽输入](../../README.md)

### Android

[Adreno 750 整局](adreno.csv) 与 [逐波记录](adreno-waves.csv) 取自 2026-12-21 的 4.0.13 和 6.0alpha1 实机采集。无尽模式 58，场景 3，排除暂停。目标 120 FPS，画布 1333×600。整局为 µs，逐波为 ms。每波按该波帧数加权，各段原始均值保留到 CSV 提供的精度。

`recording_thread_us` 是 CPU 录制线程工作时间，`recording_wall_us` 为经过的墙钟时间。设备区间依次为场景、最终输出和两者合计。汇总仅保留渲染相关指标，整机功耗需要另外测量。

## 隔离测量

### 逻辑、布局与局部 SIMD

| 记录 | 比较范围 | 解释 |
| --- | --- | --- |
| [植物遍历](plant-passes.csv) | LP14、240 Hz，三遍和一遍，六轮交替 | 各行写明压扁标记和绘制数据的位置。按计时区段看更新与绘制 |
| [轨道索引](track-index.csv) | 有序单链表对定长内联索引，每页 512 槽 | `direct` 直接读索引，`empty_skip` 额外检查全空。`game` 用游戏自然负载，`density` 控制实例占比，`recolor` 再加入改色 |
| [容器与局部向量化](simd.csv) | LP14、240 Hz，纯更新，八轮 | 总体验证和单项试验的基线不同。百分比按配对窗口计算 |
| [粒子时钟试验](particle-clocks.csv) | 持有者更新对分池统一更新，四轮 | 分别测整局面更新、窗口运行和独立尾迹。主线保留持有者更新 |

以上文件是当时试验的逐轮结果或汇总。原始编译产物和全部逐帧轨迹不在此包中。正文的历史指标还引用 [A 系列](../../../docs/95-optimization-audit.tmp.md)、[B 系列](../../../docs/Perf-逻辑搜查.md)、[破盾路径](../../../docs/Reanim-退役待办.md) 和 [静态帧行八对复测](../reanim-frame-rows-lp14-20261220/README.md)。

### 前景分组

[绘制汇总](draw-order.csv) 与 [窗口中位数](draw-windows.csv) 对比 `e2a6c924` 和 `6e0fc629` 的绘制试验。Windows x64，Core Ultra 9 185H，RTX 4070 Laptop，MSVC 19.51 Release，LP14，自动调频，Vulkan 1.3，800×600 离屏。测 `Board::Draw` 到返回，排除显式 Flush、目标切换和回读。

每场景 8 轮，每轮按 100 Hz 推进 576 拍。两进程每 72 帧交替，每轮交换先后，丢弃前两个窗口，再丢弃其余窗口的头四帧。每个场景保留 48 对窗口。`change` 和 `percent` 分别取逐窗差值和变化率的中位数。`low` 和 `high` 取整轮重采样 8,192 次的 95% 区间。[内存明细](draw-memory.csv) 用固定空间加动态预留，再加粒子池增量，单位 B。

### 矩形直写

[计数](rectangle-counts.csv) 在五个场景各跑 240 帧。`calls` 是 CPU 追加矩形段的次数，`draws` 是实例化矩形的 GPU 批次。对同一场景逐帧核对记录与裁剪区间，`digest` 用于比较输出。`track` 的 `rstore` 与 `screen` 的 `main-vk-stream` 连接两轮的计数。计数与以下计时各自运行。

- [第一轮逐次测量](track-write-rounds.csv) 只改动画图片轨道。`rqueue16` 每 16 张暂存，`rmapped` 复制打包记录，`rstore` 逐字段直接写。Windows x64 MSVC Release，Vulkan 纹理数组，LP14，800×600，100 Hz，每次 360 帧去掉前 72 帧。6 轮覆盖三种方案所有先后排列。
- [第二轮汇总](rectangle-draw.csv) 和 [逐次记录](rectangle-rounds.csv) 推广到通用入口，每后端、每场景 7 轮，480 帧去掉前 96 帧。`main-vk-stream` 已有动画轨道直写，`rect0-legacy` 和 `rect0-gl` 是另外两条路径各自的起点。
- 两轮都在相同帧号的完整 60 帧窗口内比较，按测量时间在前后基线间插值，再取中位数。`draw` 只计 CPU 侧绘制，`total` 包括逻辑更新，排除等帧、呈现等待和回读。负变化表示耗时降低。

### 无尽换轮读写

基线是 `v6.0alpha5`（`a7d36364`），对照为该提交上的本地存档优化，随后落在 `e5efeae6`。两边使用相同的 MSVC x64 Release 计时点。Windows LP14，Vulkan，600p，960×600 离屏，先初始化图集和植物缓存。换轮回放取实战推进后的 DAT64 6.11，58,087 B，生存阶段 1,024，87 株植物，4 只僵尸。它和开局用的内置阵型快照处在不同时间点。

固定随机种子与两个墙钟统计值，回放真实读档、继续框和结算路径，重设最后一拍的换轮标记。每批先逐次核对输出，再按场景比较两版的 [输入与输出摘要](save-hashes.json)。[逐次记录](save-runs.csv) 的空项表示该次未测，时间单位为 ms。[汇总](save-metrics.csv) 取每组中位数、线性插值 P90 和 P95、最大值。降幅按两组中位数计算。

| 组 | 每版次数 | 计时边界 |
| --- | ---: | --- |
| `high_score` | 48 | 玩家从 1 旗刷新到 2,050 旗，目标关卡档预先移除。四批各 12 次，顺序为旧新、新旧、新旧、旧新 |
| `existing_score` | 10 | 已有 2,050 旗，目的文件存在 |
| `forced_join` | 24 | 结算后做一次选卡更新并等待两份文件完成。排除加载和绘制 |
| `manual` | 24 | 按手动回菜单顺序同步保存两份文件。排除菜单绘制与准备 |

`load` 包括还原与继续框，`decode` 是还原部分。`encode` 属于生成快照的时间。`transition` 到进入下一轮选卡，`first` 包含同一帧绘制提交，`nextMax` 是随后 31 帧中的最大工作耗时。`maxGap` 受主动等帧和系统调度影响。嵌套区间不能相加。

[后台发布时刻](save-publish-ns.csv) 来自单独的优化版采集，两种分数组各 48 轮。单位 ns，基准为换轮起点，取每轮 `max(level_end, user_end)`。与立即等待两份写入的测法分开统计。
