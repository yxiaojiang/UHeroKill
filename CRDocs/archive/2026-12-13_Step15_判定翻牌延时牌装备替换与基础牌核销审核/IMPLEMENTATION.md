# 执行者实施与自测记录（IMPLEMENTATION）

> 本文件仅保留当前任务最近 3 轮执行记录、验证证据和未验证边界，最新在前。超过 3 轮前须先归档最旧轮次至 [`archive/INDEX.md`](../INDEX.md)。

## 第 1 轮实施记录 · Step 15（2026-12-13）

- **对应任务**：`Plan.md` Step 15（判定翻牌、延时牌、纯属性装备替换、演示清单非触发型牌核销）
- **前置交接**：Step 14 已于提交 `cdbfa44684e9ba929e81a7fe64310198000cd996` 独立收口。其第 1 轮完整审核记录已归档至 [`archive/2026-12-13_Step14_摸牌弃置转移与多目标抵消审核/INDEX.md`](../2026-12-13_Step14_摸牌弃置转移与多目标抵消审核/INDEX.md)，并登记于 [`archive/INDEX.md`](../INDEX.md)。归档正文与该提交的活动区一致，仅把相对链接多抬一层。本步没有改归档结论。
- **Review Tier**：`L2`（中等级：无牌不计失败、延时牌不重复结算、装备修正不残留）

### 实际改动清单

1. **判定、延时牌和装备放在 Effects**，没有写进数据加载器（`HeroKillGameDataLoader.cpp` 仍为 955 行）：
   - [`HeroKillJudgment.h`](../../../Source/HeroKillCore/Public/Effects/HeroKillJudgment.h) / [`HeroKillJudgment.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillJudgment.cpp)：从摸牌堆顶翻进本次判定的结算区，按花色、颜色或点数闭区间判断。仍在结算区的判定牌随后进弃牌堆。摸牌堆和弃牌堆都空时返回 `NoJudgmentCard`，失败次数不加，同一次调用也不再翻第二张。摸牌堆空但弃牌堆不空时同样不回收、不重试。
   - [`HeroKillDelayedPlay.h`](../../../Source/HeroKillCore/Public/Effects/HeroKillDelayedPlay.h) / [`HeroKillDelayedPlay.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillDelayedPlay.cpp)：使用时把实体放进目标判定区末尾。进入判定阶段时从末尾往前结算，同一阶段已结算的牌再请求就跳过。无论生效、失效还是 `NoJudgmentCard`，延时牌都从判定区进弃牌堆。失效且约定跳过出牌时，摸牌之后直接进入弃牌阶段。
   - [`HeroKillEquipmentPlay.h`](../../../Source/HeroKillCore/Public/Effects/HeroKillEquipmentPlay.h) / [`HeroKillEquipmentPlay.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillEquipmentPlay.cpp)：武器、防具、进攻坐骑、防御坐骑。同槽已有旧牌时，一次 `MoveCards` 先卸进弃牌堆再装上新牌。移牌成功后才整组替换攻击范围或距离修正，不相加。
2. **回合进入判定阶段时才结算延时牌**。`HeroKillTurnFlow.cpp` 在起始阶段推进成功之前调用 `BeginJudgmentPhase`。没有延时牌时行为与原来一样。`HeroKillCore` 仍只依赖 UE `Core`。
3. **无头回归** [`HeroKillS15JudgmentEquipTest.cpp`](../../../Source/HeroKillTests/Private/HeroKillS15JudgmentEquipTest.cpp)：
   - `HeroKill.S15.Judgment.SuccessFailAndNoCard`
   - `HeroKill.S15.Delayed.SettlesOnceOnJudgmentPhase`
   - `HeroKill.S15.Equipment.SlotReplaceDoesNotStack`
   - `HeroKill.S15.Benchmark.NonTriggerDemoCards`

### 公开接口

- `FHeroKillJudgment::TryFlip`
- `FHeroKillDelayedPlay::TryPlace`、`BeginJudgmentPhase`、`TryResolveJudgmentPhase`
- `FHeroKillEquipmentPlay::TryReplace`、`GetDistance`
- `FHeroKillBattle::GetLastJudgmentStatus`、`GetLastJudgmentReason`、`GetJudgmentFailureCount`、`ShouldSkipPlayThisTurn`

### 演示清单边界

核销只覆盖 `Content/GameData/Cards/demo_cards.json` 里当前这 9 张非触发型牌：杀、闪、桃、无中、过拆、顺牵、乐思、观星判、疾风马。`CARD_DEMO_EQUIP_WEAPON_TRIGGER` 带有 `SKILL_DEMO_EQUIP_FOLLOWUP`，属于触发型，本次不核销。这不是正式 V1 全卡牌覆盖，也没有把演示集改写成正式清单。

### 实测验证证据

1. **UE 5.4.3 Editor 编译门禁**：
   - 命令：`Tools\Scripts\BuildEditor.bat`（引擎 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，工具链 VS2022 14.38.33145 / MSVC 14.38.33130 / WinSDK 10.0.19041.0）。
   - 23/23 动作完成，耗时 `13.99s`，退出码 `0`，日志无错误行、无警告行。
2. **连续两次独立无头自动化测试与配置不变性**：
   - `Tools\Scripts\RunHeadlessTests.bat --report-dir AutomationReports\S15_R1_Run1` 与 `AutomationReports\S15_R1_Run2`：两次进程退出码均为 `0`，均输出 `**** TEST COMPLETE. EXIT CODE: 0 ****`。
   - 两份 `index.json` 均为 `succeeded=42, failed=0, notRun=0, inProcess=0, succeededWithWarnings=0`。[第一次报告](../../../AutomationReports/S15_R1_Run1/index.json) · [第二次报告](../../../AutomationReports/S15_R1_Run2/index.json)
   - 两次运行前后三份配置 SHA-256 相同：`DefaultEngine.ini` = `DC7B5493EEBB3706649F2AA49650715D62BD0A60A4BB51EB5198A0F044260CA9`，`DefaultGame.ini` = `57A6E2062B1D8DC10FA90CAD5BDEC7A98E7A2E8DD2B5B043EF32F24BE2D86AF2`，`DefaultInput.ini` = `640A118BBB5F7744E4F214A3DEDA7ABB70492FBBD486F32E4CFDE73F829B5C53`。
3. **物理行数、全中文注释与 Git 洁净门禁**：
   - `HeroKillBattle.h` 389 行，`HeroKillS15JudgmentEquipTest.cpp` 381 行，`HeroKillTurnFlow.cpp` 236 行，`HeroKillDelayedPlay.cpp` 126 行，`HeroKillJudgment.cpp` 124 行，`HeroKillGameDataLoader.cpp` 955 行。均低于 1000 行预警线与 1500 行硬上限。类写职责、依赖和生命周期，公开方法写用途、参数、返回值和失败行为。
   - 回写本记录后 `Tools\Scripts\GitDiffCheck.bat` 退出码 `0`。未纳入 `Binaries/`、`Intermediate/`、`Saved/`、`DerivedDataCache/` 和 `AutomationReports/`。本步代码与活动记录均未提交。

### 未验证边界

- 没有万分比阈值，没有 `0..9999` 穷举比较，也没有测试态强制结果。这些留在 Step 16。
- 发布包留在 Step 35。
