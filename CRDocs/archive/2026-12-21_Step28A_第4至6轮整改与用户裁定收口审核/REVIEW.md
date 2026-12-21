# Step 28A 第 4～6 轮独立审核与用户裁定收口（归档）

> 本文件自活动区 `CRDocs/REVIEW.md` 完整移出归档，相对路径已按归档层级调整。结论、问题 ID 与证据边界未改。

# 独立审核记录（REVIEW）

## Step 28A 第 6 轮收口（2026-12-21 · 用户裁定）

**APPROVED**。用户明确指示跳过第 6 轮独立复审，直接将 Step 28A 置为 `APPROVED`。本记录不是独立审核者复跑结论。基线 `main@a5cf980`，实现提交 `d18f28d`。

### 用户裁定范围

- 第 5 轮独立复审已核销玩法项，P0、P1 均为 0，仅余 P2 `S28A-R5-01`。
- 第 6 轮送审已将 [HeroKillJudgment.cpp 第 536 行](../../../Source/HeroKillCore/Private/Effects/HeroKillJudgment.cpp#L536)与[第 681 行](../../../Source/HeroKillCore/Private/Effects/HeroKillJudgment.cpp#L681)改为“翻牌前已取消（Cancelled）”。
- 执行者自测：含行尾复扫 31 个差异源码 `NON_CJK_COMMENTS = 0`；[全量 154/154](../../../AutomationReports/Run_20261221_120508_061ff1/index.json)；编译退出 0。
- `S28A-R5-01` 按用户裁定记为 `RESOLVED`。既有核销项维持 `RESOLVED`。

### 证据边界

限本机 Windows Editor 无头与纯内存隔离夹具，未验 UI、正式牌将或发布包。第 6 轮未做独立探针复跑。停在 Step 28A，待用户决定是否进入 Step 28B。

## Step 28A 第 5 轮独立复审（2026-12-21 · L2）

**REJECTED**。第 4 轮 3 项均 RESOLVED，已核销 7 项未见回归。P0、P1 均为 0。新增 1 项 P2，唯一未过的是[全中文注释硬门禁](../../../.claude/Plan.md#L11)。基线 `main@a5cf980`。本轮没有发现需要修改玩法逻辑的问题。

### P2 · OPEN

**S28A-R5-01　两处行尾注释遗漏中文。** 对 22 个跟踪差异和 9 个新增源码逐个提取行注释及块注释，包含行尾。独立注释行未见纯英文，行尾另有 2 处，均为本步新增的 `OutcomeStatus = 3; // Cancelled`，见 [HeroKillJudgment.cpp 第 536 行](../../../Source/HeroKillCore/Private/Effects/HeroKillJudgment.cpp#L536)和[第 681 行](../../../Source/HeroKillCore/Private/Effects/HeroKillJudgment.cpp#L681)。[结果码定义](../../../Source/HeroKillCore/Public/Events/HeroKillResumeTypes.h#L168)已列出对应关系。请将两处改为“翻牌前已取消（Cancelled）”或删除冗余注释，再按含行尾的口径复扫。送审记录的零命中未能复现。

### RESOLVED 与独立复测

[独立探针](../../../AutomationReports/Run_20261221_115153_372a1b/index.json)复用三席建局，独立编排响应与断言，1 项内 22 个场景全部通过，退出 0。首次扩展夹具把子时点放在摸牌之前，违反[效果末位校验](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillEffects.cpp#L90)，[该次结果](../../../AutomationReports/Run_20261221_115111_a5c592/index.json)不用于判定业务缺陷。仅调整临时夹具后复跑。

- **S28A-R1-01**　[队列收尾](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillDamageAndPhaseHooks.cpp#L145)区分同步返回、异步父子链和已让位的外层确认。[救回收尾](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L189)按派发前后事件号绑定新队列。场景 13 席 0、2 均有可选受伤摸牌，0 拒绝独立确认后双方各 3 血。场景 14 仅 2 有受伤技，反击 4 伤后 0 放弃自救、1 给药，0 回 1 血、2 仍 3 血。两路均脱离濒死，恢复席 2 原 SourceEventId、栈深 2，RequestSeq 递增，拒绝旧响应后原窗口仍在，补刀至 2 血并拒绝二次确认，栈空、无请求、无故障。
- **同步与子链**　场景 16 强制摸牌只增 1 张。17～21 分别覆盖强制父技接可选子技、救回后接子技、可选父子均发动、父子均强制及复用事件帧。父子各摸 1 张，恢复原确认时净增 2 张，继续补刀并清栈，未见双重推进。
- **S28A-R1-03**　[体力流失标志](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L171)隔离普通受伤派发。场景 15 席 0 与敌 1 均持普通受伤摸牌技，0 从 1 血自减后由 2 救回，直接收到席 1 的 SkillConfirm，0、1 分别为 1、3 血。未向 0 发确认，1 拒绝后无请求、无濒死、栈深 0。
- **S28A-R4-01**　原[回归夹具 159](../../../Source/HeroKillTests/Private/HeroKillS28ARegressionFixesTest.cpp#L159)及[阶段夹具 169](../../../Source/HeroKillTests/Private/HeroKillS28AResumeAndJudgmentTest.cpp#L169)已补中文阶段说明。
- **既有 7 项**　S28A-R1-02、04、05、06、07、S28A-R2-01、S28A-R3-01 维持核销。[永久回归](../../../Source/HeroKillTests/Private/HeroKillS28ARegressionFixesTest.cpp)覆盖转伤、决斗、反制环、改判来源、双取消顺序及雷击移交。独立探针另复测 K16、K18～K21、求药前中打断及 B289 四分支，含 K20 非终局栈空仅移交一次、终局不移交。

### 其余门禁与归档

- 行数按 Source、Tools 下 h/cpp/cs/py/bat 计 184 个，另 1 个 HTML，排除缓存和外部 bundle.py。最长 HeroKillS19ARegressionTest.cpp 992 行，均低于 1000。
- 移除临时源码后以 -NoUBTMakefiles 重链 5/5，Tools/Scripts/BuildEditor.bat 退出 0，未见编译警告。UE 5.4.3 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS 2022 14.38.33145、SDK 10.0.19041.0。
- RunHeadlessTests.bat [独立全量](../../../AutomationReports/Run_20261221_115251_ba0793/index.json)完成日志及进程退出 0，154/154，失败、警告成功、漏跑、进行中均为 0。与[第 4 轮基准](../../../AutomationReports/Run_20261221_113857_d9b877/index.json)、[本轮送审](../../../AutomationReports/Run_20261221_114635_ea3c0c/index.json)按 fullTestPath 比对，三份各 154 个唯一名称，双向差集为空，含 S28A 9 项与 S19B Fuzz。
- Git 两项 diff --check 通过，无构建产物混入，运行前后 %LOCALAPPDATA% 下均无 HeroKill。核验[归档总索引](../INDEX.md)、[第 2 轮目录索引](../2026-12-21_Step28A_第2轮整改与独立复审审核/INDEX.md)、实施和审核原文及链接，活动区保留第 3～5 轮。限 Windows Editor 无头与内存夹具，未验 UI、正式牌将或发布包。

**下一步**　仅处理 S28A-R5-01，保留本轮玩法核销结果。第 6 轮送审前归档第 3 轮并更新两级索引。停在 Step 28A。

## Step 28A 第 4 轮独立复审（2026-12-21 · L2）

**REJECTED**。原 3 项中 S28A-R3-01 核销，S28A-R1-01、S28A-R1-03 仍 OPEN。P0 为 0、P1 为 2，另有 1 项 P2 注释问题。基线 `main@a5cf980`，核对 21 个已跟踪源码差异和 9 个新增源码。依据 [004 恢复契约](../../../PlanDocs/HK-CORE-004/PROPOSAL.md#L27)及[玩法纪要](../../../.claude/contexts/requirements-2026-12-18.md)。行号按本轮工作树。

### P1 · OPEN

**S28A-R1-01　反击引出第二个确认或被救回时，原掉血窗口无法恢复。** [独立复跑](../../../AutomationReports/Run_20261221_113738_40dfe6/index.json)和[扩展探针](../../../AutomationReports/Run_20261221_113809_fc7b82/index.json)均复现。三席 0 真人、1 友、2 敌，0→2，2 放弃防御实扣至 3 血，停在 2 的 AfterTakeDamage 可选摸牌确认（事件 2），插入 2→0 反击。以下两路响应均成功，随后无请求、无故障、已脱离濒死，栈深却为 3，无法再补刀。

- 场景 13 给 0 也配置相同受伤技。反击 1 伤，0 放弃防御，确实先收到独立事件的 SkillConfirm，选择 Decline 后双方各 3 血。[伤害后队列 137–142、181–203](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillDamageAndPhaseHooks.cpp#L181) 弹回旧技能后在非异步标志分支直接返回。[弹子帧](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L551) 仅登记结果，仍需推进反击帧。
- 场景 14 只有 2 持受伤技。反击 4 伤，0 放弃防御和自救，1 给药。0 回到 1 血、2 仍为 3 血。[救回收尾 184–203](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L184) 仅凭 SkillTrigger.bActive 将外层让位队列误作本次新挂起，提前返回。
- 须区分本次新触发、外层让位和同步调用者，按实际事件归属只推进一次。两例均补永久断言，反击结清后原 SourceEventId 不变、重签 RequestSeq、拒旧响应，再补刀至 2 血，最终无请求且栈空。

**S28A-R1-03　B289 自减救回误派普通受伤技能。** 扩展探针场景 15 用 0 电脑、2 真人队友、1 敌，仅 0 配普通 AfterTakeDamage 可选摸牌。0 从 1 血自减到 0，0 过、2 给药，出现席 0 的 SkillConfirm（枚举 5），栈深 2。拒绝后才完成对 1 的独立伤害并清栈。[自减入口](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L574) 将来源设为 INDEX_NONE，但[救回分支](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L664) 仍传 true，[受伤匹配](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillDamageAndPhaseHooks.cpp#L65) 仅检查目标。须保留体力流失与实际伤害的区别，救回不得给自减者普通受伤机会，目标独立伤害仍可正常触发。补带监听者的正反断言。

### RESOLVED 与通过的分支

- **S28A-R3-01 RESOLVED**。场景 7、8 用同源两刀首刀实伤后反击 4 伤杀 0。非终局先保留归属 0，首刀确认结束才按 [B132 收尾](../../../Source/HeroKillCore/Private/Events/HeroKillEventResumeRouter.cpp#L413)，1 仍 3 血，底牌已弃、到期状态清空，ActiveSeat 变 1、Start、RoundCount 仅增 1，1 手牌未增，无末奖请求和残栈。换真人 0 死亡判 EnemyWin，归属和计数不变。
- **R1-01 部分通过**。K16 当前被问的 1 死后跳过，外层 0 无回复死亡判负。K18 外层 2 求药中内层 0 死判负。两者真人手牌实体序列保留，无请求、栈空、IsDying 为假。场景 2、3 反击普通命中和交闪均回同一事件确认，新序号拒旧输入，原伤不重扣，再补刀并拒绝第二次受伤确认后清栈。场景 4 分别在 TransferDamageRespond 和 DyingRescue 插入攻击，恢复时目标各为 4、0 血，最后救回至 1。
- **R1-03 部分通过**。K19 单杀 0→{1,1} 首刀被闪，追击中及第二刀前均按父事件查到结算底牌，1 最终 2 血，弃牌仅增闪和杀。K21 外层 0→2，反击 2→0 交闪后先追击再恢复父防御，双方 3 血，未冲突或故障。B274+B76 停第二刀通过。B289 无监听时救活、非终局豁免、终局、未豁免四路目标分别为 3、3、4、4 血。
- **S28A-R1-02、04、05、06、07 和 S28A-R2-01 维持 RESOLVED**。复核[永久回归](../../../Source/HeroKillTests/Private/HeroKillS28ARegressionFixesTest.cpp#L227)与全量结果，转伤救回、多轮决斗、反制环、独立改判来源、双取消顺序、雷击死亡移交及终局保牌未见回归。本轮未重建历轮全部临时探针。

### 五项门禁与归档

1. **S28A-R4-01 · P2 OPEN**。中文注释未完全通过。扫描 30 个差异源码的独立注释行，[回归夹具 159](../../../Source/HeroKillTests/Private/HeroKillS28ARegressionFixesTest.cpp#L159)和[阶段夹具 169](../../../Source/HeroKillTests/Private/HeroKillS28AResumeAndJudgmentTest.cpp#L169) 仅写英文阶段序列，须补中文说明。送审所述 12 文件扫描未覆盖这两处。
2. Source、Tools 排除外部 bundle.py、缓存与文档，h/cpp/cs/py/bat 共 184 个，另有 HTML 1 个，与送审 186 的口径有差异。最长 HeroKillS19ARegressionTest.cpp 992 行，未触及 1000/1500。
3. 临时探针初编命名与 UE check 宏冲突，调整探针后编译通过。复测移除临时源码，UE 5.4.3 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS 2022 14.38.33145、SDK 10.0.19041.0，-NoUBTMakefiles 重链 5/5、Tools/Scripts/BuildEditor.bat 均退出 0，无编译警告。
4. 独立探针复用三席建局，独立编排输入和断言，最终 1 项含 16 场景，13 通过、3 失败，退出 255。移除重链后 RunHeadlessTests.bat [全量](../../../AutomationReports/Run_20261221_113857_d9b877/index.json)退出 0，154/154，含 9 项 S28A 和 S19B Fuzz，失败、警告成功、漏跑、进行中均 0。按 fullTestPath 对[基准](../../../AutomationReports/Run_20261221_111005_82ca1e/index.json)无删减、无重复，仅增 HeroKill.S28A.ReviewR3 下 NestedDyingTerminalAndAfterDamageCounter、FollowupChildB274B76B289AndB132。[送审首跑](../../../AutomationReports/Run_20261221_112732_df2864/index.json)唯一失败为 S19B.Tools.BuildPanelLocalHostGuard，POST /api/run 读取响应时 WinError 10053。[送审复跑](../../../AutomationReports/Run_20261221_112814_35efa6/index.json)与本轮全量名单一致且未复现，根因未定。
5. Git 工作区和暂存区 diff --check 均通过，未见构建产物混入。运行前后 %LOCALAPPDATA% 下均无 HeroKill。核对[总索引](../INDEX.md)与[第 1 轮索引](../2026-12-21_Step28A_第1轮事件恢复判定与六阶段挂起审核/INDEX.md)，实施及审核原文可达，活动区第 2～4 轮。仅限本机 Windows Editor 无头内存夹具，未验 UI、正式牌将或发布包。

**下一步**　执行者按上述 2 项 P1 和 1 项 P2 整改，补永久回归，送第 5 轮前归档第 2 轮。停在 Step 28A。

> Step 28A 第 3 轮（`REJECTED`，核销 3 项，2 项仍开放，新增 `S28A-R3-01`）已于写入第 6 轮前完整归档至 [`archive/2026-12-21_Step28A_第3轮嵌套求药追击与B132移交审核/REVIEW.md`](../2026-12-21_Step28A_第3轮嵌套求药追击与B132移交审核/REVIEW.md)。
> Step 28A 第 2 轮（`REJECTED`，核销 3 项，4 项 OPEN + 新增 `S28A-R2-01`）已于写入第 5 轮前完整归档至 [`archive/2026-12-21_Step28A_第2轮整改与独立复审审核/REVIEW.md`](../2026-12-21_Step28A_第2轮整改与独立复审审核/REVIEW.md)。
> Step 28A 第 1 轮（`REJECTED`，`S28A-R1-01`～`07` 共 7 项 P1）已于写入第 4 轮前完整归档至 [`archive/2026-12-21_Step28A_第1轮事件恢复判定与六阶段挂起审核/REVIEW.md`](../2026-12-21_Step28A_第1轮事件恢复判定与六阶段挂起审核/REVIEW.md)。
> Step 28 第 1～2 轮（终审 `APPROVED`，提交 `a5cf980`）已完整归档至 [`archive/2026-12-21_Step28_第1至2轮多人全链路与终审通过审核/REVIEW.md`](../2026-12-21_Step28_第1至2轮多人全链路与终审通过审核/REVIEW.md)。
