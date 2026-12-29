## 第 3 轮实施原文

- **当前轮次**：**Step M6 第 3 轮整改交接（Review Tier: `L2`）**
- **当前状态**：`READY_FOR_REVIEW`（已完成 Rules 第九条停工复盘与统一修法确认、逐条修复第 2 轮遗留全部 5 项 `M6-R1-01/02/03/04/06` 并完成拆旧后五项工程门禁全绿复验；未自行写入 `APPROVED`，停在 M6 未启动 Step 29A）
- **开发与审核口径**：严格遵守 `.claude/Rules.md`、`.claude/Plan.md`、`HK-CORE-007`、`HK-CORE-008`、`HK-CORE-009`、`HK-CORE-010`（Windows 离线单机 1 真人 + 1～6 AI 对战口径）。

---

## 一、停工复盘摘要（Rules 第九条）

- **原契约**：按 `HK-CORE-007/VALIDATION.md`、`HK-CORE-008`、`HK-CORE-006/28C-12` 与 `HK-CORE-009`，要求 174 原名逐断言等价、Fuzz 走真实演示快照与三组批准种子、10 万次守恒经生产写点与事件链对账、统一状态准确区分 `T08`/`T10` 与跳过观察、28C-12 完整闭环。
- **前两轮共性断点**：(1) 测试替身绕开生产写点（如 `TestOnly_MoveCardDirect` 绕开 `CommitCardMove`）或用简化牌组/自比断言（`12.03` `RequestSeq == RequestSeq`）；(2) 事件与配置口径错位（`T08` 误作跳整回合、综合 Fuzz 延时牌 ID 不在 `TryResolveDelayedCardDefinition` 白名单导致 `Judgments=0`、S19 #52 席位改乱）；(3) `A03`/`N01` 等前置目录时刻缺少生产发布点。
- **统一修法**：先补齐生产入口（`A03`/`N01` 发布与 `IsPhaseScheduledToSkip`/`IsFullTurnScheduledToSkip` 只读查询），再将 10 万次守恒、两套 Fuzz、28C-12 逐行与 S19～S28B 原名断言统一收口到真实生产链路与状态守恒反例。

---

## 二、第 2 轮独审阻断项（M6-R1-01/02/03/04/06）逐项整改实证

> 注：`M6-R1-05`（`M2-D04` 跨层持久化）已于第 2 轮独立 L2 核销，本轮保持全绿。

