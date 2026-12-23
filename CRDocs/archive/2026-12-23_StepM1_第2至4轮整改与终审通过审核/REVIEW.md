# 独立审核记录（REVIEW）

## Step M1｜第 4 轮独立复审（HK-CORE-007 最小骨架试点｜Review Tier: `L2`）

- **日期／审核者**　2026-12-23／Codex（独立复审）
- **工作目录／分支／基线**　`D:\TEmp\HeroKill`／`codex/architecture-eval`／`d565416236946afc6b3b021d4cd3af956742edd0`（获批 M0，M1 尚未提交）
- **结论**　`APPROVED`（0 P0／0 P1／0 P2 阻断项）。第 3 轮唯一仍 OPEN 的 `M1-R1-03` 已核销，首轮 7 项问题全部 `RESOLVED`。M1 隔离骨架、八组试点及量化门禁通过独立 L2 复审，等待用户 Go / No-Go 裁定。
- **依据与范围**　[HK-CORE-007 采纳状态](../../../PlanDocs/HK-CORE-007/STATUS.md)、[内核设计第 4～5 节](../../../PlanDocs/HK-CORE-007/KERNEL_DESIGN.md)、[验证与成本门禁](../../../PlanDocs/HK-CORE-007/VALIDATION.md)、[第 4 轮实施记录](IMPLEMENTATION.md) 与下方第 3 轮结论。仅聚焦 M1-R1-03 剩余的濒死子树回复缺额、保活语义，确认既有试点及全量门禁。

### 归档与独立复测证据

1. **三轮归档**　执行者送审前已将第 1 轮完整实施记录、[独立审核](../2026-12-23_StepM1_第1轮最小骨架试点审核/REVIEW.md) 和 [归档索引](../2026-12-23_StepM1_第1轮最小骨架试点审核/INDEX.md) 移至指定目录，并同步 [归档总索引](../INDEX.md)。独立核验归档含原 7 项问题、182/183 独立失败证据、历史状态 REJECTED、边界与整改要求，原审核报告及基线报告链接可访问。活动 REVIEW 仅有第 2～3 轮，本次追加第 4 轮后保留最近三轮。IMPLEMENTATION 当前仅有第 4 轮正文，第 2、3 轮执行记录未在该文件单独保留，两轮独审及其报告仍完整可查。此为送审实施历史文件的留存差异，审核者没有原始完整文本可供还原，当前门禁均具可复核独立证据。既有第 1 轮归档直接沿用，避免重复覆盖。
2. **隔离／编译／静态与 Git**　分支、HEAD 与送审一致。基线至工作树已跟踪 `Source/ Content/ Config/ Tools/` 无差异，原 174 项用例零改动。新增 Kernel 共 8 文件，物理最长 791 行（HKCombatKernel.cpp，WritePoints 780 行），正式测试 3 文件最长 774 行，均 <800。Core 依赖仍仅为 Core。独立 `StaticGuard.bat` 扫描 221 个文件，最长 993 行，`ERROR 0 / WARN 0 / INFO 38`，退出 0。独立 `BuildEditor.bat` 实际 UE 5.4.3 路径 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，HeroKillEditor Win64 Development，Target is up to date，退出 0；后续两个独立探针使用相同目标 Build.bat 加 `-NoUBTMakefiles` 实际编译及链接、探针移出后重新链接均退出 0，MSVC 14.38.33145、Windows SDK 10.0.19041.0。两个 git diff --check 无 whitespace 错误，LF/CRLF 提示不影响结论，无构建生成物进入待提交清单。
3. **独立全量**　独立 [Run_20261223_143442_16efbd/index.json](../../../AutomationReports/Run_20261223_143442_16efbd/index.json) 发现 **182、182 成功、0 失败、0 警告、0 漏跑**；UE 和脚本退出 0。逐名与 [M0 174 项报告](../../../AutomationReports/Run_20261223_123423_d8ab59/index.json) 对照，旧名差异 0、八组 KP 全绿。
4. **独立补充反例复跑**　以相同 SHA256 `C8BF7FF9975DB7243CC664972381A3BDAE58877492F39351AEF60FB11159A79E` 恢复第 3 轮的原始探针，不修改任何断言，新增独立 R4 探针验证脱险后再回血时父预算保护和不重复预留。独立 [Run_20261223_143605_799e22/index.json](../../../AutomationReports/Run_20261223_143605_799e22/index.json) 以 `--filter StartsWith:HeroKill.KernelPilot` 运行 **10/10 全绿**（8 项正式 KP + R3、R4 两项独立探针，0 失败/警告/漏跑，UE 及脚本退出 0）。上轮真实失败反例全部转绿。探针 [R3 原样源码](../../../AutomationReports/Run_20261223_143605_799e22/HeroKillKernelPilotReviewR3Temp.cpp.txt) 与 [R4 补充源码](../../../AutomationReports/Run_20261223_143605_799e22/HeroKillKernelPilotReviewR4Temp.cpp.txt) 原样保全到报告目录（R4 SHA256 `497C6FBA04E20712D087FC7A02E40F1374A41E992F2AD98D20FCF560D8867E93`），已从 Source 测试发现目录移出，重新链接通过。移出两个探针并重新链接后再跑全量 [Run_20261223_143641_fdc217/index.json](../../../AutomationReports/Run_20261223_143641_fdc217/index.json) **182/182 通过，0 失败/警告/漏跑**，退出 0；逐名旧基线差异 0，两项临时探针均不再发现。
5. **同机性能**　全量独立报告完整命中 B437（200 次，i7-9750H、Windows 10、UE Development Editor NullRHI）avg=**0.0429 ms** / P95=**0.0481 ms** / maxDepth=5 / peakBudget=8/256；BaseMove avg=0.0060 ms / P95=0.0060 ms；旧批准开局发牌 avg=0.0058 ms / P95=0.0058 ms。UObject 净增 0，三流 Shuffle/Skill/AI=0/1/0，50/200/500 次峰值工作集 1597.4/1597.4/1597.4 MB，样本成功经 KP08 检查。最终全量复跑 B437 avg=0.0372 ms / P95=0.0387 ms / maxDepth=5 / peakBudget=8/256，BaseMove avg=0.0056 ms，旧开局 avg=0.0057 ms，三流相同、对象净增 0、峰值工作集 1598.8/1598.8/1598.8 MB。绝对阈值全部达标；旧样本 2 席开局发牌与新样本 7 席开局弃牌负载不同，作为同机量级参照；内存观察限采样粒度。
6. **人日重估**　执行者实施记录 M1 累计约 2.0～2.5 有效人日，低于硬上限 8 有效人日；M2～M6 维持 55～102 有效人日（10～16、10～18、16～28、10～20、9～20，含独立 L2 返工余量）。审核者未独立计时执行者有效投入，保留该边界交用户裁定。

