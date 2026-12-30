# Perf 类型状态核对

> 表中尺寸来自分页和同槽动画改造前。当前字段归属和容量见[对象布局](performance/README.md#layout)、[Plant.h](../pvzPerf/Lawn/Plant.h) 与 [Zombie.h](../pvzPerf/Lawn/Zombie.h)。

按 Plant 初始化的 53 个种子槽和 Zombie 初始化的 34 个类型槽列出联合体成员。表内的“无”表示该类型使用公共状态即可。形态切换时以当前实际类型为准。僵尸图鉴缓存别名、卡片按钮和枚举哨兵不占独立玩法槽。

## Windows x64 历史布局（池元数据拆分前）

| 对象 | 本体 | 每槽 | 池容量 | 本轮固定空间节省 |
|---|---:|---:|---:|---:|
| Plant | 256 B | 264 B | 256 | 34 KiB |
| Zombie | 448 B | 456 B | 1024 | 144 KiB |

仅重排字段使 Plant 每槽从 288 B 降到 264 B，Zombie 从 488 B 降到 456 B，共回收 38 KiB。两种池槽均包含 4 B 槽 ID 和 4 B 尾部对齐。

Plant 的联合体从偏移 72 到 95，占 24 B，最大成员是保龄球状态。磁铁指针和吸附起点合计 16 B。临时内联单件的布局实测会将联合体扩至 40 B，每槽变为 280 B，满池多占 4 KiB。Zombie 的联合体从偏移 200 到 215，占 16 B，最大成员是四个跟随者 ID。

每只僵王另用 96 B。磁力菇和吸金磁分别另用 28 B 和 140 B，动态分配器开销另计。固定空间节省按改前每槽 400 B、600 B 计算。

退役了植物旧矩形、序列帧计时与帧号、僵尸旧粒子偏移、上一帧号及飞行最大生命值。自定义头像的随机选择只保留在初始化栈上。

## 植物

共同使用的字段包括对象定位、生命、动作和计时、动画主体与眨眼、睡眠状态、关卡交互及花园状态。发射周期可动态调整。射手分类从植物定义读取。保留初始化时原序列帧随机数调用，以维持后续随机序列。

| ID | 类型 | 枚举 | 专属状态 |
|---:|---|---|---|
| 0 | 豌豆射手 | SEED_PEASHOOTER | 豌豆头动画 1 个 |
| 1 | 向日葵 | SEED_SUNFLOWER | 无 |
| 2 | 樱桃炸弹 | SEED_CHERRYBOMB | 无 |
| 3 | 坚果 | SEED_WALLNUT | 保龄球根运动、换行到达时间 |
| 4 | 土豆雷 | SEED_POTATOMINE | 引信灯动画 |
| 5 | 寒冰射手 | SEED_SNOWPEA | 豌豆头动画 1 个 |
| 6 | 大嘴花 | SEED_CHOMPER | 无 |
| 7 | 双发射手 | SEED_REPEATER | 豌豆头动画 1 个 |
| 8 | 小喷菇 | SEED_PUFFSHROOM | 无 |
| 9 | 阳光菇 | SEED_SUNSHROOM | 无 |
| 10 | 大喷菇 | SEED_FUMESHROOM | 无 |
| 11 | 墓碑吞噬者 | SEED_GRAVEBUSTER | 无 |
| 12 | 魅惑菇 | SEED_HYPNOSHROOM | 无 |
| 13 | 胆小菇 | SEED_SCAREDYSHROOM | 无 |
| 14 | 寒冰菇 | SEED_ICESHROOM | 无 |
| 15 | 毁灭菇 | SEED_DOOMSHROOM | 无 |
| 16 | 睡莲 | SEED_LILYPAD | 无 |
| 17 | 倭瓜 | SEED_SQUASH | 目标 ID、目标 X、起始行 |
| 18 | 三线射手 | SEED_THREEPEATER | 豌豆头动画 3 个 |
| 19 | 缠绕水草 | SEED_TANGLEKELP | 被抓目标 ID |
| 20 | 火爆辣椒 | SEED_JALAPENO | 无 |
| 21 | 地刺 | SEED_SPIKEWEED | 无 |
| 22 | 火炬树桩 | SEED_TORCHWOOD | 无 |
| 23 | 高坚果 | SEED_TALLNUT | 无 |
| 24 | 海蘑菇 | SEED_SEASHROOM | 无 |
| 25 | 路灯花 | SEED_PLANTERN | 无 |
| 26 | 仙人掌 | SEED_CACTUS | 无 |
| 27 | 三叶草 | SEED_BLOVER | 无 |
| 28 | 裂荚射手 | SEED_SPLITPEA | 豌豆头动画 2 个 |
| 29 | 杨桃 | SEED_STARFRUIT | 无 |
| 30 | 南瓜 | SEED_PUMPKINSHELL | 无 |
| 31 | 磁力菇 | SEED_MAGNETSHROOM | 磁吸起点时间和 1 个外置物件 |
| 32 | 卷心菜投手 | SEED_CABBAGEPULT | 无 |
| 33 | 花盆 | SEED_FLOWERPOT | 无 |
| 34 | 玉米投手 | SEED_KERNELPULT | 无 |
| 35 | 咖啡豆 | SEED_INSTANT_COFFEE | 无 |
| 36 | 大蒜 | SEED_GARLIC | 无 |
| 37 | 叶子保护伞 | SEED_UMBRELLA | 无 |
| 38 | 金盏花 | SEED_MARIGOLD | 无 |
| 39 | 西瓜投手 | SEED_MELONPULT | 无 |
| 40 | 机枪射手 | SEED_GATLINGPEA | 豌豆头动画 1 个 |
| 41 | 双子向日葵 | SEED_TWINSUNFLOWER | 无 |
| 42 | 忧郁菇 | SEED_GLOOMSHROOM | 无 |
| 43 | 香蒲 | SEED_CATTAIL | 无 |
| 44 | 冰西瓜 | SEED_WINTERMELON | 无 |
| 45 | 吸金磁 | SEED_GOLD_MAGNET | 磁吸起点时间和 5 个外置物件 |
| 46 | 地刺王 | SEED_SPIKEROCK | 无 |
| 47 | 玉米炮 | SEED_COBCANNON | 落点 X、Y |
| 48 | 模仿者 | SEED_IMITATER | 变身后按新类型重建 |
| 49 | 爆炸坚果 | SEED_EXPLODE_O_NUT | 保龄球根运动、换行到达时间 |
| 50 | 巨型坚果 | SEED_GIANT_WALLNUT | 保龄球根运动、换行到达时间 |
| 51 | 幼苗 | SEED_SPROUT | 无 |
| 52 | 反向双发射手 | SEED_LEFTPEATER | 豌豆头动画 1 个 |

## 僵尸

攻击与受击框、受伤和控制状态、位移、时钟、主体动画和对象关联跨类型使用。召唤计时也用于舞王、投篮车、僵王和水族馆，能和跟随者等状态同时生效。头盔与盾牌最大耐久参与损伤分级。缠绕标记从活海草的有效目标 ID 恢复。

| ID | 类型 | 枚举 | 专属状态 |
|---:|---|---|---|
| 0 | 普通 | ZOMBIE_NORMAL | 无 |
| 1 | 旗帜 | ZOMBIE_FLAG | 旗帜动画 |
| 2 | 路障 | ZOMBIE_TRAFFIC_CONE | 无 |
| 3 | 撑杆 | ZOMBIE_POLEVAULTER | 无 |
| 4 | 铁桶 | ZOMBIE_PAIL | 无 |
| 5 | 读报 | ZOMBIE_NEWSPAPER | 无 |
| 6 | 铁栅门 | ZOMBIE_DOOR | 无 |
| 7 | 橄榄球 | ZOMBIE_FOOTBALL | 无 |
| 8 | 舞王 | ZOMBIE_DANCER | 伴舞 ID 数组 |
| 9 | 伴舞 | ZOMBIE_BACKUP_DANCER | 无 |
| 10 | 鸭子救生圈 | ZOMBIE_DUCKY_TUBE | 无 |
| 11 | 潜水 | ZOMBIE_SNORKEL | 无 |
| 12 | 冰车 | ZOMBIE_ZAMBONI | 爆胎状态 |
| 13 | 雪橇小队 | ZOMBIE_BOBSLED | 队员 ID 数组 |
| 14 | 海豚骑士 | ZOMBIE_DOLPHIN_RIDER | 无 |
| 15 | 玩偶匣 | ZOMBIE_JACK_IN_THE_BOX | 无 |
| 16 | 气球 | ZOMBIE_BALLOON | 无 |
| 17 | 矿工 | ZOMBIE_DIGGER | 无 |
| 18 | 跳跳 | ZOMBIE_POGO | 无 |
| 19 | 雪人 | ZOMBIE_YETI | 无 |
| 20 | 蹦极 | ZOMBIE_BUNGEE | 目标列、目标植物、伞叶命中和绘制阶段 |
| 21 | 扶梯 | ZOMBIE_LADDER | 无 |
| 22 | 投篮车 | ZOMBIE_CATAPULT | 爆胎状态 |
| 23 | 巨人 | ZOMBIE_GARGANTUAR | 无 |
| 24 | 小鬼 | ZOMBIE_IMP | 无 |
| 25 | 僵王 | ZOMBIE_BOSS | 独立僵王对象，含驾驶员、攻击计时、蹦极队列、目标行列、冰火球 |
| 26 | 豌豆头 | ZOMBIE_PEA_HEAD | 植物头动画 |
| 27 | 坚果头 | ZOMBIE_WALLNUT_HEAD | 植物头动画 |
| 28 | 辣椒头 | ZOMBIE_JALAPENO_HEAD | 植物头动画 |
| 29 | 机枪头 | ZOMBIE_GATLING_HEAD | 植物头动画 |
| 30 | 倭瓜头 | ZOMBIE_SQUASH_HEAD | 植物头动画 |
| 31 | 高坚果头 | ZOMBIE_TALLNUT_HEAD | 植物头动画 |
| 32 | 红眼巨人 | ZOMBIE_REDEYE_GARGANTUAR | 无 |
| 33 | 自定义头像旗帜 | ZOMBIE_ZOMBATAR | 旗帜和自定义头像动画 |

## 格索引与存档

保龄球在每次根运动采样后以坚果中心更新列号。跨行时从当前列迁移，草坪外坐标限制在首末列。撑杆查询先按攻击范围筛选占用格，再按实际矩形和原槽号确定目标。保龄球绘制继续使用独立的行内位置顺序。

本表记录类型联合体迁移时的布局。后续磁吸物件已改用连续池，僵王专属状态由棋盘管理。现行磁吸 ID、僵王状态和读档规则见[存档协议](DAT-DAT64-CONVERSION.md)。

## 磁吸状态迁移

原型 `914ee05b` 使用外置指针。主线从 DAT64 v6.1 起用独立池保存磁吸物件与礼盒盆栽，植物和掉落物用 32 位槽号关联各自的物件。当前 `Plant::MagnetState` 保存池指针、吸附起点和区间 ID，使用 24 B 联合体。磁吸池容量为 128。磁力菇申请单槽，优先复用最低空位。吸金磁空闲时无需预留，开始吸取时从水位末尾连续申请五槽，最后一枚钱币到账后逐槽释放。尾部不足五槽时，钱币留在场上，等待后续吸取。

## 僵尸局部碰撞框

`mZombieRect` 和 `mZombieAttackRect` 分别表示相对僵尸原点的受击框和攻击框。当前每只僵尸保存两个 32 位 `Rect`，共 32 B。[初始化和状态切换](../pvzPerf/Lawn/Zombie.cpp) 使用 12 种受击框常量与 13 种攻击框常量。下表按 `(x, y, 宽, 高)` 记录运行中的变化。

| 触发条件 | 写入实例的局部框 |
| --- | --- |
| 撑杆跳跃结束 | 攻击框改为 `(50, 0, 20, 115)`。起跳前普通关和坚果保龄球的攻击宽度分别为 70 和 270 |
| 海豚骑士进入骑行 | 攻击框改为 `(-29, 0, 70, 115)` |
| 海豚跳跃结束 | 攻击框改为 `(30, 0, 30, 115)`，受击框改为 `(20, 0, 42, 115)` |
| 跳跳杆断裂 | 受击框改为 `(36, 17, 42, 115)`，攻击框改为 `(20, 17, 50, 115)` |
| 雪橇撞毁 | 受击框恢复为 `(36, 0, 42, 115)`。滑行时领队的宽框与队员不同 |

`GetHorizontalAttackRect` 在撑杆和海豚腾空时临时选择 `(-40, 0, 100, 115)`。反向行走的镜像、世界坐标平移、身体高度和裁剪都在副本上计算。[关卡存档](DAT-DAT64-CONVERSION.md) 保存两份局部框。

### 哪些信息能按需还原

普通出生配置可由类型表给出。单靠类型与当前阶段不能还原全部实例。撑杆正常落地时写入宽 20 的攻击框，但 `UpdateZombiePolevaulter` 在我是僵尸模式碰到脑子、`WalkIntoHouse` 从持杆状态进家时都能直接进入同一跳后阶段，沿用原框。海豚骑士从骑行走出泳池会回到初始步行阶段，同时保留骑行攻击框。雪橇滑行还要区分领队和队员。读档也可直接恢复两个局部框。

[植物受击框](../pvzPerf/Lawn/Plant.h) 与[攻击框](../pvzPerf/Lawn/Plant.cpp) 已按需计算。普通植物对象为 80×80，南瓜壳为 120×80，玉米炮的受击宽度单独取 140。攻击框还取决于关卡模式、主副武器与当前位置。共享基类的宽高还用于定位、特效和索敌，当前由通用对象记录保存。

### 16 位原型测量（已停止）

本地原型 `82de7fef` 只缩小两个局部框的四个分量，世界坐标运算继续用 32 位。保留当前宽度以方便改版扩展。此实验与[僵尸格索引退役](collision-index-audit.md)独立。

2026-12-13，Perf Windows x64 实编。Zombie 从 592 B 降至 576 B，DataArray 槽从 600 B 降至 584 B。1024 槽共节省 16 KiB。LPE15 混合移动与索敌微基准中，16 个场景耗时变化为 −2.1% 至 +4.4%。主要收益是内存。