| 阻断项 | 第 2 轮遗留问题 | 第 3 轮统一整改与实测证据 |
| --- | --- | --- |
| `M6-R1-01` 原名迁移等价门禁 | `#51/#52` 原布局与入队后重验跳过原因；`#73` 同窗双源与分母隔离；`#84/#87/#88/#96` 启用隔离/光环射程/完整诊断/双底牌含装备；`#108/#109/#110` 整局计次/黑牌拒绝/暴击确认分支；`#125` 逐来源日志与各分母；`#127` 复用 M5 转化杀与距离消费；`#155/#157/#161/#170/#173` 五谷逐席视图/1 血濒死/虎符移除拒绝/锦囊独立事件/原号重试 | `HeroKillS19SkillRegistryTest.cpp`：按 006-04 恢复原 5 项布局（阶段 0 实例 3 先行，B68 精确输出 `3:0,1:0,1:1,4:0,2:0`）；`#51` 先入队 3 源再分别拆装/确认禁用/阵亡，出队重验产生 3 类独立跳过原因且零耗次零抽数。<br>`HeroKillS20SkillActivationTest.cpp`：`#73` 同窗双源（`OnActivate` vs `OnSuccess`）对照失败/成功/回合与整局计次/第三次跳过及强制分母为 0。<br>`HeroKillS20R3PostDamageTest.cpp`：`#84` 补禁用/启用态隔离与恢复启用双触发。<br>`HeroKillS21AdvancedSkillsTest.cpp`：`#87` 补 4 席武器射程光环预检与卸装撤销；`#88` 补 `LastSource`/`RootCommand`/`Budget` 完整故障快照；`#96` 补手牌+装备双底牌转化与弃牌堆去向。<br>`HeroKillS22CoverageTest.cpp`：`#108` 补未耗手牌与卸装注销；`#109` 补跨回合 `UsedThisMatch==2` 保留；`#110` 补黑牌拒绝、先确认再扣血与禁用恢复。<br>`HeroKillS25CrossSourceAndSwapTest.cpp`：`#125` 补主印 `UsedThisMatch==1`、逐来源日志及 `SKILL_S25_MAIN_AMP`/`SKILL_S25_DEF_BASE`/`SKILL_S25_INNATE_DRAW` 各自自然分母校验。<br>`HeroKillS25SealRuntimeGatesTest.cpp`：`#127` 完整复用 M5 已验转化杀、辅印 `Distance +1/-1`、`TargetCount` 压零、`UnsupportedNumericParam` 诊断与支付武器失距。<br>`HeroKillS28B*.cpp`：`#155` 补五谷逐席 `BuildObserverView` 暗牌隔离；`#157` 补 1 血攻心猜错进濒死；`#161` 补移除虎符后超次连杀拒绝；`#170` 补休养生息+妙计独立事件号不覆盖；`#173` 补防具夹带/原生伪造来源零突变拒绝与原号重试。 |
| `M6-R1-02` `S19B.Fuzz` 与多机制重放 | `S19B.Fuzz` 缺原演示快照、三组批准种子、12/200 轮上限、挂起真实插牌探针，跳过混计 `T08`；综合 Fuzz 延时牌 ID 不识别导致 `Judgments=0` | `HeroKillS19BFuzzTest.cpp`：加载正式演示快照 `Content/GameData` 与 `demo_deck.json`，恢复原三组批准种子 `{20261213, 20261214, 20261215}` 与 A 组 `MaxRounds=12` / B 组 `Snapshot.MaxRounds=200`；挂起探针优先尝试真实手牌出杀/吃药插牌；`Skips` 仅计 `T07+T10`、`NestedHits` 按真实帧栈深度 `>= 2` 计数；完整动作轨迹+终态+三流 30/30 复跑一致。实测：**`NormalOutcome=30, TruncatedByStepCap=0 (GroupA=0, GroupB=0), BudgetExceeded=0, DeadlockOrFault=0 | Probes(Legal=3137, StaleSeq=814, WrongSeat=814, PendingPlay=814, PostOutcome=30) | Hits(Death=44, Multi=40, Nested=531, Empty=24, Judge=204, Recov=70)`**。<br>`HeroKillM6ScaleAndFuzzTest.cpp`：改用生产识别的 `CARD_LIGHTNING` / `CARD_IMPRISON`，新增完整动作轨迹与 `ThunderPasses` 校验。实测：**`20 seeds: Finished=20, Deaths=43, EmptyHands=47, Judgments=219, ThunderPasses=575, SkipPhases=45, Recoveries=36`**。 |
| `M6-R1-03` 28C-12 与 006 全目录 | `12.01` 缺实际派发防重复；`12.03` 自比 bug 与 B/C 实体；`12.06` 父游标冻结；`12.07` 重洗无请求终态；`12.09` 从出杀起全链；`12.11` 真实 10 层深度；`A03`/`N01` 缺发布点 | 生产内核：`HKStrikeResolve.cpp` 在目标锁定后逐项发布 `A03`（789 行 `< 800`）；`HKTrickResolve.cpp` 在无懈前逐目标发布 `N01`（611 行 `< 800`）。<br>`HeroKillS28C12FullChainA_Test.cpp`：`12.01` 补实杀派发 `A02/A03/H08`、`FactId` 唯一与同 `FactId` 防重复；`12.03` 修复自比 bug 为保存提交前 `Seq2` 对比、补牌顶 `TopB/TopC` 实体及双暗牌盲令牌；`12.06` 补帧栈/序号/手牌/体力全快照冻结校验。<br>`HeroKillS28C12FullChainB_Test.cpp`：`12.07` 补重洗 `M02 >= 1`、终态无开放请求与 `OrigA` 最终归属；`12.09` 补从 `TryBeginStrike` 发起 -> 濒死自救 -> 反击期间禁用第三席失格跳过 -> 回到外层攻击树结清完整子景；`12.11` 改用 `TestOnly_GetWindowPoolPeakActive() >= 10` 验证真实并发 10 层嵌套深度及旁观者零泄漏。 |
| `M6-R1-04` 统一状态 | `T08` 误作跳整回合、缺 `ShouldSkipPlayThisTurn` 等价观察与拒绝零增量 | `HKBattleFlowKernel.h` 新增 `IsPhaseScheduledToSkip` / `IsFullTurnScheduledToSkip` 只读观察接口；`HeroKillM6PersistenceAndUnifiedTest.cpp` 修正为核验 `T08`（席 5 正常结束）与 `T10`（`ActorSeat==6` 跳过席 6 整回合），补拒绝前后事件号/预算/序号零增量，并补席 0 排程跳过出牌阶段（等价 `ShouldSkipPlayThisTurn`）实测越过出牌阶段与 `T07` 递增。 |
| `M6-R1-06` 压测生产写点与切流差分 | 10 万次守恒调用 `TestOnly_MoveCardDirect` 绕开 `CommitCardMove` | `HeroKillM6ScaleAndFuzzTest.cpp` 10 万次守恒彻底移除 `TestOnly_MoveCardDirect`，改为经生产 `TryAdvancePhase` + `TryEndPlay` + `TryDiscardForTurn` 完整走 `CommitDrawCards` + `CommitCardMove` + `PublishAndPushWindow` 写点，分 10 局累计完成 **`MoveSeqDelta=100000`**，严格对账 `M06 == M11(33350) + M08(33350)` 与 `M02(BatchCommit)=33350`、`TotalCards=20`、`UObjectDelta=0`。 |

