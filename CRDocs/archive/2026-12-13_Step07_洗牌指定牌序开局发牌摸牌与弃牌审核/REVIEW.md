# 独立审核记录（REVIEW）

> 本文件仅保留当前任务最近 3 轮独立审核/整改交接，最新在前。超过 3 轮前须先归档最旧轮次至 [归档索引](../INDEX.md)。

## 第 1 轮独立审核

- **任务、日期与基线**　Step 07 · 2026-12-13 · `main` 的 HEAD 为 `6496784ded2957678f0d94598ca465c7a91fee04`，Step 07 仍在工作区。
- **审核等级与结论**　L2 · `APPROVED`。P0、P1、P2 均为空。Step 07 等待用户验收。本轮未改业务代码，未提交。

### 提交与 Step 06 归档

HEAD 等于 `6496784`。提交说明首行是「Step 06: 实现实体牌、虚拟牌 0..N 底牌派生、七大区域与唯一移牌入口」。该提交含 Step 06 的实体牌、区域管理器与 `HeroKill.S06.*`，不含 `ShuffleDrawPile`、`TryInjectFixedDrawOrder`、`DealOpeningHands`、`ShortfallNoRecycle`。`HeroKill.S07` 在该提交里只出现在 `.claude/Plan.md` 的后续验收标准中。工作区另有区域管理器改动、未跟踪的 `HeroKillS07ShuffleDealDrawDiscardTest.cpp`，以及 Step 06 归档。

归档目录含 `INDEX.md`、`STATUS.md`、`REVIEW.md`、`IMPLEMENTATION.md`。与 `6496784` 的原文比对：`REVIEW.md` 在相对链接解析到同一目标后正文一致；`STATUS.md` 与 `IMPLEMENTATION.md` 的结论句和问题 ID 计数不变，原先指向活动区的链接改为指向归档副本。S06-01、S06-02 的 `RESOLVED` 结论保持原样。根索引只新增 Step 06 一行，既有条目未改。提交时的 `DEFERRED.md` 与当前活动区相同，只有「当前无已登记的延期项」，没有延期条目被丢弃。[Step 06 归档](../2026-12-13_Step06_实体牌虚拟牌七大区域与唯一移牌入口审核/INDEX.md) · [核对日志](../../../AutomationReports/Reviewer_S07_R1/Evidence.log)

### 核心契约