### 原 7 项 P1 复核状态

| ID | 级别 | 状态 | 第 4 轮结论 |
| --- | --- | --- | --- |
| M1-R1-01 | P1 | RESOLVED | 保持先前核销，KP03/05 通过。 |
| M1-R1-02 | P1 | RESOLVED | 完整 B437 命中承接回血与失掷/移除/补 0 对照，KP01 通过。 |
| M1-R1-03 | P1 | RESOLVED | 濒死祖先识别、先预留回复与父伤后窗、回至零保持在场及防重复占用已闭环，KP06/07 和两项独立探针通过。 |
| M1-R1-04 | P1 | RESOLVED | 规范事件树因果与父帧恢复校验保留，KP 复测通过。 |
| M1-R1-05 | P1 | RESOLVED | 唯一请求身份、重签/空集关闭及观察者脱敏，KP05 通过。 |
| M1-R1-06 | P1 | RESOLVED | 完整脚本拒 Faulted、验证结清及终局冻结，原覆盖未退化。 |
| M1-R1-07 | P1 | RESOLVED | 同机绝对性能、深度、额度、三流、对象计数、工作集统计与人日重估通过。 |

#### M1-R1-03（P1，RESOLVED）｜濒死子树统一回复写点及父伤后预算收口

**独立源码复查**　[TryCommitHealAndEmitFacts](../../../Source/HeroKillCore/Private/Kernel/HKKernelWritePoints.cpp#L481) 已移除调用方特判参数，真实回复发生前从当前 FrameStack 逆序按目标席查找活跃 Dying 祖先和相邻 Damage；基于预计 HP 与 `bAfterDamageReserved` 一次性判断本次需回复事实窗及尚未预留父伤后窗的总额度。缺额直接 SealFault，随后才写 HP、标记父预留与当轮真回复，负／零 HP 且活跃濒死祖先仍在场。直接 [DyingRescue](../../../Source/HeroKillCore/Private/Kernel/HKKernelWritePoints.cpp#L249)、[RecordOrHealSelf](../../../Source/HeroKillCore/Private/Kernel/HKKernelWritePoints.cpp#L668)、[InheritAndHeal](../../../Source/HeroKillCore/Private/Kernel/HKKernelFrames.cpp#L551) 都经同一写点；[StepDamage](../../../Source/HeroKillCore/Private/Kernel/HKKernelVitalityAndExitFrames.cpp#L103) 消费既有预留、非适用时释放，未改 B83 即时冻结与 B81 求援轮转。正式 [KP07](../../../Source/HeroKillTests/Private/HeroKillKernelPilotGatesTest.cpp#L417) 第 2b/2c 段覆盖直接和嵌套反例，原 256/257、NoProgress、整批移牌边界等断言继续通过。

**原始反例与补充独立实测**　七席、归属席 2、目标席 0 初始 HP=1、席 5 发起伤害；在受限来源内触发 AfterRecover 可选 RecordOrHealSelf(+1)。原始 R3 探针完全重用其源及断言，R4 探针增加脱险后再回血的恰足/缺一对账。

| 根预算／伤害 | 实测结果 |
| --- | --- |
| 5／2（原 R3 恰足） | HP -1→0→1；脱险时 Used=4、Reserved=1，后续放弃子询问，父伤后窗正常消费预留，Used=5，完整脚本合法结清。 |
| 4／2（原 R3 缺一） | 首次回复 HP=0、Used=3，子回复在写入前立即 Faulted / BudgetExceeded，HP=0、Alive=1、Used=3、Reserved=0、Open=0。 |
| 256／3（原 R3 零体力） | HP -2→-1→0，Alive=1、Outcome=InProgress、Used=4，回复后继续规则内选择。 |
| 6／2（R4 额外一次回复恰足） | 首次脱险时 HP=1、Used=4、Reserved=1；再次回复 HP=2、Used=5、Reserved=1，原预留未双扣，父伤后正常消费后 Used=6、Reserved=0。 |
| 5／2（R4 额外一次缺一） | 脱险 HP=1、Used=4、Reserved=1；再次回复余量不足，在写入前 Faulted / BudgetExceeded，HP=1、Used=4、Reserved=0，未挪用已锁定的父伤后额度。 |

原 R3 的三个失败断言全部转绿，新增两个额度锁定对照亦通过。实际实现将边界责任收口至同一写点，R1-03 无剩余 P1。

### 证据边界及下一步

- 第 4 轮独立 L2 复审批准 M1 最小骨架试点范围，7 项原问题全部核销，无新阻断或延期项；正式资产、完整动作空间、生产切流、Shipping 剔除注入及实机发布仍按 M2～M6、正式对象阶段和 Step 39 承接。
- 本轮只回写 REVIEW 与 STATUS，前置归档已经完成并核验，无需重复归档。独立临时探针源码保留在报告目录且移出 Source，业务代码、正式测试及实施记录原样保留。
- 交用户根据 M1 实测、2.0～2.5 有效人日估计和剩余 55～102 人日评估 **Go / No-Go**；待用户明确 Go 后执行 M1 收口记忆/计划独立提交及 M2，当前 M2 未启动。

---

## Step M1｜第 3 轮独立复审（HK-CORE-007 最小骨架试点｜Review Tier: `L2`）

- **日期／审核者**　2026-12-23／Codex（独立复审）
- **工作目录／分支／基线**　`D:\TEmp\HeroKill`／`codex/architecture-eval`／`d565416236946afc6b3b021d4cd3af956742edd0`（获批 M0，M1 未提交）
- **结论**　`REJECTED`（0 P0／1 P1／0 P2）。原 7 项中 `M1-R1-01/02/04/05/06/07` 已核销；`M1-R1-03` 直接救援部分已整改，回复监听子树通过同一真实回复写点脱险时，仍存在必需父收尾额度迟预留与过早离场风险。无新增编号。
- **依据与边界**　[HK-CORE-007 采纳状态](../../../PlanDocs/HK-CORE-007/STATUS.md)、[内核设计第 4～5 节](../../../PlanDocs/HK-CORE-007/KERNEL_DESIGN.md)、[验证与成本门禁](../../../PlanDocs/HK-CORE-007/VALIDATION.md)、[实施记录](IMPLEMENTATION.md) 及下方第 2 轮结论。本轮仅核验余下 3 项及其对 M1 既有契约的影响。

### 独立复测证据

1. 实际分支和 HEAD 正确。相对已批准基线，已跟踪 `Source/ Content/ Config/ Tools/` 无差异，旧代码及 174 项既有测试零改动；新增 8 个 Kernel 文件和 3 个正式测试文件。实际物理行数 Kernel 最长 791 行（HKCombatKernel.cpp），其他最高 768 行（HKKernelWritePoints.cpp），测试最长 716 行，均 <800。独立 StaticGuard 扫描 221 文件、最长 993 行，`ERROR 0 / WARN 0 / INFO 38`，退出码 0；Git 两类 diff --check 无错误（LF/CRLF 提示）。未跟踪文件均属本次内核/正式测试，原临时探针不在发现目录。
2. `Tools/Scripts/BuildEditor.bat` 解析 UE 5.4.3 至 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，目标 HeroKillEditor Win64 Development，Target is up to date，退出 0。另为独立探针与移出后清理分别使用相同 Build.bat 目标加 `-NoUBTMakefiles`，实际重新编译探针、链接测试模块及移出后重新链接通过，MSVC 14.38.33145、Windows SDK 10.0.19041.0。
3. 独立全量 [Run_20261223_142308_c9a652/index.json](../../../AutomationReports/Run_20261223_142308_c9a652/index.json)，UE 和脚本退出 0，**182/182 成功，0 失败/警告/漏跑**。逐名与 [M0 174 名基线](../../../AutomationReports/Run_20261223_123423_d8ab59/index.json) 比较旧名零差异，8 项 KP 全过。
4. 独立 `HeroKill.KernelPilot.ReviewR3Probe` 正常组内运行 `--filter StartsWith:HeroKill.KernelPilot`，[Run_20261223_142429_6311a4/index.json](../../../AutomationReports/Run_20261223_142429_6311a4/index.json) 发现 9 项，8 Success、1 Fail，0 警告/漏跑，UE 255、脚本 1，探针 3 条失败断言，具体见 R1-03。探针 [52 行原始源码](../../../AutomationReports/Run_20261223_142429_6311a4/HeroKillKernelPilotReviewR3Temp.cpp.txt) SHA256 `C8BF7FF9975DB7243CC664972381A3BDAE58877492F39351AEF60FB11159A79E`，已移出 Source 测试发现目录、原样保全到报告目录，重新链接退出 0。移出探针后再次全量 [Run_20261223_142508_fdaf38/index.json](../../../AutomationReports/Run_20261223_142508_fdaf38/index.json) **182/182 通过、0 失败/警告/漏跑**，退出 0，174 旧名差异 0、临时探针不再发现。原始正式测试及业务代码未修改。
5. 同机完整命中 B437（200 次，i7-9750H、Win10、Development Editor NullRHI，包含开局、脚本、轨迹与终态校验）独立 avg=**0.0435 ms** / P95=**0.0598 ms** / maxDepth=5 / peakBudget=8/256。BaseMove avg=0.0068 ms / P95=0.0091 ms，旧开局发牌 avg=0.0062 ms / P95=0.0061 ms；新旧负载不同，仅作同机量级参照。UObject 净增为 0，三流 0/1/0，逐样本校验合法完成的 50/200/500 次进程峰值工作集 1592.9/1592.9/1592.9 MB。移出探针后的复测 B437 avg=0.0388 ms / P95=0.0405 ms / maxDepth=5 / peakBudget=8/256，BaseMove avg=0.0058 ms，旧开局 avg=0.0056 ms，三流一致、UObject 净增 0，峰值工作集 1592.0/1592.0/1592.0 MB。用户已确认绝对性能阈值满足，计数与内存精度仍限隔离试点。执行者补充 M1 累计估计 1.8～2.3 有效人日，M2～M6 55～102 有效人日含返工余量；独审未单独测量执行者工时。

### 7 项 P1 复核状态

| ID | 级别 | 状态 | 第 3 轮独立判定 |
| --- | --- | --- | --- |
| M1-R1-01 | P1 | RESOLVED | 原核销结论保持，KP03/KP05 通过。 |
| M1-R1-02 | P1 | RESOLVED | 真实概率命中 B437、失掷及其他对照通过。 |
| M1-R1-03 | P1 | OPEN | 直接救援写点及恰足/缺一已修复；同一濒死子树的回复监听再次回血时，父伤后预留及濒死存活边界仍有实测缺陷。 |
| M1-R1-04 | P1 | RESOLVED | 承载帧身份查询统一业务标签的 Root/Parent/Event，强化校验拒自父、跨根、身份冲突及祖先环路，KP01/03/06/07/08 实测通过。 |
| M1-R1-05 | P1 | RESOLVED | 原核销结论保持，KP05 通过。 |
| M1-R1-06 | P1 | RESOLVED | 完整脚本拒 Faulted 并返回诊断、区分允许终局、核验请求/帧/上下文/预留全清，KP06/07 的直接救回不足反例通过，KP08 全样本校验。 |
| M1-R1-07 | P1 | RESOLVED | 同机绝对性能及统计复测通过，量级参照边界已标明。 |

#### M1-R1-03（P1，OPEN）｜统一回复写点尚未覆盖真实濒死子树中的再次回血

**已核销的整改部分**　[HKKernelWritePoints.cpp:249–310](../../../Source/HeroKillCore/Private/Kernel/HKKernelWritePoints.cpp#L249) 直接 DyingRescue 确认已改走共有回复写点：本次将从 HP=0 脱险时一次预留回复窗口 1 + 父伤后 1，子结果回帧后按 `bAfterDamageReserved` 核销原额度。正式 [KP06:239](../../../Source/HeroKillTests/Private/HeroKillKernelPilotGatesTest.cpp#L239) 与 [KP07:417–467](../../../Source/HeroKillTests/Private/HeroKillKernelPilotGatesTest.cpp#L417) 对 B81 多轮、回复事实及 MaxBudget 256/4 正例、3/2 缺额负例全部通过。R2 原 4 个失败断言对应修复均已存在。

**仍存在的路径**　[TryCommitHealAndEmitFacts:502–566](../../../Source/HeroKillCore/Private/Kernel/HKKernelWritePoints.cpp#L502) 由调用方传入 `bAllowNonPositiveHp` 与 `ExtraRequiredBudgetSlots`，只有直接救援入口按其紧邻父 Damage 帧作判断。[TryExecuteSourceEffect:656](../../../Source/HeroKillCore/Private/Kernel/HKKernelWritePoints.cpp#L656) 的现有通用 `RecordOrHealSelf` 效果传固定 `false, 0`；[StepInheritAndHeal:551](../../../Source/HeroKillCore/Private/Kernel/HKKernelFrames.cpp#L551) 亦如此。当前 AfterRecover 已允许真实子机会监听，濒死者仍存活在场，故同一试点已支持的回复监听可在救援子窗口再次回血。这个通用写点未自行识别被回复席所属的活跃濒死祖先及父伤后收尾需求。实际 [StepDamage:103–132](../../../Source/HeroKillCore/Private/Kernel/HKKernelVitalityAndExitFrames.cpp#L103) 仍可能在子树脱险回父后才尝试预留，且 HP 仍 ≤0 的通用回复可能由 [ApplyResolutionHp:22–35](../../../Source/HeroKillCore/Private/Players/HeroKillPlayerState.cpp#L22) 提前置不存活。

**独立实测**　使用相同 7 席、回合归属席 2、目标席 0 初始 HP=1、席 5 发起真实 DirectDamage；在受限最小来源中为目标席 0 注册 `AfterRecover` 可选 `RecordOrHealSelf`，回复量 1（现有 KP04/KP06 同种效果/事实）。脚本仅通过正常公开行动及应答入口，首个盟友实回后确认回复监听再次实回，必要时放弃后续同类询问。

| 根预算/伤害 | 独立结果 |
| --- | --- |
| 5／2 | HP -1 → 0 → 1，后续询问放弃后合法完成，Used=5（恰足对照成功）。 |
| 4／2 | 首次回复后 HP=0、已用 3；子回复确认后 HP=1、Used=4、Reserved=0、Outcome=InProgress、Fault=0，继续询问。放弃询问后父 Damage 的伤后预留才失败，Outcome=Faulted、BudgetExceeded、HP 仍=1。缺一发生了本应拒绝的实回写入。 |
| 256／3 | HP -2，首个直接救援回到 -1，子回复回到 0；实际 HP=0、Alive=0、Outcome=InProgress、Fault=0、Used=4，尚开放 DyingRescue。未到死亡判定已离场，违反负/零体力濒死期间仍在场。 |

两种异常均由本轮新探针实测，分别覆盖预算缺额与濒死状态。直接救援已修，剩余仍是同一 M1 明确承诺的统一生命写点、必需后果预留及 B81 活体语义，不增加正式牌面/完整来源要求。

**最小整改验收**　把活跃的目标濒死上下文、对应父 Damage 收尾预留及仍未脱险时的在场语义统一到真实回复写点，按目标席实际祖先帧识别并在任意导致脱险的写入前一次预留所需子事实与尚未预留的父收尾额度。复用既有账本及标志避免双扣；若仍未脱险保持在场，故障缺额维持该次写入前 HP。将上述嵌套正好 5/缺一 4 及仍为零但在场的反例并入已有 KP06/KP07，并保留直接救援 256/4/3/2、B81 多轮、B83 冻结等原断言。完整 KP 和 174 基线及同机基准再复测。

### 下一步与边界

- 本轮仅正式回写 REVIEW 与 STATUS。临时探针已移出发现目录，报告及原始代码留证，正式代码、测试、实施记录原样保留。
- M1 仍未独立批准，只剩 R1-03 一项。下一轮开始前按 CRDocs 三轮规则先完整归档最旧轮次并更新归档索引；据实累计试点有效人日，在 8 人日上限内解决；到上限仍未达标交用户 No-Go。M1 批准后仍须用户明确 Go，方可启动 M2。
- 正式资产、完整目录、Shipping 及实机发布延续既定里程碑，当前无新增延期项。

---

## Step M1｜第 2 轮独立复审（HK-CORE-007 最小骨架试点｜Review Tier: `L2`）

- **日期／审核者**　2026-12-23／Codex（独立复审）
- **工作目录／分支／送审基线**　`D:\TEmp\HeroKill`／`codex/architecture-eval`／`d565416236946afc6b3b021d4cd3af956742edd0`（已批准 M0，M1 未提交）。本轮依用户指令使用合并回主目录的工作树。
- **结论**　`REJECTED`（0 P0／3 P1／0 P2；4 项已核销）。原 7 项中 `M1-R1-01/02/05/07` 已核销，`M1-R1-03/04/06` 仍为 OPEN，未新增问题编号。原始送审 182 项全绿，独立新增反例实测失败。阻断范围集中于生命写点预留、规范事件树因果、完整脚本故障判定。
- **依据与边界**　[007 已采纳状态](../../../PlanDocs/HK-CORE-007/STATUS.md)、[内核设计第 4～5 节](../../../PlanDocs/HK-CORE-007/KERNEL_DESIGN.md)、[验证与成本门禁](../../../PlanDocs/HK-CORE-007/VALIDATION.md)、[006 指南](../../../PlanDocs/HK-CORE-006/GUIDE.md)、[第 2 轮实施记录](IMPLEMENTATION.md)。仅采用 M1 已承诺的最小骨架指标和 L2 尺度。

### 独立复测与证据

1. HEAD、分支及隔离边界已核验。旧 `Source/ Content/ Config/ Tools/` 已跟踪文件相对获批 M0 无差异，原 174 项代码未改；新增 8 个 Kernel 源文件、3 个测试文件。实际物理行数 Kernel 最长 **791 行**（`HKCombatKernel.cpp`，实施表所记 751 行偏低），全部 <800；测试最长 649 行。Core.Build.cs 仍仅依赖 Core。独立 `StaticGuard.bat` 扫描 221 个文件，`ERROR 0 / WARN 0 / INFO 38`，退出码 0。
2. `Tools/Scripts/BuildEditor.bat` 独立解析 UE 5.4.3 至 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，目标 HeroKillEditor Win64 Development，退出 0、Target is up to date；后续独立探针采用 Build.bat 相同目标及 `-NoUBTMakefiles` 确认重新编译、链接 HeroKillTests，工具链 MSVC 14.38.33145、Windows 10 SDK 10.0.19041.0，退出 0。
3. `Tools/Scripts/RunHeadlessTests.bat` 全量独立 [Run_20261223_135539_34201a/index.json](../../../AutomationReports/Run_20261223_135539_34201a/index.json)，发现 **182、182 成功、0 失败、0 警告、0 漏跑**，UE 和脚本退出 0。与 [M0 获批 174 项报告](../../../AutomationReports/Run_20261223_123423_d8ab59/index.json) 逐名对照，旧名差异 0，8 个 KP 名称全绿；探针移出前原 R1 临时测试未被发现。此报告验证的是正式测试集合。
4. 独立补充反例 `HeroKill.KernelPilot.ReviewR2Probe`，重新编译测试模块后以 `--filter StartsWith:HeroKill.KernelPilot` 执行试点组，真实 [Run_20261223_135845_6cc2d4/index.json](../../../AutomationReports/Run_20261223_135845_6cc2d4/index.json) 发现 **9、8 成功、1 失败、0 警告、0 漏跑**，UE 255、脚本 1。探针共 4 条失败断言：真实 B437 7 条自父轨迹、预算充足的救回应派发 AfterRecover 但未派、剩余预算 0 的救回仍发生 HP 写入、完整脚本把 Faulted 当成功。首次过窄的测试过滤未匹配用例，已通过上述扩大至 KP 组的真实报告完成复测。探针原始 [69 行源码](../../../AutomationReports/Run_20261223_135845_6cc2d4/HeroKillKernelPilotReviewR2Temp.cpp.txt) 已完整移出 `Source/` 并留证，SHA256 `033B964EFB7A93D9517569C076B0E352629BFD656E3BB091EC5369D5888BBBAE`。未更改送审业务代码或正式测试，后续重编退出 0；探针移出并重新链接后再次独立全量 [Run_20261223_135941_4dc7de/index.json](../../../AutomationReports/Run_20261223_135941_4dc7de/index.json) **182/182 通过、0 失败/警告/漏跑**，退出 0，174 旧名差异 0、临时探针不再被发现，StaticGuard 再查 0 错 0 警。
5. 同机独立全量报告所载 KP08（i7-9750H、Win10、UE Development Editor NullRHI，固定 200 次，含开局/操作/轨迹终态校验）完整概率命中 B437 **avg 0.0373 ms / P95 0.0385 ms / maxDepth 5 / peakBudget 8/256**；BaseMove **avg 0.0071 ms / P95 0.0107 ms**，旧批准 Battle 开局发牌 **avg 0.0059 ms / P95 0.0058 ms**。运行时对象净增 0，三流消耗 Shuffle/Skill/AI=0/1/0，50/200/500 次工作集峰值为 1600.1/1600.1/1600.1 MB。移出探针后的全量复跑再次取得 B437 avg 0.0376 ms / P95 0.0394 ms / maxDepth 5 / peakBudget 8/256，BaseMove avg 0.0058 ms，旧开局 avg 0.0056 ms，三流相同、对象净增 0、峰值工作集 1608.2/1608.2/1608.2 MB。绝对耗时、层深、预算数字均满足确认阈值。旧样本 2 席开局发牌，新样本 7 席开局加弃牌，两者工作量不同，仅能作为量级参考，不能证明等场景相对倍数。整进程峰值/对象净增的采样精度属当前隔离试点证据。
6. 实施记录已补 M1 约 1.5～2.0 有效人日的估算及 M2～M6 逐步 55～102 有效人日含返工余量，符合原规划口径。审核者未独立计量执行者实际投入。后续整改需据实累计、到 8 人日硬上限即止损。

### 原 7 项 P1 复核状态

| ID | 级别 | 状态 | 独立复审结论 |
| --- | --- | --- | --- |
| M1-R1-01 | P1 | RESOLVED | 普通模式锁 256，四类测试根操作及受限访问器按许可拒绝，弃牌要求本人手牌及存活，合法性预检在账本重置前；KP03/KP05 实测通过。 |
| M1-R1-02 | P1 | RESOLVED | KP01 改命中种子，实际承接实体 1、席 2 HP 3→4 后才进入第二弃，失掷与移除第三方、补 0 对照通过，Draw/Move/Heal 写点及子帧真实存在；生命救援的通用写点不足归 R1-03，轨迹因果归 R1-04。 |
| M1-R1-03 | P1 | OPEN | 根及同包多投影计费、初始致濒死扣血前预留已修复；救援实际写 HP 时仍绕过回复写点/预算，救回后的必要伤后窗缺额实测仍部分提交。 |
| M1-R1-04 | P1 | OPEN | 帧下标与父续点、物理父子弹栈校验、单包多投影结构已修复；规范轨迹仍出现自父和同 EventId 不一致的父身份，现有验证函数放行。 |
| M1-R1-05 | P1 | RESOLVED | 离区后即时重读及重签、重返新授权、空集关闭、交叉/错席/错种类拒绝和脱敏战报、支付真实执行前资格重验，KP05 与代码复查通过。 |
| M1-R1-06 | P1 | OPEN | KP02 真实拒绝采样重抽及重复确认、KP04 支付取消范围、KP06 终局冻结、KP08 三流和终态比较均已补齐；完整脚本遇 Faulted 仍报告 true，导致关键终态有效性可误判。 |
| M1-R1-07 | P1 | RESOLVED | 完整命中、固定 200 次、绝对耗时/深度/额度、对象净增与工作集采样、人日重估已具；按用户确认的 <5ms 绝对判据核销。旧样本负载差异详见证据边界，修完剩余阻断后同口径重测。 |

#### M1-R1-03（P1，OPEN）｜救援实回未经过统一生命写点，缺额仍先发生生命变更

**实测及源码**　[HKKernelWritePoints.cpp:249–265](../../../Source/HeroKillCore/Private/Kernel/HKKernelWritePoints.cpp#L249) 的 `DyingRescue` 直接调用 `ApplyResolutionHp(CurrentHp+1, true)`，不经过 [TryCommitHealAndEmitFacts:449](../../../Source/HeroKillCore/Private/Kernel/HKKernelWritePoints.cpp#L449)，无必需回复事实的预算预留或派发。[HKKernelVitalityAndExitFrames.cpp:103–132](../../../Source/HeroKillCore/Private/Kernel/HKKernelVitalityAndExitFrames.cpp#L103) 在脱险返回父伤害后才预留伤后窗口。

- 独立反例使用 7 席、回合归属席 2、目标席 0 初始 HP=1、席 5 伤害 1，席 2 确认救援，挂受限 `AfterRecover` 强制观察来源（ParamValue=0，无进一步生命写入）。正常预算 256 实测 HP 0→1，Outcome=InProgress、Used=3、RecoverObs=0，实际回复却无同一骨架已实现的回复事实。
- 同初态 MaxRootBudget=2，Damage 根及 Dying 帧各计 1，确认救援前预算剩余 0。实测 HP 0→1、Outcome=Faulted、Fault=BudgetExceeded、Used=2，救回写入发生后必需父伤后窗口无法生成。初次扣血缺一反例已修，救回这条真实写点仍不满足 M1 预留契约。
- **整改验收**　使救援实回复用或等价执行统一生命写点、保留负/零体力仍在濒死的状态语义，成功派发真实恢复事实。对本次救回后必需的子事实及非终局父收尾承载帧，在 HP 提交前预留或使用已留存的额度；预算不足时 HP 保持写入前值，故障封口保全诊断。复测正常、恰足/缺一、B81 多轮与 B83 终局冻结。无需提前接入正式求药牌面。

#### M1-R1-04（P1，OPEN）｜规范轨迹存在确定的自父环，校验器无法识别

**实测及源码**　真实 B437 命中路径的独立探针记录到 7 条 `EventId == ParentEventId != 0`，如 `r=1|p=2|e=2|tag=CardsMovedCommit`、`r=1|p=3|e=3|tag=DrawCards`、`r=1|p=5|e=5|tag=HealCommitted`，另有 `EffectExecuted/ProbRoll`。同一事件的正常 AskDiscard 与 CardsMovedCommit 也使用不同父身份。 [HKKernelWritePoints.cpp:337](../../../Source/HeroKillCore/Private/Kernel/HKKernelWritePoints.cpp#L337)、[L417](../../../Source/HeroKillCore/Private/Kernel/HKKernelWritePoints.cpp#L417)、[L483](../../../Source/HeroKillCore/Private/Kernel/HKKernelWritePoints.cpp#L483)、[L534](../../../Source/HeroKillCore/Private/Kernel/HKKernelWritePoints.cpp#L534) 等使用当前承载事件号同时填 Parent 和 Event，导致序列化的规范树有环。现有 [VerifyCanonicalTraceTreeClosure:215](../../../Source/HeroKillTests/Private/HeroKillKernelPilotTestHelper.h#L215) 先把当前 EventId 加入 SeenEventIds 再检查 Parent，天然放过自父；也未核对同事件多条记录的根/父一致。

**整改验收**　承载帧的业务记录始终取实际 Root/Parent/Event 三元组，独立子事实以真实事件身份记录并校验归属；同一事件多标签应共享不可变父身份。强化校验器拒绝自父、父链环路、同 EventId 不一致根父和跨根串接，验证根、父、子闭合与实际帧压弹相符。原帧下标及父续点改造保留；无需扩大到完整正式事件目录。

#### M1-R1-06（P1，OPEN）｜完整脚本忽略 Faulted 终态，关键断言仍可假绿

**实测及源码**　[RunScriptToCompletion:145](../../../Source/HeroKillTests/Private/HeroKillKernelPilotTestHelper.h#L145) 执行完输入后只检查开放请求及 FrameStack 是否为空，直接返回 true。故障封口恰好会清栈/撤销请求，[SealFault](../../../Source/HeroKillCore/Private/Kernel/HKKernelStatePools.cpp#L167)；因此上述 MaxRootBudget=2 救回反例得到 `FullScript=1`、`Outcome=3 (Faulted)`、`Fault=1 (BudgetExceeded)`。该调用者不能把故障空栈视作合法完成，KP08 的完整脚本和试点对照也依赖这条判定。

**整改验收**　完整脚本入口显式区分合法空栈完成、正确终局和 Faulted，并校验活跃上下文、无残留额度等必要收尾状态，故障应返回失败且给出诊断。期望故障用例仍能显式断言 Faulted 及原因。将真实预算缺额后的脚本误报反例纳入 KP06/KP07，保持 KP02/KP04/KP08 已补覆盖、旧 174 项断言不变。

### 证据边界、非阻塞备注与下一步

- 当前 3 个 P1 都是已采纳 M1 的统一写点、预算预留、真实因果与脚本全结清硬契约，独立反例有实测支持。已核销旧问题不重复打回。
- 性能绝对阈值通过，等负载相对性能比尚不可由不同席数、不同操作的采样直接推得；建议下一轮同步对齐可比基础操作，明确内存缩放循环每个样本合法成功。峰值工作集稳定只能说明当前采样粒度未观测到增长。整改后复测命中 B437 与现有完整门禁。
- M1 仍未经独立批准，M2 未启动。保持 5～8 有效人日硬上限，下一轮只整改 `M1-R1-03/04/06`，把新增反例并入正式对应 KP，临时探针源码及失败报告已有可追溯留证。若试点达上限仍未闭环，按 007 交用户 No-Go 止损评估；通过独审后仍须用户 Go 裁定。
- 本轮仅正式回写 REVIEW、STATUS，另为独立验证创建并移出了临时测试探针，保留报告及源码在忽略的 AutomationReports 下。生产代码和正式测试原样保留。M2～M6、正式牌/英雄/印、Shipping、实机按既定阶段交验。

历史审核见 [归档总索引](../INDEX.md) 与 [Step M1 第 1 轮](../2026-12-23_StepM1_第1轮最小骨架试点审核/INDEX.md)。
