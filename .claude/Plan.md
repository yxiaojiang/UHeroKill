# HeroKill 详细执行计划（九阶段 85 个验收步骤）

> - **基准定稿**　[已采纳决定](../PlanDocs/DECISIONS.md) · [HK-CORE-001 核心计划](../PlanDocs/HK-CORE-001/PROPOSAL.md) · [HK-CORE-002 前置加固定稿](../PlanDocs/HK-CORE-002/PROPOSAL.md) · [HK-CORE-003 重排定稿](../PlanDocs/HK-CORE-003/PROPOSAL.md) · [HK-CORE-004 局部重构定稿](../PlanDocs/HK-CORE-004/PROPOSAL.md) · [HK-CORE-006 原子时刻定稿](../PlanDocs/HK-CORE-006/STATUS.md) · [HK-CORE-005 39 步定稿](../PlanDocs/HK-CORE-005/STATUS.md) · **[HK-CORE-007 战斗内核重构定稿](../PlanDocs/HK-CORE-007/STATUS.md)** · **[HK-CORE-011 M6 复盘与切流门禁定稿](../PlanDocs/HK-CORE-011/STATUS.md)** · **[HK-CORE-012 战斗内核复核与 29A 准入定稿](../PlanDocs/HK-CORE-012/STATUS.md)**。2026-12-23 用户采纳 `HK-CORE-007` 第 3 轮及终审调整顺序（路线 B-Clean），以 **M0 + M1～M6（7 个独立验收点）** 替代原 `28C-01～12`（12 点）；006 159 行与 005 573 行（合计 732 行）正式验收及 174 项既有批准测试名与有效断言全部继承、一条不减。
> - **核销规则**：每完成并通过验收一步，将该步标题从 `- [ ] **Step XX｜...**` 更新为 `- [x] ~~**Step XX｜...**~~（YYYY-MM-DD 验收通过，Commit: <短哈希>）`，并按“每完成一步 = 一次带步骤号的独立 Git 提交”留痕；整阶段全部划掉并同步在 [`Plan-archive.md`](Plan-archive.md) 追加阶段完成快照后，将本文件中该已完成阶段的细项折叠为一行阶段摘要，保持活跃计划精简。
> - **当前活跃焦点**　已验收至 **Step 28B**（`e9f2c18`）、**Step M0～M6 与 HK-CORE-008 全套战斗内核重建与同版切流拆旧**（2026-12-29 Step M6 第 6 轮独立 L2 终审 **`APPROVED`**，双树全量 **508/508** 全绿，`StaticGuard` 0 错 0 警，`Kernel/` 全 77 文件 `< 800` 行，`FHKBattleFlowKernel` 成为唯一战斗内核；详见 [M6 终审归档](../CRDocs/archive/2026-12-29_StepM6_第4至6轮整改切流与终审通过审核/INDEX.md)）。总计 **85 个验收点，42 已完成、43 待执行**（005 剩余 36 点 + 33～39 共 7 点）。**HK-CORE-012 第 4 步已通过独立 L2，R01～R04 全部核销。Step 29A、Step 29B、Step 29C 均已通过独立 L2，当前活跃步骤为 29D。** [审查结论](../CRDocs/archive/2027-01-01_Step29C_基本牌与普通锦囊/REVIEW.md#s29c-r2) · [任务单](../PlanDocs/HK-CORE-005/Steps/29D.md)。

---

## 全局单步五项硬门禁（含 Step 19A、19B）

1. **全中文注释契约**：所有手写 `.h` / `.cpp` / `.cs` / `.py` / `.bat` 注释一律使用中文；类/结构体/接口写明职责、依赖与生命周期边界；公开方法写明用途、参数、返回值与异常/错误码；非显性分支解释“为什么这么写”；实现体禁止翻译式注释、补丁辩解式注释与审查编号（详见 [Rules.md](Rules.md) 第 6 条）。
2. **反上帝类与行数红线**：手写源码文件（含注释与空行，不含生成物与第三方）达 **1000 行** 触发重构预警并记录评估；**1500 行** 为绝对硬上限，超限前必须按单一职责与生命周期实质拆分，严禁机械分片或堆砌 `Utils/Helper` 垃圾桶类。 004 实施期每步手写文件目标 `< 1000` 行，技能与事件拆分单元内部目标 `< 800` 行，接入前核对[文件职责与余量](../PlanDocs/HK-CORE-004/PROPOSAL.md#L84)。送审前运行 `Tools/Scripts/StaticGuard.bat`（构建面板「静态红线检查」），一并核验 `HeroKillCore` 仅依赖 Core 及禁浮点、文件 I/O、非 PCG32 随机与系统时间；退出码须为 `0`，并在 `CRDocs/IMPLEMENTATION.md` 贴出末两行摘要。
3. **本机 UE 5.4.3 编译门禁**：通过本机 `Build.bat` 编译目标零错误，在交接记录中写明实际解析到的引擎路径、工具链版本与警告情况。
4. **无头自动化回归门禁**：执行 `UnrealEditor-Cmd.exe <Project> -NullRHI -NoSound -Unattended -NoSplash "-ExecCmds=Automation RunTests StartsWith:HeroKill;Quit" "-ReportExportPath=<ReportDir>"`，核验进程退出码为 `0`、完成日志正常、本次 `index.json` 中预期用例全部发现（非零）且 `0` 失败、`0` 漏跑。用例按 `HeroKill.S<步骤号>.<对象ID>.<场景>` 命名，原步骤使用两位数字，新增步骤使用 `S19A`、`S19B`、`S28A`、`S28B` 、`S28C01`～`S28C12` 及 `S29A`～`S32K`（以正式字母步为准）。006 保留 174 个既有测试名、完整覆盖及此后新增名称，04 的 S19 期望按 B68～73 逐条留证迁移，S21 原末项限制保留。从 19B 起的每步无头回归均须发现并通过 `HeroKill.S19B.Fuzz.RandomActionsInvariant`。
5. **Git 洁净与代码审查门禁**：运行 `git diff --check` 与 `git diff --cached --check` 均零报错，核对 `git status` 未跟踪文件清单，确保无 `Binaries/`、`Intermediate/`、`DerivedDataCache/`、`Saved/` 等构建脏产物混入版本库；业务代码变更按 [`CRDocs/README.md`](../CRDocs/README.md) 交接审查。

---

## 第一阶段：UE5 工程骨架、牌组与区域守恒（Step 01 ～ Step 08）

- [x] ~~**第一阶段（Step 01～08）**~~（2026-12-13 阶段完成，Step 08 Commit: `fb58ac6`；详见 [Plan-archive.md](Plan-archive.md)）

---

## 第二阶段：对局状态、回合阶段与嵌套事件栈（Step 09 ～ Step 11）

- [x] ~~**第二阶段（Step 09～11）**~~（2026-12-13 阶段完成，Step 11 Commit: `142313b`；详见 [Plan-archive.md](Plan-archive.md)）

---

## 第三阶段：基础逐牌结算（Step 12 ～ Step 15）

- [x] ~~**第三阶段（Step 12～15）**~~（2026-12-13 阶段完成，Step 15 Commit: `a4cb8af`；详见 [Plan-archive.md](Plan-archive.md)）

---

## 第四阶段：万分比概率引擎与统计契约（Step 16 ～ Step 18）

- [x] ~~**第四阶段（Step 16～18）**~~（2026-12-13 阶段完成，Step 18 Commit: `bc58830`；详见 [Plan-archive.md](Plan-archive.md)）

---

## 第五阶段：对局加固、共用触发入口与全量卡牌收口（Step 19、19A、19B、20～22）

- [x] ~~**第五阶段（Step 19、19A、19B、20～22）**~~（2026-12-16 阶段完成，Step 22 Commit: `25b4e6e`；详见 [Plan-archive.md](Plan-archive.md)）

---

## 第六阶段：主印、辅印联动、本地持久化与 V2 养成经济（Step 23 ～ Step 27）

- [x] ~~**第六阶段（Step 23～27）**~~（2026-12-21 阶段完成，Step 27 Commit: `5395e9c`；详见 [Plan-archive.md](Plan-archive.md)）

---

## 第七阶段：多人全链路核心、106 张正式牌库、39 英雄与战术 AI（Step 28、28A、28B、28C-01～12、29A～32K、33）

- [x] ~~Step 28、28A、28B~~（已验收；原细项见 [计划归档](Plan-archive.md)。）

### Step 28C（已由 HK-CORE-007 路线 B-Clean 替代）｜原生 C++ 战斗内核重建（M0 + M1～M6，7 个独立验收点，完整承接 006 159 行与 174 既有回归）

[007 定稿与终审](../PlanDocs/HK-CORE-007/STATUS.md) · [内核设计与 123 迁移蓝图](../PlanDocs/HK-CORE-007/KERNEL_DESIGN.md) · [需求与 732 行承接](../PlanDocs/HK-CORE-007/REQUIREMENTS.md) · [验证与成本门禁](../PlanDocs/HK-CORE-007/VALIDATION.md) · [174 项逐名迁移台账](../PlanDocs/HK-CORE-007/TEST_MIGRATION_REGISTER.md) · [006 原子时刻目录](../PlanDocs/HK-CORE-006/CATALOG.md)。保留 79 文件 / 16,007 行稳固底座（Data + Core 纯值底座 + 单将配装），参考 `123` 六大核心战斗机制与 YGOPro/XMage 架构思想，在独立 `Source/HeroKillCore/{Public,Private}/Kernel/` 目录以 HeroKill 规则实现原生 C++ 战斗内核，单文件 `< 800` 行，M1～M5 隔离期零修改 968 行 `HeroKillBattle.h`、生产期零新旧双调度器互调。按终审 `007-R3-01` 逐名/逐断言渐进迁入（不把跨阶段断言提前用受控事实冲抵），`28C-01` 第 4 轮与 `Step 29` 原树只读保全。

- [x] ~~**Step M0～M6 与 HK-CORE-008（原生 C++ 战斗内核重建、159 行/164 项全核销、174 原名全等价与同版切流拆旧）**~~（2026-12-29 Step M6 第 6 轮独立 L2 终审 `APPROVED`，双树全量 508/508，64 个旧战斗文件彻底移除，提交定位 `git log -1 --format=%h -- CRDocs/archive/2026-12-29_StepM6_第4至6轮整改切流与终审通过审核/INDEX.md`；原细项见 [Plan-archive.md](Plan-archive.md) 与 [M6 终审归档](../CRDocs/archive/2026-12-29_StepM6_第4至6轮整改切流与终审通过审核/INDEX.md)）

- [x] ~~**HK-CORE-012｜Step 29A 准入前战斗内核有限整改（第 3 轮定稿｜L2｜不新增正式验收点）**~~（2026-12-31 验收通过，见第 4 步独立提交）
  - **权威依据与底账**：[HK-CORE-012 第 3 轮定稿](../PlanDocs/HK-CORE-012/PROPOSAL.md) · [独立终审与提示 N1～N5](../PlanDocs/HK-CORE-012/REVIEW.md) · [已采纳决定](../PlanDocs/DECISIONS.md#hk-core-012) · [原体检记录](../docs/BattleKernelM1M6Audit.md) · [006 执行契约](../PlanDocs/HK-CORE-006/GUIDE.md) · [010 单机口径](../PlanDocs/HK-CORE-010/PROPOSAL.md) · [项目规则第 9 条](Rules.md#L68) · [延期清单](../CRDocs/DEFERRED.md)。
  - **基线与准入边界**：基线 `codex/architecture-eval` 的 `143f868`（508 个既有唯一成功名零回退、M6 历史归档不追改、005 后续 573 行不减）。仅对已成立的玩法 P1（五谷与被动妙计）及四类工程门禁（A 统一异步摸牌 `D04` 与入手顺序 / B 结算区底牌取得与 `M09` 及同类移牌核查 / C 五谷帧内取池嵌套池与群攻拆窗锁威力 / D 逐席私密选项派生令牌 / E 164 项真实归属与 `C06` 边界）+ 并入的 `TryStart` 重开清理做有限整改。降级项（原 P1-04 改判撤销阻断、扩目标、拼点畸形字段、规模测试注释）与正式英雄/牌/印内容不提前塞入本轮。

  #### HK-CORE-012 执行者防跑偏八条铁律（升级优化自 M6 六条铁律，开工前逐条必读，任一条均不可违背）
  1. **严禁跨步/跨段连跑与跳过停点**：严格按下方「步骤 0 → 第 1 步 → 第 2 步（先 2A 再 2B）→ 第 3 步（3A → 3B → 3C → 3D）→ 第 4 步」受控推进。每次会话**只执行用户明确指定的 1 个步骤（或 1 个字母子段）**；跑完本步自检并更新 `CRDocs/IMPLEMENTATION.md` 后**立即停下汇报**，绝不自行连跑下一步、绝不提前触碰 `Step 29A` 及任何正式牌/印/英雄资产。
  2. **严禁顶爆 `Kernel < 800` 行硬红线与机械伪拆分**：一律按 `Tools/Scripts/StaticGuard.py` 编辑器末行号口径（`count('\n') + 1`）核算。当前基线：`HKBattleFlowKernel.h` **799**、`HKStrikeResolve.cpp` **791**、`HKBattleFlowKernel.cpp` **788**、`HKKernelWritePoints.cpp` **781**、`HKDelayedFlow.cpp` **780**、`HKCardMoveWritePoint.cpp` **769**、`HKTrickResolve.cpp` **763**。**第 1 步完成职责迁出并验明余量前，禁止改动任何业务规则**；此后每改完一个 `Kernel/` 文件即复核末行，任一达到 800 行立即停手调整职责；**严禁向 `HKStrikeResolve.cpp`（791）与 `HKKernelWritePoints.cpp`（781）直接追加**；严禁把单个函数截半、严禁新建 `Utils/MiscHelper` 垃圾桶类。
  3. **严禁篡改旧断言、绕路凑测或擅改既定架构**：
     - 保留全部 508 个既有测试名、174 原名、159 编号与有效断言零回退；若发现旧断言与已批准新顺序冲突，**必须先停下举证对照已采纳决定**，严禁顺手改期望迎合实现；
     - 每个新增反例/缺口**必须先留修前失败证据（或等价反证）**再改生产代码，严禁手填修正、伪造替身时点、旁路状态凑测或拿总数全绿抵扣；
     - **严禁新增第 13 种业务帧**（保持现有 11 类业务帧池与原例 69 全层只读快照兼容）；
     - **严禁虚构 `C06` 提供动作、把拼点当提供，或仅改 `HKAtomicCatalog.cpp` 字符串核销 `C06`**；若批准范围内统一核确实缺真实提供通道与双方身份，必须如实标明「未完成」并报告。
  4. **严禁半异步与栈引用悬垂（A 项专项防坑，含 `012-R3-N1`）**：
     - 必须横查并覆盖全内核全部 **11 处 `CommitDrawCards` 调用方**，任何等待挂起期间**严禁引用栈上 `OutResult`**，子树退出后必须按 `(PoolIndex, PoolGeneration)` 重取对象池上下文（旧局、失效帧不得回填）；
     - 必须将 **4 处同步断点**（舍身 `PendingDrawnIds`、监听摸牌 `bActionSucceeded / bSkillApplied / S08` 及 `bCountOnSuccessOnly` 预占、杀之贪 `FinalizeDeferredEffect` 核实际实得张数而非仅验存活、配装 `bLoadoutApplied`）以及无中生有 `CurrentTargetIdx` 游标全数改为回执消费；
     - **执行提示 `012-R3-N1`**：`ExecuteNextAppendedSubEffectInBattle` 除 `Advance()` 根续点（`HKBattleFlowKernel.cpp:563`）外还在 `HKStrikeResolve.cpp:82,103`（791 行）调用，接入 `APPEND_DRAW` 回执时必须走公共推进助手防止撑爆 800 行；`StepWindowFrame`（`HKBattleFlowWindowStep.cpp:20-120`）中监听/配装摸牌的回执消费**必须排在第 110 行 `!SettlingSkill.IsEmpty()` 发布 `S08` 之前**，严禁 `D04` 恢复时提前结清技能。
  5. **严守 4 条已拍板口径与终审避坑提示（`012-R3-N2～N5`）**：
     - **两类暂存无普通 `D05`**：五谷公开亮池绝不发普通 `D04/D05`（仅按条件发 `D06/D07/D08`、`M03/M04/M18` 与 `N12`）；舍身发待分配 `D04`，私密暂存不发 `D05/M11/M12` 或发动者 `OnDraw`，最终交付按实际接收席发 `M11/M12/M06` 与唯一 `S17` 且不补普通 `D05`；
     - **群攻拆窗与防重放（`012-R3-N2`）**：按 `StepDamageFrame` 冻结模式（`HKDamageResolve.cpp:241-322`），`CommitCardMove` 提交时构造必要移动事实与冻结 `C03`（含历史候选与空集）暂存锦囊帧，**严禁提前写入 `PublishedFacts` 或 `DispatchedFactIndices`**（防被 `HKBattleFlowWindows.cpp:362` 防重放误吞）；`HKTrickFlow.cpp:592` 写前联合预留 `1 + 必要移动有窗 + 延后 C03 有窗`（`N05` 独立核算）；实施记录须明确转化/仿用群攻 `C07/C08`（`HKCardMoveWritePoint.cpp:252-261`）归属并核 `11.09`；非群攻 `UseCard` 保持同包且必要移牌（含末手 `M07` 与适用 `M13`）排在 `C03` 前；
     - **五谷池帧栈化兼容（`012-R3-N3`）**：删除全局 `ActiveHarvestPool` 成员，观察视图从栈顶向下取最近仍公开的五谷帧；`GetActiveHarvestPool()`（`HKBattleFlowKernel.h:257`）返回栈顶最近已公开五谷帧的 `HarvestPoolCardIds` 常量引用（无公开池时返回静态空数组引用），兼容 8 处既有测试签名；
     - **D 项派生令牌与越界保护（`012-R3-N4`）**：仅在 `OpenFlowRequest` 分配 `RequestSeq` 后对 `NullifyRespond`/`DirectAssignSelect` 原私密选项写 `(uint64(RequestSeq) << 16) | (OptionIdx + 1)`，删除 `NextPrivateOpaqueToken`；因 `OpenFlowRequest` 现返回 `void`，48 位 / 65535 项越界保护须显式走 `SealFault(EHKFaultCode::InvalidFrameState, ...)` 或改为返回 `bool` 并由调用方检查，禁止静默空请求或截断；不新增私密令牌鉴权。
  6. **严禁机械开窗、越权降级或扩大架构**：B 项 5 处 `CommitCardMove(..., false)` 与 3 处 `RecycleSettlementCardsForEvent(..., false)` 必须**逐项查明原因、事实、恢复点与排除依据**，确认合法后置漏调度才修，严禁一刀切全改 `true`；不以受限监听冒充正式英雄收益，不为假想作弊加鉴权，不引入通用解析框架，不把原 P1-04（改判）、扩目标、拼点夹带字段或规模测试注释扩写成新架构。
  7. **严禁越界收口与连续试错打补丁**：严禁自行将 `CRDocs/STATUS.md` 标为 `APPROVED`；未经用户明确指令禁止 `git commit`、`git reset`、`git checkout` 还原工作树；严禁修改 `PlanDocs/DECISIONS.md` 或回改 M6 历史归档；同一阻断缺陷或同类根因若连续 **2 轮** 被独立审核打回，按 [Rules 第 9 条](Rules.md#L77)立即停工复盘，先确认统一治本方案再编码。
  8. **每步固定 6 步工作闭环（缺一不可）**：
     - ① 在 `CRDocs/IMPLEMENTATION.md` 先锁定本步批准依据、原断言位置、正式输入、真实时点、预期结果、负例与禁止副作用，并记录修前失败或等价反证；
     - ② 动手前核算所有待改及接收文件的 `StaticGuard` 末行号余量（严守 `< 800`）；
     - ③ 执行最小共用治本修改，全部手写注释使用中文（遵守 [Rules 第 6 条](Rules.md#L55)，生产代码注释严禁写审查轮次号）；
     - ④ 补齐正反例：每项拒绝/取消/跳过核手牌与归属、费用、额度、三流、预算、续点及同窗后续；可重试先拒绝再原号重提；锁定后效果前改变条件再恢复；最后额度对照同实例竞争、独立来源、失败与重入；
     - ⑤ 运行本步门禁：`BuildEditor.bat` 0 错 + 定向无头回归（第 4 步跑全量）+ `StaticGuard.bat` 0 错 0 警 + 全 `Kernel/` 编辑器末行严格 `< 800` + `git diff --check` 与 `git diff --cached --check` 0 错；
     - ⑥ 逐项更新 `CRDocs/IMPLEMENTATION.md`（标明「等价 / 已批准变化 / 未完成」、退出码、当次报告路径与末行快照）→ **立即停下汇报，等用户指令**。

  #### HK-CORE-012 轨道执行清单（步骤 0 + 第 1～4 步，逐项勾选）

  - [x] ~~**步骤 0｜新会话开工登记与基线锁定（修改第 1 行源码前必完）**~~（2026-12-30 `APPROVED`，见 [第 1 步归档](../CRDocs/archive/2026-12-30_HK-CORE-012_第1步职责拆分与重开清理审核/INDEX.md)）
    - 核对 `git rev-parse --short HEAD` 为 `143f868`（或用户指定的采纳收口提交）、`git status --short` 洁净无脏构建产物；确认已读取 `.claude/Rules.md`、`SessionBrief.md`、`Plan.md`、`CRDocs/README.md`、`CRDocs/RULES.md`、`CRDocs/STATUS.md`、`CRDocs/DEFERRED.md` 与 `PlanDocs/HK-CORE-012/{PROPOSAL,REVIEW}.md`。
    - 在 `CRDocs/STATUS.md` 开启 `HK-CORE-012` 第 1 轮（`Review Tier: L2`，状态设在途开发/勿写 `APPROVED`），在 `CRDocs/IMPLEMENTATION.md` 写入本轮开工登记、基线提交、依据定稿与待核清单底账（锁定 A～E 批准依据、原断言、正式输入、真实时点、预期、负例与禁止副作用）。

  - [x] ~~**第 1 步｜前置职责拆分（1A）与开局重开清理（1B）**~~（2026-12-30 `APPROVED`，509/509 全绿，见 [第 1 步归档](../CRDocs/archive/2026-12-30_HK-CORE-012_第1步职责拆分与重开清理审核/INDEX.md)）
    - **1A 前置职责迁出与余量核验（必先验收通过，才准动 1B 及后续任何业务）**：
      - `HKBattleFlowKernel.h`（799 → **≤759，先净减 ≥60 行，后续新增接口 ≤20 行，留 ≥40 行余量**）：将主动技快照与游标、桃、判中补摸、回合续点连同重置和待办判断归入 `HKBattleFlowContexts.h`（431 → ≤611，预计 +≤180 行）的根续点值结构；将同生命周期的请求序号与开放请求状态另行归组；迁出内联查询实现至 cpp。
      - `HKCardMoveWritePoint.cpp`（769 → 约 614）：将完整 `CommitDraw`（现 183 行）及摸牌投影迁入同类的摸牌写点实现文件（约 −180 行，为后续移牌重排与 `M09` 预留约 +25 行）。
      - `HKTrickResolve.cpp`（763 → 约 613）：迁出独立的 `HandleTrickDecision`（现 258 行）输入校验与提交（约 −250 行，为后续帧内亮池、分窗与回执预留约 +100 行）。
      - `HKDelayedFlow.cpp`（780 → 约 675）：迁出受限延时布置与测试注入（现 161 行，保留 `#if WITH_DEV_AUTOMATION_TESTS` 隔离，约 −150 行，为补摸与回收恢复预留约 +45 行）。
      - `HKBattleFlowKernel.cpp`（788）：先迁出请求生命周期职责；`HKStrikeResolve.cpp`（791）与 `HKKernelWritePoints.cpp`（781）不直接追加；全部接收文件同受 `< 800` 行红线约束。
      - 迁移前后对照原例 `56`、`69`、重开与嵌套恢复，证明**纯重构行为 100% 等价**。
    - **1B 开局 `TryStart` 重开清理并入**：
      - 在 `HKBattleFlowStartup.cpp:332-461` 所有拒绝检查通过后、安装新局状态前，复用 `ClearAllPendingContinuations()`（`HKBattleFlowKernel.cpp:130-157`），确保彻底清零 `PendingActiveSource`、`bPendingActiveSkillStart`、主动技快照及游标、待消费回执、`LastGroupTurn`、`LastGroupActor` 与开发宏内 `bTestFailAfterDecisionCommit`；区分故障中断与新局初始化，保留新装配与 `bResumingAction`/`bResumingOpportunity` 的 `TGuardValue` 作用域保护。
      - 补正反例：在主动技费用等待（可能尚欠 `S07`）与摸后等待（`S07` 已发可能欠 `S08`）分别触发非法重开与合法重开——非法重开零副作用且原号可继续提交；合法重开拒旧问，且首推进、三流、预算、事实、审计与全新实例 100% 一致（Step 34 正式会话复用留后续复验）。
    - **【第 1 步收口门禁与停点】**：`BuildEditor.bat` 0 错 + 定向回归全绿（含原例 56/69/重开/嵌套）+ `StaticGuard.bat` 0 错 0 警 + 全 `Kernel/` 编辑器末行 `< 800`（`HKBattleFlowKernel.h` 须腾出 ≥60 行余量）+ `git diff --check` & `git diff --cached --check` 0 错 + 更新 `CRDocs/IMPLEMENTATION.md` → **立即停下汇报**。

  - [x] ~~**第 2 步｜A 项：唯一可挂起摸牌请求、回执闭环、顺序修正与两类暂存口径**~~（2026-12-30 `2A` `514/514`、`2B` `518/518` 均 `APPROVED`，见 [2B 归档](../CRDocs/archive/2026-12-30_HK-CORE-012_切片2B其余入口与舍身验收/INDEX.md)）
    - **2A 核心承载与首验（正常摸二 + 无中生有 + 原例 56 故障传播）**（✅ 2026-12-30 复审 `APPROVED`，514/514 全绿，见 [REVIEW.md](../CRDocs/REVIEW.md)）：
      - 采用现有栈顶推进与父帧回执，给每个发起帧或根续点持有独立摸牌值状态（**不增第 13 种业务帧**）；存父事件、池索引与世代、原因、受益席或待分配、请求数及阶段再开窗；统一 `D04` 与普通 `D05` 为 `PerBatch / BusinessBatchId`（对齐 `HKTurnPhaseKernel.cpp:635`），一请求一批号、嵌套另号、恢复不重分，实提交分配 `CommitSeq`。
      - 写前校验及预留所需窗口，先置等待态再发一次 `D04`；正常摸由 `Draw_AfterD03`（`HKBattleFlowTurns.cpp:242-285`）在替代与修正后发起，移除原 `PerPhase` 发布，`Draw_AfterD04` 只续跑同一请求并重读 `PendingDrawModifierDelta`（杜绝双发），额外摸不走正常修正。
      - 恢复后重验资格、数量、牌堆与后窗预算，按最新状态预演（`PreviewDrawNeedsWindow` 同源且不开窗、不耗真随机流、屏蔽测试故障标志）并释放多余预留；区分未发起、失效中止、完成零张、完成有牌、故障五态。
      - 实摸阶段同步调用 `CommitDrawCards → CommitDraw` 仅一次，保存实际实体、有序明细与数量；修正 `HKCardMoveWritePoint.cpp:623-694` 顺序为「真实移牌 → 按张 `M11` → 按席 `M12` → 手牌变化 `M06` → `D05`」；后窗整棵子树结束才交回执，父方一次消费后推进（正常摸实得才标 `bAnyProgressThisRound`；无中 `HKTrickResolve.cpp:292-305` 消费回执后才推进 `CurrentTargetIdx` 一次且不再开无懈）。
      - 死亡中断、终局或封口清未用预留与续点，不重新进根，不重复支付/抽样/耗预算。
      - 复验**原例 56 写后故障**：`D04` 等待恢复后重洗改区且补摸失败，沿 `bStateMutated → SealFault(InternalWriteFailure) → Faulted` 传回帧推进、根循环及本次应答调用，清请求和未消费回执，禁续跑/假成功/回滚重抽；覆盖直接推进、应答续体与三层嵌套，对照写前拒绝零改区与合法双空零张。
      - 首验正反例：正常摸二与无妙计/未抵消无中——`D04` 等待时抽牌尚未发生；实摸后同一请求核 `M11(A) → M11(B) → M12(A,B) → M06 → D05(2)`；首张监听等待时两牌已入手且后续监听未执行（区分整包事实入账与逐项执行）；替代原请求/无中被抵消/未发起均无 `D04`；双空零张无获得、完成一次、无欠债；跨重洗只算一批且 `D06/D07` 与明细一致。
    - **2B 其余 8 处摸牌入口 + 两段式舍身 + 五谷/舍身无 `D05` 唯一口径（闭合 4 处同步断点与 `012-R3-N1`）**：
      - **监听摸牌（`HKWindowListenerExecution.cpp:77-110`）**：等回执实际数量决定 `bActionSucceeded`、`bSkillApplied` 与 `S08`；`bCountOnSuccessOnly` 成功计次先预占（复用 `PendingOnSuccessQuotaReservations`），实得扣一次、零张释放、发动计次不退；核同来源最后一次额度嵌套竞争；**严守 `012-R3-N1`**（`StepWindowFrame` 消费回执排在 `HKBattleFlowWindowStep.cpp:110` 发 `S08` 之前）。
      - **杀之贪（`HKBattleFlowCombatProb.cpp:301`）**：保存本次抽样与效果标识，`FinalizeDeferredEffect` 依真实回执结 `P04`（不可仅验存活）；等待中牌堆被取尽时命中仍在、效果未成功。
      - **配装（`HKLoadoutFlow.cpp:688`）**：等回执实得再合并 `bLoadoutApplied`，零张不得覆盖此前成功或制造成功，主效果与追加游标各推一次（同守 `012-R3-N1`）。
      - **普通主动技（`HKBattleFlowKernel.cpp:537-554`）、追加（`HKBattleFlowCombatProb.cpp:502` 含 `HKStrikeResolve.cpp:82,103` 守 `012-R3-N1`）、判中补摸（`HKJudgmentFlow.cpp:698-711`）、受限延时补摸（`HKDelayedFlow.cpp:666`）**：各自保存来源、效果序号与父事件，回执完成后才续跑追加/判定/延时收尾；逐入口对照有牌、耗尽与等待恢复，核 `S07/S08`、次数与牌区、无二次伤害或重发。
      - **两段式舍身（`HKSpecialInteractionFlow.cpp:592-723`）与两类暂存唯一口径**：
        - **五谷取池**：仅按条件发 `D06/D07/D08`、`M03/M04/M18` 与 `N12`，**绝无普通 `D04/D05`**；
        - **舍身**：Step 0 发待分配 `D04`（不把行动席当已获得者），等真实暂存回执填 `PendingDrawnIds` 后才进 Step 1（等待不是双空，拒绝不丢牌，收尾无残留）；私密暂存**绝不发 `D05/M11/M12` 或发动者 `OnDraw`**；依 `009-R2-N1` 与 `HeroKillM5R8SpecialAndParityTest.cpp:290`，双空无 `S16/S17`，有牌发 `S16` 且跨回收先拒再原号合法提交；交付按接收席发 `M11/M12/M06`（同席两张 2×`M11`+1×`M12`，异席两张 2×`M11`+2×`M12`），最后获得子树结束后仅一次 `S17`，交付**不补普通 `D05`**；对照发动者未获牌与本人合法受领（`07.08` 预填席只证分牌）。
    - **【第 2 步收口门禁与停点】**：`BuildEditor.bat` 0 错 + A 项新正反例与受影响既有回归（含 `S10/S19A/S20/S21/S28C06/S28C07/M3/M4/M5/M6`）全绿 + `StaticGuard.bat` 0 错 0 警 + 全 `Kernel < 800` + 两类 `git diff --check` 0 错 + 更新 `CRDocs/IMPLEMENTATION.md` → **立即停下汇报**。

  - [x] ~~**第 3 步｜B / C / D / E 依次收口（可按 3A～3D 逐段执行与停点自检）**~~（2026-12-31 `3A` `524/524`、`3B` `528/528`、`3C` `531/531`、`3D` `532/532` 均已独立 L2 `APPROVED`；`C06` 保留未完成边界，3C/3D 非阻塞 P2 留待第 4 步收口）
    - **3A｜B 项：结算区底牌取得、`M09` 有效原主与 5+3 处同类移牌核查**（✅ 2026-12-30 复审 `APPROVED`，`524/524`，见 [3A 复审归档](../CRDocs/archive/2026-12-30_HK-CORE-012_切片3A复审通过/INDEX.md)）
      - `HKWindowListenerExecution.cpp:237-261`（`ClaimSettlementBaseCard`）：沿已有预演、预算、去重和调度入口贯通真实获得子树（传 `true`），保留 `HeroKillS28C12FullChainA_Test.cpp:560-617` 按张三次/按批两次断言及 `HeroKillM4KernelHardeningA_Test.cpp:814-835` 不回取外层牌。单底伤害首验：只取一次、`M11/M12` 按张按批、获得等待结束才恢复父动作、回收不重复；对照前源取尽/无底/阵亡无额外获得（芦叶枪双底/手捧雷/救回后留 32F，不作正式回血 P1）。
      - `HKCardMoveWritePoint.cpp:328-337`（`M09`）：修正 `StealTake` 要求原主有效（`FromLocation.OwnerSeat != INDEX_NONE`）且异席；正例探囊（`HKBattleFlowCardIO.cpp:374-390`）与借刀夺武器（`HKTrickResolve.cpp:52-61`），负例五谷、弃牌承接、结算底牌 `M09` 为零且保留 `M11/M12`。
      - **5+3 处 `false` 分支逐项留证（禁止机械全改 `true`）**：登记 5 处 `CommitCardMove(..., false)`（`HKDelayedFlow.cpp:367,527,600,636`、`HKWindowListenerExecution.cpp:261`）与 3 处 `RecycleSettlementCardsForEvent(..., false)`（`HKDelayedFlow.cpp:685`、`HKNullifyFlow.cpp:45`、`HKSpecialInteractionFlow.cpp:362`）的原因、事实、可订阅性、恢复点与排除依据；确认合法后置漏调度（如延时 `M17/M18`、雷余牌回收、无懈/拼点 `SettlementFinish` 的 `M02/M03/M04`，用毕不算 `M08`）按门禁修正并验等待恢复不重复伤害/传递。
    - **3B｜C 项：五谷帧内取池/嵌套帧栈化 + 群攻拆窗与预算预留（含 `012-R3-N2/N3`）**（✅ 2026-12-30 复审 `APPROVED`，`528/528`，见 [REVIEW.md](../CRDocs/REVIEW.md)）
      - **五谷（玩法 P1）与池帧栈化**：将取池与亮池从 `HKTrickFlow.cpp:659-705` 迁回 `StepTrickFrame`，在 `C03` 子树结束后按**存活人数**只取一次（免疫过滤只影响可选席），先存续点、实体及归属，必要移动窗结束再于 `N12` 公开（前窗未结不得公开新池，空池有明确状态）；移除全局可变 `ActiveHarvestPool` 成员，观察视图从栈顶向下取最近仍公开五谷帧，`GetActiveHarvestPool()` 返回栈顶池引用或静态空数组引用（**`012-R3-N3`**）；选牌只扣本帧，普通子锦囊退出不动父池，子五谷公开显子池、回收恢复父池剩余明细，终局/故障无残留。
        - 正反例：两席存活 + 行动席被动妙计 + 原生非黑桃 `CARD_HARVEST`（`Amount=1`、目标留空自动生成），牌顶 A/B/C 实证手 A、池 B/C；另验可选监听等待期间未公开池、无妙计/妙笔红桃手牌（按 `31I-09`）负例、短堆/回收/首人被无懈后余池不减/后席选牌/余牌清理、父池已取一张后嵌套锦囊与拒绝重试恢复（保留 `HeroKillS28BRound3FixesTest.cpp:249-294`；不伪造仿用五谷）。
      - **群攻拆窗与锁威力（工程门禁，含 `012-R3-N2`）**：
        - `HKTrickFlow.cpp:592` 写前联合预留按同一预演分别判断两窗：`1 + 必要移动有窗 + 延后 C03 有窗`（两窗均需时 +1 格，扣来源与移牌前完成，延后格归本锦囊帧持有，`N05` 独立核算不得挪用，空窗/失败/中断/清栈各释放未消费部分一次）；对照恰足、差一（禁先移牌/扣次/抽样/留预留）、仅单窗。
        - `CommitCardMove` 对群攻按伤害冻结模式（`HKDamageResolve.cpp:241-322`）同时构造必要移动事实与 `C03`，冻结使用事实号、有效牌名、有序底牌、来源世代与历史候选（含空集）暂存锦囊帧，**绝不提前写 `PublishedFacts` 或 `DispatchedFactIndices`**；在实施记录明确转化/仿用/零底牌 `C07/C08` 归属（**`012-R3-N2`**）；非群攻 `UseCard` 保持同包，必要移牌（含末手 `M07` 与适用 `M13`）排在 `C03` 之前，投影/预演/监听一致。
        - `StepTrickFrame` 严格按「必要移动子树结束 → `N05` 窗结束 → 按张判定锁本事件威力 → 带冻结候选调 `PublishAndPushWindow` 一次 → `C03` 子树结束 → 逐目标反制」推进，压窗前存续点，执行重验存活/封锁/世代/剩余额度、后装不追溯。
        - 正反例：保留 `HeroKillS28C12FullChainA_Test.cpp:238` 与 `11.09`（`HeroKillM5R8SpecialAndParityTest.cpp:586`），新增非空 `RequiredEffectiveCardId` 匹配与错印对照，在其他用牌技等待时核实际判定记录/随机流/本事件威力，锁后受效前改变可变条件再恢复验证不重掷不改锁值，核末手/非末手、失效跳过与同窗后续、自然失败/全抵消不退不重判、合法仿用新事件独立判。
    - **3C｜D 项：逐席私密选项派生令牌（含 `012-R3-N4`）**（✅ 2026-12-30 独立 L2 `APPROVED`，`531/531`，见 [REVIEW.md](../CRDocs/REVIEW.md)）
      - 在 `OpenFlowRequest`（`HKBattleFlowKernel.cpp:319`）分配 `RequestSeq` 后，仅对 `NullifyRespond` 与 `DirectAssignSelect` 原私密编号选项按 `(uint64(RequestSeq) << 16) | (OptionIdx + 1)` 生成 `OpaqueToken`；删除 `NextPrivateOpaqueToken` 及初始化；保留独立 `NextPrivateRequestSeq` 与公共盲选映射。
      - 限定请求号 ≤ 48 位、每问 ≤ 65535 项，越界在开放前报错禁止截断（**`012-R3-N4`**：明确走 `SealFault(EHKFaultCode::InvalidFrameState, ...)` 或改签名返回 `bool` 并由调用点检查，禁止静默）；保留实体授权与目标/暂存牌校验，不新增私密令牌鉴权。
      - 跨席双局差分：三席从 0 起问，席 0 留一普通手牌，席 1 一张普通暗牌与未公开无懈互换，席 2 固定持一无懈，0/1 放弃；比较本人信息相同观察者在每次等待时的请求、可见手牌、选项、日志、序号与公开节奏完全一致；覆盖 `C04` 挂起重开、非法重提保原号、多层无懈、舍身后续分配、拒旧局旧号与公共盲选旧令牌拒绝。
    - **3D｜E 项：164 项真实归属全表守门与 `C06` 边界（含 `012-R3-N5`）**（✅ 2026-12-31 独立 L2 `APPROVED`，`532/532`，`C06` 保留未完成边界，2 项非阻塞 P2 留第 4 步前收口，见 [REVIEW.md](../CRDocs/REVIEW.md)）
      - 修正 `HKAtomicCatalog.cpp` 全部 29 行缺 `F`（第 57、78、85～88、92～109、114、118～120、179 行，含 `L11` 不重复计数）及全部写点错指：`L11`（`StepDeathFrame`）、`D04`（修后共用入口）、`T13`（`PumpTurnLifecycle`）、`A19`（`BeginStrikeInternal`）、`C05/C06`（`FHKCardMoveWritePoint::CommitMoveBatch` 且单列 `C06` 未完成边界）、`C12/C13`（攻击/锦囊主责代表+分支）、`L05/J03/J06`（恢复发布点）、`N03/N09/N11/S14/S17`（对应帧发布点）、`G06`（`RotateToNextAliveTurnOwner`）、`T05`（`TryAdvancePhase` 代表 + `TryEndPlay`）、`A05/A12`（`StepStrikeFrame`）、`H14`（`ExecuteRecoverHpInCurrentRoot`）、`J11`（`StepDelayedSettleFrame`）；核 `G01` 委托与 `H16/L12` 夹具标注。
      - 单字符串 `WritePointOwner` 规则：共用生产写点填共用点，独立多分支填常规主流程代表（不拼接多符号），在测试期望表与交接表全量登记全部实际分支——覆盖 `T05、C10～13、D07、M03/04/06/11/12/18、S03、S09` 以及 **`012-R3-N5` 补充的 `G05、G07/G08、T01、H13、S02`**。
      - 升级 `HeroKillM6Batch7AuditTest.cpp:135-154`：以独立审定的 164 项编号到代表及分支集合为期望，自动校验 164 项唯一、无缺漏、完整类名含 `F`、方法名精确相等、代表属于分支集合（改名/漏 `F`/错换无关函数必检出）；动态正反例按族与已批准矩阵执行，不造 164 套新场景。
      - **`C06` 未完成处置**：核查批准范围下统一核是否缺真实提供通道与提供者/受益者双方身份；若属缺口须补真实通道与正反例才可核销，若确属后续正式对象则列批准依据与复验步，无依据则保留未完成，**严禁虚构或改串核销**。
    - **【第 3 步收口门禁与停点】**：每子段（3A/3B/3C/3D）完成均跑定向回归 + `StaticGuard` + 全 `Kernel < 800` + 两类 `git diff --check` 并更新 `CRDocs/IMPLEMENTATION.md`；第 3 步全部收口后**立即停下汇报**（降级项 F 除并入的重开与 `M09` 外按原触发点留后续复查，不在本步扩写）。

  - [x] ~~**第 4 步｜同版五项硬门禁全量复验与独立 L2 送审**~~（2026-12-31 验收通过，542/542，提交定位 `git log -1 --format=%h -- Source/HeroKillTests/Private/HeroKillHK012RecheckTest.cpp`）
    - 2026-12-31 原终审 532/532 后，[追加整体复审](../CRDocs/REVIEW.md#hk-core-012-第-4-步追加整体复审m1m62026-12-31l2)打回 R01 装备后误判耗尽、R02 超限弃牌漏 T05、R03 重洗后漏 D06、R04 C04 后漏无懈选项。按[原始反例](../CRDocs/archive/2026-12-31_HK-CORE-012_M1至M6整体复审证据/INDEX.md)整改，执行者定向 10/10、全量 542/542，首轮独审核销 R02～R04，R01 补验 T08 跨轮预约后[独立 L2 通过](../CRDocs/archive/2026-12-31_HK-CORE-012_第4步整体复审与R01补验/REVIEW.md#r01-final-l2)，四项全部核销。保留 C06、29B 正式组合与 32H 蓄谋复验，T10 标注偏差登记非阻断 P2。
    - 在同一冻结候选上依次核验并留存同版退出码、日志与报告路径：
      1. **中文注释与代码规范**：全部新增/改动文件全中文注释、公开契约完整、生产代码注释零审查轮次号；
      2. **Git 洁净全项检查**：工作树 `git diff --check` 0 错、暂存区 `git diff --cached --check` 0 错、基线至候选提交区间差异检查 0 错、`git status` 未跟踪文件清单核对无构建脏产物；
      3. **静态红线与 `< 800` 行红线**：`Tools/Scripts/StaticGuard.bat` 退出码 `0`（`ERROR 0 / WARN 0`），贴出末两行摘要；全 `Kernel/` 每个文件按 `count('\n')+1` 编辑器末行号**严格 `< 800` 行**；
      4. **UE 5.4.3 编译**：`BuildEditor.bat` 零错误，记录引擎路径、工具链版本与警告情况；
      5. **定向及全量无头回归**：`RunHeadlessTests.bat` 退出码 `0`，逐名核对 508 个既有测试名及有效断言零回退、174 原名齐全、159 编号齐全、164 项归属自动守门通过、A～E 全部增量正反例通过，保留 `HeroKill.S19B.Fuzz.RandomActionsInvariant`、综合模糊、10 万次移牌守恒、5σ、`KP08`、`M6.Bench` 与热路径零 `UObject`，`0` 失败、`0` 警告、`0` 漏跑、`0` 进行中。
    - 完整更新 `CRDocs/IMPLEMENTATION.md`（逐项标明「等价 / 已批准变化 / 未完成」与全部报告定位），将 `CRDocs/STATUS.md` 置为 `READY_FOR_REVIEW` 交独立 L2 代码审核（**严禁执行者自行写 `APPROVED`、未经用户授权不得提交 Git**）。
  - **单步最终退出门槛**：`HK-CORE-012` 第 1～4 步及同版五项硬门禁获独立 L2 终审 `APPROVED` 并完成独立 Git 提交后，方可解冻并启动 [Step 29A](../PlanDocs/HK-CORE-005/Steps/29A.md#L40)。

### 正式牌、英雄、印及后续步骤（HK-CORE-005 已采纳，39 个独立 L2 验收点｜已准入，当前为 `Step 29D`）

[任务总目录](../PlanDocs/HK-CORE-005/README.md) · [执行契约](../PlanDocs/HK-CORE-005/GUIDE.md) · [审计及复验对照](../PlanDocs/HK-CORE-005/TRACE.md) · [006 正式对象映射](../PlanDocs/HK-CORE-006/MAPPING.md)。**M6 与 HK-CORE-012 均独立 L2 通过并提交后才开始 29A**。39 份任务单、573 行矩阵为本 Plan 的分文件详细实施及验收正文，逐步保留全部既有断言和正式来源复验。四个父步骤仅汇总，不另计验收或提交。旧 28C 的 30 行由 M1～M6 承接 006 保留复验，绝不以隔离夹具充抵正式对象验收。

### Step 29｜正式牌表、锦囊、装备及底牌（汇总，12 个独立 L2 子步）

**继承的父步实施与验收范围**　落盘 106 张正式实体牌表（`♠26/♣26/♥27/♦27`）、12 种锦囊与 17 件装备完整机制（`HK-CORE-003` 新增｜Review Tier: `L2`）

  - **涉及路径**：`Content/GameData/Cards/`、`Content/GameData/Decks/`、`docs/Manifests/CardsManifest.md`、`Source/HeroKillCore/Private/Effects/`、`Source/HeroKillTests/`。
  - **详细实施内容**：
    1. 保留 `demo_*` 夹具不动，在 `Content/GameData/` 落盘正式 **106 张牌表**（基本 53：杀 30/闪 15/药 8 + 锦囊 36 + 装备 17，严格吻合 `♠26/♣26/♥27/♦27` 分布）并登记 `CardsManifest.md`（标注 `B439` 待实机复核）。
    2. 完整实现并核销全部 12 种锦囊（釜底 6、探囊 5、无中 4、无懈 4 多层反制、决斗 3 非杀伤、烽火 3、借刀 2 不出杀夺武器、五谷 2 亮牌与威强/蝶魂钩子、万箭 1、休养 1 全满血禁发、画地 3、手捧雷 2 黑桃 `2～9` 炸 3 点无来源伤且绕场无合法接收者留回原主后本判定阶段停手防死循环）。
    3. 完整实现并核销全部 11 种共 17 件装备：玉如意（2，每独立闪请求判 1 次）、芦叶枪（1，2 手牌转杀且**一红一黑=无色杀**）、虎符（2，模拟移出重验次数）、鱼肠剑（1，无视玉如意/国色）、龙鳞刀（1，B437 修订，目标手牌、装备、判定三区全空禁发，命中确认发动即免伤且不可取消，逐张弃置，每张全场联动结清后重查三区，弃满 2 张或届时无牌才停）、盘龙棍（1，完全闪避后单目标追杀）、博浪锤（1，弃**除自身外** 2 牌强命）、狼牙棒（1，出杀离手瞬间空手锁 `1～3` 目标）、霸王弓（1，杀伤拆实体马）及 3 进攻马 / 3 防御马。
  - **父步汇总验收标准**：`HeroKill.S29*`（含本组字母步新增用例及原有父级名称） 核对 106 张展开总量与四花色分布，逐牌跑通 30 种正式牌种合法结算、非法拦截及全部特例边界（芦叶枪混色无色杀、博浪锤禁弃自身、手捧雷防死循环等）。 用正式牌重跑 28A／28B 的嵌套响应与模拟支付夹具，按 006 复验真实原子时刻及龙鳞刀强制逐张弃置动态候选。

- [x] ~~**Step 29A｜锁定正式牌表与逐牌验收底账（Review Tier: `L2`）**~~（2026-12-31 验收通过，提交定位 `git log -1 --format=%h -- docs/Manifests/S29ADeckLedger.md`）
  - **验收证据**　独立 L2 13/13，两次全量 545/545。见[逐牌底账](../docs/Manifests/S29ADeckLedger.md)与[独审记录](../CRDocs/archive/2026-12-31_Step29A_正式牌表与底账独立L2/REVIEW.md)。
  - **详细任务单**　[29A](../PlanDocs/HK-CORE-005/Steps/29A.md)，含源码入口、前置、实施顺序、验收矩阵和停点。
  - **实施内容**　在 006 的 28C-12 已验收基线上分清现存实现、缺失行为和证据。使正式数据可独立装载并可逐张追溯。
  - **单步验收**　`HeroKill.S29A.*`，13 行，逐行执行任务单与 TRACE 的适用复验，累计通过五项门禁。

- [x] ~~**Step 29B｜逐目标无懈与父窗口恢复（Review Tier: `L2`）**~~（2027-01-01 验收通过，提交定位 `git log -1 --format=%h -- CRDocs/archive/2027-01-01_Step29B_逐目标无懈与父窗口恢复/INDEX.md`）
  - **验收证据**　第 2 轮独立 L2 通过，11/11 等价，定向 10/10、全量 555/555。S29-A07（29B）与 S29B-R1-01 核销，无新增问题。见[独审归档](../CRDocs/archive/2027-01-01_Step29B_逐目标无懈与父窗口恢复/REVIEW.md#s29b-r2)。
  - **详细任务单**　[29B](../PlanDocs/HK-CORE-005/Steps/29B.md)，含源码入口、前置、实施顺序、验收矩阵和停点。
  - **实施内容**　用 28A 栈顶帧和 28B 只读预检，先用正式无中生有建立可编译的无懈与恢复路径。
  - **单步验收**　`HeroKill.S29B.*`，11 行，逐行执行任务单与 TRACE 的适用复验，累计通过五项门禁。

- [x] ~~**Step 29C｜基本牌与普通锦囊（Review Tier: `L2`）**~~（2027-01-01 验收通过，提交定位 `git log -1 --format=%h -- CRDocs/archive/2027-01-01_Step29C_基本牌与普通锦囊/INDEX.md`）
  - **验收证据**　第 2 轮独立 L2 通过，13/13 等价，旧名前缀 2/2、定向 11/11、全量 567/567。`S29C-R1-01～04` 全部核销，无新增问题。见[独审归档](../CRDocs/archive/2027-01-01_Step29C_基本牌与普通锦囊/REVIEW.md#s29c-r2)。
  - **详细任务单**　[29C](../PlanDocs/HK-CORE-005/Steps/29C.md)，含源码入口、前置、实施顺序、验收矩阵和停点。
  - **实施内容**　接入 29B 的无懈和 28B 的观察者视图，逐项证明前三种基本牌和四种普通锦囊可从正式手牌使用。
  - **单步验收**　`HeroKill.S29C.*`，13 行，逐行执行任务单与 TRACE 的适用复验，累计通过五项门禁。

- [ ] **Step 29D｜画地与手捧雷的判定生命周期（Review Tier: `L2`）**
  - **当前活跃下一步**　在 29B 反制后由正式回合自然进入判定阶段，完整走过取消、改判、伤害、传递和收尾，核销 29D 13 行矩阵。
  - **详细任务单**　[29D](../PlanDocs/HK-CORE-005/Steps/29D.md)，含源码入口、前置、实施顺序、验收矩阵和停点。
  - **实施内容**　在 29B 反制后由正式回合自然进入判定阶段，完整走过取消、改判、伤害、传递和收尾。
  - **单步验收**　`HeroKill.S29D.*`，13 行，逐行执行任务单与 TRACE 的适用复验，累计通过五项门禁。

- [ ] **Step 29E｜四种群体锦囊的逐人结算（Review Tier: `L2`）**
  - **详细任务单**　[29E](../PlanDocs/HK-CORE-005/Steps/29E.md)，含源码入口、前置、实施顺序、验收矩阵和停点。
  - **实施内容**　复用 29B，分开记录烽火、万箭、五谷和休养的当前目标与整张牌共享状态。
  - **单步验收**　`HeroKill.S29E.*`，13 行，逐行执行任务单与 TRACE 的适用复验，累计通过五项门禁。

- [ ] **Step 29F｜统一攻击杀与响应杀的底牌（Review Tier: `L2`）**
  - **详细任务单**　[29F](../PlanDocs/HK-CORE-005/Steps/29F.md)，含源码入口、前置、实施顺序、验收矩阵和停点。
  - **实施内容**　用 28B 的来源确认和 29C 的原生杀作为对照，先在主动杀与烽火中证明底牌和用途可追溯。
  - **单步验收**　`HeroKill.S29F.*`，11 行，逐行执行任务单与 TRACE 的适用复验，累计通过五项门禁。

- [ ] **Step 29G｜决斗轮询与借刀内嵌攻击（Review Tier: `L2`）**
  - **详细任务单**　[29G](../PlanDocs/HK-CORE-005/Steps/29G.md)，含源码入口、前置、实施顺序、验收矩阵和停点。
  - **实施内容**　使用 29B 的无懈、29F 的底牌与 28B 双响应夹具，验证两种特殊锦囊的不同出杀语义。
  - **单步验收**　`HeroKill.S29G.*`，13 行，逐行执行任务单与 TRACE 的适用复验，累计通过五项门禁。

- [ ] **Step 29H｜六匹坐骑、虎符、玉如意与鱼肠剑（Review Tier: `L2`）**
  - **详细任务单**　[29H](../PlanDocs/HK-CORE-005/Steps/29H.md)，含源码入口、前置、实施顺序、验收矩阵和停点。
  - **实施内容**　让 29C 的攻防和 29E 的万箭走相同防御资格判定，并从正常装备动作验证四类槽。
  - **单步验收**　`HeroKill.S29H.*`，12 行，逐行执行任务单与 TRACE 的适用复验，累计通过五项门禁。

- [ ] **Step 29I｜芦叶枪与狼牙棒（Review Tier: `L2`）**
  - **详细任务单**　[29I](../PlanDocs/HK-CORE-005/Steps/29I.md)，含源码入口、前置、实施顺序、验收矩阵和停点。
  - **实施内容**　用 29F 的多底牌、29G 的特殊响应和 29H 的实际装备入口核验转化与空手锁定。
  - **单步验收**　`HeroKill.S29I.*`，12 行，逐行执行任务单与 TRACE 的适用复验，累计通过五项门禁。

- [ ] **Step 29J｜盘龙棍追杀与博浪锤强命（Review Tier: `L2`）**
  - **详细任务单**　[29J](../PlanDocs/HK-CORE-005/Steps/29J.md)，含源码入口、前置、实施顺序、验收矩阵和停点。
  - **实施内容**　复用 29F 的共用攻击契约与 29G 已接入的嵌套攻击、29H 的装备资格和 29I 的目标限制，在完全闪避后给出正确选择。
  - **单步验收**　`HeroKill.S29J.*`，14 行，逐行执行任务单与 TRACE 的适用复验，累计通过五项门禁。

- [ ] **Step 29K｜龙鳞刀选牌与霸王弓拆马（Review Tier: `L2`）**
  - **详细任务单**　[29K](../PlanDocs/HK-CORE-005/Steps/29K.md)，含源码入口、前置、实施顺序、验收矩阵和停点。
  - **实施内容**　按 006 全场链逐弃结清后重查最新三区，分开防伤替换与实伤后拆马。
  - **单步验收**　`HeroKill.S29K.*`，21 行，逐行执行任务单与 TRACE 的适用复验，累计通过五项门禁。

- [ ] **Step 29L｜正式牌逐项签收与来源联验（Review Tier: `L2`）**
  - **详细任务单**　[29L](../PlanDocs/HK-CORE-005/Steps/29L.md)，含源码入口、前置、实施顺序、验收矩阵和停点。
  - **实施内容**　收齐 29A～K 的正式卡牌证据。用最小来源夹具验证共用仿用、转化入口能到达正式结算。
  - **单步验收**　`HeroKill.S29L.*`，12 行，逐行执行任务单与 TRACE 的适用复验，累计通过五项门禁。

### Step 30｜技能职责复核和十一种辅印（汇总，6 个独立 L2 子步）

**继承的父步实施与验收范围**　技能与事件职责拆分复核与 11 种正式独立辅印全量落地（`HK-CORE-004` 调整｜Review Tier: `L2`）

  - **涉及路径**：`Source/HeroKillCore/Public/Skills/`、`Source/HeroKillCore/Private/Skills/`、`Content/GameData/Seals/Support/`、`docs/Manifests/SealsManifest.md`、`Source/HeroKillTests/`。
  - **详细实施内容**：
    1. **复核 28～28B 拆分成果**：核对 `HeroKillSkillRegistry.cpp`（拆分前 982 行，28A 后 407 行）与 `HeroKillSkillExecutor.cpp`（拆分前 980 行，28A 后 640 行）已按单一职责拆分为注册限次封锁、转化与花色/属性光环、攻防命中与目标转移、主动交互技（拼点/猜花色/选牌分配）、受伤濒死与摸弃联动 5 组高内聚单元（内部设计余量目标 `< 800` 行，严守 1000 行预警 / 1500 行上限）。
    2. **11 种正式独立辅印落盘与核销**：落盘并登记杀之贪、精准、强化、吸血、杀之卸、伤之仇、伤之卸、黑杀盾、红杀盾、狼烟、万箭全部 11 种独立辅印（1～5 星 × 1～50 级，均不依附主印，同种跨星禁叠装、不同种自由叠加独立判定）：核销精准优先破双盾、双盾整张免杀（无色杀跳过不判）、强化原伤 `+1` 一次性扣血不重入杀之贪、吸血仅攻击杀掉血且满血跳过、杀之卸/伤之卸/伤之仇**严格仅限【杀】实际伤害**（卸印只弃装备区 1 张，伤之仇先于伤之卸）、狼烟/万箭整张威力 `+1` 及等价换槽零差异。
  - **父步汇总验收标准**：`HeroKill.S30*`（含本组字母步新增用例及原有父级名称） 逐印覆盖全部正反例、满血/空装/强命/无色杀跳过不计分母与等价换槽不变性，全工程手写单文件全部 `< 1000` 行。

- [ ] **Step 30A｜职责余量与独立辅印目录（Review Tier: `L2`）**
  - **详细任务单**　[30A](../PlanDocs/HK-CORE-005/Steps/30A.md)，含源码入口、前置、实施顺序、验收矩阵和停点。
  - **实施内容**　以 29L 的正式对局和 Step 25、27 装配为基础，让 11 种辅印可独立加载、预览和合法装备。
  - **单步验收**　`HeroKill.S30A.*`，12 行，逐行执行任务单与 TRACE 的适用复验，累计通过五项门禁。

- [ ] **Step 30B｜精准与红黑杀盾（Review Tier: `L2`）**
  - **详细任务单**　[30B](../PlanDocs/HK-CORE-005/Steps/30B.md)，含源码入口、前置、实施顺序、验收矩阵和停点。
  - **实施内容**　接 30A 来源，使用 29H 防具、29I 混色杀与 29J 闪避后武器，锁定每个攻击目标的防御路径。
  - **单步验收**　`HeroKill.S30B.*`，13 行，逐行执行任务单与 TRACE 的适用复验，累计通过五项门禁。

- [ ] **Step 30C｜强化与杀之贪（Review Tier: `L2`）**
  - **详细任务单**　[30C](../PlanDocs/HK-CORE-005/Steps/30C.md)，含源码入口、前置、实施顺序、验收矩阵和停点。
  - **实施内容**　在 30B 确定命中后区分伤害修正与实伤收益，用 29K 替换和 29I 多目标做对照。
  - **单步验收**　`HeroKill.S30C.*`，13 行，逐行执行任务单与 TRACE 的适用复验，累计通过五项门禁。

- [ ] **Step 30D｜吸血的实伤与满血边界（Review Tier: `L2`）**
  - **详细任务单**　[30D](../PlanDocs/HK-CORE-005/Steps/30D.md)，含源码入口、前置、实施顺序、验收矩阵和停点。
  - **实施内容**　基于 30C 的实际伤害记录和 29G 的借刀攻击，保证吸血只在有效机会消耗概率。
  - **单步验收**　`HeroKill.S30D.*`，13 行，逐行执行任务单与 TRACE 的适用复验，累计通过五项门禁。

- [ ] **Step 30E｜杀之卸、伤之仇与伤之卸（Review Tier: `L2`）**
  - **详细任务单**　[30E](../PlanDocs/HK-CORE-005/Steps/30E.md)，含源码入口、前置、实施顺序、验收矩阵和停点。
  - **实施内容**　复用 30C 的伤害分类和 29K 的霸王弓选择，在每个收益窗口重验来源存活和装备。
  - **单步验收**　`HeroKill.S30E.*`，14 行，逐行执行任务单与 TRACE 的适用复验，累计通过五项门禁。

- [ ] **Step 30F｜狼烟、万箭与十一印总验（Review Tier: `L2`）**
  - **详细任务单**　[30F](../PlanDocs/HK-CORE-005/Steps/30F.md)，含源码入口、前置、实施顺序、验收矩阵和停点。
  - **实施内容**　把 29E 的群攻增强锁在整张牌，收齐 30A～F 的 11 组 55 档正式来源、等价换槽和统计。
  - **单步验收**　`HeroKill.S30F.*`，16 行，逐行执行任务单与 TRACE 的适用复验，累计通过五项门禁。

### Step 31｜前二十名英雄与三十主印（汇总，10 个独立 L2 子步）

**继承的父步实施与验收范围**　正式落地第 01～20 名英雄（时迁至铁木真：32 技能 / 30 主印 + 2 原生专属）（`HK-CORE-003` 新增｜Review Tier: `L2`）

  - **涉及路径**：`Content/GameData/Heroes/`、`Content/GameData/Skills/`、`Content/GameData/Seals/Main/`、`Source/HeroKillCore/Private/Skills/`、`docs/Manifests/`、`Source/HeroKillTests/`。
  - **详细实施内容**：
    1. 落盘并登记前 20 名英雄、32 个技能与 30 种开放主印（含已采纳首版拟值：**时迁轻敏 1 星/飞贼 2 星/神偷 3 星、林冲豹头 4 星**及小乔天香 5 星等），锁定 **秦琼【门神】、李白【谪仙】** 为原生专属不开放主印。
    2. 逐项实现并核销：时迁（轻敏/飞贼/神偷）、林冲（豹头锁结果与跳过精准/双盾）、任桓之（侠胆暗拼点与双目标/禁杀）、褒姒（烽火/治愈）、小乔（天香取消留置延时与回合封锁技能、国色虚拟玉如意）、曹操（奸雄仿本回合主动牌）、西施（魅惑/沉鱼模拟移出测距与连锁禁回传）、陈圆圆（红颜他男不可无懈决斗/楚楚）、武松（醉酒）、关羽（单骑/回合外补刀连斩与反击先后序）、李世民（控局按持有者上限 $M$）、李逵（复仇）、秦琼（反击无视距离红杀强命/门神接管与重叠两刀）、项羽（霸王）、荆轲（刺秦/绝击含 `B289` 1 血自减血濒死后仍结算特例）、李白（妙笔/谪仙）、李自成（鲁莽/勇闯）、赵匡胤（释权黑手牌转釜底不触发妙计）、岳飞（武穆）、铁木真（骑射/强征）。
  - **父步汇总验收标准**：`HeroKill.S31*`（含本组字母步新增用例及原有父级名称） 逐英雄、逐技能、逐主印跨英雄装配及关键跨角联动（门神+反击+补刀、沉鱼+豹头、天香封锁复仇/留置手捧雷、1 血绝击等）100% 通过。 正式复验 B222 沉鱼转移及 B273 门神接管后按新目标重算豹头、精准与防御标记，覆盖原目标和新目标判定相反的两种方向。

- [ ] **Step 31A｜前二十将、技能与主印引用表（Review Tier: `L2`）**
  - **详细任务单**　[31A](../PlanDocs/HK-CORE-005/Steps/31A.md)，含源码入口、前置、实施顺序、验收矩阵和停点。
  - **实施内容**　在 30F 正式牌印基础上建立时迁至铁木真的稳定引用，先确定每项数据由谁实现和验证。
  - **单步验收**　`HeroKill.S31A.*`，13 行，逐行执行任务单与 TRACE 的适用复验，累计通过五项门禁。

- [ ] **Step 31B｜时迁、武松、李世民、铁木真（Review Tier: `L2`）**
  - **详细任务单**　[31B](../PlanDocs/HK-CORE-005/Steps/31B.md)，含源码入口、前置、实施顺序、验收矩阵和停点。
  - **实施内容**　接 31A 定义、29C 三区选择、29J 闪避事件和 30C 增伤，验七项技能随持有者变化。
  - **单步验收**　`HeroKill.S31B.*`，18 行，逐行执行任务单与 TRACE 的适用复验，累计通过五项门禁。

- [ ] **Step 31C｜林冲豹头与任桓之侠胆（Review Tier: `L2`）**
  - **详细任务单**　[31C](../PlanDocs/HK-CORE-005/Steps/31C.md)，含源码入口、前置、实施顺序、验收矩阵和停点。
  - **实施内容**　在 29I 多目标、30B 防御和 28B 暗选基础上，把拼点结果和逐目标强命限定到正确时点。
  - **单步验收**　`HeroKill.S31C.*`，15 行，逐行执行任务单与 TRACE 的适用复验，累计通过五项门禁。

- [ ] **Step 31D｜小乔天香、国色与李逵复仇（Review Tier: `L2`）**
  - **详细任务单**　[31D](../PlanDocs/HK-CORE-005/Steps/31D.md)，含源码入口、前置、实施顺序、验收矩阵和停点。
  - **实施内容**　用 29D、29H 正式判定和 30E 受伤窗口替换前期虚拟来源夹具。
  - **单步验收**　`HeroKill.S31D.*`，16 行，逐行执行任务单与 TRACE 的适用复验，累计通过五项门禁。

- [ ] **Step 31E｜曹操奸雄、褒姒烽火与治愈、赵匡胤释权（Review Tier: `L2`）**
  - **详细任务单**　[31E](../PlanDocs/HK-CORE-005/Steps/31E.md)，含源码入口、前置、实施顺序、验收矩阵和停点。
  - **实施内容**　将 29L 来源分流和 30F 整张强化接到正式技能，限制仿用记录和费用。
  - **单步验收**　`HeroKill.S31E.*`，15 行，逐行执行任务单与 TRACE 的适用复验，累计通过五项门禁。

- [ ] **Step 31F｜岳飞武穆、项羽霸王、李自成鲁莽与勇闯（Review Tier: `L2`）**
  - **详细任务单**　[31F](../PlanDocs/HK-CORE-005/Steps/31F.md)，含源码入口、前置、实施顺序、验收矩阵和停点。
  - **实施内容**　正式替换 29F、29G、29J 和 31D 的转化及双响应夹具，将决斗转换与普通攻击区分。
  - **单步验收**　`HeroKill.S31F.*`，15 行，逐行执行任务单与 TRACE 的适用复验，累计通过五项门禁。

- [ ] **Step 31G｜西施魅惑、沉鱼与陈圆圆红颜、楚楚（Review Tier: `L2`）**
  - **详细任务单**　[31G](../PlanDocs/HK-CORE-005/Steps/31G.md)，含源码入口、前置、实施顺序、验收矩阵和停点。
  - **实施内容**　在 31C 锁定与 31F 双响应之上，区分攻击目标转移、费用型决斗和回合结束独立摸牌。
  - **单步验收**　`HeroKill.S31G.*`，18 行，逐行执行任务单与 TRACE 的适用复验，累计通过五项门禁。

- [ ] **Step 31H｜秦琼反击、门神与关羽单骑、补刀（Review Tier: `L2`）**
  - **详细任务单**　[31H](../PlanDocs/HK-CORE-005/Steps/31H.md)，含源码入口、前置、实施顺序、验收矩阵和停点。
  - **实施内容**　让 31G 的转移、31F 的多来源响应与 30E 的受伤顺序在重叠攻击中正确恢复。
  - **单步验收**　`HeroKill.S31H.*`，18 行，逐行执行任务单与 TRACE 的适用复验，累计通过五项门禁。

- [ ] **Step 31I｜荆轲刺秦、绝击与李白妙笔、谪仙（Review Tier: `L2`）**
  - **详细任务单**　[31I](../PlanDocs/HK-CORE-005/Steps/31I.md)，含源码入口、前置、实施顺序、验收矩阵和停点。
  - **实施内容**　在 31H 死亡中断、31D 翻前取消和 29E 五谷上落实两个独立濒死例外。
  - **单步验收**　`HeroKill.S31I.*`，16 行，逐行执行任务单与 TRACE 的适用复验，累计通过五项门禁。

- [ ] **Step 31J｜二十将跨持有者与前批联验（Review Tier: `L2`）**
  - **详细任务单**　[31J](../PlanDocs/HK-CORE-005/Steps/31J.md)，含源码入口、前置、实施顺序、验收矩阵和停点。
  - **实施内容**　收齐 31A～I 的真实定义与交互证据，交给第二批英雄一份可重复加载的正式目录。
  - **单步验收**　`HeroKill.S31J.*`，13 行，逐行执行任务单与 TRACE 的适用复验，累计通过五项门禁。

### Step 32｜后十九名英雄、全局特例和正式商店（汇总，11 个独立 L2 子步）

**继承的父步实施与验收范围**　正式落地第 21～39 名英雄（张飞至扁鹊：28 技能 / 25 主印 + 3 原生专属）、五大全局特例与正式全目录商店联验（`HK-CORE-003` 新增｜Review Tier: `L2`）

  - **涉及路径**：`Content/GameData/`、`Source/HeroKillCore/Private/Skills/`、`docs/Manifests/`、`Source/HeroKillTests/`。
  - **详细实施内容**：
    1. 落盘并登记后 19 名英雄、28 个技能与 25 种开放主印，锁定 **吕雉【鸩杀】、商鞅【变法】、虞姬【诀别】** 为原生专属不开放主印：张飞（斗神）、刘彻（威强/睿德）、朱元璋（强运空手摸 2 无限次）、程咬金（三板斧多目标均结）、嬴政（集权含存活夺手捧雷）、陈胜（起义替代摸牌且不触发兵仙）、宋江（疏财）、慕容（蝶魂 4 群锦囊免效摸 1）、勾践（隐忍主动杀/决斗破功否则上限 20、图强回合内外每出闪含虚拟闪摸 1）、韩信（兵仙/攻心猜花色暂冻结算区）、吕雉（鸩杀破例毒攻击范围内濒死敌友打断求药与谪仙、蓄谋摸 3 跳下整回合）、澹台名（傲剑）、刘邦（驭人）、李师师（曼舞 1 红桃整笔转伤后按目标已损血摸牌、红妆全场景黑桃视红桃）、商鞅（变法/法家）、诸葛亮（妙计/洞察）、虞姬（舍身含伤害与体力流失每点摸 2 分配、诀别濒死前全交存活他男）、杨延昭（天狼）、扁鹊（回春/疗伤）。
    2. **五大全局防崩坏特例专项联调**：① 5 例原生专属禁主印；② 修订版 B76 攻击者阵亡即停 + 荆轲 1 血绝击特例；③ `B414` 仅原生非延时锦囊与曹操奸雄仿非延时锦囊触发妙计；④ `B367` 宋江疏财送空最后手牌禁触发强运；⑤ `B426` 吕雉装回春主印禁红牌发鸩杀。
    3. **正式全目录新档与商店联验（回应 `003-R1-01`）**：基于正式 `Content/GameData/` 跑通真实 V2 新档初始化（39 名正式英雄 1 星 1 级空配装）、商店直购并持久化回读全部 **55 种开放主印 + 11 种辅印各 1～5 星 1 级（共 110 个商品）**，断言 5 例原生专属严格不在主印定义与商店目录中。
  - **父步汇总验收标准**：`HeroKill.S32*`（含本组字母步新增用例及原有父级名称） 覆盖后 19 英雄逐技能/主印、五大防崩坏特例专项回归及正式 39 人/110 商品全目录直购回读联验 100% 通过。 用正式数据复验跨批次判定、嵌套与多底牌响应。

- [ ] **Step 32A｜后十九将目录与专属隔离（Review Tier: `L2`）**
  - **详细任务单**　[32A](../PlanDocs/HK-CORE-005/Steps/32A.md)，含源码入口、前置、实施顺序、验收矩阵和停点。
  - **实施内容**　在 31J 已通过的快照上追加张飞至扁鹊，前批稳定 ID、四类清单与引用不变。
  - **单步验收**　`HeroKill.S32A.*`，12 行，逐行执行任务单与 TRACE 的适用复验，累计通过五项门禁。

- [ ] **Step 32B｜张飞斗神、澹台名傲剑、杨延昭天狼（Review Tier: `L2`）**
  - **详细任务单**　[32B](../PlanDocs/HK-CORE-005/Steps/32B.md)，含源码入口、前置、实施顺序、验收矩阵和停点。
  - **实施内容**　将 31C 侠胆、31F 双响应与 31H 额外杀接到摸牌替代、红牌转杀和无限次数。
  - **单步验收**　`HeroKill.S32B.*`，14 行，逐行执行任务单与 TRACE 的适用复验，累计通过五项门禁。

- [ ] **Step 32C｜朱元璋强运、宋江疏财、刘邦驭人（Review Tier: `L2`）**
  - **详细任务单**　[32C](../PlanDocs/HK-CORE-005/Steps/32C.md)，含源码入口、前置、实施顺序、验收矩阵和停点。
  - **实施内容**　依 006 已审 M07 接入正式强运，正式复跑 29K 龙鳞刀与强运及连续响应。
  - **单步验收**　`HeroKill.S32C.*`，19 行，逐行执行任务单与 TRACE 的适用复验，累计通过五项门禁。

- [ ] **Step 32D｜刘彻、陈胜与韩信的摸弃及攻心（Review Tier: `L2`）**
  - **详细任务单**　[32D](../PlanDocs/HK-CORE-005/Steps/32D.md)，含源码入口、前置、实施顺序、验收矩阵和停点。
  - **实施内容**　在 29E 五谷、32B 替代摸牌和 32C 空手之上接威强、睿德、起义、兵仙、攻心。
  - **单步验收**　`HeroKill.S32D.*`，16 行，逐行执行任务单与 TRACE 的适用复验，累计通过五项门禁。

- [ ] **Step 32E｜程咬金三板斧、勾践隐忍图强、慕容蝶魂（Review Tier: `L2`）**
  - **详细任务单**　[32E](../PlanDocs/HK-CORE-005/Steps/32E.md)，含源码入口、前置、实施顺序、验收矩阵和停点。
  - **实施内容**　在 31F 双闪、32C 空手、32D 五谷顺序基础上核对逐目标分支与响应后摸牌。
  - **单步验收**　`HeroKill.S32E.*`，16 行，逐行执行任务单与 TRACE 的适用复验，累计通过五项门禁。

- [ ] **Step 32F｜嬴政集权、商鞅变法法家、诸葛亮妙计洞察（Review Tier: `L2`）**
  - **详细任务单**　[32F](../PlanDocs/HK-CORE-005/Steps/32F.md)，含源码入口、前置、实施顺序、验收矩阵和停点。
  - **实施内容**　用 29F 底牌归属、31D 翻前窗口和 31E 来源分类统一处理取牌、改判和锦囊资格。
  - **单步验收**　`HeroKill.S32F.*`，18 行，逐行执行任务单与 TRACE 的适用复验，累计通过五项门禁。

- [ ] **Step 32G｜李师师红妆与曼舞（Review Tier: `L2`）**
  - **详细任务单**　[32G](../PlanDocs/HK-CORE-005/Steps/32G.md)，含源码入口、前置、实施顺序、验收矩阵和停点。
  - **实施内容**　复用 32F 真实改判和集权、30C 整笔增伤、31G 目标转移，区分牌面归属与实际受伤者。
  - **单步验收**　`HeroKill.S32G.*`，16 行，逐行执行任务单与 TRACE 的适用复验，累计通过五项门禁。

- [ ] **Step 32H｜吕雉鸩杀蓄谋与扁鹊回春疗伤（Review Tier: `L2`）**
  - **详细任务单**　[32H](../PlanDocs/HK-CORE-005/Steps/32H.md)，含源码入口、前置、实施顺序、验收矩阵和停点。
  - **实施内容**　复用 31I 谪仙、32G 红妆和 28B 求药来源校验，区分救人、毒杀和跳回合。
  - **单步验收**　`HeroKill.S32H.*`，14 行，逐行执行任务单与 TRACE 的适用复验，累计通过五项门禁。

- [ ] **Step 32I｜虞姬舍身与诀别（Review Tier: `L2`）**
  - **详细任务单**　[32I](../PlanDocs/HK-CORE-005/Steps/32I.md)，含源码入口、前置、实施顺序、验收矩阵和停点。
  - **实施内容**　用 32G 转伤与 32H 求药窗口，验证按点分配和求药前主动死亡的不同生命周期。
  - **单步验收**　`HeroKill.S32I.*`，15 行，逐行执行任务单与 TRACE 的适用复验，累计通过五项门禁。

- [ ] **Step 32J｜全英雄主印联验与五大全局特例（Review Tier: `L2`）**
  - **详细任务单**　[32J](../PlanDocs/HK-CORE-005/Steps/32J.md)，含源码入口、前置、实施顺序、验收矩阵和停点。
  - **实施内容**　合并 31J 与 32A～I 的正式数据，以正式来源替换跨步夹具，逐个核销五项规则。
  - **单步验收**　`HeroKill.S32J.*`，18 行，逐行执行任务单与 TRACE 的适用复验，累计通过五项门禁。

- [ ] **Step 32K｜正式新档与全目录交易回读（Review Tier: `L2`）**
  - **详细任务单**　[32K](../PlanDocs/HK-CORE-005/Steps/32K.md)，含源码入口、前置、实施顺序、验收矩阵和停点。
  - **实施内容**　以 32J 正式字典交付外置经济表、建档与迁移事务、110 商品直购和重开对账。
  - **单步验收**　`HeroKill.S32K.*`，19 行，逐行执行任务单与 TRACE 的适用复验，累计通过五项门禁。

- [ ] **Step 33｜实现零作弊两档战术启发式 AI（简单 / 标准）与代控真人席多人完赛验证（`HK-CORE-003` 重排｜Review Tier: `L2`，追溯原 Step 32）**
  - **涉及路径**：`Source/HeroKillCore/Public/AI/`（或 `Source/HeroKill/Public/AI/`）、`Source/HeroKillTests/`。
  - **详细实施内容**：
    1. 构建物理隔离暗手牌、盲选真实映射与摸牌堆序列的 `FHeroKillAiVisibleView`，所有随机分支与简单档扰动仅消费独立 `AI` 随机流。
    2. 实现“简单 / 标准”两档认阵营启发式决策器：集火残血敌方、优先救真人玩家与核心队友、无懈保队友解控、群攻核算敌我净损益（防误杀残血真人）、适配 39 名英雄主动/转化/响应技并内置防死循环停手保护。
    3. 无头测试支持由 AI 代控 `bIsHuman = true` 真人席位，自动化验证**友方队友仍存活但真人席阵亡时立即判我方失败终局（`C6`）**。
  - **单步验收标准**：`HeroKill.S33.*` 验证零暗牌访问、仅推进 AI 流、两档难度确定性复现、代控真人席即死判负及 2～7 人全英雄池多局自动完赛零非法提交、零挂起。 共用 28B 的观察者脱敏视图，检查请求、可见结果和战报无暗牌泄露。

---

## 第八阶段：UE5 桌面养成与多人对战界面（UMG / Slate）（Step 34 ～ Step 37）

- [ ] **Step 34｜搭建 `UHeroKillSessionSubsystem` 全链路桥接、D3D11/D3D12 兼容、主菜单 6 大路由与游戏设置页（`HK-CORE-003` 重排｜Review Tier: `L2`，追溯原 Step 27）**
  - **涉及路径**：`Config/DefaultEngine.ini`、`Source/HeroKill/Public/Subsystem/`、`Source/HeroKill/Public/UI/`、`Source/HeroKill/Private/`、`Content/UI/`、`Tools/`、`Source/HeroKillTests/`。
  - **详细实施内容**：
    1. 配置 Windows 默认 `D3D11 / PCD3D_SM5` 并兼烘 `D3D12 / PCD3D_SM5`，提供 `-d3d11`/`-d3d12` 启动脚本、中文字体、DPI 缩放与缺图高对比度中文卡面/印章占位样式。
    2. 建立 `UHeroKillSessionSubsystem`：统一托管正式静态快照、V2 存档服务、多人对局与 AI 倍速调度；局号分配器以 `QueryNextBattleId()`（历史最大 `BattleId + 1`）为下限并在本次运行单调递增（切局或未结算即重开立即作废旧 `BattleId` 回调令牌）。
    3. 落地主菜单 **6 大正式页面路由**（① 开始对局、② 英雄养成与配印、③ 仓库与宝具商店、④ 战绩与技能触发统计、⑤ 开发调试台、⑥ 游戏设置，正式裁撤牌组编辑页与独立概率实验室页）及游戏设置页持久化（分辨率/窗口、音量、默认 AI 速度、调试检视开关）。
  - **单步验收标准**：`HeroKill.S34.*` 验证子系统生命周期、6 大页面路由、设置回读及未结算即重开时旧局回调被拒；有窗口实机验证 D3D11/D3D12 与 `1280×720`/`1920×1080` 及 `100%`/`150%` 缩放中文清晰无裁切。

- [ ] **Step 35｜实现「英雄养成与配印（B61）」「仓库与宝具商店」「开发调试台（B30）」三大局外页面（`HK-CORE-003` 重排｜Review Tier: `L2`，追溯原 Step 28）**
  - **涉及路径**：`Source/HeroKill/Public/UI/`、`Source/HeroKill/Private/UI/`、`Content/UI/`、`Source/HeroKillTests/`。
  - **详细实施内容**：
    1. **英雄养成与配印页（B61 全信息）**：展示 39 英雄名、性别、阵营、基础体力、等级/星级、持有元神、9 种升星材料需求与缺口、金币/元宝升级与升星、原生技能、星级解锁槽位、主辅印属性/最终概率与冲突原因、装卸替换时的**旧印拆卸元宝费二次确认弹窗**（失败保留未保存视图）。
    2. **仓库与宝具商店页**：无限背包实例筛选（主/辅印、星级、等级、空闲/已装备归属英雄、包内强化辅印超等级实时拦截）；商店开放全部 55 主印 + 11×5 档辅印（110 商品）明码直购（1～3 星金币、4～5 星元宝）。
    3. **开发调试台（B30）**：单英雄调星级/等级（降星降级自动免费卸越界印）、全员一键五星 50 级、批量添加主/辅印/货币/元神/9 材料、免费拆指定或全部英雄印、二次确认重置存档（全免费且持久化至共用 `player.db`）。
  - **单步验收标准**：`HeroKill.S35.*` 覆盖三大页面视图模型全交互链路与写库失败保留未保存编辑态；有窗口实机复核交互流畅。

- [ ] **Step 36｜实现「2～7 人战前配置房间（含 C9 快捷预设与 E3 折叠种子）」与环形牌桌暗牌脱敏全局视图（`HK-CORE-003` 重排｜Review Tier: `L2`，追溯原 Step 29）**
  - **涉及路径**：`Source/HeroKill/Public/UI/Room/`、`Source/HeroKill/Public/UI/Battle/`、`Source/HeroKill/Private/UI/`、`Content/UI/`、`Source/HeroKillTests/`。
  - **详细实施内容**：
    1. **战前配置房间**：配置 1 真人 + 1～6 电脑（我/敌阵营不对称分配、全场英雄禁重、电脑难度与虚拟星级/等级/配印校验）、C9 一键快捷预设（随机合法阵容、对齐真人等级配印、自动记忆上一局配置）及 E3 高级折叠区指定/复制对局种子号。
    2. **2～7 人环形牌桌与卡牌控件**：底部真人完整手牌（空手/10+ 张自适应多选）、装备、判定与技能限次；环绕 1～6 名电脑公开状态区与阵营标识，**正常模式严格隐藏友方与敌方全部电脑暗手牌与摸牌堆牌序**；卡面清晰展示红黑花色点数及无色虚拟牌态。
  - **单步验收标准**：`HeroKill.S36.*` 验证房间禁重与快捷预设记忆、种子传递、环形多席状态实时同步及正常模式友/敌电脑暗牌零泄露；实机核查双分辨率下卡面与环形席位不遮挡。 共用 28B 的观察者脱敏视图，检查请求、可见结果和战报无暗牌泄露。

- [ ] **Step 37｜实现局内完整交互、实时中文战报、AI 倍速、复用唯一幂等事务的终局结算回查与「战绩统计页」（`HK-CORE-003` 重排｜Review Tier: `L2`，追溯原 Step 30、33）**
  - **涉及路径**：`Source/HeroKill/Private/UI/Battle/`、`Source/HeroKill/Private/UI/History/`、`Source/HeroKill/Private/Subsystem/`、`Content/UI/`、`Source/HeroKillTests/`。
  - **详细实施内容**：
    1. **局内交互与实时中文战报**：合法目标高亮与不可选原因、绑定 `(BattleId, RequestSeq)` 的防连点响应确认区、侠胆暗拼点/攻心猜花色/五谷亮牌选牌/虞姬舍身分配交互面板、`1x / 2x / 瞬时` 倍速切换与右侧脱敏实时中文战报流水（展示技能发动、判定牌面、辅印阈值与成败，绝不泄露暗牌）。
    2. **唯一幂等事务结算与战绩统计页**：终局统一调用 Step 27 `SettleAndRecordBattleOutcome` 完成战绩四表与胜利战力差奖励原子入账，展示结算奖励弹窗；实现战绩统计页回查历史多人对局摘要、版本种子与七级漏斗技能触发率；验证重启后新局 `BattleId` 不与历史 V1/V2 记录相撞及未结算即重开旧回调被拒。
  - **单步验收标准**：`HeroKill.S37.*` 覆盖目标过滤、防连点、专属交互面板、脱敏日志、终局重复回调幂等只发一次奖、重启后新局防撞号及历史统计回读一致。 共用 28B 的观察者脱敏视图，检查请求、可见结果和战报无暗牌泄露。

---

## 第九阶段：千局压测、正式清单 100% 签收与 Win64 离线发布（Step 38 ～ Step 39）

- [ ] **Step 38｜执行 1000 局 2～7 人（含 AI 代控真人席）全英雄/全印压测、确定性重放与四类正式清单 100% 签收（`HK-CORE-003` 重排｜Review Tier: `L2`，追溯原 Step 34）**
  - **涉及路径**：`Source/HeroKillTests/`、`docs/Manifests/`、`Content/GameData/`。
  - **详细实施内容**：
    1. **1000 局多人全池自动压测**：固定种子集连续无头运行 `1,000` 局 2～7 人不对称阵营（覆盖全部 39 英雄、55 主印、11 辅印、106 牌，含 AI 代控真人席验证队友存活时真人阵亡即负及全员胜负/平局路径），核验正常终局合计 `1,000`、`0` 崩溃、`0` `BudgetExceeded`、`0` `UObject`/内存泄漏，抽样确定性重放 100% 逐事件一致。
    2. **四类正式清单 100% 放行门禁**：严格排除 `DEMO` 与 `PENDING` 条目，逐条跑完正式四类清单（**106 张牌、39 名英雄、60 个技能、55 主印 + 11 辅印**）全部适用自动化回归，确认四类覆盖率均达 `100%` 且零失败，输出正式签收覆盖率报告。
  - **单步验收标准**：`HeroKill.S38.*` 1000 局压测零异常零超限、重放零差异、正式四类清单 100% 零失败签收。

- [ ] **Step 39｜执行 UE5 Win64 `BuildCookRun` 独立打包、干净环境离线故障演练与端到端玩家闭环终验（`HK-CORE-003` 合并收口｜Review Tier: `L2`，追溯原 Step 35、36）**
  - **涉及路径**：`Tools/Scripts/`、`Config/`、`Releases/`（`.gitignore` 排除）、`%LOCALAPPDATA%\HeroKill\`、`docs/`、`CRDocs/`。
  - **详细实施内容**：
    1. **Win64 独立目录包构建**：封装并跑通 `RunUAT.bat BuildCookRun` 独立打包脚本，确认 `HeroKillTests` 未混入发布包，006 的测试事实注入接口若在 05 未实测剔除则本步终验并核销对应记录、`Content/GameData/` 保持 `NonUFS` 只读散文件 JSON、随包附带 `Engine/Extras/Redist/en-us/UEPrereqSetup_x64.exe`、独立启动前先决检查脚本与 `-d3d11` 兼容启动入口。
    2. **干净 Windows x64 环境 L2 离线演练**：断网实测缺 VC++ 运行库引导与安装启动、默认 `D3D11/SM5` 与 `D3D12/SM5`（及 `-d3d11`）启动、抽掉单份 `GameData/` JSON 精准报错与恢复、本地数据库锁占用与坏库备份自愈（无独立干净物理机/虚拟机时如实记入 `CRDocs/DEFERRED.md`）。
    3. **脱离编辑器玩家端到端全链路终验**：直接运行独立发布包完整走通「新档 39 英雄初始化 → 商店购印、英雄升星升级与带元宝拆印确认的配印（含调试台验证）→ 2～7 人指定种子人机对战（含倍速、实时中文战报与主辅印联动）→ 获胜幂等发奖落库 → 退出重启回查存档余额、背包归属与战绩统计」闭环。
  - **单步验收标准**：`BuildCookRun` 零错误产出完整独立包，离线故障演练与端到端五步玩家链路零报错、零崩溃、数据前后完全自洽，完成最终交验归档。
