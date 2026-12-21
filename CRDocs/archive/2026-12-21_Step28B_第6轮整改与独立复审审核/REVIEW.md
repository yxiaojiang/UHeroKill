# 独立审核记录（REVIEW）

## Step 28B 第 6 轮 · 2026-12-21 · L2 · REJECTED

累计 7 项 RESOLVED（01～07），P0 0 项，P1 OPEN 仅 S28B-R1-08。按 [004 第 117 行](../../../PlanDocs/HK-CORE-004/PROPOSAL.md#L117) 的来源区分及 B414 验收。以下反例复用本轮 HeroKillS28BRound5FixesTest.cpp 的 MakeReq，路径相对 Source/HeroKillCore/Private。

### S28B-R1-08 · OPEN

1. **原生无懈漏触发响应者妙计。** 给非行动席也装 SKILL_R5_MIAOJI，0 出可抵消 CARD_DRAW，响应者以 CARD_NULLIFY 实际抵消。响应前 4 张，支付 1 张后应按 [B413～B416](../../../.claude/contexts/requirements-2026-12-18.md#L371) 补 1，实测只剩 3。Effects/HeroKillTrickPlay.cpp:288–325 在无懈入结算区后未按响应者触发。补回合外原生无懈恰好一次及不覆盖主动记录的断言。
2. **仿用绕过原锦囊的抵消窗口。** 同局原锦囊被抵消后，用 CARD_PEACH 仿用成功，但没有 TrickNullify 请求。Skills/HeroKillSkillExecutor.cpp:154–191 将底牌直接弃置并直接摸牌，未处理被仿牌的 ResponseCardIds。保留新事件、独立底牌及一次计次，复用已有锦囊询问和恢复流程。分别验放行、抵消时的妙计与本体收益，抵消后不退费。
3. **主动转化结清后无可仿记录。** 新局用 SKILL_R5_DRAWCONV 将 CARD_STRIKE 转为 CARD_DRAW，结清后 LastActivePlayCardId 为空，随后仿用被拒。Skills/HeroKillVirtualCardConvert.cpp:683–736 直结没有写记录，Effects/HeroKillTrickPlay.cpp:258–265 挂起结清也排除 Convert。按 [B203～B209](../../../.claude/contexts/requirements-2026-12-18.md#L241) 记录主动使用的生效牌名，响应不覆盖。分别验转化时不触发妙计、后续合法仿用该锦囊时触发一次。

### 已通过部分与独立证据

- 第 5 轮四个反例均通过，装备占位、跨回合清空、按 DrawCount 摸牌、原生可抵消锦囊放行及抵消后保留记录均已验证。剩余三处限现有隔离夹具，不要求提前落地正式英雄。
- main HEAD 3f91832。核对工作区 diff、未跟踪实现与第 3 轮归档及索引。StaticGuard 退出 0，207 文件，最长 993 行，ERROR 0 / WARN 0 / INFO 38。UE 5.4.3 BuildEditor 退出 0。[首跑](../../../AutomationReports/Run_20261221_180226_b0afb0/index.json) 169/170，唯一失败为 S19B.Tools.BuildPanelLocalHostGuard 的 WinError 10053，未归因于本步。[独立专项](../../../AutomationReports/Run_20261221_180345_a6dd3c/index.json) 送审 S28B 16 项通过，附加 Review6.Probe 内 4 条检查失败，牌区守恒通过。
- 移除探针并重建后，[最终全量](../../../AutomationReports/Run_20261221_180436_37d937/index.json) 退出 0，170/170，名称集与送审一致，含 S19B Fuzz。Git 工作区及缓存区 diff --check 均通过。未改业务代码，报告仅本机可用，限 Windows Editor 无头和内存夹具，未验 UI、正式数据、发布包。
- 第 7 轮写入前归档第 4 轮并更新两个索引，仅整改 08 后送 L2，暂不进入 Step 29。
