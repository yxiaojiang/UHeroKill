# 独立审核记录（REVIEW）

> 本文件仅保留当前任务最近 3 轮独立审核/整改交接，最新在前。超过 3 轮前须先归档最旧轮次至 [归档索引](../INDEX.md)。

## 第 1 轮独立审核

- **任务、日期与基线**　Step 11 · 2026-12-13 · `main` 的 HEAD 为 `b1ea8b8c3e0b892e2186e623a56f38f482693c7b`，Step 11 仍在工作区。
- **审核等级与结论**　L2 · `APPROVED`。P0、P1、P2 均为空。本轮未改业务代码，未提交。

### 提交与 Step 10 归档

HEAD 等于 `b1ea8b8`。提交说明首行是「Step 10: 实现座次轮转、六阶段状态机、操作权限校验与回合末清理」。该提交的源码没有 `TryCancelPlayIntent`、`TryPushChildEvent`、`DrawExhausted`、`BudgetExceeded`、`CompletedRounds` 或 `HeroKill.S11`。工作区另有事件栈、轮末结局，以及 Step 10 归档。`Content/GameData/Rules/demo_rules.json` 与 `HeroKillCore.Build.cs` 相对 HEAD 无差异。

归档目录含 `INDEX.md`、`STATUS.md`、`REVIEW.md`、`IMPLEMENTATION.md`。与 `b1ea8b8` 的原文比对：`REVIEW.md` 与 `IMPLEMENTATION.md` 在相对链接解析到同一目标后正文一致；`STATUS.md` 的结论句和 `APPROVED` / `P0` / `P1` / `P2` 计数不变，原先指向活动区的链接改为指向归档副本。根索引只新增 Step 10 一行，既有条目未改。[Step 10 归档](../2026-12-13_Step10_座次轮转六阶段状态机与回合末清理审核/INDEX.md) · [核对日志](../../../AutomationReports/Reviewer_S11_R1/Evidence.log)

### 核心契约

