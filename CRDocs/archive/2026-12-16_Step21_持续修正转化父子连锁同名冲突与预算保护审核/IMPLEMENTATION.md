# 实施与自测记录（IMPLEMENTATION）

> 本文件保留当前任务（Step 21）最近 3 轮实施与自测交接，最新在前。[归档索引](archive/INDEX.md)

## 第 2 轮实施记录 — Step 21 首轮整改（2026-12-16）

基线为 `main` 的 `3a84acc` 加第 1 轮工作区。按[独立审核记录](REVIEW.md)整改，以下为执行者自测，问题核销交由第 2 轮 `L2` 独立复审。

### 整改与回归

新增 [5 项自动化用例](../Source/HeroKillTests/Private/HeroKillS21ReviewRegressionTest.cpp)，与原 5 项共用[固定牌序夹具](../Source/HeroKillTests/Private/HeroKillS21Fixture.h)。先对整改前的业务代码执行 `Tools\Scripts\RunHeadlessTests.bat --filter StartsWith:HeroKill.S21`，原 5 项通过，当时新增的 4 项均失败，复现祖父尾项缺失且残留 1 帧、转化误放行、子时点顺序错误和未询问抵消。[修复前报告](../AutomationReports/Run_20261216_221156_7ea573/index.json)不含随后补充的救援用例。

