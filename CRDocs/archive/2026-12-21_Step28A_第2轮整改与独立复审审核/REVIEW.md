# Step 28A 第 2 轮独立复审（归档）

## Step 28A 第 2 轮独立复审（2026-12-21 · L2）

**REJECTED**。原 7 项中 3 项 RESOLVED、4 项 OPEN，新增 1 项 P1。合计 P0 为 0、P1 为 5、P2 为 0。基线 `main@a5cf980`，复核 19 个跟踪源码差异及 8 个新增源码。依据[步骤验收](../../../.claude/Plan.md#L262)、[004 恢复契约](../../../PlanDocs/HK-CORE-004/PROPOSAL.md#L27)及[玩法纪要](../../../.claude/contexts/requirements-2026-12-18.md)。下文行号以第 2 轮送审工作树为准。

### P1 · OPEN

- **S28A-R1-01　父请求重签已修，死亡与超限仍会重开请求。** [永久回归 191–223](../../../Source/HeroKillTests/Private/HeroKillS28ARegressionFixesTest.cpp#L191)及独立探针确认活人决斗恢复，父子旧序号均拒绝。另测 0 和 1 同阵营、2 为敌，0 对 1 决斗待出杀，2 嵌套攻击 1 造成 4 伤，防御及两席救援均放弃。1 已死且未终局，仍收到出杀请求，栈深 1。[路由 98–164](../../../Source/HeroKillCore/Private/Events/HeroKillEventResumeRouter.cpp#L98) 丢弃死人快照后又用原 DuelTurnIndex 发问。另把预算设为 1，根杀后压子攻击触发 BudgetExceeded，[事件栈 279–282、519–535](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L519) 先关闭再回滚重开，GetOpenRequest 仍非空。须按父帧进度重验双方存活，失效决斗结清底牌并弹栈，终局、超限和故障禁止重开。补这两条及真实反击回原伤害窗口再补刀、求药前打断的永久断言。
- **S28A-R1-03　禁回传与双向重算通过，有序目标尚未推进。** 永久回归 250–280 覆盖锁定→免疫、2→1→2 拒绝且序号不变，独立反向测得精准生效→锁定并关闭精准。静查 [StrikePlay:135–141、215–217、374–376、393–452](../../../Source/HeroKillCore/Private/Effects/HeroKillStrikePlay.cpp#L393) 与 VirtualCardConvert:561–563，所有入口仅建一个 TargetItem，CurrentTargetIndex 只赋 0，收尾直接 FinishAttackCards。原测试用两名攻击者嵌套两次，无法证明同一攻击的两个目标项。按 B274、B76 实现同源接管重叠两刀依序结算，验证底牌一次、每项独立转移链、首刀反击杀死来源后停第二刀及 B289 非终局例外。
- **S28A-R1-06　同回合封锁与嵌套候选隔离通过，独立来源仍未落实。** [Judgment:44–58、426–439、571–578](../../../Source/HeroKillCore/Private/Effects/HeroKillJudgment.cpp#L426) 按座位去重且每次改判后进下一席。[预检 300–307](../../../Source/HeroKillCore/Private/Events/HeroKillDecisionPrecheck.cpp#L300) 直接用 ChosenBranch 作全局键。探针中 1、2 各持一张合法牌且同名分支，第二席误拒。传入 {1,1} 时首改后已无第二机会，接口无法表达同席两个独立来源。永久回归 369–381 只提交 SRC_A，ModB 被丢弃。用帧内持有者及来源实例安排询问、校验和去重，验证同席双来源、异席同名、同一实例拒重、回合末解除。
- **S28A-R1-07　当前持有者留雷、继续 OTHER、正式入口禁重均通过，取消仍改变顺序。** [派发 436–443](../../../Source/HeroKillCore/Private/Effects/HeroKillCardPlayDispatcher.cpp#L436) 写入生效 ID，[延时 541–592](../../../Source/HeroKillCore/Private/Effects/HeroKillDelayedPlay.cpp#L541) 已局部停止同名传递。另测 1 先放 A 再放 B，按 B、A 依次翻前取消。第 514–518、560 行把每张牌放回末尾，原 [A,B] 变成 [B,A]，下轮先判对象颠倒。须保留相对位置，补双取消跨阶段顺序断言。
- **S28A-R2-01　雷击致回合归属者非终局阵亡后未移交。** 0 真人、1 友、2 敌，1 回合触发黑桃必中 4 伤，0、1 依次让过，1 确认阵亡，ActiveSeat 仍为 1，期望 2。[伤害收尾 60–78](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L60) 在延时帧仍在栈上时直接返回路由，[延时队列结束 263–271](../../../Source/HeroKillCore/Private/Effects/HeroKillDelayedPlay.cpp#L263) 直接切 Judgment，漏过 B132。结清合法效果和延时牌后执行一次死亡收尾，验证无普通末奖、下一活席 Start、无残栈请求、终局不移交。

### RESOLVED

- **S28A-R1-02**　[DamagePlay:601–656](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L601) 保留等待 Apply 完成的续体。永久回归 227–247 与独立探针均确认 4 伤转给 1，0 让过，1 给药回到 1 血且栈深 0，永久回归还验证无请求且可结束出牌。
- **S28A-R1-04**　[TrickModes:90–94、126–145](../../../Source/HeroKillCore/Private/Effects/HeroKillTrickModes.cpp#L90) 分席恢复每轮杀数。永久 1 对 2 多轮通过，另测双方各需 2，按 2、2、0、0、2、2、0 出杀后 0 放弃，仅扣 1 血，栈空。
- **S28A-R1-05**　[普通反制环](../../../Source/HeroKillCore/Private/Effects/HeroKillTrickPlay.cpp#L308) 与[延时反制环](../../../Source/HeroKillCore/Private/Effects/HeroKillDelayedPlay.cpp#L423) 每次出牌重建，预检 135–142 检查延时白名单。永久回归 323–350 只实测普通第三席反制。独立探针补验延时候选 1、2，1 错交闪被拒且牌与序号不变，1 让过、2 出无懈、1 反制、2 和 1 均过，再进入翻前取消，栈空。建议把这条独立正反例留作永久测试。

### 独立证据与边界

- [送审](../../../AutomationReports/Run_20261221_104144_e5dc85/index.json)和[独立全量](../../../AutomationReports/Run_20261221_104347_f4ee12/index.json)均 150/150，按 fullTestPath 集合核对，与上轮 148 项相比仅增 [ReviewR1 的两项](../../../Source/HeroKillTests/Private/HeroKillS28ARegressionFixesTest.cpp#L182) ParentResumeTransferMarksAndDuel 和 NullifyRingJudgeLockAndDelayed。含 S26/27/28/28A 各 10/3/2/5 项、七人贯通及 S19B Fuzz。失败、警告成功、漏跑、进行中均为 0。
- [独立探针](../../../AutomationReports/Review28A_R2_1046/index.json) 复用原三席内存夹具，单项内 16 个场景，原 7 个场景未再报错。扩展场景中 6 个场景共 7 条断言失败，进程退出 255。探针不计入 150 项。已移除临时探针源码，以 -NoUBTMakefiles 重链退出 0，[恢复后全量](../../../AutomationReports/Run_20261221_104727_4f8d5a/index.json) 名单一致，150/150，进程退出 0。运行前后 %LOCALAPPDATA% 下的 HeroKill 目录均不存在。
- UE 5.4.3 本机 Windows Editor，BuildEditor.bat 增量检查与 RunHeadlessTests.bat 首次全量均退出 0。Git 双差异检查通过。手写 h/cpp/cs/py/bat 排除外部 bundle.py 共 183 个，另有 1 个 HTML，最长 992 行。未改业务代码，未验 UI、正式牌将、发布包或 28B 通用响应协议。

**下一步**　执行者仅整改上述 5 项 OPEN，补永久回归并按五项门禁交第 3 轮复审，保留本轮及上轮记录。
