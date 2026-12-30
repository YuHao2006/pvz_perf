# Pickup 掉落物字段使用表

按当前代码中会影响模拟、绘制或交互的读取统计。所有类型共用同一布局。表内的「—」表示常规流程中没有该项有效状态，即使初始化、判空或存档时仍会访问该字段。枚举省略 `PICKUP_` 前缀，编号 0 为 `PICKUP_NONE`。

关卡掉落物按每页 512 槽存放，用自身槽号找主体动画，主体内联 6 个轨道索引。关卡提供战斗时钟，商店钻石另用视觉时钟与自有主体动画。原生字段和磁盘字段分别见 [Pickup.h](../pvzPerf/Lawn/Pickup.h) 与 [DAT64 v6.11](DAT-DAT64-CONVERSION.md)。

## 共用字段

| 用途 | 字段 | 实际使用 |
|---|---|---|
| 所属环境 | 调用方参数 | 关卡操作显式传入 `Board*` 和槽号。商店奖励允许空 Board |
| 身份与生命周期 | `mType`、`mIsBeingCollected` | 按类型分派并阻止重复领取。更新结束后由持有者解除引用并回收 |
| 位置和命中 | `mX`、`mY`、`mWidth`、`mHeight` | 本体直接保存浮点坐标与命中尺寸。绘制使用存活槽和阶段索引 |
| 运动 | `mPickupMotion`、`mVelocity`、`mGroundY`、`mHitGround` | 普通落地时定位并触发一次落地音效。银币和金币还按落地状态切换绘制。奖励散射不走落地判定，剩余小推车兑换的金币直接领取 |
| 绘制 | `mDrawPhase`、`mScale` | 绘制阶段参与命中优先级。可用植物卡直接按原尺寸绘制。其他类型通过贴图、附件或领取动画使用缩放 |
| 时间 | `mBirthTimeNs`、`mDisappearStartTimeNs`、`mFadeEndTimeNs` | 出生年龄、开始计算留场时间、淡出截止分别独立。下表列出各类型实际使用的计时 |
| 附件与箭头 | `mAttachments`、`mNeedsBouncyArrow`、`mHasBouncyArrow` | `SingleAttachment` 保存一个粒子簇槽号。待挂箭头与已经挂上分别记录。表中「奖励」含落地箭头，普通关卡的居中奖励还会挂拾取特效 |

## 各类型额外读取

速度 `mVelocity` 与领取起点 `mOrigin` 共用空间。可用卡可以放回，持有期间保留速度。距离 `mCollectionDistance`、卡片信息 `mCard`、礼盒槽号 `mGiftID` 共用另一段空间。下表只列常规路径实际读取的成员。「出生时间」为 `mBirthTimeNs`。另有一条运动规则适用于所有按 `PICKUP_MOTION_FROM_PRESENT` 生成的对象，出生 800 ms 后自动领取。表中「落地超时」包含超时后的淡出。

