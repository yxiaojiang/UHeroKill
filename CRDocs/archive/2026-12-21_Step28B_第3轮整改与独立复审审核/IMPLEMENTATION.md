# Step 28B 实施与自测记录（IMPLEMENTATION）

> 基线提交 `d18f28d`（Step 28A）。本步 Review Tier 为 `L2`。执行者不得自行批准。

## 第 3 轮整改送审（2026-12-21｜Review Tier `L2`）

### 一、按剩余 S28B-R1-02、05、06、08 的整改

| 问题 | 整改 | 固化反例与验收 |
| --- | --- | --- |
| S28B-R1-02 | 响应转化改走 `ValidateResponsePrecheck`，不套用主动出牌时机与限次；决斗比对视为牌与白名单；零底牌要求实例绑定当前防具且具备 `EFF_ARMOR_JUDGE`；决斗多底牌一次批量移牌；防具判定成功计入独立防御次数。 | `HeroKill.S28B.ReviewR2.ResponseArmorConvertDuel`：诀别实例冒充防具拒绝、`EFF_NONE` 闪可转化、决斗拒绝视为摸牌、芦叶枪双底牌。 |
| S28B-R1-05 | 诀别只标记死亡，终局计数与清区统一交给 `AdvanceOrFinalizeDyingRound`。 | `HeroKill.S28B.ReviewR2.FarewellTerminalAndSheshenRecycle`：真人诀别后计数 1、无后续询问、不移牌；B426 拒绝转化药；已回复仍可被鸩杀打断。 |
| S28B-R1-06 | 舍身改走 `DrawCardsToSettlement`，复用摸牌回收洗牌，直接进入结算区。 | 同上：牌堆仅留 1 张时仍摸满 2 张，非法分配可重试，守恒且不误触强运。 |
| S28B-R1-08 | 补真实转化移除虎符、强运补第二闪、攻心濒死、五谷局守恒、狼牙锁目标、疏财真实批次、来源分类。全量套件继续重跑 28A。 | `HeroKill.S28B.ReviewR2.AcceptanceClassification`。 |

五个第 2 轮反例均已写入上述回归，不再依赖临时探针。

### 二、自测证据

| 门禁 | 自测结果与证据 |
| --- | --- |
| 静态红线 | `Tools/Scripts/StaticGuard.bat` 退出 0。末两行：`[静态红线] 扫描 204 个手写文件，最长 993 行（Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp）。` 与 `[静态红线] ERROR 0 / WARN 0 / INFO 37`。 |
| UE 编译 | `Tools/Scripts/BuildEditor.bat` 退出 0，未见编译警告。引擎 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS2022 MSVC 14.38.33130，WinSDK 10.0.19041.0。 |
| 无头回归 | `Tools/Scripts/RunHeadlessTests.bat` 退出 0。报告 [`AutomationReports/Run_20261221_155432_e49bfb/index.json`](../../../AutomationReports/Run_20261221_155432_e49bfb/index.json)：发现 164、成功 164、失败 0、未跑 0。含 10 项 `HeroKill.S28B.*`、既有 S24/S25/S28/S28A 与 `HeroKill.S19B.Fuzz.RandomActionsInvariant`。 |
| Git 检查 | 工作区与缓存区 `git diff --check` 退出 0。未跟踪外部文件 `Tools/bundle.py`、`Tools/HeroKill_Bundle.md` 不纳入本步。 |

### 三、验证边界

- 限本机 Windows Editor 无头与纯内存隔离夹具。未验 UI、正式 106 牌/39 英雄或发布包。
- 正式装备与完整英雄技能仍留给 Step 29；本轮狼牙棒以夹具锁定目标验证。
- 支付体力分类入口本步无独立生产技能，伤害/流失已由攻击杀、攻心与舍身断言区分。
- 执行者未自行批准。待第 3 轮 `L2` 独立复审。