| 审核项 | 修改与回归证据 |
| --- | --- |
| `S21-R1-01` | [子时点派发](../Source/HeroKillCore/Private/Skills/HeroKillSkillChain.cpp#L169)保存本层入栈下标，挂起时用 `IsValidIndex` 校验后回写本层。[异步收尾](../Source/HeroKillCore/Private/Skills/HeroKillSkillExecutor.cpp#L954)从保存的队列游标推进一次，避免复用事件帧时读到内层游标。[ThreeLevelsResumeInOrder](../Source/HeroKillTests/Private/HeroKillS21ReviewRegressionTest.cpp#L52)分别覆盖新建帧确认和复用帧放弃，检查孙、父尾项、祖父尾项的先后顺序、实得牌、清栈、预算归零和后续行动。 |
| `S21-R1-01` 关联路径 | [濒死救回](../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L129)后将伤害收尾信息留在最外层伤害后队列。[RescueResumesDamageAfterNestedChoice](../Source/HeroKillTests/Private/HeroKillS21ReviewRegressionTest.cpp#L114)通过测试访问器直接施加伤害构造独立根帧，正式提交救援和放弃响应，核对嵌套非法转化只记跳过、有效子技可响应、根帧关闭和阶段可推进。 |
| `S21-R1-02` | [统一预检](../Source/HeroKillCore/Private/Skills/HeroKillSkillEffects.cpp#L40)只允许主动技能把 `EFF_VIRTUAL_CARD_CONVERT` 作为唯一效果。嵌套时点与直接派发、伤害后派发均可记录不可执行监听者的跳过原因。[PassiveAndMixedRejectedBeforeCost](../Source/HeroKillTests/Private/HeroKillS21ReviewRegressionTest.cpp#L156)验证强制、带选牌费用的可选及混合主动配置，不产生请求、意图、移牌、计次、抽数、自然分母或生效记录。 |
| `S21-R1-03` | 采用审核方案①，[预检要求子时点必须放在末尾](../Source/HeroKillCore/Private/Skills/HeroKillSkillEffects.cpp#L49)，同步和异步统一执行该约束。[RejectNonterminalTimingBeforeDispatch](../Source/HeroKillTests/Private/HeroKillS21ReviewRegressionTest.cpp#L218)隔离先触发再摸牌和连续两次触发，保留先摸牌再触发的同级技能，验证一次响应即可收尾。 |
| `S21-R1-04` | [转化摸牌](../Source/HeroKillCore/Private/Skills/HeroKillVirtualCardConvert.cpp#L589)有抵消名单时复用[锦囊续体](../Source/HeroKillCore/Private/Effects/HeroKillTrickPlay.cpp#L145)，沿用根事件及原始底牌集合，空名单仍直接摸牌。[DrawNullifyAndResolve](../Source/HeroKillTests/Private/HeroKillS21ReviewRegressionTest.cpp#L266)用测试抵消牌验证名单外拒绝后可重试、两底牌抵消和零底牌放行。同步修正同事件去重注释，复用帧不另计预算，三层用例实测分别计 3 次和 1 次。 |

### 五项硬门禁

| 门禁 | 实测证据 |
| --- | --- |
| 中文注释 | 检查工作区 28 个改动及新增源码文件的注释，复核新增夹具、私有锦囊入口、父续体恢复和预检限制的中文说明。 |
| 文件行数 | 用 `[System.IO.File]::ReadAllLines()` 扫描 `Source/` 和 `Tools/` 的 135 个手写文件（含构建面板 HTML），无文件达到 1000 或 1500 行。最长 `HeroKillS19ARegressionTest.cpp` 992 行，`HeroKillSkillExecutor.cpp` 由 993 降至 984 行。执行器仍接近预警线，Step 22 扩展前应复核职责与行数。 |
| 编译 | `Tools\Scripts\BuildEditor.bat`，注册表解析至 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，UE 5.4.3、VS2022 14.38.33145、MSVC 14.38.33130、SDK 10.0.19041.0。HeroKillEditor Win64 Development 完成 38 个构建动作，退出码 0，零错误零编译警告。 |
| 全量无头 | `Tools\Scripts\RunHeadlessTests.bat`（`StartsWith:HeroKill`），进程退出码与 `TEST COMPLETE` 均为 0。[本次报告](../AutomationReports/Run_20261216_221451_75a858/index.json)与源码 96 个用例名逐项一致，保留第 1 轮 91 项，新增 5 项。96/96 成功，失败、含警告、未跑、进行中均为 0。含 10 项 `HeroKill.S21.*` 及 `HeroKill.S19B.Fuzz.RandomActionsInvariant`，30 局正常终局 28、B 组步数截断 2、超预算 0、死锁或故障 0、重放一致 30/30。 |
| Git 洁净 | `Tools\Scripts\GitDiffCheck.bat` 退出码 0，`git diff --check`、`git diff --cached --check` 与 9 个未跟踪源码文件检查通过。Git 提示部分 LF 将转为 CRLF，无空白错误。核对 `git status --short --untracked-files=all` 与索引，未混入构建产物或报告。 |

### 验证边界

限本机 Windows Editor 无头纯 C++ 自动化。抵消牌和伤害根帧使用测试夹具，报告为本机忽略目录中的证据。未实现被动转化、转化伴生效果或子时点后的同技能续跑，均在发动前拒绝或隔离。触发型装备仍归 Step 22，主印实时绑定 [S19B-D01](DEFERRED.md) 归 Step 23～24，正式内容与发布包实机分别归 Step 34、35。

## 第 1 轮实施记录 — Step 21 持续修正禁用恢复、底牌转化、父子连锁、同名冲突与循环预算保护（2026-12-15）

### 一、逐项实施明细

1. **持续光环修正与禁用／恢复不重影**
   - 新增 [HeroKillSkillAuras.h](../Source/HeroKillCore/Public/Skills/HeroKillSkillAuras.h) / [HeroKillSkillAuras.cpp](../Source/HeroKillCore/Private/Skills/HeroKillSkillAuras.cpp)：实现无缓存的实时被动光环汇总器 `FHeroKillSkillAuras`（`DeriveSeatAura` / `ResolveEffectiveStrikeLimit`），支持攻击范围（`EFF_AURA_ATTACK_RANGE`）、攻防距离（`EFF_AURA_DISTANCE_OFFSET`）、手牌上限（`EFF_AURA_HAND_LIMIT`）、出杀次数（`EFF_AURA_STRIKE_LIMIT`）与增减伤（`EFF_AURA_DAMAGE_MOD`）实时聚合。
   - 在 [HeroKillSkillRegistry.h](../Source/HeroKillCore/Public/Skills/HeroKillSkillRegistry.h) / [HeroKillSkillRegistry.cpp](../Source/HeroKillCore/Private/Skills/HeroKillSkillRegistry.cpp) 新增幂等恢复接口 `TryEnable` 与共用在位判定 `IsInstanceAnchoredAndEnabled`；光环实时接入 [HeroKillEquipmentPlay.cpp](../Source/HeroKillCore/Private/Effects/HeroKillEquipmentPlay.cpp)、[HeroKillTurnFlow.cpp](../Source/HeroKillCore/Private/Turns/HeroKillTurnFlow.cpp)、[HeroKillStrikePlay.cpp](../Source/HeroKillCore/Private/Effects/HeroKillStrikePlay.cpp) 与 [HeroKillDamagePlay.cpp](../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp)，确保禁用即时撤回、重复恢复绝不重影叠加。
2. **转化技（`0..N` 底牌生成虚拟牌并锁入结算区）**
   - 新增 [HeroKillVirtualCardConvert.h](../Source/HeroKillCore/Public/Skills/HeroKillVirtualCardConvert.h) / [HeroKillVirtualCardConvert.cpp](../Source/HeroKillCore/Private/Skills/HeroKillVirtualCardConvert.cpp)：实现 `EFF_VIRTUAL_CARD_CONVERT` 的 `0..N` 底牌只读预检（数量、去重、允许来源区域 `Hand`/`Equipment`、颜色、可选花色 `RequiredSuit`、可选卡牌类型 `RequiredCategory` 与目标牌使用前提），非法组合零变更直接拒绝；正式提交时构造 `FHeroKillVirtualCard`、将 `1..N` 底牌锁入绑定根事件号的结算区（`0` 底牌零物理移牌），并按目标牌定义完成或挂起结算、收尾入弃牌堆。
   - 接入 [HeroKillEventStack.cpp](../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp)（意图预检）、[HeroKillSkillExecutor.cpp](../Source/HeroKillCore/Private/Skills/HeroKillSkillExecutor.cpp)（提交分派）、[HeroKillSkillRegistry.cpp](../Source/HeroKillCore/Private/Skills/HeroKillSkillRegistry.cpp)（允许装备区来源时的实时重验）、[HeroKillSkillEffects.cpp](../Source/HeroKillCore/Private/Skills/HeroKillSkillEffects.cpp) 与 [HeroKillBattle.h](../Source/HeroKillCore/Public/Battle/HeroKillBattle.h)（`GetLastConvertedVirtualCard`）。
3. **父子技能连锁、四元组去重与三种同名冲突策略**
   - 新增 [HeroKillSkillChain.h](../Source/HeroKillCore/Public/Skills/HeroKillSkillChain.h) / [HeroKillSkillChain.cpp](../Source/HeroKillCore/Private/Skills/HeroKillSkillChain.cpp)：实现父子技能续体压栈 `ParentSkillTriggerStack` 与同步／异步恢复父游标、四元组 `(EventId, SourceInstanceId, EffectIdx, JudgeUnit)` 去重表 `TriggeredSkillDedupKeys`、`ReentryPolicy::Deny` 嵌套自身重入拦截，以及 `EFF_TRIGGER_TIMING` 嵌套时点派发。
   - 在 [HeroKillSkillDefinition.h](../Source/HeroKillCore/Public/Skills/HeroKillSkillDefinition.h)、[HeroKillSkillRegistry.h](../Source/HeroKillCore/Public/Skills/HeroKillSkillRegistry.h) / [HeroKillSkillRegistry.cpp](../Source/HeroKillCore/Private/Skills/HeroKillSkillRegistry.cpp) 与 [HeroKillSkillJson.cpp](../Source/HeroKillData/Private/StaticData/HeroKillSkillJson.cpp) 新增 `EHeroKillSameNameConflictPolicy`（`Reject` / `Merge` / `Independent`）、贡献者集合 `FHeroKillSkillContributor`、`TryRegisterWithPolicy`、`TryRemoveContributor` 与 `GetMergedActiveProbBonusBp`；合并技能共享实例、一次判定与一份限次，移除单个贡献者后即时按余项重算。
4. **异常递归预算熔断与诊断快照增强**
   - 扩展 [HeroKillEventTypes.h](../Source/HeroKillCore/Public/Events/HeroKillEventTypes.h) `FHeroKillBudgetDiagnostic` 与 [HeroKillEventStack.cpp](../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp) `CheckEventBudget`：互锁循环触发 `BudgetExceeded` 时完整导出触发事件链 `TriggerEventTrace`、事件号链 `OperationEventChain`、当前局面快照（双方体力/手牌数/摸弃堆余量）、随机种子与玩家输入序列，不误标内部故障且不伪装为平局。
5. **自动化回归与已有用例适配**
   - 新增 [HeroKillS21AdvancedSkillsTest.cpp](../Source/HeroKillTests/Private/HeroKillS21AdvancedSkillsTest.cpp)（5 项 `HeroKill.S21.*` 用例）：`Aura.DisableRemovesAndReenableRestoresOnce`、`VirtualConvert.ZeroOneMultiBaseAndIllegalRejected`、`Chain.ParentChildResumeAndDedupNoReentry`、`SameNameConflict.RejectMergeAndIndependent`、`Budget.MutualRecursionHaltsWithFullDiagnostic`。
   - 因 `EFF_VIRTUAL_CARD_CONVERT` 已在本步正式落地，将 [HeroKillS20R2HardeningTest.cpp](../Source/HeroKillTests/Private/HeroKillS20R2HardeningTest.cpp) 的 `ActiveConvertRejectedZeroLoss` 适配为使用 Step 22 才落地的 `EFF_FOLLOWUP_STRIKE`，继续守护未实现主动效果零损耗拒绝契约。

### 二、五项硬门禁自测结果（第 1 轮）

| 门禁 | 执行命令 / 检查方式 | 结果 |
| --- | --- | --- |
| 1. 全中文注释与接口契约 | 复核全部新增模块（`FHeroKillSkillAuras`、`FHeroKillVirtualCardConvert`、`FHeroKillSkillChain`）与修改接口的中文职责、参数、返回值与边界说明 | 通过 |
| 2. 1000 / 1500 行红线 | 使用 `[System.IO.File]::ReadAllLines()` 按物理行统计 `Source/` 与 `Tools/` 全部 132 个手写源文件 | 通过，全工程 0 个文件 ≥ 1000 行；最长 `HeroKillSkillExecutor.cpp` 993 行、`HeroKillS19ARegressionTest.cpp` 992 行、`HeroKillS19BFuzzTest.cpp` 944 行、`HeroKillEventStack.cpp` 902 行、`HeroKillSkillRegistry.cpp` 881 行 |
| 3. UE 5.4.3 Editor 编译 | `Tools\Scripts\BuildEditor.bat`（`D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS2022 14.38.33145 / MSVC 14.38.33130 / SDK 10.0.19041.0） | 通过，退出码 `0`，零错误零警告 |
| 4. 无头全量自动化回归 | `Tools\Scripts\RunHeadlessTests.bat`（`StartsWith:HeroKill`） | 通过，退出码 `0`，发现 91 项，成功 91、失败 0、警告 0、未跑 0；含 Step 19B 30 局固定种子压测与 5 项 `HeroKill.S21.*`。[报告](../AutomationReports/Run_20261215_213336_9d9172/index.json) |
| 5. Git 洁净门禁 | `Tools\Scripts\GitDiffCheck.bat`（`git diff --check`、`git diff --cached --check` 与未跟踪文件扫描） | 通过，退出码 `0`，无空白错误与跟踪的构建脏产物 |

### 三、未验证边界

- 仅在 Windows Editor 与无头纯 C++ 环境验证；触发型装备接入共用入口与当前版逐牌逐英雄全量回归归 Step 22，主印实时绑定 `S19B-D01` 归 Step 23～24，正式 V1 内容与发布包实机分别归 Step 34、35。
