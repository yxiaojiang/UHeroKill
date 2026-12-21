# Step 28B 实施与自测记录（IMPLEMENTATION）

> 基线提交 `d18f28d`（Step 28A）。本步 Review Tier 为 `L2`。执行者不得自行批准。

## 第 5 轮整改送审（2026-12-21｜Review Tier `L2`）

第 2 轮记录已归档至 [`archive/2026-12-21_Step28B_第2轮整改与独立复审审核/`](../2026-12-21_Step28B_第2轮整改与独立复审审核/INDEX.md)。

### 一、按剩余 S28B-R1-02、08 的整改

| 问题 | 整改 | 固化反例与验收 |
| --- | --- | --- |
| S28B-R1-02 | 完成一闪进入下一独立防御机会时复位 `bArmorJudgeConsumedThisOpportunity`；失败、取消或无牌后恢复当前机会仍禁止重判。 | `HeroKill.S28B.ReviewR4.ArmorIndependentDodgeOpportunity`：双判成功；失败后实体闪再进入第二次判定。 |
| S28B-R1-08 | 支付体力须保留至少 1 点，成功后清空意图。妙计只给使用者，并在锦囊结算前触发。仿用须有本回合主动记录，消费新底牌、意图与次数，并按被仿用牌结算。 | `HeroKill.S28B.ReviewR4.PayHpMiaojiImitateSettlement`：1 血拒绝、2 血扣到 1、其他妙计持有者手牌不变、仿用底牌入弃牌堆、旧意图不可重放、守恒。 |

### 二、自测证据

| 门禁 | 自测结果与证据 |
| --- | --- |
| 静态红线 | `Tools/Scripts/StaticGuard.bat` 退出 0。末两行：`[静态红线] 扫描 206 个手写文件，最长 993 行（Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp）。` 与 `[静态红线] ERROR 0 / WARN 0 / INFO 38`。 |
| UE 编译 | `Tools/Scripts/BuildEditor.bat` 退出 0，未见编译警告。引擎 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS2022 MSVC 14.38.33130，WinSDK 10.0.19041.0。 |
| 无头回归 | `Tools/Scripts/RunHeadlessTests.bat` 退出 0。报告 [`AutomationReports/Run_20261221_171017_ade743/index.json`](../../../AutomationReports/Run_20261221_171017_ade743/index.json)：发现 169、成功 169、失败 0、未跑 0。含 15 项 `HeroKill.S28B.*`、既有 S24/S25/S28/S28A 与 `HeroKill.S19B.Fuzz.RandomActionsInvariant`。 |
| Git 检查 | 工作区与缓存区 `git diff --check` 退出 0。未跟踪外部文件 `Tools/bundle.py`、`Tools/HeroKill_Bundle.md` 不纳入本步。 |

### 三、验证边界

- 限本机 Windows Editor 无头与纯内存隔离夹具。未验 UI、正式 106 牌/39 英雄或发布包。
- 正式装备与完整英雄技能仍留给 Step 29。
- 执行者未自行批准。待第 5 轮 `L2` 独立复审。
