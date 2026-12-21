# Step 28B 实施与自测记录（IMPLEMENTATION）

> 基线提交 `d18f28d`（Step 28A）。本步 Review Tier 为 `L2`。执行者不得自行批准。

## 第 1 轮送审（2026-12-21｜Review Tier `L2`）

### 一、改动范围

- 统一响应：`FHeroKillResponse` 增加有序 `0..N` 底牌、来源实例、使用方式、多目标与自选顺序字段。旧 `EntityCardId` 适配为一张底牌，双重声明拒绝。预检与续体消费规范化载荷。
- 支付前只读预检：新增 `HeroKillPaymentPrecheck`。模拟排除拟移走的手牌/装备后重核距离、攻击范围、出杀次数；禁弃自身装备；失败零变更可重试。转化预检接入该路径，并保留辅印攻击范围增量。
- 整批移牌：对局级 `MoveCardsWithEquipment` 在成功批次后按持有者记录空手事实。正常弃牌阶段、死亡清区、睿德换牌、疏财送空排除强运。持有 `EFF_HAND_EMPTY_DRAW` 的座位按批次摸 2。
- 濒死专属：按技能处理器识别诀别、谪仙、鸩杀，不硬编码正式英雄 ID。鸩杀只收原生实体药，拒绝转化，保留原伤害来源。
- 选择与取消：同人同级且定义不同的可选技先发自选顺序窗口。`Decline` 只放弃本项；`Cancel` 关闭本人本次机会剩余可选项。请求携带两种操作的不同后果说明。
- 观察者视图：新增独立编译单元，按观察者过滤手牌、拼点揭示、攻心猜测与舍身分配。五谷亮牌池仍走既有公开池。
- 有效花色：按持有者计算，不改原始牌面。
- 测试：新增 3 项 `HeroKill.S28B.*`。未删改或放宽 S12～S25 旧断言。

### 二、自测证据

| 门禁 | 自测结果与证据 |
| --- | --- |
| 静态红线 | `Tools/Scripts/StaticGuard.bat` 退出 0。末两行：`[静态红线] 扫描 202 个手写文件，最长 993 行（Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp）。` 与 `[静态红线] ERROR 0 / WARN 0 / INFO 38`。 |
| UE 编译 | `Tools/Scripts/BuildEditor.bat` 退出 0。引擎 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS2022 MSVC 14.38.33130，WinSDK 10.0.19041.0。 |
| 无头回归 | `Tools/Scripts/RunHeadlessTests.bat` 退出 0。报告 [`AutomationReports/Run_20261221_151353_d73dd8/index.json`](../../../AutomationReports/Run_20261221_151353_d73dd8/index.json)：发现 157、成功 157、失败 0、未跑 0。含 3 项 `HeroKill.S28B.*`、既有 `HeroKill.S28.*` / `HeroKill.S28A.*` 与 `HeroKill.S19B.Fuzz.RandomActionsInvariant`。 |
| Git 检查 | `git diff --check` 退出 0。未跟踪外部文件 `Tools/bundle.py`、`Tools/HeroKill_Bundle.md` 不纳入本步。 |
| 中文注释 | 新增与改动的手写源码注释为中文。 |

### 三、验证边界与停审

- 限本机 Windows Editor 无头与纯内存隔离夹具。未验 UI 对局、正式 106 牌/39 英雄或发布包。
- 虎符、博浪锤、狼牙棒、芦叶枪以夹具装备效果表达，正式 17 件装备留给 Step 29。
- 五谷沿用 28A 公开亮牌池；本步观察者用例覆盖拼点、攻心、舍身与他人手牌脱敏。
- 同名同级独立实例仍走稳定排序，避免改写 S24 双主槽确认路径；不同定义的同级可选技才进入自选顺序窗口。
- 执行者未自行批准。待第 1 轮 `L2` 独立审核。
