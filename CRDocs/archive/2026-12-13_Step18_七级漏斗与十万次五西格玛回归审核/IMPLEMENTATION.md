# 执行者实施与自测记录（IMPLEMENTATION）

> 本文件仅保留当前任务最近 3 轮执行记录、验证证据和未验证边界，最新在前。超过 3 轮前须先归档最旧轮次至 [`archive/INDEX.md`](../INDEX.md)。

## 第 1 轮实施记录 · Step 18（2026-12-13）

- **对应任务**：`Plan.md` Step 18（七级概率漏斗、10 万次批量模拟、`5σ` 同种子复跑）
- **前置交接**：Step 17 已于提交 `71b4cc511ca174da19571866fa93e62f1bf0774f` 独立收口。其第 1 轮完整审核记录已归档至 [`archive/2026-12-13_Step17_int64定点修正流水线与多次独立判定审核/INDEX.md`](../2026-12-13_Step17_int64定点修正流水线与多次独立判定审核/INDEX.md)，并登记于 [`archive/INDEX.md`](../INDEX.md)。归档正文与该提交的活动区一致，仅把相对链接多抬一层。本步没有改归档结论。
- **Review Tier**：`L2`（中等级：分母不串账、10 万次真实试验、同种子序列一致）

### 实际改动清单

1. **漏斗和批量试验放在已有的 Probability 目录**，没有改数据加载器（`HeroKillGameDataLoader.cpp` 仍为 955 行）：
   - [`HeroKillFunnel.h`](../../../Source/HeroKillCore/Public/Probability/HeroKillFunnel.h) / [`HeroKillFunnel.cpp`](../../../Source/HeroKillCore/Private/Probability/HeroKillFunnel.cpp)：按来源 ID、等级、判定单位和最终阈值分组。七级是总事件、条件满足、通过限次及费用、确认发动、有效自然判定、自然成功、效果生效。玩家放弃停在确认之前，强制注入停在自然判定之前，所以这两类都不进入自然分母。自然触发率是「成功数/判定数」；分母为 0 时写「无有效判定」。
   - `FHeroKillNaturalBatch::TryRun` 用固定种子创建技能流，把同一请求重复交给 Step 16 的 `TryRoll`。结果数组先按次数预留，循环里不创建 UObject。`HeroKillCore` 仍只依赖 UE `Core`。`5σ` 的开方只在测试模块里计算。
2. **无头回归** [`HeroKillS18FunnelBatchTest.cpp`](../../../Source/HeroKillTests/Private/HeroKillS18FunnelBatchTest.cpp)：
   - `HeroKill.S18.Funnel.FivePathsDoNotMixDenominators`
   - `HeroKill.S18.Batch.HundredThousandWithinFiveSigma`
   - 三组阈值 1500、3000、5000 各跑 100000 次，并且同种子再跑一次。两次无头都会完整跑这 30 万次试验。

### 公开接口

- `FHeroKillFunnel::Record`、`Find`、`FormatNaturalRate`
- `FHeroKillNaturalBatch::TryRun`

### 实测验证证据

1. **UE 5.4.3 Editor 编译门禁**：
   - 命令：`Tools\Scripts\BuildEditor.bat`（引擎 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，工具链 VS2022 14.38.33145 / MSVC 14.38.33130 / WinSDK 10.0.19041.0）。
   - 7/7 动作完成，耗时 `7.05s`，退出码 `0`，日志无错误行、无警告行。
2. **连续两次独立无头自动化测试与配置不变性**：
   - `Tools\Scripts\RunHeadlessTests.bat --report-dir AutomationReports\S18_R1_Run1` 与 `AutomationReports\S18_R1_Run2`：两次进程退出码均为 `0`，均输出 `**** TEST COMPLETE. EXIT CODE: 0 ****`。
   - 两份 `index.json` 均为 `succeeded=49, failed=0, notRun=0, inProcess=0, succeededWithWarnings=0`。[第一次报告](../../../AutomationReports/S18_R1_Run1/index.json) · [第二次报告](../../../AutomationReports/S18_R1_Run2/index.json)
   - 两次运行前后三份配置 SHA-256 相同：`DefaultEngine.ini` = `DC7B5493EEBB3706649F2AA49650715D62BD0A60A4BB51EB5198A0F044260CA9`，`DefaultGame.ini` = `57A6E2062B1D8DC10FA90CAD5BDEC7A98E7A2E8DD2B5B043EF32F24BE2D86AF2`，`DefaultInput.ini` = `640A118BBB5F7744E4F214A3DEDA7ABB70492FBBD486F32E4CFDE73F829B5C53`。
3. **物理行数、全中文注释与 Git 洁净门禁**：
   - `HeroKillFunnel.h` 177 行，`HeroKillFunnel.cpp` 119 行，`HeroKillS18FunnelBatchTest.cpp` 127 行，`HeroKillGameDataLoader.cpp` 955 行。均低于 1000 行预警线与 1500 行硬上限。类写职责、依赖和生命周期，公开方法写用途、参数、返回值和失败行为。
   - 回写本记录后 `Tools\Scripts\GitDiffCheck.bat` 退出码 `0`。未纳入 `Binaries/`、`Intermediate/`、`Saved/`、`DerivedDataCache/` 和 `AutomationReports/`。本步代码与活动记录均未提交。

### 未验证边界

- 没有技能 JSON 加载，没有多来源注册，也没有出队重验优先队列。这些留在 Step 19。
- 发布包留在 Step 35。
