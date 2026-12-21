# 独立审核记录（REVIEW）

## Step 28B 第 5 轮 · 2026-12-21 · L2 · REJECTED

对照 [004 单步验收](../../../PlanDocs/HK-CORE-004/PROPOSAL.md#L117)，前轮六条失败检查对应的修复已通过。累计 7 项 RESOLVED（01～07），P0 0 项，P1 OPEN 1 项（08）。以下路径相对 Source/HeroKillCore/Private。反例均复用送审 HeroKillS28BRound4FixesTest.cpp 的 MakeReq 和已有卡牌类型。

### S28B-R1-08 · P1 OPEN

- **主动记录跨回合残留，装备不能阻断回溯。** 两个独立场景均先正常结清 CARD_DRAW。其一随后通过 TryPlayCard 装备 CARD_ARMOR，其二结束出牌并正常轮转至本人下一回合出牌阶段。两局均能用 CARD_PEACH 提交仿用并取得旧锦囊收益。全仓写入 LastActivePlayCardId、LastActivePlaySeat 的位置仅 Effects/HeroKillCardPlayDispatcher.cpp:278–280，装备标记只写 false。Skills/HeroKillSkillExecutor.cpp:105–110 没有回合校验。按 [B203～B206](../../../.claude/contexts/requirements-2026-12-18.md#L241) 由已结清的主动用牌更新记录，装备占位禁止回溯，换回合失效，嵌套响应不覆盖。同一回合次出牌阶段保留。两类拒绝均应不扣底牌、次数或随机数。
- **仿用效果忽略原牌参数。** 仅将 CARD_DRAW 的 DrawCount 改为 2。仿用前 9 张，支付 1 张、妙计加 1、锦囊应加 2，预期 11，实得 10。Skills/HeroKillSkillExecutor.cpp:176、184–191 固定摸 1 且使用常量事件号。按被仿牌定义执行已有结算路径，使用本次事件号。测试应精确比对各方手牌、底牌去向、实际生效次数和重投前后状态，不能仅用手牌数不等于某个错误值证明无副作用。
- **同一张原生锦囊一旦允许抵消就漏掉妙计及仿用记录。** 给 CARD_DRAW 配置非空响应白名单，所有响应者均选 Resolve，无人抵消，窗口正常关闭。持有妙计的使用者手牌应由 7 变 8，实际仍为 7，随后仿用被拒。Effects/HeroKillCardPlayDispatcher.cpp:225–238 提前转入 HeroKillTrickPlay，绕过 :278–319 的记录和触发。依据 [B414](../../../.claude/contexts/requirements-2026-12-18.md#L371)，应让直结与挂起路径共用来源判断，按使用者在结算前触发一次，结清后维护主动记录。补无人抵消、实际抵消和转化不触发的断言。

### 已核销与独立证据

- **S28B-R1-02 RESOLVED**　Events/HeroKillEventResumeRouter.cpp:195–210 与 Effects/HeroKillStrikePlay.cpp:790–799 分别在防具成功和实体闪完成后为下一闪复位。双判成功、判黑后本次禁止重判、改交实体闪再判均通过。
- **08 已修部分**　1 血支付拒绝、2 血支付留 1、意图不可重放、直接锦囊不再让他人白摸、异类新底牌进入弃牌堆均通过。保留这些断言。剩余要求仅针对本轮已接通的隔离夹具及既有窗口，不提前要求正式英雄全量实现。
- main HEAD 3f91832，检查实际工作区 diff 和未跟踪源码。第 2 轮归档含实施、审核、目录索引，根索引及归档链接已核。StaticGuard 退出 0，206 文件，最长 993 行，ERROR 0 / WARN 0 / INFO 38。UE 5.4.3 BuildEditor 退出 0。[独立首跑](../../../AutomationReports/Run_20261221_174756_5db7da/index.json) 169/169。[修正探针后的 S28B 专项](../../../AutomationReports/Run_20261221_175008_e7f50f/index.json) 送审 15 项全部通过，附加 1 项 Review5.Probe 内 5 条检查失败，覆盖上述 4 种场景，牌区守恒通过。首次探针误用 Pass，已改用 Resolve 重跑，未把该输入错误计入结论。
- 移除临时探针并重建后，[最终全量](../../../AutomationReports/Run_20261221_175056_1c7e5a/index.json) 退出 0，169/169，失败及漏跑均 0，名称集与送审一致，含 15 项 S28B 和 S19B Fuzz。工作区及缓存区 diff --check 均通过。未修改业务代码。报告仅本机可用，限 Windows Editor 无头及内存夹具，未验 UI、正式数据或发布包。
- 写入第 6 轮之前先归档第 3 轮并更新两个索引。仅整改 S28B-R1-08，固化四个场景后再送 L2，暂不进入 Step 29。
