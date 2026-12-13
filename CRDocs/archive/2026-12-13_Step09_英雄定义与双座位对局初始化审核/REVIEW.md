# 独立审核记录（REVIEW）

> 本文件仅保留当前任务最近 3 轮独立审核/整改交接，最新在前。超过 3 轮前须先归档最旧轮次至 [归档索引](../INDEX.md)。

## 第 1 轮独立审核

- **任务、日期与基线**　Step 09 · 2026-12-13 · `main` 的 HEAD 为 `fb58ac6d3bf712596616f85cb894c6f301db35ed`，Step 09 仍在工作区。
- **审核等级与结论**　L2 · `APPROVED`。P0、P1、P2 均为空。本轮未改业务代码，未提交。

### 提交与 Step 08 归档

HEAD 等于 `fb58ac6`。提交说明首行是「Step 08: 实现跨牌堆末尾弃牌回收、五区隔离与 10 万次移牌守恒压力回归」。该提交的源码没有 `TryStart`、`TrySetCurrentHp`、`LoadHeroDefinitions`、`FHeroKillHeroDefinition` 或 `HeroKill.S09`。工作区另有英雄、玩家、对局、英雄 JSON 解析，以及 Step 08 归档。`docs/ManifestSchema.md` 与 `Content/GameData/Heroes/demo_heroes.json` 相对 HEAD 无差异。

归档目录含 `INDEX.md`、`STATUS.md`、`REVIEW.md`、`IMPLEMENTATION.md`。与 `fb58ac6` 的原文比对：`REVIEW.md` 与 `IMPLEMENTATION.md` 在相对链接解析到同一目标后正文一致；`STATUS.md` 的结论句和 `APPROVED` / `P0` / `P1` / `P2` 计数不变，原先指向活动区的链接改为指向归档副本。根索引只新增 Step 08 一行，既有条目未改。[Step 08 归档](../2026-12-13_Step08_跨末尾弃牌回收五区隔离与十万次守恒压测审核/INDEX.md) · [核对日志](../../../AutomationReports/Reviewer_S09_R1/Evidence.log)

### 核心契约

