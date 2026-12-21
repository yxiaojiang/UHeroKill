# Step 28A 第 3 轮独立复审（归档）

## Step 28A 第 3 轮独立复审（2026-12-21 · L2）

**REJECTED**。本轮复审的 5 项中 3 项 RESOLVED、2 项仍 OPEN，新增 1 项 P1。合计 P0 为 0、P1 为 3、P2 为 0。基线 `main@a5cf980`，工作树 21 个跟踪源码差异及 8 个新增源码。依据 [004 栈顶恢复契约](../../../PlanDocs/HK-CORE-004/PROPOSAL.md#L27)、[步骤验收](../../../.claude/Plan.md#L262)与[玩法纪要](../../../.claude/contexts/requirements-2026-12-18.md)。行号对应本轮送审工作树。

### P1 · OPEN

**S28A-R1-01　嵌套求药仍可卡住，反击与补刀时序未获验证。** 死人决斗清底牌、Budget=1 拒绝重开、非致命打断后重签和旧序号拒绝通过。另测内外两层均给药救回，栈深归零。以下分支仍失败。

- 探针 K16 使用三席 0 真人、1 同阵营、2 敌方。2 对 0 造成 4 伤，0 放弃求药，轮到 1 时插入 2→1 的 4 伤攻击，放弃防御及内层两次救援。1 阵亡后外层无请求、无终局、栈深 2。依 B81 应跳过已死救援者，本轮无人回复，0 死亡判负。[路由 119–137、255–258](../../../Source/HeroKillCore/Private/Events/HeroKillEventResumeRouter.cpp#L119) 丢弃失效请求后落入 Generic 成功返回，未推进求药游标。
- K18 先令 2 濒死，求药时 1→0 造成 4 伤，0 和 1 均放弃救援。已判 EnemyWin 且无请求，但栈深 2、IsDying 仍真。[伤害收尾 117–132](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L117) 先恢复外层濒死，[终局路由 23–60](../../../Source/HeroKillCore/Private/Events/HeroKillEventResumeRouter.cpp#L23) 遇通用帧即停。须作废剩余续体及让位快照，保留 B83 牌区和结果，禁止再触发效果。
- [永久测试 520–565](../../../Source/HeroKillTests/Private/HeroKillS28ARegressionFixesTest.cpp#L520) 在原目标尚未掉血时登记追击并插入反击，返回的是防御请求。按 [B248～251](../../../.claude/contexts/requirements-2026-12-18.md#L264)，应以隔离夹具证明原目标先实扣血，反击命中和落空两条路径均回到同一掉血窗口，再询问补刀，原伤不重扣。另补求药前动作与求药中打断的区别，不要求接入正式英雄。

**S28A-R1-03　同源两刀可推进，但追击会截断父攻击。** 独立链、禁回传、重算、无追击时底牌一次及终局优先通过。以下复现使用与送审测试相同的 ScheduleStrikeFollowupForTest，底层与 [EFF_FOLLOWUP_STRIKE](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillEffects.cpp#L465) 共用。

- K19 单张杀 0→{1,1}，首刀登记追击并被闪，追击放弃防御。底牌提前入弃牌堆，追击后没有第二刀，1 剩 3 血，预期两次受伤剩 2。[StrikePlay:561–651](../../../Source/HeroKillCore/Private/Effects/HeroKillStrikePlay.cpp#L561) 仅在 Followup 为空时保留后续目标，否则先 FinishAttackCards。K21 外层 0→2，反击 2→0 登记追击，0 交闪即报“已有未完成的决策请求”并进入内部故障。[FinishAttackCards:62–73](../../../Source/HeroKillCore/Private/Effects/HeroKillStrikePlay.cpp#L62) 已重开父请求，随后又尝试挂起追击。应先结清当前单目标子链，再恢复父项和下一游标，保留父底牌且仅结一次。
- [永久测试 604–668](../../../Source/HeroKillTests/Private/HeroKillS28ARegressionFixesTest.cpp#L604) 证明布尔豁免可让第二刀继续，真人死亡时终局优先。其反击发生在第一刀掉血之前，且 [B289](../../../.claude/contexts/requirements-2026-12-18.md#L287) 专指 1 血自减后的独立技能伤害。请补 B274 首刀已扣血再反击致来源死亡、B76 停第二刀，另用隔离夹具验证 B289 自减濒死后救活或非终局阵亡仍结目标 1 伤，终局则中断。普通多目标杀不得借此绕过 B76。

**S28A-R3-01　攻击收尾后漏掉 B132 回合移交。** K20 复用送审 28605 阵营，0 为电脑回合归属者、2 为真人队友、1 为敌。0 发起 {1,1}，1 反击 4 伤，0、2 让过，0 非终局死亡，按现有路径完成首刀。栈已空、第二刀已停，ActiveSeat 仍为死者 0，预期下一活席 1。[StrikePlay:75–79、569–575](../../../Source/HeroKillCore/Private/Effects/HeroKillStrikePlay.cpp#L569) 弹根帧后直接返回，[响应末尾](../../../Source/HeroKillCore/Private/Events/HeroKillEventResumeRouter.cpp#L366) 只结束根操作，未到达栈空移交逻辑。须在全部合法父子效果结清后统一执行一次死亡收尾，补 ActiveSeat、Start、计数、无末奖、无请求及终局不移交断言。与已修复的雷击路径分开核销。

### RESOLVED 与回归

- **S28A-R1-06**　[显式来源顺序](../../../Source/HeroKillCore/Private/Effects/HeroKillJudgment.cpp#L62)及[按席与来源校验](../../../Source/HeroKillCore/Private/Events/HeroKillDecisionPrecheck.cpp#L300)通过。永久测试 683–729 验证 1:A、1:B、2:A，重用 1:A 拒绝且不耗牌、不换序号，封锁到期后可重启。上轮嵌套隔离与独立同名探针通过。
- **S28A-R1-07**　[按初始快照插回](../../../Source/HeroKillCore/Private/Effects/HeroKillDelayedPlay.cpp#L589)经唯一移牌入口执行。永久测试 732–781 验证双取消后 [A,B]，下一轮仍先 B 后 A。正式入口同名禁重、留雷于当前持有者并继续 OTHER 均通过。
- **S28A-R2-01**　[延时队列收尾](../../../Source/HeroKillCore/Private/Effects/HeroKillDelayedPlay.cpp#L272)及[阶段保护](../../../Source/HeroKillCore/Private/Turns/HeroKillTurnFlow.cpp#L282)通过。永久测试 784–853 覆盖非终局只移交一次、清到期状态、无末奖、新席 Start，真人死判 EnemyWin 保手牌不移交，无残栈请求。K13 独立复现非终局移交成功。
- **S28A-R1-02、04、05** 保持 RESOLVED。原永久回归与独立探针均通过，覆盖转伤救回 1 血栈空、双方多轮双杀半途放弃、普通第三席反制及延时错牌零消费和末席出牌后前席反制。

### 复跑与交接

- UE 5.4.3，`D:\Ga\UEEngine\UnrealEngine-5.4.3-release`。Tools/Scripts 下 BuildEditor.bat 增量检查和 RunHeadlessTests.bat 均退出 0。[送审](../../../AutomationReports/Run_20261221_110228_589275/index.json)与[独立全量](../../../AutomationReports/Run_20261221_110700_c7d0a4/index.json)均 152/152。逐名对比[上轮 150 项](../../../AutomationReports/Run_20261221_104727_4f8d5a/index.json)，无删除或重名，仅新增 HeroKill.S28A.ReviewR2 下 DeathBudgetOverlapB76B289 和 JudgeSourcesCancelOrderAndB132。含 S26/27/28/28A 各 10/3/2/7 项、七人贯通与 S19B Fuzz。
- [独立探针复测](../../../AutomationReports/Review28A_R3_1109/index.json)为 1 项内存测试、22 个场景，退出 255。上轮 K0～15 全过，新增 K17 双救回通过，K16、18～21 共 5 个场景 11 条错误记录，包含同因派生断言。临时源码已移除，使用 -NoUBTMakefiles 强制重链退出 0，[重链后全量](../../../AutomationReports/Run_20261221_111005_82ca1e/index.json)退出 0，152/152 名单一致。两次独立全量均无失败、含警告成功、漏跑或进行中项。运行前后 %LOCALAPPDATA% 下均无 HeroKill 目录。
- 行数按 h/cpp/cs/py/bat 排除外部 bundle.py 共 183 个，另有 1 个 HTML。最长 HeroKillS19ARegressionTest.cpp 992 行，无文件达到 1000 行。Git 双差异检查通过。未改业务代码，限本机 Windows Editor 无头和纯内存夹具，未验正式牌将、UI 或发布包。
- 第 3 轮恰满活动区上限。执行者写第 4 轮前先归档第 1 轮并更新两级索引，按以上 3 项 OPEN 补永久回归和门禁证据，不进入 Step 28B。
