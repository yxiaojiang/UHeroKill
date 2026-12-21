# 独立审核记录（REVIEW）

## Step 28B 第 4 轮 · 2026-12-21 · L2 · REJECTED

依据 [004 单步验收](../../../PlanDocs/HK-CORE-004/PROPOSAL.md#L117)。第 3 轮的四个具体反例已通过。累计 6 项 RESOLVED（01、03、04、05、06、07），P0 0 项，P1 OPEN 2 项（02、08）。以下行号相对 Source/HeroKillCore/Private。仅要求在 28B 隔离夹具中闭环，不要求提前落正式英雄和装备。

### P1 · OPEN

- **S28B-R1-02 · 第一闪的防具限制延续到了第二闪。** 已确认判黑恢复交闪、同机会禁重判、转化颜色预检及原序号保留通过。独立探针用全红桃 MakeReq，座位 1 装 CARD_ARMOR，要求两闪。第一闪防具成功后第二闪已换请求序号，同一合法来源却被拒。Events/HeroKillEventResumeRouter.cpp:195–208 将 bArmorJudgeConsumedThisOpportunity 置真，成功进入下一闪未复位。Effects/HeroKillStrikePlay.cpp:790–798 在判黑再交实体闪后也直接发下一请求。按 [B192](../../../.claude/contexts/requirements-2026-12-18.md#L214) 在完成一闪进入下一独立机会时复位。失败、取消或无牌后恢复当前机会仍应禁止重判。补双判成功、失败后实体闪接第二次判定的完整回归。
- **S28B-R1-08 · 支付体力突破下限。** 实测座位 0 仅 1 血，SKILL_R3_PAYHP 仍提交成功，体力变成 0。Skills/HeroKillSkillExecutor.cpp:84–97 仅检查支付前大于 0，直接扣血返回。按 [B82](../../../.claude/contexts/requirements-2026-12-18.md#L74) 默认支付后至少保留 1 点。补 1 血拒绝且状态不变、2 血正常扣到 1、成功后意图不可重放。
- **S28B-R1-08 · 妙计触发对象和时点错误。** 在第 4 轮夹具中给座位 1 也装 SKILL_R3_MIAOJI，座位 0 使用 CARD_DRAW，座位 1 手牌从 3 增至 4。Effects/HeroKillCardPlayDispatcher.cpp:278–350 先结算锦囊并弃牌、弹帧，再遍历全场实例发牌。Skills/HeroKillSkillExecutor.cpp:117–147 仿用也遍历全场。依 [B413～B416](../../../.claude/contexts/requirements-2026-12-18.md#L371) 按使用者及生效牌来源，在非延时锦囊结算前触发。用多持有者和可区分牌顶验证实际收牌人、时序、普通转化不触发。
- **S28B-R1-08 · 仿用没有消费底牌和意图。** 实测先打原生 CARD_DRAW，再提交另一张 CARD_DRAW 为仿用底牌。成功后该实体仍在手中，未重新设置意图再次 TryCommitActiveSkillIntent 仍成功。Skills/HeroKillSkillExecutor.cpp:98–150 只看费用牌类别并发妙计，直接返回，未消费意图、底牌或次数。按 [B203～B206](../../../.claude/contexts/requirements-2026-12-18.md#L241) 区分被仿用的牌与新底牌，合法提交仅消费一次。补无可仿记录拒绝、异类新底牌、旧意图重投不增牌与牌区守恒。现有测试只查标签，无法证明实际结算。

### RESOLVED 与证据

- **S28B-R1-06**　Skills/HeroKillSkillInteraction.cpp:181–193 在零张时清交互、弹帧并结束操作。双堆耗尽、跨回收均通过。独立另验弃牌堆空且仅余一张，按一张分配成功，无故障、无挂起、牌区守恒。
- 08 已通过部分包括驭人整批弃空后强运摸 2、牌顶补闪用于第二闪、狼牙双目标锁定、回复到 0 后鸩杀。不要回退已通过路径。
- 对照 main HEAD 3f91832、工作区 diff 与未跟踪文件。第 1 轮归档含实施、审核及目录索引，根索引和归档链接已核。StaticGuard 退出 0，205 文件，最长 993 行，ERROR 0 / WARN 0 / INFO 38。UE 5.4.3 BuildEditor 退出 0。[独立首跑](../../../AutomationReports/Run_20261221_170051_9fbf20/index.json) 167/167。[独立扩展](../../../AutomationReports/Run_20261221_170246_1c1ffb/index.json) 166/168，临时 Review4.Probe 有 6 条失败检查，另 S19B.Tools.BuildPanelLocalHostGuard 一次 WinError 10053，未归因于 28B。探针复用 HeroKillS28BRound3FixesTest.cpp 的 MakeReq。
- 临时探针已移除并重建。[最终全量](../../../AutomationReports/Run_20261221_170346_f019a2/index.json) 退出 0，167/167，失败及漏跑均 0，名称集与送审一致，含 13 项 S28B 和 S19B Fuzz。两项 Git diff --check 通过。未修改业务代码。报告仅本机可用，限 Windows Editor 无头与内存夹具，未验 UI、正式数据或发布包。
- 写入第 5 轮前先归档第 2 轮并更新两个索引。仅整改 S28B-R1-02、08，补齐反例和交接证据后再送 L2，不开启 Step 29。
