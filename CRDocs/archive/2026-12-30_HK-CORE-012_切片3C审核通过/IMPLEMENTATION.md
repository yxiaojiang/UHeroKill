# 执行记录（IMPLEMENTATION）

### 第 3 步切片 3C 执行明细与门禁证据（2026-12-30｜独立 L2 `APPROVED`）

#### 修前失败证据（规则第 9 条：先于修改生产代码捕获）

- 新增 `Source/HeroKillTests/Private/HeroKillHK012PrivateToken3CTest.cpp`，先编写两项无需改生产头文件的反例：`ThreeSeatNullifyDerivedTokenDiff`（三席双局差分：席 0 留 1 普通手牌，席 1 普通暗牌与未公开无懈互换，席 2 持 2 张无懈，覆盖多层无懈与后续舍身分配）与 `NullifyC04ResumeAssignsNewSeqAndToken`（`C04` 挂起恢复重开）。
- 修前报告（基线提交 `94cc2b4`，修改任何生产代码前捕获）：`AutomationReports/Run_20261230_194344_471fa2/index.json`（`19:43:59`，退出码 `255`，`ok=0 / fail=2`）：
  1. `NullifyC04ResumeAssignsNewSeqAndToken`：`C04 恢复后选项按自身 RequestSeq 派生` 期望 `65536131073`，实得共享旧流 `10000002`；
  2. `ThreeSeatNullifyDerivedTokenDiff`：
     - **A 局（席 1 暗牌 `CARD_OTHER`）**：第 0 层席 2 为 `10000001/10000002`（期望 `65536196609/65536196610`），第 1 层席 2 为 `10000003`（期望 `65536393217`），舍身分配席 0 为 `10000004/10000005`（期望 `65536458753/65536458754`）；
     - **B 局（席 1 暗牌 `CARD_NULLIFY`）**：第 0 层席 2 漂移为 `10000002/10000003`（+1 泄密），第 1 层席 2 漂移为 `10000005`（+2 泄密），舍身分配席 0 漂移为 `10000006/10000007`（+2 泄密）；
     - 双局差分断言 `Seat2Step2: OptionTokens`、`Seat2Step5: OptionTokens`、`双局第0层席2令牌完全一致`、`双局第1层席2令牌完全一致`、`双局舍身分配令牌完全一致` 全部失败。

#### D 项与 `012-R3-N4` 治本改动（7 个 `Kernel/` 文件，零新增业务帧，全 `Kernel/` 81 文件严格 `< 800` 行）

1. **彻底删除 `NextPrivateOpaqueToken`**：
   - `Source/HeroKillCore/Public/Kernel/HKBattleFlowContexts.h`（633 行）：从 `FHKFlowRequestState` 删除 `uint64 NextPrivateOpaqueToken = 10000001ULL;`；保留独立 `NextPrivateRequestSeq` 与公共盲选 `NextOpaqueToken`。
   - `Source/HeroKillCore/Private/Kernel/HKNullifyFlow.cpp`（241 行）与 `Source/HeroKillCore/Private/Kernel/HKSpecialInteractionFlow.cpp`（771 行）：删除两处 `Opt.OpaqueToken = RequestState.NextPrivateOpaqueToken++;` 赋值。全 `Source/` 检索 `NextPrivateOpaqueToken` 命中 **`0`** 处。
2. **统一在 `OpenFlowRequest` 派生令牌并落地 `012-R3-N4` 越界报错通道**：
   - `Source/HeroKillCore/Private/Kernel/HKBattleFlowRequests.cpp`（188 行）：仅对 `NullifyRespond` 与 `DirectAssignSelect` 在分配请求号前校验 `ProspectiveSeq` 位于 `1 ~ ((1ULL << 48) - 1ULL)` 且 `Options.Num() <= 65535`；越界时立即 `SealFault(EHKFaultCode::InvalidFrameState, TEXT("OpenFlowRequest"), ErrMsg)` 并直接返回（不递增序号、不截断、不留静默空请求）。正常分配 `AssignedSeq` 后，仅对 `!Options[OptIdx].bPublicCard` 按 `(AssignedSeq << 16) | static_cast<uint64>(OptIdx + 1)` 派生 `OpaqueToken`。
   - `Source/HeroKillCore/Private/Kernel/HKBattleFlowWindows.cpp`（644 行）：`OpenResponseRequest` 直开分支与 `C04` 挂起恢复 lambda 均检查 `Outcome == EHKBattleOutcome::Faulted`，将越界封口原样向上返回（`EHKStepOutcome::Faulted` / `Reason` + `false`）。
   - `Source/HeroKillCore/Private/Kernel/HKSpecialInteractionFlow.cpp`（771 行）：`DirectAssignSelect` 调用 `OpenFlowRequest` 后同样按 `Outcome == EHKBattleOutcome::Faulted` 回传 `EHKStepOutcome::Faulted`。
   - 不新增私密令牌鉴权：`HKNullifyFlow.cpp` 仍仅验实体授权，`HKSpecialInteractionDecision.cpp` 仍仅验接收者与暂存牌；旧局/旧请求号校验与公共盲选 `NextOpaqueToken` 保持不变。
