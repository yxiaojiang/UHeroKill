# 独立审核记录（REVIEW）

> 本文件仅保留当前任务最近 3 轮独立审核/整改交接，最新在前。超过 3 轮前须先归档最旧轮次至 [归档索引](../INDEX.md)。

## 第 1 轮独立审核

- **任务、日期与基线**　Step 19 · 2026-12-13 · `main` 的 HEAD 为 `bc58830eb66cf557f0ffa6ee338e9760818672a0`，Step 19 仍在工作区。
- **审核等级与结论**　L2 · `APPROVED`。P0、P1、P2 均为空。本轮未改业务代码，未提交。

### 提交与 Step 18 归档

HEAD 等于 `bc58830eb66cf557f0ffa6ee338e9760818672a0`。提交说明首行是「Step 18: 实现七级概率漏斗日志、10 万次批量模拟与 5σ 统计回归」。该提交的源码没有 `FHeroKillSkillRegistry`、`HeroKill.S19` 或 `SkillsById`。工作区另有技能定义、注册队列、技能 JSON 校验和 Step 19 测试，以及 Step 18 归档。`HeroKillCore.Build.cs` 与 `HeroKillData.Build.cs` 相对 HEAD 无差异。

归档目录含 `INDEX.md`、`STATUS.md`、`REVIEW.md`、`IMPLEMENTATION.md`。与 `bc58830` 的原文比对：`REVIEW.md` 与 `IMPLEMENTATION.md` 在相对链接解析到同一目标后正文一致；`STATUS.md` 的结论句和 `APPROVED` / `P0` / `P1` / `P2` 计数不变，原先指向活动区的链接改为指向归档副本。根索引只新增 Step 18 一行，既有条目未改。[Step 18 归档](../2026-12-13_Step18_七级漏斗与十万次五西格玛回归审核/INDEX.md) · [核对日志](../../../AutomationReports/Reviewer_S19_R1/Evidence.log)

### 核心契约

