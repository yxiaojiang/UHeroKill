# SessionBrief — HeroKill

更新于 2026-12-21。已采纳 [HK-CORE-004 第 2 轮 L2 定稿](../PlanDocs/HK-CORE-004/STATUS.md)，[PlanDocs](../PlanDocs/STATUS.md) 保持 IDLE。[开发计划](Plan.md) 共九阶段 43 步。**已验收至 Step 28A**：Step 28 为第 2 轮 L2 `APPROVED`（145/145）；Step 28A 由用户指示跳过第 6 轮独立复审，直接置为 `APPROVED`（实现提交 `d18f28d`，送审自测 154/154）。该收口依据用户当场裁定，不是第 6 轮独立审核者复跑后的结论。静态红线检查与注释、计划上下文收紧已完成第 1 轮 `L1` 独立审核 `APPROVED`，用户确认后归档。当前 [CRDocs](../CRDocs/STATUS.md) 为 `IDLE`。下一步待用户决定是否开启 Step 28B。

## 当前状态与收口

- **Step 28A 实现范围**：按 004 契约落地栈顶 `FrameKind + EventId + ResumeCursor` 轻量值类型续体。事件栈只保留压弹与预算，请求预检与按帧恢复路由已拆到独立编译单元；攻防命中与目标转移、受伤濒死与摸弃联动也已拆出。覆盖重叠两刀且底牌只结一次、反击结束恢复原伤害窗口再补刀、整笔转伤、借刀内嵌攻击、决斗交替双响应、多层无懈、B76 来源死亡停后续目标、B289 仅非终局特例、终局优先。判定走翻前取消、翻牌入结算区、逐独立来源改判、按实际判定者有效花色求值与最终去向。延时牌后放先判、生效期间暂驻所属事件结算区。六阶段可在摸牌替代/修正、弃牌后换牌、结束摸牌或选人处挂起，跳整回合仍结到期时钟。
- **审核与归档**：Step 28 第 1～2 轮、Step 28A 第 1～6 轮均已归档。静态红线检查第 1 轮实施与独立审核已归档至 `CRDocs/archive/2026-12-21_静态红线检查与注释计划上下文收口审核/`。
- **静态红线门禁**：`Tools/Scripts/StaticGuard.bat` 只读扫描行数红线与 Core 纯内存／确定性红线。收口复跑退出 0：扫描 186 个手写文件，最长 993 行，`ERROR 0 / WARN 0 / INFO 37`。构建面板已注册「静态红线检查」。注释契约改为头文件保留公开 API 说明，实现体只写原因，生产代码不写审查编号。
- **Step 28A 门禁证据**：沿用第 6 轮送审自测 [全量 154/154](../AutomationReports/Run_20261221_120508_061ff1/index.json)，含 9 项 `HeroKill.S28A.*`、七人贯通与 `HeroKill.S19B.Fuzz.RandomActionsInvariant`。UE 5.4.3 编译退出 0、零警告。第 6 轮未做独立探针复跑。
- **验证边界**：限本机 Windows Editor 无头与纯内存夹具，未接入 UI、正式 106 牌/39 英雄或发布包。`bEnableInteractiveJudgment` 默认关闭以保持旧同步用例。外部未跟踪 `Tools/bundle.py`、`Tools/HeroKill_Bundle.md` 不纳入提交。当前无活动延期项。正式防具/延时接线、统一响应与观察者视图留给 28B/29。

## 下一步计划

[模块入口](contexts/00-index.md) · [架构契约](ProjectMemory.md) · [玩法定稿](contexts/requirements-2026-12-18.md) · [配装](contexts/seals.md) · [CRDocs](../CRDocs/STATUS.md)。保留 Core 纯内存、Data 集中存储、唯一移牌、三路随机与事件预算；演示夹具零退化。送审前运行 `Tools/Scripts/StaticGuard.bat`，退出码须为 0。

1. **等待用户决定是否开启 Step 28B**。未经指示不开展下一步实现。
2. **Step 28B**：支付前只读预检、统一 `0..N` 底牌响应、整批移牌空手触发、同级自选顺序与取消语义、观察者脱敏视图。
3. **Step 29～39**：落地 106 牌、17 装备、11 辅印及 39 英雄 60 技能，联验 55 主印、5 专属排除和商品；完成双档 AI、六入口 UI、千局重放、正式清单与 Win64 离线终验。

[未决假设](../PlanDocs/DECISIONS.md#L130) 含 146 项及 B202 实机复核、版本同步、单进程局号和干净机条件。