3. **测试态边界探针与 `012-R3-N4` 专项测试**：
   - `Source/HeroKillCore/Public/Kernel/HKBattleFlowKernel.h`（746 行）与 `Source/HeroKillCore/Private/Kernel/HKBattleFlowTestSupport.cpp`（404 行）：在 `#if WITH_DEV_AUTOMATION_TESTS` 下新增 `TestOnly_SetNextPrivateRequestSeq` 与 `TestOnly_ProbeOpenFlowRequest`（纯测试态隔离，生产零影响）。
   - `Source/HeroKillTests/Private/HeroKillHK012PrivateToken3CTest.cpp` 新增 `BoundsCheck48BitAnd65535Options`：实测 `2^48 - 1` 真实无懈通过且无截断、`0` 与 `2^48` 真实无懈/舍身均返回失败并封口为 `InvalidFrameState`（`LastSource == "OpenFlowRequest"`，`!HasOpenRequest()`）、`65535` 选项双入口通过且末项为 `(Seq << 16) | 65535`、`65536` 选项双入口封口 `InvalidFrameState` 禁止截断。

#### 3C 同版门禁核验结果

1. **时间戳同版链**：核心源码 `19:44:17`（6 文件）与 `19:44:30`（`HKBattleFlowKernel.h`）、测试源码 `19:44:30` → `UnrealEditor-HeroKillCore.dll` `19:48:07` → `UnrealEditor-HeroKillTests.dll` `19:49:13` → 定向 `Run_20261230_194914_707087`（`19:49:29`）→ 全量 `Run_20261230_194930_3c3c20`（`19:50:20`）。
2. **UE 5.4.3 编译门禁**：`Tools\Scripts\BuildEditor.bat` 退出码 **`0`**（50/50 动作，0 错误 0 警告）。
3. **无头回归门禁**：
   - 定向 `RunHeadlessTests.bat --filter StartsWith:HeroKill.HK012.3C`：退出码 **`0`**，报告 `AutomationReports/Run_20261230_194914_707087/index.json`：**`3/3`** 全绿（`ok=3 / warn=0 / fail=0 / notRun=0 / inProc=0`）。
   - 全量 `RunHeadlessTests.bat --filter StartsWith:HeroKill`：退出码 **`0`**，报告 `AutomationReports/Run_20261230_194930_3c3c20/index.json`：**`531/531`** 全 `Success`（`ok=531 / warn=0 / fail=0 / notRun=0 / inProc=0`，相对 3B 复审基线 `Run_20261230_193112_78c27c` 的 `528` 精确新增 3 项 `HeroKill.HK012.3C.*`、`REMOVED: []`、`NON-OK: []`）。
4. **静态红线与 `< 800` 行门禁**：`Tools\Scripts\StaticGuard.bat` 退出码 **`0`**（末两行：`[静态红线] 扫描 295 个手写文件，最长 990 行（Source/HeroKillTests/Private/HeroKillS22CoverageTest.cpp）。` / `[静态红线] ERROR 0 / WARN 0 / INFO 13`）；全 `Kernel/` **81** 文件编辑器末行严格 `< 800` 行（`Over>=800: 0`，最长 `HKKernelWritePoints.cpp` **781**、`HKBattleFlowTurns.cpp` **780**、`HKStrikeResolve.cpp` **771**、`HKSpecialInteractionFlow.cpp` **771**、`HKTurnPhaseKernel.cpp` **768**；其余本次修改：`HKBattleFlowKernel.h` **746**、`HKBattleFlowWindows.cpp` **644**、`HKBattleFlowContexts.h` **633**、`HKBattleFlowTestSupport.cpp` **404**、`HKNullifyFlow.cpp` **241**、`HKBattleFlowRequests.cpp` **188**）。
5. **三轮归档与后续边界**：最旧一轮 `切片 3A 复审` 已在提交 `94cc2b4` 归档至 [`archive/2026-12-30_HK-CORE-012_切片3A复审通过/`](../2026-12-30_HK-CORE-012_切片3A复审通过/INDEX.md)，本轮经独立 L2 **`APPROVED`** 并于提交 `34c742e` 固化（同步归档 `切片 3B 初审`）。