| 范围 | 独立复核结果 |
| --- | --- |
| 技能 JSON | 独立文件校验技能 ID、发动方式、监听时点、条件、目标规则、费用、判定单位、计次策略、优先级、每回合和整局上限、重置时点、基础万分比、效果序列和重入策略。未知条件、未知效果或 `baseProbBp` 超出 `0..10000` 记入诊断，整批不替换已有技能表。演示批次仍加载 5 条技能。加载器只增加路径解析、前置声明和一次调用，相对 HEAD 为 23 行增、1 行删，现为 977 行。[技能解析](../../../Source/HeroKillData/Private/StaticData/HeroKillSkillJson.cpp#L85-L340) · [接入](../../../Source/HeroKillData/Private/StaticData/HeroKillGameDataLoader.cpp#L962-L968) |
| 注册 | 英雄自带、主印、装备、临时状态共用同一登记入口。同一持有者、来源类别和定义 ID 只登记一份。实例号从 1 递增，不按槽位跳号。[登记](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillRegistry.cpp#L75-L103) |
| 排序与重验 | 顺序是阶段升序、优先级降序、从当前行动者起算的座次、再按来源类别、定义 ID、实例号和效果序号升序。出队执行前和确认提交前共用重验。来源不在、持有者阵亡、技能禁用、条件或目标失效、费用或限次不足都跳过。跳过记录的扣费、计次和抽数标志保持 false，接口不接收随机流。拆装备、禁用和击杀三种后序都走这条路径。[排序](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillRegistry.cpp#L27-L60) · [重验](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillRegistry.cpp#L158-L243) |
| 范围边界 | `HeroKillCore` 仍只依赖 UE `Core`。`HeroKillData` 依赖 Core 与 HeroKillCore，方向没有反过来。计次策略只保存，不执行扣次。没有主动取消零损耗、锁定技自动生效，也没有可选概率技放弃不进分母。 |

### 五项门禁

| 门禁 | 独立复核结果 |
| --- | --- |
| 全中文注释 | 技能定义、实例、队列和注册表的公开类型与方法写明职责、依赖、生命周期、参数、返回值与失败行为。重复登记不分配新号、确认前再查一次、整批失败不替换技能表，这三处都有中文说明。 |
| 手写源码行数 | 本步改动文件最大为 `HeroKillGameDataLoader.cpp` 的 977 行，低于 1000 行预警线。技能解析 341 行，注册实现 243 行，注册头文件 221 行，Step 19 测试 230 行。均低于 1500 行硬上限。[核对日志](../../../AutomationReports/Reviewer_S19_R1/Evidence.log) |
| UE 5.4.3 Editor 编译 | 第一次 `BuildEditor.bat` 报告目标已是最新，退出 0。删除注册、技能解析、加载器和相关测试的对象文件后再次执行，13/13 完成并重新链接，退出 0，日志无错误行、无警告行。引擎为 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，工具链为 VS2022 14.38.33145、MSVC 14.38.33130、Windows SDK 10.0.19041.0。[首次日志](../../../AutomationReports/Reviewer_S19_R1/Build.log) · [重编日志](../../../AutomationReports/Reviewer_S19_R1/Rebuild.log) |
| 无头自动化回归 | 两次 `RunHeadlessTests.bat` 分别写入 `Reviewer_S19_R1/Run1` 与 `Reviewer_S19_R1/Run2`，进程都跑到结束，退出码均为 0，并输出 `**** TEST COMPLETE. EXIT CODE: 0 ****`。两份 `index.json` 均为 `succeeded=52`、`failed=0`、`notRun=0`、`inProcess=0`、`succeededWithWarnings=0`。52 个 `fullTestPath` 与源码声明集合一致，两次报告顺序相同，每条均为 `Success` 且 `warnings=0`、`errors=0`。三个 `HeroKill.S19.*` 都是 `Success`。三份 `Config/*.ini` 的 SHA-256 在两次运行前后保持 `DefaultEngine.ini` = `DC7B5493EEBB3706649F2AA49650715D62BD0A60A4BB51EB5198A0F044260CA9`，`DefaultGame.ini` = `57A6E2062B1D8DC10FA90CAD5BDEC7A98E7A2E8DD2B5B043EF32F24BE2D86AF2`，`DefaultInput.ini` = `640A118BBB5F7744E4F214A3DEDA7ABB70492FBBD486F32E4CFDE73F829B5C53`。[第一次报告](../../../AutomationReports/Reviewer_S19_R1/Run1/index.json) · [第二次报告](../../../AutomationReports/Reviewer_S19_R1/Run2/index.json) |
| Git 洁净 | 17 个候选路径纳入临时索引。`git add -N -A` 后 `git diff --check` 退出 0，独立临时索引 `git add -A` 后 `git diff --cached --check` 退出 0。`GitDiffCheck.bat` 退出 0。真实索引哈希与修改时间保持 `7427EC715785B8B77BDBFC15262A19192899A41C2F6036B81DFDFD36FBB09C2D`，暂存区为空。候选路径无构建生成物。[回写前](../../../AutomationReports/Reviewer_S19_R1/Evidence.log) · [回写后](../../../AutomationReports/Reviewer_S19_R1/TempIndexFinal.log) · [项目门禁](../../../AutomationReports/Reviewer_S19_R1/GitDiffCheck.log) |

证据覆盖 Windows Editor 编译和无头纯 C++ 复核。主动取消、锁定技自动生效、可选概率技放弃不进分母，以及按发动/按成功的完整扣次留在 Step 20。用户已要求做到 Step 19 后停止，本轮不进入 Step 20。发布包留在 Step 35。本轮只回写 `REVIEW.md` 与 `STATUS.md`。

Step 18 的审核原文已完整归档。归档结论仍是第 1 轮 `L2` `APPROVED`，P0、P1、P2 均为空。

- [Step 18 归档](../2026-12-13_Step18_七级漏斗与十万次五西格玛回归审核/INDEX.md)