| 编号 | 类型 | 枚举 | 联合体 | 距离 | 出生时间 | 附件和箭头 | 计时用途 |
|---:|---|---|---|---|---|---|---|
| 1 | 银币 | `SILVER` | 宽屏投影用 `mOrigin` | 结算、缩放、透明度 | 吸金磁资格 | 动画＋首次教学箭头 | 落地超时 |
| 2 | 金币 | `GOLD` | 宽屏投影用 `mOrigin` | 结算、缩放、透明度 | 吸金磁资格 | 动画＋首次教学箭头 | 落地超时 |
| 3 | 钻石 | `DIAMOND` | 宽屏投影用 `mOrigin` | 结算、缩放、透明度 | 吸金磁资格 | 动画 | 落地超时 |
| 4 | 普通阳光 | `SUN` | — | 结算、缩放、透明度 | — | 动画 | 落地超时 |
| 5 | 小阳光 | `SMALLSUN` | — | 结算、缩放、透明度 | — | 动画 | 落地超时 |
| 6 | 大阳光 | `LARGESUN` | — | 结算、缩放、透明度 | — | 动画 | 落地超时 |
| 7 | 通关植物卡 | `FINAL_SEED_PACKET` | `mOrigin` | — | 奖励闪烁 | 奖励 | 居中飞行、放大 |
| 8 | 奖杯 | `TROPHY` | `mOrigin` | — | 奖励闪烁 | 奖励 | 居中飞行、放大 |
| 9 | 铲子 | `SHOVEL` | `mOrigin` | — | 奖励闪烁 | 奖励 | 居中飞行、放大 |
| 10 | 图鉴 | `ALMANAC` | `mOrigin` | — | 奖励闪烁 | 奖励 | 居中飞行、放大 |
| 11 | 车钥匙 | `CARKEYS` | `mOrigin` | — | 奖励闪烁 | 奖励 | 居中飞行、放大 |
| 12 | 花瓶 | `VASE` | `mOrigin` | — | 奖励闪烁 | 奖励 | 居中飞行、放大 |
| 13 | 水壶 | `WATERING_CAN` | `mOrigin` | — | 奖励闪烁 | 奖励 | 居中飞行、放大 |
| 14 | 魔法玉米卷 | `TACO` | `mOrigin` | — | 奖励闪烁 | 奖励 | 居中飞行、放大 |
| 15 | 僵尸来信 | `NOTE` | — | — | 奖励闪烁 | 奖励箭头 | 领取即请求淡出 |
| 16 | 可用植物卡 | `USABLE_SEED_PACKET` | `mCard.seed`、`mCard.timesDropped` | — | — | — | 落地超时、临期闪烁、放回 |
| 17 | 普通盆栽礼盒 | `PRESENT_PLANT` | `mGiftID` | — | — | — | 落地超时、领取后展示 2 秒再请求淡出 |
| 18 | 钱袋 | `AWARD_MONEY_BAG` | `mOrigin` | — | 奖励闪烁 | 奖励 | 居中飞行、放大，无尽奖励直接淡出 |
| 19 | 奖励盆栽礼盒 | `AWARD_PRESENT` | `mGiftID` | — | 奖励闪烁 | 奖励箭头 | 领取后展示 2 秒再请求淡出 |
| 20 | 钻石袋 | `AWARD_BAG_DIAMOND` | `mOrigin` | — | 奖励闪烁 | 奖励 | 居中飞行、放大，无尽奖励直接淡出 |
| 21 | 银向日葵奖杯 | `AWARD_SILVER_SUNFLOWER` | `mOrigin` | — | 奖励闪烁 | 奖励 | 居中飞行、放大 |
| 22 | 金向日葵奖杯 | `AWARD_GOLD_SUNFLOWER` | `mOrigin` | — | 奖励闪烁 | 奖励 | 居中飞行、放大 |
| 23 | 普通巧克力 | `CHOCOLATE` | — | — | — | — | 落地超时、领取即请求淡出 |
| 24 | 奖励巧克力 | `AWARD_CHOCOLATE` | — | — | 奖励闪烁 | 奖励箭头 | 领取即请求淡出 |
| 25 | 小游戏解锁礼盒 | `PRESENT_MINIGAMES` | — | 到达提示区 | — | 解锁箭头 | 等待提示结束 |
| 26 | 解谜解锁礼盒 | `PRESENT_PUZZLE_MODE` | — | 到达提示区 | — | 解锁箭头 | 等待提示结束 |
| 27 | 生存解锁礼盒 | `PRESENT_SURVIVAL_MODE` | — | 到达提示区 | — | 解锁箭头 | 等待提示结束 |

## 路径差异

- 领取时除盆栽和可用卡外都会写入 `mOrigin`。阳光和解锁礼盒按当前位置追踪目标。普通货币只在特定宽屏绘制路径读取起点。
- 通关植物卡由关卡编号推导种类。场上可用卡必须记住种类和放回次数。盆栽礼盒通过 16 位槽号访问单独的盆栽池。
- 退场动画会影响实际销毁时间。普通关卡奖励触发关卡淡出后，`UpdateFade` 会平移部分奖励的淡出截止时间。来信和无尽解谜奖励可自行淡出。
- 花瓶与生存解锁礼盒按现有类型分支列出，当前未找到直接生成它们的调用。

源码见 [Pickup.h](../pvzPerf/Lawn/Pickup.h)、[Pickup.cpp](../pvzPerf/Lawn/Pickup.cpp)、[Plant.cpp](../pvzPerf/Lawn/Plant.cpp) 和 [PoolRecords.h](../pvzPerf/Lawn/System/PoolRecords.h)。
