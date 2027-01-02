# pvz_perf

基于 [PvZ-Portable](https://github.com/wszqkzqk/PvZ-Portable) 修改，继续优化《植物大战僵尸》的 CPU 热路径、资源装载、图形提交和跨平台输入。游戏行为以零售 1073 为主要核对依据。

[v6.0.8 更新说明（需同步更新素材包）](docs/releases/v6.0.8.md) · [下载 v6.0.8 安装包和工具](https://github.com/YuHao2006/pvz_perf/releases/tag/v6.0.8) · [v4.0.13 以来的性能优化](docs/performance/README.md) · [文档索引](docs/README.md)

## 图片素材与版权说明

为降低因未经授权分发游戏图片而被认定侵权或收到版权下架通知的风险，本仓库已从**所有公开分支、标签及其 Git 历史中移除 PvZ 图片素材**，包括原版、重植版、AI 修复图、母图和审核截图。图片目录仅保留 `.gitkeep`，素材只在开发者本地保存，不随源码仓库分发。

资源定义、图集布局缓存，以及资源编译器生成的 C++／头文件继续保留。重新编译资源时，需要自行提供有权使用的本地素材；直接克隆仓库并不包含完整游戏图片。详细规则见[仓库素材管理规则](docs/ASSETS.md)。

这项清理针对 Git 源码仓库及其历史。GitHub Release 提供无内置游戏资源的程序包。网盘完整运行包包含游戏资源。

上述清理用于减少素材分发风险，不表示已取得游戏素材授权，也不保证排除所有版权争议；游戏名称、角色及素材的权利仍归各自权利人。

版本号采用三段规则：**第一个数表示破坏性更新，第二个数表示功能更新，第三个数表示 bug 修复**。兼容性以各版发行说明为准。

## 下载与运行

默认的 x86-64 原生构建要求 CPU 和操作系统支持 AVX。为旧机器编译时，可在 CMake 配置阶段传入 `-DPVZ_ENABLE_AVX=OFF`。

| 平台 | 运行方式 |
| --- | --- |
| Windows | x64／ARM64，双击 `play.exe` 自动选择 Vulkan 1.3、1.0。x64 还支持 OpenGL 3.3。ARM64 需要 Windows 11。 |
| Linux | x64／ARM64，X11，Vulkan 1.3 或 1.0。打开 `play.desktop` 或运行 `sh play.sh`。 |
| macOS | Apple Silicon，使用 Metal。解压后打开 `pvz_perf.app`。 |
| iOS | ARM64，使用 Metal。IPA 需适合目标设备的侧载签名。 |
| Android | 一个 APK 同时支持 `arm64-v8a` 和 `x86_64`。启动器可选择 Vulkan 1.0 或 1.3，并提供存档工具。 |
| 鸿蒙与网页 | 源码提供相应构建入口。网页支持 WebGPU 和 WebGL 2。 |

GitHub 下载的程序需要另配 v6.0 的 `main.pak64`。可选 600p、1200p 或 2400p。Windows 和 Linux 将资源包放到启动器旁边，macOS 放在复制到可写目录的 `pvz_perf.app` 旁边，移动端通过启动器导入。资源包直接使用，无需解压。

离线工具包 `pvz-perf-6.0.8-save-tools.zip` 提供原版转换器和 v7 布阵编辑器。打开 `save-converter.html` 导入关卡，打开 `save-editor-offline.html` 编辑阵型和导出存档。

**v6.0 使用 DAT64 v7。请在升级前备份。** 续关时会删除识别为旧格式的关卡快照，包括 v5.0 的 DAT64 v6.2 无尽对局。玩家列表 `users.dat` 和既有 PVZUSR64 v13 玩家进度可以沿用。转换器只从原版 1073 单向导入关卡。[存档协议](docs/DAT-DAT64-CONVERSION.md) · [v6.0 更新说明](docs/releases/v6.0.md)

## 设置与存档

- Windows 和 Linux 启动器默认使用启动器旁的 `data/`，也支持 `PVZ_APPDATA_DIR`。
- Android：通常为 `Android/media/com.openpvz.perf/`，无需额外存储权限。
- 网页：当前网站来源的 IndexedDB，游戏虚拟目录 `/persist/development-v331/`；不是系统文件夹。设置页部分选项和自定义阵型列表另存 localStorage。不同浏览器／网站不共享，清除网站数据会删除进度；可在“自定义无尽”中导出 DAT64。
- Linux 直接运行可执行文件时，按 `PVZ_APPDATA_DIR` 或 XDG 目录查找。详见[资产与运行边界](docs/ASSETS.md)。

`settings.json` 首次创建时自动跟随刷新率；Windows 默认桌面 UI，Android 默认横板 UI。已有配置保留，目标帧率最低 30。横板 UI 在画幅不足时回退桌面布局。音量按滑条值保存并钳制在 0～100。退出时通过游戏菜单保存，安装覆盖或强退不会替未保存的关卡回写进度。

`settings.json` 可设置 `"unlockAllLevels": true`，临时开放全部已实现的小游戏、解谜、生存关卡，并在小游戏选择页显示 Limbo 入口；默认为 `false`。修改后重启生效，不修改用户进度；改回 `false` 后恢复按用户存档解锁。未实现的“自制关卡”占位始终隐藏。

Android HDR 当前禁用，设置项保留但不可启用；Win7 使用 SDR。桌面缩放配置由 `scale.json` 管理，各后端支持范围见[GPU 提交](docs/gpu-submission.md)。

## 性能与实现

Windows 无尽实战使用同一份 1073 阵型起点。以下两次运行均为 600p、Vulkan、SDR，绑定逻辑处理器 14，目标 240 FPS。

| 程序 | 绘制 FPS | CPU 时间／绘制帧 |
| --- | ---: | ---: |
| v6.0alpha5（`a7d36364`） | **239.941** | **2.582 ms** |
| 普通版 4.0.13beta，Vulkan 1.3 | 213.427 | 4.153 ms |

首尾两次实战的每帧进程 CPU 时间相差 37.8%。操作、出怪和系统负载随局变化。4.0.13beta 为实测构建，代码梳理从正式标签 v4.0.13 开始。换轮存档优化发生在 alpha5 之后。[优化原理与实测范围](docs/performance/README.md) · [逐波交互页](docs/performance/benchmarks.html) · [原始数据](Tests/evidence/performance-20261230/README.md)

早期的两组运行另有各自的帧率上限和设置。[早期性能总账](docs/perf-fix-ledger.md)

| 历史程序 | 绘制 FPS | CPU 时间／绘制帧 |
| --- | ---: | ---: |
| v3.2.4 对应构建，Vulkan | 196.736 | 4.552 ms |
| 原版 1073，100 Hz 逻辑 | 43.951 | 20.676 ms |

战场按格、行与前景层绘制。植物和僵尸可用自身槽号取得主体动画。普通图片、动画图片轨道和粒子共享 64 B 矩形直写路径，时间和布局细节见[运行时](docs/runtime.md)及 [GPU 提交](docs/gpu-submission.md)。

## 构建入口

正式配置使用 Release／LTO；`out/`、本机依赖、个人存档和临时日志不进入源码仓库。

| 目标 | 入口 |
| --- | --- |
| Windows Vulkan | CMake：`PVZ_RENDER_BACKEND=VULKAN`，输出 `out/x64-win32-vulkan/Release/` |
| Windows 7 OpenGL | `tools/build-win7-opengl.ps1` |
| Windows DX12 | `tools/build-d3d12-game.ps1` |
| Windows 7 DX9 | `tools/build-win7-opengl.ps1 -RenderBackend D3D9` |
| Android | NDK 原生构建后用 `tools/build-android-apk.ps1 -BuildDirectory <tree> -Sign` 打包，详见[Android](docs/android-port.md) |
| Linux Vulkan 源码目标 | `sh tools/build-linux-game.sh x11` 或 `wayland` |
| 鸿蒙 | 根目录 CMake 和 DevEco Studio，详见[鸿蒙构建](docs/harmonyos.md) |
| 网页版（WebGPU／WebGL 2） | `tools/build-web-toy.ps1`；[构建与本地运行说明](tools/wasm/README.md) |

Android 不需要安装 Android Studio；可使用命令行 SDK、NDK、JDK、CMake 和 Ninja。兼容包使用 `PVZ_VULKAN_LEGACY=ON`，必须配套 Android API 24 原生构建；现代包与兼容包不得交叉混用 `.so`、PAK 和 shader。

资源入口为 `assets/definitions/ResourceBuild.pvzbuild`。图集已完成布局缓存位于 `assets/definitions/atlas-cache/`；未证明最优的限时排布如实记录。资源构建链和存档转换器的源码迁至独立开源仓库 [PvzDevTools](https://github.com/YuHao2006/PvzDevTools)，本仓库只附带 `tools/bin/windows-x64/` 中的预编译工具。主 CMake 直接运行 C++ 工具，不通过 Python 构建资源；其他主机可自行构建工具并设置 `PVZ_DEVTOOLS_BIN_DIR`。测试与性能采集脚本继续保留，性能采集位于 `Tests/performance/`。源码构建不要求相邻的原版安装目录。

## 文档与贡献

- [文档索引](docs/README.md)：现行机制和平台说明。
- [新一期性能优化](docs/performance/README.md)与[早期性能总账](docs/perf-fix-ledger.md)按原理收录机制、基准与复现范围。
- [原版调查](docs/research/README.md)：1073、Windows Phone、Free 与资源证据。
- [验证说明](docs/validation.md)、[无尽基准](Tests/README.md)、[性能工具](Tests/performance/README.md)。
- [资产与许可边界](docs/ASSETS.md)、[参与开发](CONTRIBUTING.md)。

调查报告不替代当前代码，历史测试不替代新版本验收。临时排障、候选优化和未验证结论不进入公开机制文档。

This product includes portions of the PopCap Games Framework, (c) 2005-2009 PopCap Games, Inc. All rights reserved.
框架许可见 [PopCap Framework License](pvzPerf/SexyAppFramework/PopCap%20Framework%20License.txt)。游戏素材、依赖和外部效果保留各自权利与许可；根目录 LICENSE 不代替它们。
