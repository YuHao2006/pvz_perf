pvz_perf 6.0 存档工具

存档转换器
双击 save-converter.html 可离线使用。原版 1.2.0.1073 的 game<ID>_<模式>.dat 单向导入 DAT64 v7，粒子效果会清空。原版与 PVZUSR64 v13 的玩家资料支持双向转换，users.dat 用户列表直接沿用。

布阵工具
解压后使用新版 Edge 或 Chrome 打开 save-editor-offline.html。选择用户、场景和阵型，在布阵页生成关卡后，从 DAT64 页导出存档。
浏览器会把进度保存在当前配置的 IndexedDB 中。关闭游戏后，把导出的文件放进目标玩家的存档目录，核对用户名编号和关卡模式。覆盖文件前请留好副本。
通过本地服务器使用模块版时，请把目录里的 JS 文件放在 save-editor.html 旁边。
