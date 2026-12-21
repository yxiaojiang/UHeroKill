# Step 28B 实施与自测记录（IMPLEMENTATION）

> 基线提交 `d18f28d`（Step 28A）。本步 Review Tier 为 `L2`。执行者不得自行批准。

## 第 6 轮整改送审（2026-12-21｜Review Tier `L2`）

第 3 轮记录已归档至 [`archive/2026-12-21_Step28B_第3轮整改与独立复审审核/`](../2026-12-21_Step28B_第3轮整改与独立复审审核/INDEX.md)。

### 一、按剩余 S28B-R1-08 的整改

| 问题 | 整改 | 固化反例与验收 |
| --- | --- | --- |
| S28B-R1-08 | 主动记录在结清后写入，并绑定当前回合数；换回合清空。装备占位禁止回溯。原生可抵消锦囊在询问前给使用者触发妙计，结清后维护记录。仿用按被仿牌 `DrawCount` 与本次事件号结算。 | `HeroKill.S28B.ReviewR5.ImitateRecordParamsAndNullify`：装备占位与跨回合拒绝且底牌、次数、随机数不变；`DrawCount=2` 时支付 1、妙计 1、锦囊 2；无人抵消、实际抵消后仍可仿；转化不触发妙计。 |

第 4 轮已通过的支付下限、妙计使用者与仿用消费断言继续保留。

### 二、自测证据

| 门禁 | 自测结果与证据 |
| --- | --- |
| 静态红线 | `Tools/Scripts/StaticGuard.bat` 退出 0。末两行：`[静态红线] 扫描 207 个手写文件，最长 993 行（Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp）。` 与 `[静态红线] ERROR 0 / WARN 0 / INFO 38`。 |
| UE 编译 | `Tools/Scripts/BuildEditor.bat` 退出 0，未见编译警告。引擎 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS2022 MSVC 14.38.33130，WinSDK 10.0.19041.0。 |
| 无头回归 | `Tools/Scripts/RunHeadlessTests.bat` 退出 0。报告 [`AutomationReports/Run_20261221_180031_92a476/index.json`](../../../AutomationReports/Run_20261221_180031_92a476/index.json)：发现 170、成功 170、失败 0、未跑 0。含 16 项 `HeroKill.S28B.*`、既有 S24/S25/S28/S28A 与 `HeroKill.S19B.Fuzz.RandomActionsInvariant`。此前一次全量中 `HeroKill.S19B.Tools.BuildPanelLocalHostGuard` 出现 WinError 10053，复跑后通过，未归因于 28B。 |
| Git 检查 | 工作区与缓存区 `git diff --check` 退出 0。未跟踪外部文件 `Tools/bundle.py`、`Tools/HeroKill_Bundle.md` 不纳入本步。 |

### 三、验证边界

- 限本机 Windows Editor 无头与纯内存隔离夹具。未验 UI、正式 106 牌/39 英雄或发布包。
- 正式装备与完整英雄技能仍留给 Step 29。
- 执行者未自行批准。待第 6 轮 `L2` 独立复审。
