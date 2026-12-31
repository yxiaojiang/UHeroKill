# 执行记录归档：HK-CORE-012 第 1 轮（切片 3B 复审）

> 原记录完整迁自 `CRDocs/IMPLEMENTATION.md`（基线提交 `8f74895`），未删改任何问题 ID、结论与证据。

### 切片 3B 打回整改明细与门禁证据（2026-12-30｜复审 `APPROVED`）

#### 修前失败证据（规则第 9 条：先于修改生产代码捕获）

- 在 `Source/HeroKillTests/Private/HeroKillHK012GroupHarvest3BTest.cpp` 新增 `HeroKill.HK012.3B.GroupTrickDeferredC03CostShortageBudget`（`HK012-3B-01`：带 1 牌费用且提交瞬间空手的可选 `C03` 监听，临界预算下验证是否写前拒绝而非写后 `BudgetExceeded` 封口）。
- 修前运行（**修改任何生产代码前**）：`RunHeadlessTests.bat --filter StartsWith:HeroKill.HK012.3B`，退出码 **`255`**，报告 `AutomationReports/Run_20261230_192803_811499/index.json`（`19:28:19`，`succeeded=3 / failed=1`）：
  - `3B01差一(1<2)` 触发**写后**故障封口：`Outcome != InProgress`、`底牌已离开席0手牌`、`概率已抽样 1 次`、`移牌/用牌事实已发出`，确证预演与提交冻结候选判定源分裂导致写前漏预留延迟 `C03` 格并在写后触发 `BudgetExceeded`。（注：同批 `BudgetCap == 2` 后续因 `NullifyChain`+`DamageApply` 实需 4 槽，修后同步校正为 `{1, 2, 4}` 分层验证写前 `TrickBeginPreReserve` 拒绝、预留消费不死于 `PostEventWindow` 及完整结清。）

#### 逐项治本修复

1. **`HK012-3B-01`（P1 · 延迟 `C03/C07/C08` 写前预演与提交冻结候选判定源分裂）**：
   - `Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp`（626 → **639** 行，第 312–324 行）：将 `PreviewCardMoveNeedsWindow` 对 `DeferredUseFacts` 的判定由 `HasAnyExecutableListenerForProjections` 统一改为与 `CommitCardMove`（`HKBattleFlowCardIO.cpp:197`）及 `HKDamageResolve.cpp:244-251` 同源的 `CollectFilteredCandidatesForFact`（任一延迟事实候选非空即 `*bOutDeferredUseNeedsWin = true`）。即时移牌批 `ImmediateFacts` 维持 `HasAnyExecutableListenerForProjections` 与其派发入口一致。
2. **P2-1（`PushFrame` 失败路径防双释放）**：
   - `Source/HeroKillCore/Private/Kernel/HKTrickFlow.cpp`（693 行，第 623–627 行）：`PushFrame` 失败分支的 `ReleasePoolSlot(TrickResolve)` 已释放 `bHasReservedDeferredC03`，此处改为仅在 `bMoveNeedsWin` 为真时释放 1 格必要移牌窗格，消除双释放隐患。
