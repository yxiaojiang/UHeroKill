# 独立审核记录（REVIEW）

> 本文件仅保留当前任务最近 3 轮独立审核/整改交接，最新在前。超过 3 轮前须先归档最旧轮次至 [归档索引](../INDEX.md)。

## 第 1 轮独立审核

- **任务、日期与基线**　Step 12 · 2026-12-13 · `main` 的 HEAD 为 `142313b13129d7e1e6f496e65546a165c9469123`，Step 12 仍在工作区。
- **审核等级与结论**　L2 · `APPROVED`。P0、P1、P2 均为空。本轮未改业务代码，未提交。

### 提交与 Step 11 归档

HEAD 等于 `142313b`。提交说明首行是「Step 11: 实现操作意图与取消回滚、嵌套事件响应栈及两类规则平局终局」。该提交的源码没有 `FHeroKillStrikePlay`、`CheckTargets`、`ComputeDistance`、`TryRespond` 或 `HeroKill.S12`。工作区另有目标距离规则、杀牌流水线，以及 Step 11 归档。`HeroKillCore.Build.cs` 与 `HeroKillGameDataLoader.cpp` 相对 HEAD 无差异。

归档目录含 `INDEX.md`、`STATUS.md`、`REVIEW.md`、`IMPLEMENTATION.md`。与 `142313b` 的原文比对：`REVIEW.md` 与 `IMPLEMENTATION.md` 在相对链接解析到同一目标后正文一致；`STATUS.md` 的结论句和 `APPROVED` / `P0` / `P1` / `P2` 计数不变，原先指向活动区的链接改为指向归档副本。根索引只新增 Step 11 一行，既有条目未改。[Step 11 归档](../2026-12-13_Step11_操作意图事件栈与轮末终局审核/INDEX.md) · [核对日志](../../../AutomationReports/Reviewer_S12_R1/Evidence.log)

### 核心契约

