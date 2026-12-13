# 独立审核记录（REVIEW）

> 本文件仅保留当前任务最近 3 轮独立审核/整改交接，最新在前。超过 3 轮前须先归档最旧轮次至 [归档索引](../INDEX.md)。

## 第 1 轮独立审核

- **任务、日期与基线**　Step 08 · 2026-12-13 · `main` 的 HEAD 为 `25f5bb508e9bcd49b2f36d78732a9244fcae38fa`，Step 08 仍在工作区。
- **审核等级与结论**　L2 · `APPROVED`。P0、P1、P2 均为空。本轮未改业务代码，未提交。

### 提交与 Step 07 归档

HEAD 等于 `25f5bb5`。提交说明首行是「Step 07: 实现洗牌、测试态指定牌序、开局发牌、摸牌与弃牌」。该提交的摸牌不足码仍是 `ShortfallNoRecycle`。`HeroKillDrawRecycle`、`AllowsDiscardRecycle`、`StressIterations` 与 `HundredThousand` 不在该提交中。`RecycleDisabled` 与 `Exhausted` 在该提交里只出现在后续计划条文，以及一条写明二者留给 Step 08 的注释。工作区另有回收实现、Step 08 用例、测试模块对 `CoreUObject` 的依赖，以及 Step 07 归档。

归档目录含 `INDEX.md`、`STATUS.md`、`REVIEW.md`、`IMPLEMENTATION.md`。与 `25f5bb5` 的原文比对：`REVIEW.md` 与 `IMPLEMENTATION.md` 在相对链接解析到同一目标后正文一致；`STATUS.md` 的结论句和 `APPROVED` / `P0` / `P1` / `P2` 计数不变，原先指向活动区的链接改为指向归档副本。根索引只新增 Step 07 一行，既有条目未改。提交时的 `DEFERRED.md` 仍是空模板，活动区文件与之相同，没有延期条目被丢弃。[Step 07 归档](../2026-12-13_Step07_洗牌指定牌序开局发牌摸牌与弃牌审核/INDEX.md) · [核对日志](../../../AutomationReports/Reviewer_S08_R1/Evidence.log)

### 核心契约