3. **`HK012-3B-02`（P1 · 补齐 `012-R2-03` 与定稿 C 节锁定必验反例）**：
   - 更新 `Source/HeroKillTests/Private/HeroKillHK012GroupHarvest3BTest.cpp`（507 → **778** 行）：
     1. **锁后受效前改变可变条件 + 万箭匹配正例**：`3A` 在 `SK_3B_C03` 停点实调用 `TryDisableSourceByToken` 禁用 `SK_3B_BEACON_PWR`，验目标 1/2 仍受锁威力 2 伤、概率记录不增、`Skill` 随机流消费数（`GetStreamConsumedDraws`）不再推进；新增 `3A-Arrows`（`CARD_ARROW_BARRAGE` 匹配正例，含锁后禁用、零重掷、零流推进、双目标 2 伤）；
     2. **后装 `C03` 不追溯**：`3A` 在 `M07` 恢复后、`N05` 前调用 `TestOnly_AddListener` 装入 `SK_3B_LATE_C03`，全程验未出现在 `PromptKey` 且未追溯触发；
     3. **写前预算仅单窗与差一不扣授权/不抽样对照**：`3C` 补带限次授权来源 `SK_3B_BUD_AUTH`（`LimitPerTurn = 1`）与概率来源 `SK_3B_BUD_PROB`，验差一（`2 < 3`）写前拒绝时 `Code == BudgetExceeded`、`LastSource == "TrickBeginPreReserve"`、`UsedThisTurn == 0`、`ProbRecords == 0`、`SkillDraws == 0`、`ReservedCount == 0` 且底牌在手、零 `M02/M03/M07/C03`；新增 `3C-Single`（席 0 持 2 张非末手无 `M07`、仅挂 `C03`，预算 2 放行停 `C03`、预算 1 写前拒绝）；
     4. **五谷嵌套拒绝重试 + 首人无懈 + 短堆对照**：`2B` 子五谷公开期间提交 `ParentB` 验返回 `false` 且保留原 `RequestSeq` 后再合法选子池；新增 `1E`（首人被席 1 `CARD_NULLIFY` 无懈后余池仍为 2 张、席 1 正常选牌、`N14 == 1`、结算区清空守恒）与 `1F`（3 席存活禁重洗牌堆仅 2 张，亮池 2 张、`N12.Amount == 2`、前 2 席各选 1 张末席跳过、`N14 == 1` 守恒）。

#### 3B 整改同版门禁核验结果

1. **时间戳同版链**：核心源码 `19:28:34`（`HKBattleFlowWindows.cpp`、`HKTrickFlow.cpp`）→ `UnrealEditor-HeroKillCore.dll` `19:29:32`；测试源码 `19:30:47`（`HeroKillHK012GroupHarvest3BTest.cpp`）→ `UnrealEditor-HeroKillTests.dll` `19:30:52` → 定向 `Run_20261230_193053_0aeff9`（`19:31:06`）→ 全量 `Run_20261230_193112_78c27c`（`19:32:02`）。
2. **UE 5.4.3 编译门禁**：`Tools\Scripts\BuildEditor.bat` 退出码 **`0`**（0 错误 0 警告）。
3. **无头回归门禁**：
   - 定向 `RunHeadlessTests.bat --filter StartsWith:HeroKill.HK012.3B`：退出码 **`0`**，报告 `AutomationReports/Run_20261230_193053_0aeff9/index.json`：**`4/4`** 全绿（0 失败 0 警告 0 漏跑）。
   - 全量 `RunHeadlessTests.bat --filter StartsWith:HeroKill`：退出码 **`0`**，报告 `AutomationReports/Run_20261230_193112_78c27c/index.json`：**`528/528`** 全 `Success`（`succeeded=528 / succeededWithWarnings=0 / failed=0 / notRun=0 / inProcess=0`，相对 3B 初版基线 `Run_20261230_191949_4eb184` 的 `527` 精确新增 1 项 `HeroKill.HK012.3B.GroupTrickDeferredC03CostShortageBudget`、`REMOVED: []`、`NON-OK: []`）。
4. **静态红线与 `< 800` 行门禁**：`Tools\Scripts\StaticGuard.bat` 退出码 **`0`**（扫描 **294** 文件，最长 **990** 行，`ERROR 0 / WARN 0 / INFO 13`）；全 `Kernel/` **81** 文件编辑器末行严格 `< 800` 行（`HKKernelWritePoints.cpp` **781**、`HKBattleFlowTurns.cpp` **780**、`HKSpecialInteractionFlow.cpp` **772**、`HKStrikeResolve.cpp` **771**、`HKTurnPhaseKernel.cpp` **768**；本次修改 `HKTrickFlow.cpp` **693**、`HKBattleFlowWindows.cpp` **639**）。
5. **三轮归档与后续边界**：写入本轮前已将最旧一轮 `切片 3A 初审` 完整归档至 [`archive/2026-12-30_HK-CORE-012_切片3A初审打回与B项留证/`](../2026-12-30_HK-CORE-012_切片3A初审打回与B项留证/INDEX.md) 并同步更新 `archive/INDEX.md` 与 `REVIEW.md`。`git diff --check` 与 `git diff --cached --check` 均为 **`0`**；**未进入 3C～3D，未执行 `git commit`**。
