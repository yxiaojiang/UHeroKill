# 独立审核记录（REVIEW）

## Step 28B 第 1 轮 · 2026-12-21 · L2 · REJECTED

依据 [004 提交、触发与可见性](../../../PlanDocs/HK-CORE-004/PROPOSAL.md#L46)、[单步验收](../../../PlanDocs/HK-CORE-004/PROPOSAL.md#L117) 与 [玩法纪要](../../../.claude/contexts/requirements-2026-12-18.md)。P0 0 项，P1 8 项 OPEN，P2 0 项。下述源码行号相对 Source/HeroKillCore/Private。标明“实测”的反例来自临时隔离夹具，其余为静态调用链复核。

### P1 · OPEN

1. **S28B-R1-01 支付后重新读回虎符。** Events/HeroKillPaymentPrecheck.cpp:162–167 已排除拟移走武器，又调用 Skills/HeroKillSkillAuras.cpp:90–117 从真实装备槽取回无限次数。实测座位 0 装唯一 CARD_TALLY，用一次杀，目标 1 放弃，确认已用 1 次，再以虎符为底牌对 1 模拟主动杀，Validate 错误返回 true。限次、光环与最终目标检查需使用同一份模拟状态。补保留虎符、移除唯一来源、仍有其他来源、弃进攻马失距及真实提交失败零变更测试。
2. **S28B-R1-02 统一响应未核验能力，决斗仍消费单牌。** Events/HeroKillDecisionPrecheck.cpp:65–119、405–435。实测座位 1 用自己的诀别实例声明 Convert，以普通杀成功防御。零底牌只查非零实例号和防具标志，决斗 Convert 可无来源绕过白名单。Effects/HeroKillTrickModes.cpp:115–125 只移 EntityCardId，多底牌规范化后该值为 0。Effects/HeroKillStrikePlay.cpp:692–759 逐张支付后直接完成防御，缺连续两闪的独立机会。按窗口校验有效实例、区域、张数、费用去重与视为牌，统一批量消费，复验防具、杀闪互转、装备红牌、双牌枪、第一闪强运补第二闪。
3. **S28B-R1-03 拼点封存泄露且揭示结果丢失。** Events/HeroKillEventResumeRouter.cpp:351–362 将实体号写入输入历史，Events/HeroKillObserverView.cpp:72–79 原样公开，VerifyNoHiddenLeak 未查战报。实测首次 Seal 后座位 1 可从 VisibleLog 读取 Action=Seal,Card=封存号。第二次 Seal 后座位 2 看到的揭示数为 0，Skills/HeroKillSkillInteraction.cpp:292 已重置状态。分离私有输入与公开结果，保留可消费的同时揭示事件，逐席验证封存前后、日志、候选与旧令牌。
4. **S28B-R1-04 非法交互消耗请求并封死对局。** Events/HeroKillDecisionPrecheck.cpp:511–520、558–567 未验排列或分配，Skills/HeroKillSkillInteraction.cpp:404–424、451–485 才检查，此时路由已关闭请求，失败进入 MarkInternalFault（:446–452）。实测三席舍身两张分给 [1,7] 后内部故障，同序号改 [1,2] 失败。另 TryCommit 在检查拼点/攻心手牌前已开根操作、压栈并清意图（:59–105）。把可预见错误前移，断言栈、历史、牌区、预算、随机流与请求不变并可重试。
5. **S28B-R1-05 濒死顺序与死亡中断不符。** Effects/HeroKillDamagePlay.cpp:409–437、607–632 先排友方，Effects/HeroKillDyingExclusive.cpp:41–76 再追加敌方。实测 0 为回合归属敌方鸩杀席，1 为濒死谪仙席，首问实际为 1。已入队友方未重验毒杀射程，敌方也收到普通 Rescue（DamagePlay:158）。鸩杀后 ApplyResolutionHp(0,true) 恢复存活标记，若本轮曾回复，:453 会先重开求药。诀别在判定终局前已移牌（DyingExclusive:136–172）。按环形顺序生成合法动作，核验 B426，强制死亡优先于 B81，补终局禁移牌、保留来源和谪仙被打断测试。
6. **S28B-R1-06 攻心与舍身未走约定牌区及掉血流程。** Skills/HeroKillSkillInteraction.cpp:98–109、315–374 在猜后才取目标首牌，直接 ApplyResolutionHp(...,true)，1 血猜错会留下 0 血存活者且无求药窗口。按 004 在猜测期间冻结暗牌，走伤害、濒死与恢复后归还。:155–181 舍身先摸入手再转结算，空手发动者会产生 SheshenHold 清空事实，Decks/HeroKillHandEmptyFacts.cpp:10–34 未排除，可能误触强运。改为直接暂存分配，验证空手强运持有者、濒死救回与牌区守恒。
7. **S28B-R1-07 自选顺序只对首组生效。** Skills/HeroKillSkillExecutor.cpp:175、284 与 Skills/HeroKillSkillInteraction.cpp:492 以整条队列共用 bSkillOrderResolved，首组提交后后续持有者或优先级组不再获选序机会。SameDefIds.Num()>1 还排除了同定义独立实例，交接所述兼容理由未获契约豁免。按机会、持有者及同级组记录进度，复验两人各两项、换槽、同名实例、单项放弃与支付取消，保留 S24 旧断言。
8. **S28B-R1-08 关键回归与来源分类缺失。** [新增测试](../../../Source/HeroKillTests/Private/HeroKillS28BPaymentResponseTest.cpp) 的三项仅覆盖部分路径。濒死停在首个求药请求，五谷未执行，OptA/B 未装配，排除原因只测字符串，未断言拼点首次封存后的日志及最终揭示。LastUsageMode 仅见拼点写 Native，LastVitalityKind 等局部赋值不足以证明事件分类。补上述反例及 004 要求的真实批次、驭人/图强/蝶魂不重复、狼牙棒锁目标、统一响应重跑 28A、逐席五谷、B367/B388/B414/B426，区分仿用/转化/原生、攻击/响应杀、伤害/流失/支付体力。交接逐项对应测试和结果，补编译警告情况与缓存区检查。

### 独立证据与交接

- main HEAD 3f91832，对照 d18f28d、工作区 diff 与未跟踪源码。旧测试无改动。StaticGuard 退出 0，202 文件，最长 993 行，ERROR 0 / WARN 0 / INFO 38。UE 5.4.3 BuildEditor 退出 0，首次为增量已最新，移除探针后重建通过。Git 工作区及缓存区 diff --check 均为 0，外部 Tools/bundle.py 与 Tools/HeroKill_Bundle.md 未动。
- [独立首跑](../../../AutomationReports/Run_20261221_151635_cf3b7f/index.json) 与 [移除探针后的复跑](../../../AutomationReports/Run_20261221_151946_1ac24f/index.json) 均退出 0，157/157，失败及漏跑均 0。复跑名称集与送审一致，含 S28、S28A、S28B、S19B Fuzz。
- 临时探针复用送审 MakeRequest、EnterPlay 和 MakeResp。[首次](../../../AutomationReports/Run_20261221_151759_484eba/index.json) 原 157 项通过，探针 5 条断言失败。[扩展](../../../AutomationReports/Run_20261221_151850_6d8f83/index.json) 探针共 7 条断言失败，另 S19B.Tools.BuildPanelLocalHostGuard 一次 WinError 10053，移除探针后复跑通过，未归因于 28B。报告为本机文件。未改业务或保留探针，未验 UI、正式数据、发布包。
- 下一轮仅整改以上 8 项，沿用编号，更新 IMPLEMENTATION 和 STATUS 后送审。未验收，不开启 Step 29。
