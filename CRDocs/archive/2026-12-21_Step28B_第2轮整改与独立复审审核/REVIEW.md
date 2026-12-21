# 独立审核记录（REVIEW）

## Step 28B 第 2 轮 · 2026-12-21 · L2 · REJECTED

依据 [004 第 46～52 行](../../../PlanDocs/HK-CORE-004/PROPOSAL.md#L46) 与 [第 117 行验收项](../../../PlanDocs/HK-CORE-004/PROPOSAL.md#L117)。原 8 项中 4 项 RESOLVED，4 项 P1 OPEN，无 P0。以下路径相对 Source/HeroKillCore/Private。复核 main 工作区（HEAD 3f91832），包括未跟踪的实现及测试。

### P1 · OPEN

- **S28B-R1-02 · 统一响应仍混用主动出牌规则。** 独立实测三处。① 给座位 1 装无效果 CARD_ARMOR，使用其诀别实例零底牌 Defend 竟成功。Events/HeroKillDecisionPrecheck.cpp:75–87 只验有防具、实例归属，未核对绑定与判定能力。② 用送审 MakeReq 的 SKILL_FIX_DODGECONV 提交一张手牌转闪，因 CARD_DODGE 的 EFF_NONE 被 Skills/HeroKillVirtualCardConvert.cpp:314–317 拒绝。③ 在隔离夹具把转化目标效果换成 EFF_DRAW_CARDS，决斗只允许 CARD_STRIKE，仍接受 PlayStrike。预检 :448–464 未比对视为牌与决斗白名单。应分离主动与响应条件，按窗口核验能力和视为牌。另 Effects/HeroKillTrickModes.cpp:123–142 仍逐张 MoveTrickCard，交接所称批量支付未实现。Events/HeroKillEventResumeRouter.cpp:192–201 防具成功直接结束防御，未与实体闪共用计数。补真实双底牌、合法防具及双闪混用回归。
- **S28B-R1-05 · 终局诀别重复写入胜负。** 敌方鸩杀顺序与禁普通救援已通过，强制死亡已优先于本轮曾回复。实测将三席夹具真人改为 1，受致命伤后诀别指定男性 0，GetDeathOutcomeAssignmentCount() 实为 2。Effects/HeroKillDyingExclusive.cpp:162–172 设置终局并计数后，又进 HeroKillDamagePlay.cpp:442–453 重判并计数。统一死亡确认入口，保留终局不移牌，断言计数 1、无后续询问、无清区。补 B426 和已获回复仍被鸩杀的回归。
- **S28B-R1-06 · 舍身绕过弃牌回收。** 攻心已在猜前冻结并调用伤害链，舍身已直接移入结算区。实测开启回收，将摸牌堆除第一张外全移入弃牌堆，舍身掉 1 血只获 1 张。Skills/HeroKillSkillInteraction.cpp:173–201 牌堆空就退出，未沿用 Decks/HeroKillDrawRecycle.cpp:104–189 的回收洗牌规则。应复用摸牌逻辑并指定结算区目的地，覆盖跨回收、完全耗尽、分配重试、强运不误触和全程守恒。
- **S28B-R1-08 · 核心验收仍缺有效断言。** HeroKillS28BReviewFixesTest.cpp:257 把已装备虎符直接当手牌出，无法证明实际转化移除虎符时的限次校验。:291 人工补第二闪，未验证强运补牌。:393 允许仅凭 HP≤0 通过，旧的零血存活错误也能满足。:433 守恒检查对象为舍身局，非五谷局。交接把狼牙棒锁目标推至 29，004 要求 28B 先用隔离夹具验证。仍需补真实移牌排除及驭人/图强/蝶魂、统一响应重跑 28A、换槽取消、B367/B388/B414/B426。LastUsageMode 仅见拼点赋 Native，未证明原生/仿用/转化、攻击杀/响应杀、伤害/流失/支付体力区分。将本轮五个反例固化为回归，交接逐项列出实际通过证据。

### RESOLVED

- **S28B-R1-01**　PaymentPrecheck:166 改用 ResolveEffectiveStrikeLimitIgnoring，核对武器及绑定光环均过滤拟移走装备。保留/移除唯一虎符对照通过。真实入口的测试缺口归 08。
- **S28B-R1-03**　提交历史对封存号置零，揭示后保留两张牌。原泄露与结果丢失反例通过。非阻塞提醒：ObserverView:67、135 起会把上次公开结果误判为本次泄露，建议按事件号区分历史揭示与当前封存。
- **S28B-R1-04**　分配与排列均在关闭请求前校验，开根操作前已验拼点及攻心手牌。非法分配可重试，独立探针重复排列后同序号倒序提交成功。
- **S28B-R1-07**　已按事件、持有者和优先级记录选序。独立探针令两席 OptA/B 均为无目标，逐人倒序生效，首席 Cancel 后次席仍获选序。S21Fixture 仅在 Activate 前适配新增顺序窗口，未删旧断言。首次探针用 Self 且预绑座位 0，第二席不满足条件，该项已剔除。

### 证据与下一步

- [首次全量](../../../AutomationReports/Run_20261221_154303_bc8eb8/index.json) 160/161，唯一失败为 S19B.Tools.BuildPanelLocalHostGuard 的 WinError 10053，未归因于 28B。[修正夹具后的独立探针](../../../AutomationReports/Run_20261221_154609_a5751c/index.json) 原 161 项全部成功，额外 1 项探针内 5 个反例失败。探针复用 HeroKillS28BReviewFixesTest.cpp 的 MakeReq。报告仅本机可用。

- 移除临时探针后 UE 5.4.3 BuildEditor 重建退出 0，[最终全量](../../../AutomationReports/Run_20261221_154713_b379ad/index.json) 退出 0，161/161，与送审名称集一致，含 7 项 S28B 和 S19B Fuzz。StaticGuard 退出 0，203 文件，最长 993 行，ERROR 0 / WARN 0 / INFO 37。工作区与暂存区 git diff --check 均通过。仅本机 Editor 无头及内存夹具，未验 UI、正式数据及发布包。未修改业务代码。
- 第 3 轮仅整改 S28B-R1-02、05、06、08，更新 IMPLEMENTATION 和 STATUS 后再送 L2。暂不进入 Step 29。
