# 文档索引

主线实现按主题查阅。原版调查和各版发行说明分别有逐篇索引。旧构建的测量数据以当时的提交、硬件和测试范围为准。

[v6.0 安装、存档升级与更新内容](releases/v6.0.md)

## 性能优化

| 入口 | 内容 |
| --- | --- |
| [v4.0.13 以来的性能优化](performance/README.md) | 按原理整理查询、复用、存储布局、离线求值、特效、事件时间、绘制顺序、矩形提交和存档 |
| [实测交互页](performance/benchmarks.html) | 本地打开 HTML，切换四版 Windows 无尽逐波值、Adreno 750 分段、矩形提交次数和换轮分位数 |
| [样本、口径与复算](../Tests/evidence/performance-20261230/README.md) | 从逐秒、逐波、逐轮数据回算。涵盖性能试验和正式标签的区别 |
| [早期性能总账](perf-fix-ledger.md) | 原文与原始测量，含 1.0 微基准、3.2.4 和 4.0.13beta |
| [基准输入](../Tests/README.md) · [采集工具](../Tests/performance/README.md) | 准备无尽存档、选择计时边界、运行采样 |

## 运行时与玩法

| 文档 | 什么时候查 |
| --- | --- |
| [运行时](runtime.md) | 核对调度步长、时钟域、根运动和粒子更新 |
| [主动调整的原版行为](gameplay-differences.md) | 查主线与 1073 的玩法和画面差异、调整原因及原版证据 |
| [关卡存档](DAT-DAT64-CONVERSION.md) | 判断续关时读入、删除和拒绝的条件，查看 DAT64 v7 布局和换轮写入 |
| [弹体更新](research/projectile-update.md) | 按单遍执行顺序查各步访问的字段、同拍变化和历史对照 |
| [掉落物字段](pickup-fields.md) | 查各类 Pickup 在更新、收取和绘制中使用的字段 |
| [触控](touch-input.md) | 核对多触点、鼠标并用、拖放和模式分派 |

## 绘制与资源

| 文档 | 什么时候查 |
| --- | --- |
| [战场绘制顺序与全局排序退役](draw-order.md) | 查遮挡、分行绘制、前景层桶和剩余局部排序 |
| [GPU 提交](gpu-submission.md) | 查混合、合批、采样、后端同步和帧资源复用 |
| [泳池绘制](gpu-pool-production.md) | 核对水面波纹、焦散、裁剪和像素参照 |
| [裁剪与文字布局](clipping-and-text-layout.md) | 判断哪些裁剪有业务用途，如何测量文字 |
| [资源格式](resource-format.md) | 查编译产物、粒子定义、静态绑定和纹理所有权 |
| [场景图集 DSL](scene-atlas-dsl.md) | 编写 sheet、view 和图集定义 |
| [素材库与发行边界](ASSETS.md) | 准备本地素材、构建输入与可发行文件 |
| [对话框烘焙记录](main-dialog-baking-todo.md) | 查普通和高底座的九区适配、尺寸与像素验证 |
| [资源烘焙记录](main-hd-baking-20261118.md) | 追溯透明蒙版合并、泳池背景和商店后盖制作参数 |

## 平台、验证与维护

| 文档 | 什么时候查 |
| --- | --- |
| [Android](android-port.md) | 查移植边界、窗口、打包与存档目录 |
| [鸿蒙](harmonyos.md) | 构建原生库和着色器，使用 DevEco 打包 |
| [网页版](../tools/wasm/README.md) | 查 Wasm 构建、后端选择与本地运行流程 |
| [网页存档](web-save-storage.md) | 查 IndexedDB、云端同步和网页恢复路径 |
| [修复总账](fix-ledger.md) | 按根因查已解决的缺陷和回归条件 |
| [验证入口](validation.md) | 选择原生测试、图像回归及平台专项检查 |
| [主线与改版待办](main-backlog.md) | 查未实施项、外部工具依赖、验收环境和用户反馈 |
| [原版调查逐篇索引](research/README.md) | 查特定原版行为的证据、来源和适用边界 |
| [发行说明逐版索引](releases/README.md) | 查每版修改、兼容性及发布附件 |

## 历史核查和待办

这些清单保留当时的编号、结构体尺寸和试验条件，便于定位到原始判断。后续替代方案见[优化原理](performance/README.md)。

| 文档 | 查阅范围 |
| --- | --- |
| [95 版回迁清单](95-optimization-audit.tmp.md) | v5.0 前后 A1–A37 的查证、计时与取舍 |
| [碰撞与索敌核查](collision-index-audit.md) · [类型状态核对](actor-type-storage.md) | 当时的索敌条件、类型联合体及空间统计 |
| [Reanim 迁移记录](Reanim-退役待办.md) | 轨道绘制、外观、破盾局部计时 |
| [逻辑搜查记录](Perf-逻辑搜查.md) | B49–B106、历史基线和文件指纹 |
| [查询与更新待办](Perf-查询待办.md) | 保留未完成的复核项，含分阶段更新试验 |

## 仓库入口

| 文档 | 用途 |
| --- | --- |
| [项目说明](../README.md) · [贡献指南](../CONTRIBUTING.md) | 构建、配置、提交与许可 |
| [工具](../tools/README.md) · [效果文件](../effects/README.md) | 主机程序、打包脚本和后处理效果 |
| [测试目录](../Tests/README.md) · [性能采集](../Tests/performance/README.md) | 测试套件和基准入口 |
| [参考数据](../Tests/reference/README.md) · [1073 资源](../Tests/reference/legacy1073-resources/README.md) | 对照来源和精简资源范围 |
| [微基准](../Tests/reference/microbenchmarks/README.md) · [绘制分组](../Tests/reference/render-groups/README.md) | 历史测量输入及绘制分组对照 |
| [性能视频](../media/performance-video/README.md) · [动态画面](../media/performance-video/motion/README.md) | 演示素材与制作流程 |
