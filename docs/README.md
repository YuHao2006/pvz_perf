# 文档索引

主线实现按主题查阅。原版调查和各版发行说明分别有逐篇索引。旧构建的测量数据以当时的提交、硬件和测试范围为准。

## 运行时与玩法

| 文档 | 什么时候查 |
| --- | --- |
| [运行时](runtime.md) | 核对调度步长、时钟域、根运动和粒子更新 |
| [关卡存档](DAT-DAT64-CONVERSION.md) | 判断续关时读入、删除和拒绝的条件，查看 DAT64 v6.2 布局 |
| [碰撞与索敌](collision-index-audit.md) | 按植物、僵尸和弹体查找候选来源、碰撞框与例外 |
| [植物和僵尸专属状态](actor-type-storage.md) | 核对类型联合体使用范围，追溯迁移时的结构体布局 |
| [掉落物字段](pickup-fields.md) | 查各类 Pickup 在更新、收取和绘制中使用的字段 |
| [触控](touch-input.md) | 核对多触点、鼠标并用、拖放和模式分派 |

## 绘制与资源

| 文档 | 什么时候查 |
| --- | --- |
| [战场绘制顺序与全局排序退役](draw-order.md) | 查遮挡、绘制阶段、索引遍历、延迟绘制栈和剩余局部排序 |
| [GPU 提交](gpu-submission.md) | 查混合、合批、采样、后端同步和帧资源复用 |
| [泳池绘制](gpu-pool-production.md) | 核对水面波纹、焦散、裁剪和像素参照 |
| [裁剪与文字布局](clipping-and-text-layout.md) | 判断哪些裁剪有业务用途，如何测量文字 |
| [资源格式](resource-format.md) | 查编译产物、粒子定义、静态绑定和纹理所有权 |
| [场景图集 DSL](scene-atlas-dsl.md) | 编写 sheet、view 和图集定义 |
| [素材库与发行边界](ASSETS.md) | 准备本地素材、构建输入与可发行文件 |
| [仓库图片规则](repository-artwork-policy.md) | 判断哪些美术文件可进入源码仓库 |
| [对话框烘焙记录](main-dialog-baking-todo.md) | 查普通和高底座的九区适配、尺寸与像素验证 |
| [资源烘焙记录](main-hd-baking-20261118.md) | 追溯透明蒙版合并、泳池背景和商店后盖制作参数 |

## 平台、验证与维护

| 文档 | 什么时候查 |
| --- | --- |
| [Android](android-port.md) | 查移植边界、窗口、打包与存档目录 |
| [鸿蒙](harmonyos.md) | 构建原生库和着色器，使用 DevEco 打包 |
| [网页版](../tools/wasm/README.md) | 查 Wasm 构建、后端选择与本地运行流程 |
| [网页存档](web-save-storage.md) | 查 IndexedDB、云端同步和网页恢复路径 |
| [性能总账](perf-fix-ledger.md) | 查优化依据、历史对照与测试条件 |
| [修复总账](fix-ledger.md) | 按根因查已解决的缺陷和回归条件 |
| [验证入口](validation.md) | 选择原生测试、图像回归及平台专项检查 |
| [主线待办](main-backlog.md) | 跟踪用户反馈、待验收和暂缓项目 |
| [改版待办](mod-port-todo.md) | 查跨项目迁移、旧原型和外部工具依赖 |
| [原版调查逐篇索引](research/README.md) | 查特定原版行为的证据、来源和适用边界 |
| [发行说明逐版索引](releases/README.md) | 查每版修改、兼容性及发布附件 |

## 仓库入口

| 文档 | 用途 |
| --- | --- |
| [项目说明](../README.md) · [贡献指南](../CONTRIBUTING.md) | 构建、配置、提交与许可 |
| [工具](../tools/README.md) · [效果文件](../effects/README.md) | 主机程序、打包脚本和后处理效果 |
| [测试目录](../Tests/README.md) · [性能采集](../Tests/performance/README.md) | 测试套件和基准入口 |
| [参考数据](../Tests/reference/README.md) · [1073 资源](../Tests/reference/legacy1073-resources/README.md) | 对照来源和精简资源范围 |
| [微基准](../Tests/reference/microbenchmarks/README.md) · [绘制分组](../Tests/reference/render-groups/README.md) | 历史测量输入及绘制分组对照 |
| [性能视频](../media/performance-video/README.md) · [动态画面](../media/performance-video/motion/README.md) | 演示素材与制作流程 |