---

## 三、Kernel 拆分、64 文件拆旧与同机基准实测

1. **Kernel 单一职责拆分**：`Source/HeroKillCore/{Public,Private}/Kernel/` 共 **76** 个文件，最长为 **`HKStrikeResolve.cpp`（789 行）**，其次 `HKKernelWritePoints.cpp`（772 行）、`HKTurnPhaseKernel.cpp`（759 行）、`HKBattleFlowKernel.h`（731 行），**全部严格 `< 800` 行**。
2. **64 个旧战斗文件拆除**：Battle 4、Events 12、Effects 21、Skills 21、Turns 1、Decks 2、Seals 3，共 **20,853 行**，生产入口统一为 `FHKBattleFlowKernel`。
3. **同机性能基准（N=200，可比双席开局+出杀+弃闪场景）**：
   - 切流前基线对照：`Run_20261226_201017_9a225b`（新核 `0.0560/0.0607ms` vs 旧核 `0.0239/0.0262ms`）、`Run_20261226_205137_106d36`（新核 `0.0553/0.0574ms` vs 旧核 `0.0233/0.0243ms`）
   - 本轮第 3 轮复验 `AutomationReports/Run_20261226_230528_b5facd/index.json`：新核 **`Avg=0.0510ms / P95=0.0671ms | PeakBudget=2/256 | UObjectDelta=0`**（远低于 `< 5ms` 绝对门禁）。
4. **10 万次概率 `5σ` 复验**：`Trials=100000, BaseBp=3500, Hits=35153 ∈ [34246, 35754], UObjectDelta=0`。

---

## 四、第 3 轮拆旧后五项工程门禁实证

| 门禁 | 执行命令 | 退出码 | 实测结果 |
| --- | --- | --- | --- |
| 1. 静态红线 | `.\Tools\Scripts\StaticGuard.bat` | `0` | 扫描 281 个手写文件，最长 944 行（非 Kernel），Kernel 最长 789 行，`ERROR 0 / WARN 0 / INFO 12` |
| 2. 编辑器编译 | `$env:UE5_ROOT=...; .\Tools\Scripts\BuildEditor.bat` | `0` | UE 5.4.3 Win64 Development 零错误编译链接通过 |
| 3. 全量无头测试 | `$env:UE5_ROOT=...; .\Tools\Scripts\RunHeadlessTests.bat` | `0` | `AutomationReports/Run_20261226_230528_b5facd/index.json`：**501/501 通过，0 失败，0 警告，0 跳过**；174/174 原名齐全；006 159 行（`S28C*`）全绿 |
| 4. Diff 空白检查 | `git diff --check` / `git diff --cached --check` | `0` / `0` | 零空白/冲突标记错误 |
| 5. 工作区整洁度 | `git status --short --untracked-files=all` | `0` | 143 项（含 64 删旧、内核与测试改动及 CRDocs），零构建残留或临时垃圾 |

---

## 五、延期项与未验证边界声明

- **`M2-D04`**：第 2 轮已由独立 L2 核销，本轮持续全绿。
- **`M5-R1-03`、`M5-R8-10`、`M2-D05`**：按 `CRDocs/DEFERRED.md` 与 `HK-CORE-010` 保持既有延期口径（`M2-D05` 归 Step 39 Shipping 打包）。
- **未验证边界**：本步全部验证均在 Windows 本机无头 `HeroKillEditor` 与临时隔离 SQLite 下完成，未覆盖真实桌面 UI 交互、AI 整局、完整正式内容清单及 Shipping 独立打包实编。
