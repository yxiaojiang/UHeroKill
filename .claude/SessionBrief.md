# SessionBrief — HeroKill

2026-12-25 `HK-CORE-008` 第一段（判定返回保护、A1、A5、S2 拆分、B5、A3、A2 及雷伤归属、A4）已通过第 2 轮独立 L2 复审（`APPROVED`，`008-R1-01`～`03` 全核销），并已完整归档至 [`CRDocs/archive/2026-12-25_HK-CORE-008_第一段A1至A5与B5第1至2轮整改与终审通过审核/`](../CRDocs/archive/2026-12-25_HK-CORE-008_第一段A1至A5与B5第1至2轮整改与终审通过审核/INDEX.md)。`PlanDocs` 为 `IDLE`，`CRDocs` 已重置 `IDLE` 准备启动第二段。工作目录 `D:\TEmp\HeroKill`，分支 `codex/architecture-eval`。保全原 28C-01 候选和 Step 29 工作树。

## 已验收基线

- [正式计划](Plan.md)九阶段 85 点，37 已完成、48 待执行（M5～M6、005 的 39 步、33～39）。沿用 007 路线 B-Clean，保留 174 项批准测试名及有效断言、006 的 159 行和 005 的 573 行。已通过 28B、M0～M4、M1～M4 跨阶段加固（`37d3cdf`，376/376）及 **HK-CORE-008 第一段**（`6edabc0`，独立全量 [HK008_R2Review/index.json](../AutomationReports/HK008_R2Review/index.json) **390/390**，含 376 基线、14 项新增及 `S19B.Fuzz`，`StaticGuard` 零错零警）。
- 第一段落地成果：判定帧输出与子窗回执隔离（覆盖自动与挂起监听）、A1 唯一写点延时绑定原子迁移与整批同名禁重、A5 拼点双席预检与可答性、S2 拆分 `HKStrikeResolve.cpp` / `HKTrickResolve.cpp`、B5 借刀双重锁定及公开信息省问与联合预留、A3 六阶段 T07 续点及真实原因、A2 画地排程与雷伤独立归属及非终局 J10 收尾、A4 按目标项隔离防御与命中进度。旧 `HeroKillBattle.h` 及 174 项旧测试零改动。

## 当前任务与下一步

1. **立即启动 HK-CORE-008 第二段**，按[第 3 轮定稿](../PlanDocs/HK-CORE-008/PROPOSAL.md)及[补充说明](../PlanDocs/HK-CORE-008/SUPPLEMENT.md)（措辞有出入时以补充说明为准）依次完成：
   - **A6 权限收口与正向夹具迁移**：区分玩家意图、规则内部命令与受限测试构造；按 S4 直接复用 `FHKSourceRegistry` 来源实例号与世代校验持有席、用途、牌种与机会（跨用途/跨席/过期/重放拒绝）；决斗首次及换边按对手能力重算欠杀数；按[基线迁移表](../CRDocs/HK-CORE-008-Baseline.md)迁移 5 处已知夹具冲突并保留原断言。
   - **B1/B2 鸩杀射程与普通救援阵营**：开问与提交共用资格，鸩杀仅限射程内其他人且仅原生实体药；普通救援仅限自救或友救，敌方伪普通药拒绝并保留原问，合法毒杀截断谪仙并保留伤源。
   - **A7 监听动作白名单**：开局与 `TestOnly_AddListener` 共用白名单，注册及执行前拒绝未支持动作与 `None`，纯确认夹具显式迁移为 `SuspendConfirmOnly`。
2. 保留全部既有断言，复跑五项门禁（全中文注释、`StaticGuard` 零错零警、UE 5.4.3 编译、无头全量含 `S19B.Fuzz`、`git diff --check`），单独提交并回写 `CRDocs/IMPLEMENTATION.md` 与 `CRDocs/STATUS.md` 交独立 L2 审核。通过后仍停下待用户启动 M5。

## 后续分界

M5 接五类来源、替代和修正、拼点共同结算、四象限、有效花色、观察者脱敏及概率统计，核销 [M2-D03 及 D04 运行期部分](../CRDocs/DEFERRED.md)。M6 统一状态、全量等价及压力复验和 D04 持久化通过后切流拆旧，再全量独审。接续 29A～32K 和 33～39，29D 正式复跑 13 行，Step 39 核销 D05。

[模块入口](contexts/00-index.md) · [稳定契约](ProjectMemory.md) · [采纳决定](../PlanDocs/DECISIONS.md#hk-core-008) · [迁移台账](../PlanDocs/HK-CORE-007/TEST_MIGRATION_REGISTER.md)
