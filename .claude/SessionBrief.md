# SessionBrief — HeroKill

更新于 2026-12-21。已采纳 [HK-CORE-004 第 2 轮 L2 定稿](../PlanDocs/HK-CORE-004/STATUS.md)，[PlanDocs](../PlanDocs/STATUS.md) 保持 IDLE。[开发计划](Plan.md) 共九阶段 43 步，**已验收至 Step 28**（第 2 轮 L2 `APPROVED`，独立复跑 145/145，`S28-R1-01`～`06` 全部核销，无 P0/P1/P2 阻断项）。**Step 28A 已实现并送第 6 轮 L2 复审**，[CRDocs](../CRDocs/STATUS.md) 为 `READY_FOR_REVIEW`。执行者不得自行写入 `APPROVED`，Plan 中 Step 28A 仍保持未勾选，亦不得进入 Step 28B。

## 当前状态与 Step 28A 送审

- **实现范围**：按 004 契约落地栈顶 `FrameKind + EventId + ResumeCursor` 轻量值类型续体。`HeroKillEventStack.cpp` 只保留压弹与预算，请求预检与按帧恢复路由已拆到独立编译单元；攻防命中与目标转移、受伤濒死与摸弃联动也已拆出。覆盖重叠两刀且底牌只结一次、反击结束恢复原伤害窗口再补刀、整笔转伤、借刀内嵌攻击、决斗交替双响应、多层无懈、B76 来源死亡停后续目标、B289 仅非终局特例、终局优先。判定走翻前取消、翻牌入结算区、逐独立来源改判、按实际判定者有效花色求值与最终去向。延时牌后放先判、生效期间暂驻所属事件结算区，救回后取牌窗口结束再留置、传递或弃置。六阶段可在摸牌替代/修正、弃牌后换牌、结束摸牌或选人处挂起，跳整回合仍结到期时钟。
- **审核与归档**：Step 28 第 1～2 轮已归档。Step 28A 第 1～3 轮已分别归档至 `CRDocs/archive/`，活动区只保留第 4～6 轮。第 5 轮独立复审确认玩法项核销，仅余 `S28A-R5-01`：`HeroKillJudgment.cpp` 两处行尾 `Cancelled` 未写中文。第 6 轮已改为“翻牌前已取消（Cancelled）”，并按含行尾口径复扫 31 个差异源码，`NON_CJK_COMMENTS = 0`。
- **门禁证据**：第 6 轮送审 [全量 154/154](../AutomationReports/Run_20261221_120508_061ff1/index.json)，0 失败、0 含警告成功、0 漏跑、0 进行中，名单与第 5 轮独立全量一致，含 9 项 `HeroKill.S28A.*`、七人贯通与 `HeroKill.S19B.Fuzz.RandomActionsInvariant`。UE 5.4.3 编译退出 0、零警告。手写代码 184 个另加 HTML 1 个，最长 `HeroKillS19ARegressionTest.cpp` 992 行。Git 工作区与暂存区 `diff --check` 通过。运行前后 `%LOCALAPPDATA%\HeroKill` 均不存在。
- **完成度核对**：对照 Plan 与 004 契约，隔离夹具路径上的核心机制成立。另用临时探针复测永久回归未单列的四条路径：防御中防具改判后恢复原攻防并重签序号、防御中无牌可判不开改判、延时无懈错牌零消费且不跳过下一张、`DrawModify` 在常规摸 2 上加 1。探针通过后已删除并重链，不计入 154 项正式名单。未发现需要改玩法代码的机制错误。
- **未关闭边界**：`bEnableInteractiveJudgment` 默认关闭以保持旧同步用例；正式防具/延时出牌接线、统一 `0..N` 底牌响应与观察者脱敏视图留给 28B/29；反击与补刀仍由隔离夹具驱动。验证限本机 Windows Editor 无头与纯内存夹具，未接入 UI、正式 106 牌/39 英雄或发布包。外部未跟踪 `Tools/bundle.py`、`Tools/HeroKill_Bundle.md` 不纳入提交。当前无活动延期项。

## 下一步计划

[模块入口](contexts/00-index.md) · [架构契约](ProjectMemory.md) · [玩法定稿](contexts/requirements-2026-12-18.md) · [配装](contexts/seals.md)。保留 Core 纯内存、Data 集中存储、唯一移牌、三路随机与事件预算；演示夹具零退化。

1. **Step 28A 第 6 轮独立复审**：审核 `S28A-R5-01` 与五项门禁。获 `APPROVED` 后再勾选 Plan 并做收口留痕。若打回，只处理仍为 OPEN 的问题。
2. **Step 28B**：支付前只读预检、统一响应、整批移牌空手触发、同级自选顺序与取消语义、观察者脱敏视图。
3. **Step 29～39**：落地 106 牌、17 装备、11 辅印及 39 英雄 60 技能，联验 55 主印、5 专属排除和商品；完成双档 AI、六入口 UI、千局重放、正式清单与 Win64 离线终验。

[未决假设](../PlanDocs/DECISIONS.md#L130) 含 146 项及 B202 实机复核、版本同步、单进程局号和干净机条件。
