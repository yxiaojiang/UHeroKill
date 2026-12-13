# 执行者实施与自测记录（IMPLEMENTATION）

> 本文件仅保留当前任务最近 3 轮执行记录、验证证据和未验证边界，最新在前。超过 3 轮前须先归档最旧轮次至 [`archive/INDEX.md`](../INDEX.md)。

## 第 1 轮实施记录 · Step 16（2026-12-13）

- **对应任务**：`Plan.md` Step 16（万分比基础阈值、`0..9999` 穷举比较器、测试态强制结果）
- **前置交接**：Step 15 已于提交 `a4cb8af671d0c30fc8d5aa8c9aa28a230fed8f14` 独立收口。其第 1 轮完整审核记录已归档至 [`archive/2026-12-13_Step15_判定翻牌延时牌装备替换与基础牌核销审核/INDEX.md`](../2026-12-13_Step15_判定翻牌延时牌装备替换与基础牌核销审核/INDEX.md)，并登记于 [`archive/INDEX.md`](../INDEX.md)。归档正文与该提交的活动区一致，仅把相对链接多抬一层。本步没有改归档结论。
- **Review Tier**：`L2`（中等级：越界拒绝、确定结果不耗流、穷举比较、强制结果隔离）

### 实际改动清单

1. **比较器放在已有的 Probability 目录**，没有改 `HeroKillGameDataLoader.cpp`（仍为 955 行）：
   - [`HeroKillPermyriad.h`](../../../Source/HeroKillCore/Public/Probability/HeroKillPermyriad.h) / [`HeroKillPermyriad.cpp`](../../../Source/HeroKillCore/Private/Probability/HeroKillPermyriad.cpp)：`TryAccept` 只接受 `0..10000`。`TryRoll` 在阈值为 0 时确定失败，为 10000 时确定成功，两者都不调用技能流，但把 `Attempts` 加一。`0 < k < 10000` 时只调用技能流已有的 `TryNextUniform(10000)`，得到闭区间 `[0, 9999]` 的 `u`，严格 `u < k` 才成功。洗牌流和电脑流不参与。
   - 测试注入带技能 ID 和事件 ID，方式是强制成功、强制失败或指定 `u`。诊断写成 `ForcedTest`。这种调用不推进技能流，也不改自然统计。比较器本身没有接到正式对局 UI。
2. **可选字段校验单独放在 Data**，避免把比较器写进加载器：
   - [`HeroKillPermyriadJson.h`](../../../Source/HeroKillData/Public/StaticData/HeroKillPermyriadJson.h) / [`HeroKillPermyriadJson.cpp`](../../../Source/HeroKillData/Private/StaticData/HeroKillPermyriadJson.cpp)：`baseProbBp`、`minProbBp`、`maxProbBp`、`overrideProbBp` 缺省时通过；出现了就必须是 `0..10000` 的整数。`Content/GameData/Skills/demo_skills.json` 只有 `baseProbBp`，没有后三个字段，校验仍然通过。
3. **无头回归** [`HeroKillS16PermyriadTest.cpp`](../../../Source/HeroKillTests/Private/HeroKillS16PermyriadTest.cpp)：
   - `HeroKill.S16.Config.RejectOutOfRangeAndKeepLegacy`
   - `HeroKill.S16.Roll.BoundsZeroConsumeAndExhaustiveCompare`
   - `HeroKill.S16.Force.DoesNotTouchNaturalStreamOrStats`
   - 穷举是 `for (Sample = 0; Sample <= 9999; ++Sample)` 的 10000 次真实比较，不是抽样。

### 公开接口

- `FHeroKillPermyriad::TryAccept`、`TryCompareSample`、`TryRoll`
- `FHeroKillPermyriadJson::TryValidateObject`、`TryValidateSkillList`

### 实测验证证据

1. **UE 5.4.3 Editor 编译门禁**：
   - 命令：`Tools\Scripts\BuildEditor.bat`（引擎 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，工具链 VS2022 14.38.33145 / MSVC 14.38.33130 / WinSDK 10.0.19041.0）。
   - 10/10 动作完成，耗时 `7.70s`，退出码 `0`，日志无错误行、无警告行。
2. **连续两次独立无头自动化测试与配置不变性**：
   - `Tools\Scripts\RunHeadlessTests.bat --report-dir AutomationReports\S16_R1_Run1` 与 `AutomationReports\S16_R1_Run2`：两次进程退出码均为 `0`，均输出 `**** TEST COMPLETE. EXIT CODE: 0 ****`。
   - 两份 `index.json` 均为 `succeeded=45, failed=0, notRun=0, inProcess=0, succeededWithWarnings=0`。[第一次报告](../../../AutomationReports/S16_R1_Run1/index.json) · [第二次报告](../../../AutomationReports/S16_R1_Run2/index.json)
   - 两次运行前后三份配置 SHA-256 相同：`DefaultEngine.ini` = `DC7B5493EEBB3706649F2AA49650715D62BD0A60A4BB51EB5198A0F044260CA9`，`DefaultGame.ini` = `57A6E2062B1D8DC10FA90CAD5BDEC7A98E7A2E8DD2B5B043EF32F24BE2D86AF2`，`DefaultInput.ini` = `640A118BBB5F7744E4F214A3DEDA7ABB70492FBBD486F32E4CFDE73F829B5C53`。
3. **物理行数、全中文注释与 Git 洁净门禁**：
   - `HeroKillS16PermyriadTest.cpp` 159 行，`HeroKillPermyriad.h` 141 行，`HeroKillPermyriad.cpp` 135 行，`HeroKillPermyriadJson.cpp` 102 行，`HeroKillGameDataLoader.cpp` 955 行。均低于 1000 行预警线与 1500 行硬上限。类写职责、依赖和生命周期，公开方法写用途、参数、返回值和失败行为。
   - 回写本记录后 `Tools\Scripts\GitDiffCheck.bat` 退出码 `0`。未纳入 `Binaries/`、`Intermediate/`、`Saved/`、`DerivedDataCache/` 和 `AutomationReports/`。本步代码与活动记录均未提交。

### 未验证边界

- 没有定点修正流水线，没有槽位无关汇总，也没有多次独立判定。这些留在 Step 17。
- 发布包留在 Step 35。
