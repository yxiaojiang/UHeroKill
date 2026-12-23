# 当前任务 — Step M2（HK-CORE-007 13 族目录、强类型模型、监听注册、中立能力查询与 05 受控骨架）

- **审查状态**　`APPROVED`
- **Review Tier**　`L2`
- **日期／分支**　2026-12-23／`codex/architecture-eval`（工作目录 `D:\TEmp\HeroKill`，基线提交 `496fcf7`）
- **当前负责人**　执行者（采纳终审结论、提交 Step M2 并刷新项目记忆）
- **第 3 轮独立 L2 终审结论**　**`APPROVED`**（`0 P0 / 0 P1 / 0 单列 P2`）。第 2 轮剩余 3 项 P1（`M2-R1-03`、`M2-R1-04`、`M2-R1-05`）经源码逐行审查与新内核贯通用例复核全部核销为 **`RESOLVED`**（第 1 轮全部 8 项 P1 `M2-R1-01`～`08` 均已闭环）：
  - `M2-R1-03`（`RESOLVED`）：`TryRegisterInternal` / `TryReplaceAnchorInternal` 补齐 `Existing.Spec.SameNamePolicy` 双边校验（`Reject` 优先、策略冲突拒绝且换槽失败零副作用）；主收集与独立全扫均将死亡专属快照精确锚定至 `AffectedSeat == OwnerSeat && CommitSeq == DeathSnapshotCommitSeq`；`03.04`/`03.07`/`03.13` 完成策略防绕过、他人死亡不误匹配及 `FHKAtomicKernel` 死亡专属执行 1 次不复发、同包中途 `TestOnly_RegisterMidMatchSource` 不追认、`LimitPerTurn=1` 限次拦截贯通实测。
  - `M2-R1-04`（`RESOLVED`）：`FHKWindowScheduler` 新增携带 `IsExecutableFn` 谓词的 `NeedsOwnerOrderChoice` / `TryApplyOwnerOrderChoice` 重载，`StepAtomicWindow` 与 `SubmitDecision` 共用 `RecheckCandidateRealtime` 过滤暂缺费用项并保留 `Pending` 待补足重验；`04.05`/`04.06`/`04.07` 完成 `FHKAtomicKernel` 同级 1 可付 + 1 暂缺不误弹选序、挂起补牌重验执行、2 可付 + 1 暂缺过滤选序、中途条件失效/死亡跳过零扣费零额度、技能内主/追加段放弃跳过贯通实测。
  - `M2-R1-05`（`RESOLVED`）：`05.06` 在非空活栈（`FrameStackDepth == 2`、`OpenRequestFrameKind == SkillTrigger`）上经 `TryDeliverChildResult` 真实命中并实测重复交付已消费子号、错父号（`999999`）与非栈顶根帧（`1`）均被拒且诊断非空，合法恢复后父子各段恰执行 1 次无重复推进。
- **第 3 轮五项硬门禁独立实测**　`StaticGuard.bat` 退出码 `0`（243 文件，最长 993 行，`ERROR 0 / WARN 0 / INFO 38`，`Kernel/` 21 文件按 UTF-8 精确统计全部 `< 800` 行，最长 `HKSourceRegistry.cpp` 792 行）；UE 5.4.3 `BuildEditor.bat` 退出码 `0`（`Target is up to date`，0 错 0 警）；`RunHeadlessTests.bat` 退出码 `0`，[**独立终审报告 265/265 全绿**](../AutomationReports/Run_20261223_163434_70b2bb/index.json)（182 项 M1 基线缺 0、新增 83、与执行者报告 `Run_20261223_162445_daf81e` 及第 2 轮独立报告 `Run_20261223_161102_a8dbc5` 双向差异均为 0，0 失败/漏跑/警告，含 S19B Fuzz）；`git diff --check` 与 `git diff --cached --check` 均为 `0`，22 个未跟踪文件行尾空白 `0` 命中，`HeroKillBattle.h` 与 174 旧测试零改动。
- **未验证与跨阶段承接边界（已同步登记 [`DEFERRED.md`](DEFERRED.md)）**　依 `007-R3-01` 严禁以受控事实冲抵真实业务：① `M2-D01` `S11.Intent/Outcome`（真实出牌结算区、轮限/双空）由 **M3** 首次完整核销；② `M2-D02` `S19A.R4/R5`（真实杀/锦囊白名单逗号/引号/嵌入 `U+0000` 诊断边界）由 **M4** 首次完整核销；③ `M2-D03` `05.16/18/22/23` 真实业务帧由 **M4/M5** 复验；④ `M2-D04` `S26/S27` 真实概率/四象限与跨层持久化由 **M5/M6** 复验；⑤ `M2-D05` `05.26` Shipping 独立打包剔除注入由 **Step 39** 核销。上述 174 原测试均零改动且全绿。
- **下一步**　执行者采纳 Step M2 终审结论，做 Step M2 独立 Git 提交，刷新 `.claude/SessionBrief.md`、`.claude/Plan.md` 与相关 `contexts`，并在启动 Step M3 前将本步 3 轮 `CRDocs` 完整归档至 `CRDocs/archive/`。

## 本任务轮次索引

| 轮次 | 日期 | 状态 | 实施记录 | 审核记录 |
| --- | --- | --- | --- | --- |
| 第 3 轮 | 2026-12-23 | `APPROVED` | [`IMPLEMENTATION.md`](IMPLEMENTATION.md#第-3-轮step-m2-整改针对第-2-轮剩余-m2-r1-030405review-tier-l2) | [第 3 轮 L2 独审](REVIEW.md#第-3-轮step-m2hk-core-007review-tier-l2) · 3 RESOLVED / 0 OPEN（终审通过） |
| 第 2 轮 | 2026-12-23 | `REJECTED` | [`IMPLEMENTATION.md`](IMPLEMENTATION.md#第-2-轮step-m2-整改针对第-1-轮-m2-r1-0108review-tier-l2) | [第 2 轮 L2 独审](REVIEW.md#第-2-轮step-m2hk-core-007review-tier-l2) · 5 RESOLVED / 3 P1 OPEN |
| 第 1 轮 | 2026-12-23 | `REJECTED` | [`IMPLEMENTATION.md`](IMPLEMENTATION.md#第-1-轮step-m2hk-core-007review-tier-l2) | [第 1 轮 L2 独审](REVIEW.md#第-1-轮step-m2hk-core-007review-tier-l2) · 8 P1 OPEN |

## 最近归档

| 任务 | 日期 | Review Tier | 结论 | 入口 |
| --- | --- | --- | --- | --- |
| Step M1 第 2～4 轮 | 2026-12-23 | `L2` | `APPROVED` | [`INDEX.md`](archive/2026-12-23_StepM1_第2至4轮整改与终审通过审核/INDEX.md) |
| Step M1 第 1 轮 | 2026-12-23 | `L2` | `REJECTED` | [`INDEX.md`](archive/2026-12-23_StepM1_第1轮最小骨架试点审核/INDEX.md) |
| Step M0 第 1～2 轮 | 2026-12-23 | `L1` | `APPROVED` | [`INDEX.md`](archive/2026-12-23_StepM0_HK-CORE-007前置基线恢复与采纳归档/INDEX.md) |

> 更早轮次见 [`archive/INDEX.md`](archive/INDEX.md)。