| 范围 | 独立复核结果 |
| --- | --- |
| 先抽尽再回收一次 | 请求 `K` 张时先从索引 0 取 `min(K, 牌顶张数)`。凑满则返回 `Exact`。允许回收且弃牌堆非空时，只把弃牌堆经 `MoveCards` 转入已经抽空的摸牌堆，再调用 `ShuffleDrawPile` 使用洗牌流重洗一次，然后补摸剩余张数。补摸后仍不足返回 `Exhausted`，不再重洗。[摸牌](../../../Source/HeroKillCore/Private/Decks/HeroKillDrawRecycle.cpp#L91-L175) |
| 五区隔离 | 回收批次只遍历弃牌堆。手牌、结算区、装备区、判定区、移出区不进入该批次。正在结算的底牌若位于结算区，不会被这次回收取走。[回收批次](../../../Source/HeroKillCore/Private/Decks/HeroKillDrawRecycle.cpp#L131-L144) |
| 缺牌返回码 | 禁止回收且张数不足时返回已摸到的牌和 `RecycleDisabled`，弃牌堆不动，洗牌流不推进。允许回收但弃牌堆为空，含双堆皆空的 0 张，返回 `Exhausted` 并结束，没有重试循环。初始化从牌表复制 `bAllowDiscardRecycle`。[禁回收](../../../Source/HeroKillCore/Private/Decks/HeroKillDrawRecycle.cpp#L108-L122) · [开关](../../../Source/HeroKillCore/Private/Decks/HeroKillCardZoneManager.cpp#L65) |
| 枚举 | `EHeroKillDrawAvailability` 为 `Exact`、`RecycleDisabled`、`Exhausted`。工作区源码不再使用 `ShortfallNoRecycle`。[枚举](../../../Source/HeroKillCore/Public/Decks/HeroKillCardZoneManager.h#L128-L144) |
| 10 万次压测 | 循环上界是 `StressIterations`，其值为 `100000`。每次迭代做摸牌、结算、装备、判定、移出或弃牌中的一类，并调用守恒检查。结束时要求实体牌总数不变、五类操作都实际发生过，且 `GUObjectArray` 的已占用数与槽位数等于循环前。`CoreUObject` 只加在测试模块，`HeroKillCore` 仍只依赖 UE `Core`。[压测](../../../Source/HeroKillTests/Private/HeroKillS08RecycleAndConservationTest.cpp#L15-L16) · [循环](../../../Source/HeroKillTests/Private/HeroKillS08RecycleAndConservationTest.cpp#L264-L351) |
| 用例 | `HeroKill.S08.Recycle.CrossEndOrderAndFiveZoneIsolation` 核对原牌顶先入、重洗后的补摸顺序、洗牌流消费，以及五区原牌不动。`HeroKill.S08.Recycle.DisabledAndExhaustedCodes` 覆盖禁回收、双空 0 张和回收后仍不足。`HeroKill.S08.Conservation.HundredThousandZeroUObject` 覆盖 10 万次守恒与零 `UObject` 增量。 |

### 五项门禁

| 门禁 | 独立复核结果 |
| --- | --- |
| 全中文注释 | 回收实现文件、摸牌结果枚举和 `DrawCards` 写明职责或用途、依赖、生命周期、参数、返回值与缺牌行为。回收只发生一次、禁回收不读弃牌堆、双空直接结束，这三处都有中文说明。 |
| 手写源码行数 | `HeroKillCardZoneManager.h` 410 行，`HeroKillCardZoneManager.cpp` 727 行，`HeroKillDrawRecycle.cpp` 176 行，`HeroKillS08RecycleAndConservationTest.cpp` 352 行，`HeroKillS07ShuffleDealDrawDiscardTest.cpp` 309 行，`HeroKillTests.Build.cs` 30 行。最大 727 行，低于 1000 行预警线与 1500 行硬上限。[核对日志](../../../AutomationReports/Reviewer_S08_R1/Evidence.log) |
| UE 5.4.3 Editor 编译 | 第一次 `BuildEditor.bat` 因目标已是最新，2.27 秒退出 0；当时四个对象文件的写入时间不早于对应源码。删除这四个对象文件后再次执行，9/9 完成，编译了区域管理器、回收实现和两份测试并重新链接。日志无错误行、无警告行，退出 0。引擎为 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，工具链为 VS2022 14.38.33145、MSVC 14.38.33130、Windows SDK 10.0.19041.0。[首次日志](../../../AutomationReports/Reviewer_S08_R1/Build.log) · [重编日志](../../../AutomationReports/Reviewer_S08_R1/Rebuild.log) |
| 无头自动化回归 | 两次 `RunHeadlessTests.bat` 分别写入 `Reviewer_S08_R1/Run1` 与 `Reviewer_S08_R1/Run2`，进程都跑到结束，退出码均为 0，并输出 `**** TEST COMPLETE. EXIT CODE: 0 ****`。两份 `index.json` 均为 `succeeded=22`、`failed=0`、`notRun=0`、`inProcess=0`、`succeededWithWarnings=0`。22 个 `fullTestPath` 与源码声明集合一致，两次报告顺序相同，每条均为 `Success` 且 `warnings=0`、`errors=0`。`HeroKill.S08.Conservation.HundredThousandZeroUObject` 两次都是 `Success`，耗时约 0.11 秒，状态不是未跑。三份 `Config/*.ini` 的 SHA-256 在两次运行前后保持 `DefaultEngine.ini` = `DC7B5493EEBB3706649F2AA49650715D62BD0A60A4BB51EB5198A0F044260CA9`，`DefaultGame.ini` = `57A6E2062B1D8DC10FA90CAD5BDEC7A98E7A2E8DD2B5B043EF32F24BE2D86AF2`，`DefaultInput.ini` = `640A118BBB5F7744E4F214A3DEDA7ABB70492FBBD486F32E4CFDE73F829B5C53`。[第一次报告](../../../AutomationReports/Reviewer_S08_R1/Run1/index.json) · [第二次报告](../../../AutomationReports/Reviewer_S08_R1/Run2/index.json) |
| Git 洁净 | 14 个候选路径纳入临时索引。`git add -N -A` 后 `git diff --check` 退出 0，独立临时索引 `git add -A` 后 `git diff --cached --check` 退出 0。`GitDiffCheck.bat` 退出 0。真实索引哈希与修改时间保持 `248337674990BC67B66CA52162D09641C4FC05D9662458ECC6176DF3713B58D8`，暂存区为空。候选路径无构建生成物。[回写前](../../../AutomationReports/Reviewer_S08_R1/Evidence.log) · [回写后](../../../AutomationReports/Reviewer_S08_R1/TempIndexFinal.log) · [项目门禁](../../../AutomationReports/Reviewer_S08_R1/GitDiffCheck.log) |

证据覆盖 Windows Editor 编译和无头纯 C++ 复核，含同一进程内 100,000 次混合移牌。发布包留在 Step 35。本轮只回写 `REVIEW.md` 与 `STATUS.md`。

Step 07 的审核原文已完整归档。归档结论仍是第 1 轮 `L2` `APPROVED`，P0、P1、P2 均为空。

- [Step 07 归档](../2026-12-13_Step07_洗牌指定牌序开局发牌摸牌与弃牌审核/INDEX.md)