| 范围 | 独立复核结果 |
| --- | --- |
| 英雄字段与缺省 | 模型含英雄 ID、名称、阵营、初始体力、体力上限、自带技能、主印槽、辅印槽、资源路径和启用标志。JSON 没写阵营、印槽和资源路径时保留空字符串、`0`、`0`、空字符串。冻结演示文件因此仍能整批加载。[定义](../../../Source/HeroKillCore/Public/Heroes/HeroKillHeroDefinition.h#L16-L49) · [可选字段](../../../Source/HeroKillData/Private/StaticData/HeroKillHeroJson.cpp#L163-L167) |
| 整批拒绝 | `Validate` 拒绝体力上限小于等于 0、初始体力越出 `1..MaxHp`、负数印槽，以及非字母、数字、下划线的技能 ID。诊断非空时不返回新快照。存储层只在成功时替换活动快照，失败后旧指针保持不变。[校验](../../../Source/HeroKillCore/Private/Heroes/HeroKillHeroDefinition.cpp#L34-L81) · [发布](../../../Source/HeroKillData/Private/StaticData/HeroKillGameDataLoader.cpp#L903-L917) · [存储](../../../Source/HeroKillData/Private/StaticData/HeroKillGameDataStore.cpp#L8-L20) |
| 双座位与深拷贝 | `TryStart` 在临时对局里复制牌表和双方英雄，展开共享牌堆，再调用已有 `DealOpeningHands`。成功后才替换当前对局。局外随后改请求里的英雄或内容版本，不会写进已经复制的玩家快照。座位 0 与座位 1 是两份玩家状态。体力、持续状态和牌区视图按座位分开。回合计数与整局计数开局为 0。[开局](../../../Source/HeroKillCore/Private/Battle/HeroKillBattle.cpp#L24-L76) |
| 模块边界 | `HeroKillCore.Build.cs` 相对 HEAD 无差异，仍只依赖 UE `Core`。`HeroKillData.Build.cs` 相对 HEAD 无差异，公开依赖 `Core` 与 `HeroKillCore`，私有依赖 `Json`。Core 头文件不包含 Data。 |
| 范围边界 | 新代码没有六阶段枚举、回合末清理或操作权限校验。发牌不直接改区域数组。 |
| 用例 | `HeroKill.S09.HeroJson.LoadAndRejectIllegalFields` 覆盖演示文件加载、缺省字段、体力上限 0、负主印槽、含空白的技能 ID，以及失败后旧快照不变。`HeroKill.S09.Battle.DualSeatIsolationAndDealConservation` 覆盖双方体力、技能数量、印槽、状态隔离、局外修改不影响快照，以及开局后 8 张实体牌守恒。 |

### 五项门禁

| 门禁 | 独立复核结果 |
| --- | --- |
| 全中文注释 | 英雄、玩家、对局和开局请求写明职责、依赖和生命周期。`Validate`、`TryStart`、体力与持续状态写入写明参数、返回值与失败行为。可选字段缺省、临时对局失败不替换、体力为 0 只改存活标志，这三处都有中文说明。 |
| 手写源码行数 | 本步触及的手写源码最大为 `HeroKillGameDataLoader.cpp` 的 919 行。英雄解析 221 行，路径解析 94 行，对局实现 94 行，Step 09 测试 277 行。均低于 1000 行预警线与 1500 行硬上限。[核对日志](../../../AutomationReports/Reviewer_S09_R1/Evidence.log) |
| UE 5.4.3 Editor 编译 | 第一次 `BuildEditor.bat` 因目标已是最新，2.93 秒退出 0；当时八个对象文件已经存在。删除这些对象文件后再次执行，15/15 完成，编译了英雄、玩家、对局、路径、英雄 JSON、加载器和两份测试并重新链接。日志无错误行、无警告行，退出 0。引擎为 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，工具链为 VS2022 14.38.33145、MSVC 14.38.33130、Windows SDK 10.0.19041.0。[首次日志](../../../AutomationReports/Reviewer_S09_R1/Build.log) · [重编日志](../../../AutomationReports/Reviewer_S09_R1/Rebuild.log) |
| 无头自动化回归 | 两次 `RunHeadlessTests.bat` 分别写入 `Reviewer_S09_R1/Run1` 与 `Reviewer_S09_R1/Run2`，进程都跑到结束，退出码均为 0，并输出 `**** TEST COMPLETE. EXIT CODE: 0 ****`。两份 `index.json` 均为 `succeeded=24`、`failed=0`、`notRun=0`、`inProcess=0`、`succeededWithWarnings=0`。24 个 `fullTestPath` 与源码声明集合一致，两次报告顺序相同，每条均为 `Success` 且 `warnings=0`、`errors=0`。两个 `HeroKill.S09.*` 与 10 万次用例都是 `Success`。三份 `Config/*.ini` 的 SHA-256 在两次运行前后保持 `DefaultEngine.ini` = `DC7B5493EEBB3706649F2AA49650715D62BD0A60A4BB51EB5198A0F044260CA9`，`DefaultGame.ini` = `57A6E2062B1D8DC10FA90CAD5BDEC7A98E7A2E8DD2B5B043EF32F24BE2D86AF2`，`DefaultInput.ini` = `640A118BBB5F7744E4F214A3DEDA7ABB70492FBBD486F32E4CFDE73F829B5C53`。[第一次报告](../../../AutomationReports/Reviewer_S09_R1/Run1/index.json) · [第二次报告](../../../AutomationReports/Reviewer_S09_R1/Run2/index.json) |
| Git 洁净 | 20 个候选路径纳入临时索引。`git add -N -A` 后 `git diff --check` 退出 0，独立临时索引 `git add -A` 后 `git diff --cached --check` 退出 0。`GitDiffCheck.bat` 退出 0。真实索引哈希与修改时间保持 `C77A9122479E5CB6A3B234EE494C32B7EC001B3ED252C71E39C8FB6F5F3ECBA8`，暂存区为空。候选路径无构建生成物。[回写前](../../../AutomationReports/Reviewer_S09_R1/Evidence.log) · [回写后](../../../AutomationReports/Reviewer_S09_R1/TempIndexFinal.log) · [项目门禁](../../../AutomationReports/Reviewer_S09_R1/GitDiffCheck.log) |

证据覆盖 Windows Editor 编译和无头纯 C++ 复核。六阶段、回合末清理和操作权限留在 Step 10，发布包留在 Step 35。本轮只回写 `REVIEW.md` 与 `STATUS.md`。

Step 08 的审核原文已完整归档。归档结论仍是第 1 轮 `L2` `APPROVED`，P0、P1、P2 均为空。

- [Step 08 归档](../2026-12-13_Step08_跨末尾弃牌回收五区隔离与十万次守恒压测审核/INDEX.md)