| 范围 | 独立复核结果 |
| --- | --- |
| 意图与提交 | 取消只清空意图，不移牌、不改回合计数、不推进三路随机流。正式提交先经 `MoveCards` 把牌送入结算区，成功后才分配递增 `EventId` 并入栈。根事件的 `ParentEventId` 为 0。移牌失败时栈不变。[取消](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L41-L51) · [提交](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L54-L104) |
| 决策请求 | 挂起栈顶时请求带 `BattleId`、`RequestSeq`、`ResponderSeat`、`AllowedActions`。错对局号、过期序号、非指定座位、不在允许列表或重复提交都在改栈之前返回。[请求](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L106-L173) |
| 子事件恢复 | 压栈时抄下父帧游标。出栈只写回这一次，子帧随后不在栈上，根帧也不能再被弹出。[子事件](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L175-L221) |
| 轮末优先级 | 一轮在座位 1 结束回合且事件栈为空时结算。`CompletedRounds` 这时加一。顺序是预算异常、双方同死、单方死亡、双堆皆空且本轮无实质进展的 `DrawExhausted`、达到 `MaxRounds` 的 `DrawRoundLimit`。实得牌、出牌、弃牌、体力变化和状态增删记为进展；回合数、阶段切换和限次归零不记。[轮末](../../../Source/HeroKillCore/Private/Turns/HeroKillTurnFlow.cpp#L48-L74) · [判定](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L315-L355) |
| 预算与规则缺省 | 单次派发超过预算时写成 `BudgetExceeded` 并返回失败，不改判成平局。加载器先放上 200 和 256，字段存在时再读入。演示规则文件本身带这两个值，工作区没有改它。[缺省](../../../Source/HeroKillData/Private/StaticData/HeroKillGameDataLoader.cpp#L562-L586) |
| 范围边界 | 终局在 `Events`，不在 `HeroKillGameDataLoader.cpp`。没有目标数量、距离或攻防伤害。`HeroKillCore` 仍只依赖 UE `Core`。 |
| 用例 | `HeroKill.S11.Intent.CancelThenCommit` 覆盖取消零副作用和提交后才入栈。`HeroKill.S11.Event.RequestGuardAndSingleParentRestore` 覆盖错号、过期、错座位、重复提交，以及父游标只恢复一次。`HeroKill.S11.Outcome.PriorityAndBudget` 覆盖同死优先、单方获胜、双空无进展、有进展满轮，以及超预算异常。 |

### 五项门禁

| 门禁 | 独立复核结果 |
| --- | --- |
| 全中文注释 | 意图、事件帧、决策请求和结局枚举写明职责、依赖和生命周期。提交、取消、决策、子事件和派发写明参数、返回值与失败行为。取消不改牌、出栈只恢复一次、超预算不是平局，这三处都有中文说明。 |
| 手写源码行数 | `HeroKillBattle.h` 312 行，`HeroKillEventStack.cpp` 388 行，`HeroKillS11EventAndOutcomeTest.cpp` 254 行，`HeroKillGameDataLoader.cpp` 955 行。最大 955 行，低于 1000 行预警线与 1500 行硬上限。[核对日志](../../../AutomationReports/Reviewer_S11_R1/Evidence.log) |
| UE 5.4.3 Editor 编译 | 第一次 `BuildEditor.bat` 因目标已是最新，2.34 秒退出 0；当时五个对象文件已经存在。删除这些对象文件后再次执行，12/12 完成，编译了事件栈、回合推进、对局、加载器和 Step 11 测试并重新链接。日志无错误行、无警告行，退出 0。引擎为 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，工具链为 VS2022 14.38.33145、MSVC 14.38.33130、Windows SDK 10.0.19041.0。[首次日志](../../../AutomationReports/Reviewer_S11_R1/Build.log) · [重编日志](../../../AutomationReports/Reviewer_S11_R1/Rebuild.log) |
| 无头自动化回归 | 两次 `RunHeadlessTests.bat` 分别写入 `Reviewer_S11_R1/Run1` 与 `Reviewer_S11_R1/Run2`，进程都跑到结束，退出码均为 0，并输出 `**** TEST COMPLETE. EXIT CODE: 0 ****`。两份 `index.json` 均为 `succeeded=30`、`failed=0`、`notRun=0`、`inProcess=0`、`succeededWithWarnings=0`。30 个 `fullTestPath` 与源码声明集合一致，两次报告顺序相同，每条均为 `Success` 且 `warnings=0`、`errors=0`。三个 `HeroKill.S11.*` 都是 `Success`。三份 `Config/*.ini` 的 SHA-256 在两次运行前后保持 `DefaultEngine.ini` = `DC7B5493EEBB3706649F2AA49650715D62BD0A60A4BB51EB5198A0F044260CA9`，`DefaultGame.ini` = `57A6E2062B1D8DC10FA90CAD5BDEC7A98E7A2E8DD2B5B043EF32F24BE2D86AF2`，`DefaultInput.ini` = `640A118BBB5F7744E4F214A3DEDA7ABB70492FBBD486F32E4CFDE73F829B5C53`。[第一次报告](../../../AutomationReports/Reviewer_S11_R1/Run1/index.json) · [第二次报告](../../../AutomationReports/Reviewer_S11_R1/Run2/index.json) |
| Git 洁净 | 16 个候选路径纳入临时索引。`git add -N -A` 后 `git diff --check` 退出 0，独立临时索引 `git add -A` 后 `git diff --cached --check` 退出 0。`GitDiffCheck.bat` 退出 0。真实索引哈希与修改时间保持 `40FAEE0885858CF5D4B506C8C75A08A8D2293095A31AFD2BFE4ED9C04A389CFA`，暂存区为空。候选路径无构建生成物。[回写前](../../../AutomationReports/Reviewer_S11_R1/Evidence.log) · [回写后](../../../AutomationReports/Reviewer_S11_R1/TempIndexFinal.log) · [项目门禁](../../../AutomationReports/Reviewer_S11_R1/GitDiffCheck.log) |

证据覆盖 Windows Editor 编译和无头纯 C++ 复核。目标合法性、距离和攻防伤害留在 Step 12，发布包留在 Step 35。本轮只回写 `REVIEW.md` 与 `STATUS.md`。

Step 10 的审核原文已完整归档。归档结论仍是第 1 轮 `L2` `APPROVED`，P0、P1、P2 均为空。

- [Step 10 归档](../2026-12-13_Step10_座次轮转六阶段状态机与回合末清理审核/INDEX.md)
