# 归档执行记录（切片 3A 打回整改）

### 切片 3A 打回整改明细与门禁证据（2026-12-30｜复审 `APPROVED`）

#### 修前失败证据（规则第 9 条：先于修改生产代码捕获）

- 在 `Source/HeroKillTests/Private/HeroKillHK012BItem3ATest.cpp` 新增 3 项反例：`ThunderDeathInM18WindowRecyclesSettlement`（`HK012-3A-01`）、`NullifiedThunderPassSuspendsBeforeJ11AndJ10`（`HK012-3A-02`）、`RecycleBudgetFaultPreservesCode`（P2-1）。
- 修前报告（均在修改生产代码前实跑留存）：
  1. `AutomationReports/Run_20261230_180621_821196/index.json`（退出码 `255`）：
     - `NullifiedThunderPassSuspendsBeforeJ11AndJ10`：`首停` 为 `SK_3A_PASS_J11` 而非 `SK_3A_PASS_M17`，`M17` 挂起期间 `J11` 已提前为 `1`（确认子窗顺序倒置/被吞）；
     - `RecycleBudgetFaultPreservesCode`：`Faulted` 成立但 `Diagnostic.Code` 被外层覆写，不再等于 `BudgetExceeded`。
  2. `AutomationReports/Run_20261230_180707_105087/index.json`（修正测试牌堆中席 0 摸牌顺位使席 1 真实翻出黑桃 7 引爆手捧雷后，退出码 `255`）：
     - `ThunderDeathInM18WindowRecyclesSettlement`：`手捧雷已回收至弃牌堆 == false` 且 `结算区彻底清空无滞留 == false`（确认雷爆牌永久滞留 `Settlement`）。

#### 逐项治本修复

1. **`HK012-3A-01`（P1 · 雷爆移入结算后在 `M17/M18` 窗口内非终局死亡导致手捧雷滞留泄漏）**：
   - `Source/HeroKillCore/Private/Kernel/HKDelayedFlow.cpp`（677 → **702** 行，第 547–567 行）：在 `bPendingThunderDamage` 的 `!IsSeatAlive(Ctx->OwnerSeat)` 分支补齐 `RecycleSettlementCardsForEvent(Ctx->ItemEventId, Ctx->OwnerSeat, RecycleErr, true)`（含防覆写 `SealFault` 与 `Faulted / Terminal / HasPushedChildAbove / Pools.Delayed.Find` 守卫），确保宿主死亡跳过雷伤时仍回收结算区手捧雷至弃牌堆。
2. **`HK012-3A-02`（P1 · 手捧雷被无懈抵消调用 `PassThunder` 缺守卫导致子窗被吞或与 `J11/J10` 倒序）**：
   - `Source/HeroKillCore/Private/Kernel/HKDelayedFlow.cpp`（第 370–397 行）：将 `Faulted / Terminal / HasPushedChildAbove / Pools.Delayed.Find` 守卫统一提到 `if (Ctx->CurrentBinding.bIsThunder) ... else ...` 之外，同时覆盖雷与非雷两条无懈抵消分支；并在第 478–483 行判定未中 `PassThunder` 分支补齐 `Ctx = Pools.Delayed.Find` 世代重取。
3. **P2-1（故障诊断码防覆写）与 P2-2（留证表行号校对）**：
   - 在 `HKDelayedFlow.cpp:313,513,555`、`HKNullifyFlow.cpp:47`、`HKSpecialInteractionFlow.cpp:365` 统一改为 `if (Outcome != EHKBattleOutcome::Faulted) SealFault(EHKFaultCode::InternalWriteFailure, ...)`，保留内部 `BudgetExceeded` 原始故障码。
   - 已同步校对上方 3A 留证表全部最新行号（`HKDelayedFlow.cpp:390/467/498/511`、`HKSpecialInteractionFlow.cpp:363`）。

#### 3A 整改同版门禁核验结果

1. **时间戳同版链**：测试源码 `18:06:50` → `UnrealEditor-HeroKillTests.dll` `18:07:01`；核心源码 `18:07:35` → `UnrealEditor-HeroKillCore.dll` `18:08:00` → 定向 `Run_20261230_180826_a3e588`（`18:08:40`）→ 全量 `Run_20261230_180850_e7e692`（`18:09:38`）。
2. **UE 5.4.3 编译门禁**：`Tools\Scripts\BuildEditor.bat` 退出码 **`0`**（6/6 动作，0 错误 0 警告）。
3. **无头回归门禁**：
   - 定向 `RunHeadlessTests.bat --filter StartsWith:HeroKill.HK012.3A`：退出码 **`0`**，报告 `AutomationReports/Run_20261230_180826_a3e588/index.json`：**`6/6`** 全绿（0 失败 0 警告 0 漏跑）。
   - 全量 `RunHeadlessTests.bat --filter StartsWith:HeroKill`：退出码 **`0`**，报告 `AutomationReports/Run_20261230_180850_e7e692/index.json`：**`524/524`** 全 `Success`（`succeeded=524 / succeededWithWarnings=0 / failed=0 / notRun=0 / inProcess=0`，相对 3A 初版 `521` 精确新增 3 项、0 缺失）。
4. **静态红线与 `< 800` 行门禁**：`Tools\Scripts\StaticGuard.bat` 退出码 **`0`**（扫描 **293** 文件，最长 **990** 行，`ERROR 0 / WARN 0 / INFO 13`）；全 `Kernel/` 严格 `< 800` 行（最长 `HKKernelWritePoints.cpp` **781**、`HKSpecialInteractionFlow.cpp` **772**、`HKDelayedFlow.cpp` **702**、`HKNullifyFlow.cpp` **242**）。
5. **Git 洁净与后续边界**：`git diff --check` 与 `git diff --cached --check` 均为 **`0`**；**未进入 3B～3D，未执行 `git commit`**。
