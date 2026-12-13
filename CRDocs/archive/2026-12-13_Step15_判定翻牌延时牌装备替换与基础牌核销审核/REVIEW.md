# 独立审核记录（REVIEW）

> 本文件仅保留当前任务最近 3 轮独立审核/整改交接，最新在前。超过 3 轮前须先归档最旧轮次至 [归档索引](../INDEX.md)。

## 第 1 轮独立审核

- **任务、日期与基线**　Step 15 · 2026-12-13 · `main` 的 HEAD 为 `cdbfa44684e9ba929e81a7fe64310198000cd996`，Step 15 仍在工作区。
- **审核等级与结论**　L2 · `APPROVED`。P0、P1、P2 均为空。本轮未改业务代码，未提交。

### 提交与 Step 14 归档

HEAD 等于 `cdbfa44684e9ba929e81a7fe64310198000cd996`。提交说明首行是「Step 14: 实现摸牌弃置转移类效果、多目标逐一响应与抵消结算」。该提交的源码没有 `TryFlip`、`NoJudgmentCard`、`BeginJudgmentPhase`、`TryReplace` 或 `HeroKill.S15`。工作区另有判定翻牌、延时牌、装备替换、回合接入，以及 Step 14 归档。`HeroKillCore.Build.cs` 与 `HeroKillGameDataLoader.cpp` 相对 HEAD 无差异。

归档目录含 `INDEX.md`、`STATUS.md`、`REVIEW.md`、`IMPLEMENTATION.md`。与 `cdbfa44` 的原文比对：`REVIEW.md` 与 `IMPLEMENTATION.md` 在相对链接解析到同一目标后正文一致；`STATUS.md` 的结论句和 `APPROVED` / `P0` / `P1` / `P2` 计数不变，原先指向活动区的链接改为指向归档副本。根索引只新增 Step 14 一行，既有条目未改。[Step 14 归档](../2026-12-13_Step14_摸牌弃置转移与多目标抵消审核/INDEX.md) · [核对日志](../../../AutomationReports/Reviewer_S15_R1/Evidence.log)

### 核心契约

