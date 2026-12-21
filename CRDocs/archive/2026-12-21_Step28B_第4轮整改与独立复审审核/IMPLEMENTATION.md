# Step 28B 实施与自测记录（IMPLEMENTATION）

> 基线提交 `d18f28d`（Step 28A）。本步 Review Tier 为 `L2`。执行者不得自行批准。

## 第 4 轮整改送审（2026-12-21｜Review Tier `L2`）

第 1 轮记录已归档至 [`archive/2026-12-21_Step28B_第1轮支付预检统一响应与观察者视图审核/`](../2026-12-21_Step28B_第1轮支付预检统一响应与观察者视图审核/INDEX.md)。

### 一、按剩余 S28B-R1-02、06、08 的整改

| 问题 | 整改 | 固化反例与验收 |
| --- | --- | --- |
| S28B-R1-02 | 防具判定恢复改用本次 `ChildOutcome`，失败/取消/无牌不计闪并恢复防御；同一机会结束后禁止重判。响应转化与主动路径共用底牌颜色、有效花色与类别校验。 | `HeroKill.S28B.ReviewR3.ArmorFailAndConvertColor`：黑桃判定失败后恢复 `StrikeDefend`，红桃不能满足黑色转化且原序号可重试。 |
| S28B-R1-06 | 舍身摸到 0 张时直接结束，不发空分配请求。 | `HeroKill.S28B.ReviewR3.SheshenExhaustedNoFault`：双堆耗尽无故障、无挂起、守恒。 |
| S28B-R1-08 | 驭人弃空触发强运；图强/蝶魂后续摸牌不重复派发。狼牙改用 `EFF_STAT_EMPTY_HAND_MULTI` 锁定多目标。第二闪使用强运摸到的牌顶闪。来源由技能推导，不采信客户端仿用标签。补原生/转化/仿用妙计对照与支付体力分类。鸩杀回归改为先手回复后再毒杀。 | `HeroKill.S28B.ReviewR3.YuRenWolfMiaojiPayHp` 与修正后的 `HeroKill.S28B.ReviewR2.FarewellTerminalAndSheshenRecycle`。 |

### 二、自测证据

| 门禁 | 自测结果与证据 |
| --- | --- |
| 静态红线 | `Tools/Scripts/StaticGuard.bat` 退出 0。末两行：`[静态红线] 扫描 205 个手写文件，最长 993 行（Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp）。` 与 `[静态红线] ERROR 0 / WARN 0 / INFO 38`。 |
| UE 编译 | `Tools/Scripts/BuildEditor.bat` 退出 0，未见编译警告。引擎 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS2022 MSVC 14.38.33130，WinSDK 10.0.19041.0。 |
| 无头回归 | `Tools/Scripts/RunHeadlessTests.bat` 退出 0。报告 [`AutomationReports/Run_20261221_161643_0c3a6c/index.json`](../../../AutomationReports/Run_20261221_161643_0c3a6c/index.json)：发现 167、成功 167、失败 0、未跑 0。含 13 项 `HeroKill.S28B.*`、既有 S24/S25/S28/S28A 与 `HeroKill.S19B.Fuzz.RandomActionsInvariant`。 |
| Git 检查 | 工作区与缓存区 `git diff --check` 退出 0。未跟踪外部文件 `Tools/bundle.py`、`Tools/HeroKill_Bundle.md` 不纳入本步。 |

### 三、验证边界

- 限本机 Windows Editor 无头与纯内存隔离夹具。未验 UI、正式 106 牌/39 英雄或发布包。
- 正式装备与完整英雄技能仍留给 Step 29；本轮以隔离夹具验证狼牙、妙计、仿用与支付体力。
- 执行者未自行批准。待第 4 轮 `L2` 独立复审。