| 范围 | 独立复核结果 |
| --- | --- |
| 目标校验 | `CheckTargets` 拒绝次数用尽、数量越出上下限、存活标记错位、不允许的自身目标和死亡目标。`TryBegin` 在调用 `MoveCards` 之前做这些检查，并确认进攻牌仍在当前行动方手牌。超距离和死人拒绝后移牌序号不变。[校验](../../../Source/HeroKillCore/Private/Rules/HeroKillCombatRules.cpp#L8-L45) · [开打](../../../Source/HeroKillCore/Private/Effects/HeroKillStrikePlay.cpp#L88-L127) |
| 距离 | 距离是基础距离加上进攻修正和防御修正，结果用下限 1 托住。攻击范围单独与这段距离比较：范围够得到才算在攻击距离内，加大范围不会把目标推远。-1 与 +1 相抵后仍是 1；只有进攻修正时也不会低于 1。[距离](../../../Source/HeroKillCore/Private/Rules/HeroKillCombatRules.cpp#L47-L56) |
| 攻防闭环 | 校验通过后把进攻牌锁进新 `EventId` 的结算区，压入事件帧，并向目标挂起 `Defend` / `Pass`。合法防御先走子事件，防御牌经自己的结算区进入弃牌堆，再弹出子事件，不扣血。放弃防御只把体力减到 `max(0, 当前体力 - 基础伤害)`。收尾只弃掉仍挂在本次进攻事件结算区的牌。跨区移动都走 `MoveCards`。[响应](../../../Source/HeroKillCore/Private/Effects/HeroKillStrikePlay.cpp#L152-L235) · [收尾](../../../Source/HeroKillCore/Private/Effects/HeroKillStrikePlay.cpp#L37-L61) |
| 每回合次数 | 成功开打后增加 `StrikeUsesThisTurn`。该座位结束回合时清零，所以限制按回合而不是按整局。[清零](../../../Source/HeroKillCore/Private/Turns/HeroKillTurnFlow.cpp#L48-L61) |
| 范围边界 | 没有回复截断、来源或目标增减伤、濒死求救和死亡离场。放弃防御后目标仍留在座位上。攻防代码在 `Rules` 与 `Effects`，没有写入加载器。`HeroKillCore` 仍只依赖 UE `Core`。 |
| 用例 | `HeroKill.S12.Rules.TargetAndDistanceBounds` 覆盖非法目标数、死人、指自己、次数用尽、距离下限、加减修正和超距离不移牌。`HeroKill.S12.Strike.DefenseNegatesAndPassDamages` 覆盖防御免伤、攻防两张牌进入弃牌堆、同回合第二次杀被拒绝、错误防御不扣血，以及放弃防御从 4 点扣到 3 点。 |

### 五项门禁

| 门禁 | 独立复核结果 |
| --- | --- |
| 全中文注释 | 目标输入、距离输入、杀牌入口和公开方法写明职责或用途、依赖、生命周期、参数、返回值与失败行为。距离下限、收尾只弃本事件的牌、放弃防御不进入濒死，这三处都有中文说明。 |
| 手写源码行数 | 本步改动文件最大为 `HeroKillBattle.h` 的 322 行。杀牌实现 236 行，回合文件 224 行，测试 192 行。`HeroKillGameDataLoader.cpp` 未改。均低于 1000 行预警线与 1500 行硬上限。[核对日志](../../../AutomationReports/Reviewer_S12_R1/Evidence.log) |
| UE 5.4.3 Editor 编译 | 第一次 `BuildEditor.bat` 因目标已是最新，1.94 秒退出 0；当时四个对象文件已经存在。删除这些对象文件后再次执行，9/9 完成，编译了距离规则、杀牌流水线、回合文件和 Step 12 测试并重新链接。日志无错误行、无警告行，退出 0。引擎为 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，工具链为 VS2022 14.38.33145、MSVC 14.38.33130、Windows SDK 10.0.19041.0。[首次日志](../../../AutomationReports/Reviewer_S12_R1/Build.log) · [重编日志](../../../AutomationReports/Reviewer_S12_R1/Rebuild.log) |
| 无头自动化回归 | 两次 `RunHeadlessTests.bat` 分别写入 `Reviewer_S12_R1/Run1` 与 `Reviewer_S12_R1/Run2`，进程都跑到结束，退出码均为 0，并输出 `**** TEST COMPLETE. EXIT CODE: 0 ****`。两份 `index.json` 均为 `succeeded=32`、`failed=0`、`notRun=0`、`inProcess=0`、`succeededWithWarnings=0`。32 个 `fullTestPath` 与源码声明集合一致，两次报告顺序相同，每条均为 `Success` 且 `warnings=0`、`errors=0`。两个 `HeroKill.S12.*` 都是 `Success`。三份 `Config/*.ini` 的 SHA-256 在两次运行前后保持 `DefaultEngine.ini` = `DC7B5493EEBB3706649F2AA49650715D62BD0A60A4BB51EB5198A0F044260CA9`，`DefaultGame.ini` = `57A6E2062B1D8DC10FA90CAD5BDEC7A98E7A2E8DD2B5B043EF32F24BE2D86AF2`，`DefaultInput.ini` = `640A118BBB5F7744E4F214A3DEDA7ABB70492FBBD486F32E4CFDE73F829B5C53`。[第一次报告](../../../AutomationReports/Reviewer_S12_R1/Run1/index.json) · [第二次报告](../../../AutomationReports/Reviewer_S12_R1/Run2/index.json) |
| Git 洁净 | 15 个候选路径纳入临时索引。`git add -N -A` 后 `git diff --check` 退出 0，独立临时索引 `git add -A` 后 `git diff --cached --check` 退出 0。`GitDiffCheck.bat` 退出 0。真实索引哈希与修改时间保持 `0332A6429773EA8753FA478147B63EB22C2AE77655F96A56CE1875E7B25C6F3D`，暂存区为空。候选路径无构建生成物。[回写前](../../../AutomationReports/Reviewer_S12_R1/Evidence.log) · [回写后](../../../AutomationReports/Reviewer_S12_R1/TempIndexFinal.log) · [项目门禁](../../../AutomationReports/Reviewer_S12_R1/GitDiffCheck.log) |

证据覆盖 Windows Editor 编译和无头纯 C++ 复核。回复截断、增减伤、濒死求救和死亡离场留在 Step 13，发布包留在 Step 35。本轮只回写 `REVIEW.md` 与 `STATUS.md`。

Step 11 的审核原文已完整归档。归档结论仍是第 1 轮 `L2` `APPROVED`，P0、P1、P2 均为空。

- [Step 11 归档](../2026-12-13_Step11_操作意图事件栈与轮末终局审核/INDEX.md)