| 范围 | 独立复核结果 |
| --- | --- |
| 判定翻牌 | `TryFlip` 把摸牌堆顶一张牌经 `MoveCards` 移入本次判定事件的结算区，按花色、颜色或闭区间点数判定生效或失效。收尾时仍留在该结算区的牌进入弃牌堆。双堆皆空，或摸牌堆已空而弃牌堆还有牌，都返回 `NoJudgmentCard`，写下原因，不回收、不翻第二张，也不把失败次数加一。[翻牌](../../../Source/HeroKillCore/Private/Effects/HeroKillJudgment.cpp#L61-L124) |
| 延时牌 | 使用时进入目标判定区末尾。目标离开起始阶段时开始判定，按后入先判逐张结算。同一阶段里已结算的牌再次请求时跳过，不再翻牌。生效、失效和 `NoJudgmentCard` 都会把这张延时牌弃置；无牌可翻时不摸牌、不跳过出牌。失效且约定跳过出牌时，离开摸牌阶段直接进入弃牌阶段，标记只消费一次。[延时结算](../../../Source/HeroKillCore/Private/Effects/HeroKillDelayedPlay.cpp#L47-L126) · [阶段接入](../../../Source/HeroKillCore/Private/Turns/HeroKillTurnFlow.cpp#L86-L138) |
| 装备替换 | 武器、防具、进攻坐骑、防御坐骑同槽替换时，一次 `MoveCards` 先卸旧牌入弃牌堆，再装入新牌。移牌成功后攻击范围或距离修正整组替换，不相加。移牌失败不改修正。[替换](../../../Source/HeroKillCore/Private/Effects/HeroKillEquipmentPlay.cpp#L10-L79) |
| 演示清单核销 | 当前 `demo_cards.json` 的九张非触发牌都有逐张打出或结算：杀、闪、桃、无中、过拆、顺牵、乐思、观星判、疾风马。带 `SKILL_DEMO_EQUIP_FOLLOWUP` 的 `CARD_DEMO_EQUIP_WEAPON_TRIGGER` 写明排除。这是演示清单，不是正式 V1 全卡牌。 |
| 范围边界 | 公开入口为 `FHeroKillJudgment::TryFlip`，`FHeroKillDelayedPlay::TryPlace`、`BeginJudgmentPhase`、`TryResolveJudgmentPhase`，`FHeroKillEquipmentPlay::TryReplace`、`GetDistance`，以及 `GetLastJudgmentStatus`、`GetLastJudgmentReason`、`GetJudgmentFailureCount`、`ShouldSkipPlayThisTurn`。判定逻辑在 `Effects`，没有写入加载器。`HeroKillCore` 仍只依赖 UE `Core`。没有万分比阈值、`0..9999` 穷举比较器或测试态强制结果。 |

### 五项门禁

| 门禁 | 独立复核结果 |
| --- | --- |
| 全中文注释 | 判定、延时牌、装备替换的公开类型和方法写明职责、依赖、生命周期、参数、返回值与失败行为。双堆皆空不计失败、同阶段不重复翻牌、同槽修正整组替换，这三处都有中文说明。 |
| 手写源码行数 | 本步改动文件最大为 `HeroKillBattle.h` 的 389 行。测试 381 行，回合流程 236 行，延时实现 126 行，判定实现 124 行。`HeroKillGameDataLoader.cpp` 未改。均低于 1000 行预警线与 1500 行硬上限。[核对日志](../../../AutomationReports/Reviewer_S15_R1/Evidence.log) |
| UE 5.4.3 Editor 编译 | 第一次 `BuildEditor.bat` 报告目标已是最新，退出 0。删除判定、延时、装备、回合流程和 Step 15 测试的对象文件后再次执行，10/10 完成并重新链接，退出 0，日志无错误行、无警告行。引擎为 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，工具链为 VS2022 14.38.33145、MSVC 14.38.33130、Windows SDK 10.0.19041.0。[首次日志](../../../AutomationReports/Reviewer_S15_R1/Build.log) · [重编日志](../../../AutomationReports/Reviewer_S15_R1/Rebuild.log) |
| 无头自动化回归 | 两次 `RunHeadlessTests.bat` 分别写入 `Reviewer_S15_R1/Run1` 与 `Reviewer_S15_R1/Run2`，进程都跑到结束，退出码均为 0，并输出 `**** TEST COMPLETE. EXIT CODE: 0 ****`。两份 `index.json` 均为 `succeeded=42`、`failed=0`、`notRun=0`、`inProcess=0`、`succeededWithWarnings=0`。42 个 `fullTestPath` 与源码声明集合一致，两次报告顺序相同，每条均为 `Success` 且 `warnings=0`、`errors=0`。四个 `HeroKill.S15.*` 都是 `Success`。三份 `Config/*.ini` 的 SHA-256 在两次运行前后保持 `DefaultEngine.ini` = `DC7B5493EEBB3706649F2AA49650715D62BD0A60A4BB51EB5198A0F044260CA9`，`DefaultGame.ini` = `57A6E2062B1D8DC10FA90CAD5BDEC7A98E7A2E8DD2B5B043EF32F24BE2D86AF2`，`DefaultInput.ini` = `640A118BBB5F7744E4F214A3DEDA7ABB70492FBBD486F32E4CFDE73F829B5C53`。[第一次报告](../../../AutomationReports/Reviewer_S15_R1/Run1/index.json) · [第二次报告](../../../AutomationReports/Reviewer_S15_R1/Run2/index.json) |
| Git 洁净 | 17 个候选路径纳入临时索引。`git add -N -A` 后 `git diff --check` 退出 0，独立临时索引 `git add -A` 后 `git diff --cached --check` 退出 0。`GitDiffCheck.bat` 退出 0。真实索引哈希与修改时间保持 `E2172BC90BB11D594C3F4F5F958EC4452FE7D75AC92CF673563B8728537E7107`，暂存区为空。候选路径无构建生成物。[回写前](../../../AutomationReports/Reviewer_S15_R1/Evidence.log) · [回写后](../../../AutomationReports/Reviewer_S15_R1/TempIndexFinal.log) · [项目门禁](../../../AutomationReports/Reviewer_S15_R1/GitDiffCheck.log) |

证据覆盖 Windows Editor 编译和无头纯 C++ 复核。万分比阈值、`0..9999` 穷举比较器和测试态强制结果留在 Step 16，发布包留在 Step 35。本轮只回写 `REVIEW.md` 与 `STATUS.md`。

Step 14 的审核原文已完整归档。归档结论仍是第 1 轮 `L2` `APPROVED`，P0、P1、P2 均为空。

- [Step 14 归档](../2026-12-13_Step14_摸牌弃置转移与多目标抵消审核/INDEX.md)