| 范围 | 独立复核结果 |
| --- | --- |
| 洗牌 | `ShuffleDrawPile` 从末尾下标走到 1，每步以 `TryNextUniform(i + 1)` 取闭区间 `[0, i]` 的无偏整数并交换。抽样在洗牌流副本上进行，成功后才写回摸牌堆和正式洗牌流。`GetShuffleStream` 返回的是成员引用，写回会进入对局随机管理器。不足两张时不消费随机流。交换不增删实体牌，随后只刷新区内顺序。技能流与电脑决策流无读取。[洗牌](../../../Source/HeroKillCore/Private/Decks/HeroKillCardZoneManager.cpp#L501-L544) · [无偏上界](../../../Source/HeroKillCore/Public/Probability/HeroKillPcg32.h#L73-L80) |
| 指定牌序 | `TryInjectFixedDrawOrder` 不接收随机管理器。指定序列必须与当前摸牌堆同一集合，否则整次拒绝且原序不变。通过后只替换摸牌堆顺序。[注入](../../../Source/HeroKillCore/Private/Decks/HeroKillCardZoneManager.cpp#L546-L593) |
| 开局发牌、摸牌、弃牌 | 三处跨区移动都构造批次并调用 `MoveCards`。发牌按轮次从座位 0 到末座各发一张，牌顶先到座位 0，插入手牌末尾；张数不够则在调用移牌入口前整批拒绝。摸牌从索引 0 起取，牌顶第一张先入手牌；请求 `K` 而只剩 `M` 张时只移走 `M` 张，余量变为抽后剩余，并标记 `ShortfallNoRecycle`。`DrawCards` 不读取弃牌堆。弃牌在牌已位于弃牌堆时于移牌前拒绝，诊断含「已不在手牌」，弃牌堆不追加。[发牌](../../../Source/HeroKillCore/Private/Decks/HeroKillCardZoneManager.cpp#L595-L647) · [摸牌](../../../Source/HeroKillCore/Private/Decks/HeroKillCardZoneManager.cpp#L649-L710) · [弃牌](../../../Source/HeroKillCore/Private/Decks/HeroKillCardZoneManager.cpp#L712-L788) |
| 区内重排 | 洗牌和指定牌序直接写摸牌堆数组，牌的区域仍是摸牌堆。这是同一区域内的顺序刷新。跨区的发牌、摸牌、弃牌没有绕过 `MoveCards`。 |
| 范围边界 | 结果枚举只有 `Exact` 与 `ShortfallNoRecycle`。源码中没有 `Exhausted`、`RecycleDisabled` 的实现，也没有把弃牌堆洗回摸牌堆或做 10 万次压力循环。摸牌不足时的实得行为停在 Step 07。[枚举](../../../Source/HeroKillCore/Public/Decks/HeroKillCardZoneManager.h#L123-L138) |
| 用例 | 四个 `HeroKill.S07.*` 覆盖同种子洗牌复现、指定牌序开局后的双方手牌与牌顶余牌、摸 3 张顺序与余量、重复弃置被拒且弃牌堆无重号。同种子用例还核对洗牌流消费与技能流、电脑决策流隔离，以及洗牌后实体牌集合和摸牌堆归属。[用例](../../../Source/HeroKillTests/Private/HeroKillS07ShuffleDealDrawDiscardTest.cpp#L104-L304) |

### 五项门禁

| 门禁 | 独立复核结果 |
| --- | --- |
| 全中文注释 | 本步新增类型写明职责、依赖和生命周期。洗牌、指定牌序、发牌、摸牌、弃牌写明用途、参数、返回值与失败行为。非显性分支说明了副本抽样、不足两张不消费随机流、余量不足不回收，以及重复弃置的诊断。 |
| 手写源码行数 | `HeroKillCardZoneManager.h` 394 行，`HeroKillCardZoneManager.cpp` 788 行，`HeroKillS07ShuffleDealDrawDiscardTest.cpp` 304 行。最大 788 行，低于 1000 行预警线与 1500 行硬上限。[核对日志](../../../AutomationReports/Reviewer_S07_R1/Evidence.log) |
| UE 5.4.3 Editor 编译 | 第一次 `BuildEditor.bat` 因目标已是最新，3.63 秒退出 0；当时两个对象文件的写入时间不早于对应源码。删除这两个对象文件后再次执行，7/7 完成，编译了区域管理器与 Step 07 测试并重新链接。日志无错误行、无警告行，退出 0。引擎为 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，工具链为 VS2022 14.38.33145、MSVC 14.38.33130、Windows SDK 10.0.19041.0。[首次日志](../../../AutomationReports/Reviewer_S07_R1/Build.log) · [重编日志](../../../AutomationReports/Reviewer_S07_R1/Rebuild.log) |
| 无头自动化回归 | 两次 `RunHeadlessTests.bat` 分别写入 `Reviewer_S07_R1/Run1` 与 `Reviewer_S07_R1/Run2`，进程退出码均为 0，并输出 `**** TEST COMPLETE. EXIT CODE: 0 ****`。两份 `index.json` 均为 `succeeded=19`、`failed=0`、`notRun=0`、`inProcess=0`、`succeededWithWarnings=0`。19 个 `fullTestPath` 与源码声明集合一致，两次报告顺序相同，每条均为 `Success` 且 `warnings=0`、`errors=0`。三份 `Config/*.ini` 的 SHA-256 在两次运行前后保持 `DefaultEngine.ini` = `DC7B5493EEBB3706649F2AA49650715D62BD0A60A4BB51EB5198A0F044260CA9`，`DefaultGame.ini` = `57A6E2062B1D8DC10FA90CAD5BDEC7A98E7A2E8DD2B5B043EF32F24BE2D86AF2`，`DefaultInput.ini` = `640A118BBB5F7744E4F214A3DEDA7ABB70492FBBD486F32E4CFDE73F829B5C53`。[第一次报告](../../../AutomationReports/Reviewer_S07_R1/Run1/index.json) · [第二次报告](../../../AutomationReports/Reviewer_S07_R1/Run2/index.json) |
| Git 洁净 | 11 个候选路径纳入临时索引。`git add -N -A` 后 `git diff --check` 退出 0，独立临时索引 `git add -A` 后 `git diff --cached --check` 退出 0。`GitDiffCheck.bat` 退出 0。真实索引哈希与修改时间保持 `6F7D14A617D2F2AB1F2C4AE3D56E4BFE45153F41783528EEDD53D1AE85559582`，暂存区为空。候选路径无构建生成物。[回写前](../../../AutomationReports/Reviewer_S07_R1/Evidence.log) · [回写后](../../../AutomationReports/Reviewer_S07_R1/TempIndexFinal.log) · [项目门禁](../../../AutomationReports/Reviewer_S07_R1/GitDiffCheck.log) |

证据覆盖 Windows Editor 编译和无头纯 C++ 复核。跨末尾弃牌回收、五区隔离补摸与 10 万次守恒压力回归留在 Step 08，发布包留在 Step 35。本轮只回写 `REVIEW.md` 与 `STATUS.md`。

Step 06 的两轮审核原文已完整归档。归档结论仍是第 2 轮 `L2` `APPROVED`，S06-01 与 S06-02 均为 `RESOLVED`。

- [Step 06 归档](../2026-12-13_Step06_实体牌虚拟牌七大区域与唯一移牌入口审核/INDEX.md)
