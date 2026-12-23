# 独立审核记录（REVIEW）

## Step M0｜第 2 轮独立复审（`M0-R1-01` 归档相对链接整改｜Review Tier: `L1`）

- **日期／审核者**　2026-12-23／Antigravity（独立复审）
- **工作树／分支／送审基线**　`D:\TEmp\HeroKill-ArchitectureEval`／`codex/architecture-eval`／`b5e5d3805c3e684ae2baa880d3d44325e5c8c9f2`
- **结论**　`APPROVED`（`M0-R1-01` 已闭环；0 P0／0 P1／0 P2 阻断）
- **范围**　按 L1 尺度复核第 2 轮仅文档整改（`M0-R1-01` 相对链接修复）、历史快照保全及代码/工具/测试零改动边界。未修改任何业务代码、工具或测试，未启动 M1。

### 独立核对与实测

1. **相对链接全量实测**　独立以 UTF-8 解析 `PlanDocs/` 顶层 5 份文档、`PlanDocs/HK-CORE-007/` 全部 8 份可浏览定稿文档、`.claude/Plan.md`、`.claude/SessionBrief.md` 及 `CRDocs/{STATUS,IMPLEMENTATION,REVIEW,DEFERRED}.md` 中的仓库内本地相对链接（排除 `RESEARCH.md` 中 12 条指向本机外部参考仓的 `file:///D:/Soft/LanChat/ReceivedFiles/123/...` 绝对 URI），共核验 **255 条本地相对链接，0 处失效**：
   - [PROPOSAL.md](../PlanDocs/HK-CORE-007/PROPOSAL.md)：19/19 本地相对链接可达；
   - [REVIEW.md](../PlanDocs/HK-CORE-007/REVIEW.md)：18/18 本地相对链接可达；
   - [VALIDATION.md](../PlanDocs/HK-CORE-007/VALIDATION.md)：5/5 本地相对链接可达，L24 已改指实存的 [HeroKillArchitectureEvalTest.cpp.txt](../PlanDocs/HK-CORE-007/Round-01/HeroKillArchitectureEvalTest.cpp.txt)（18,133 字节）。
2. **正文与历史快照完整性**　逐行 `difflib` 比对定稿 `PROPOSAL.md`、`REVIEW.md`、`VALIDATION.md` 与 `Round-03/` 同名文件：三份定稿仅改动相对路径（分别为 19 处、17 处、1 处，共 37 处），正文结论、轮次、数据与证据一字未改；`Round-01/02/03` 全部历史快照文件完整留存。
3. **代码/工具/测试零改动与基线复用**　独立执行 `git diff --stat -- Source Content Config` 输出为空；`git diff -- Tools/Scripts/BuildPanelServer.py` 与第 1 轮已通过的 15 行 `drain_bounded_body` 修复完全一致，无新增改动；`Source/HeroKillTests/Private/HeroKillArchitectureEvalTest.cpp` 仍确认不存在；`git diff --check` 与 `git diff --cached --check` 退出码均 `0`（仅既有 LF/CRLF 提示）。因代码、工具与测试零变动，沿用第 1 轮独立实测证据：UE 5.4.3 编译门禁通过、无头回归 [Run_20261223_123423_d8ab59/index.json](../AutomationReports/Run_20261223_123423_d8ab59/index.json) **174/174 全绿**（`NameDiffCount=0`）、Python Host 50/50 与拒绝路径 20/20 通过、`StaticGuard` 210 文件 / 最长 993 行 / `ERROR 0 / WARN 0`。

### P0／P1／P2 问题及分项核销

| 编号 | 级别 | 状态 | 结论 |
| --- | --- | --- | --- |
| `M0-R1-01` | P1 | `RESOLVED` | 007 定稿 `PROPOSAL.md`、`REVIEW.md`、`VALIDATION.md` 全部 37 处失效相对链接已修正，仓库内 255 条本地相对链接实测 0 失效，正文与 `Round-01/02/03` 快照原样保全。 |
| 工具修复及原四项 Host 断言 | — | `RESOLVED` | 与第 1 轮已通过版一致，零改动，沿用第 1 轮独立实测通过证据。 |
| 原型移出、重编、逐名批准基线 | — | `RESOLVED` | 代码与测试零改动，原型仍不存在，沿用第 1 轮 174/174 全绿与静态/Git 门禁通过证据。 |

### 证据边界及下一步

- 本次 `APPROVED` 仅覆盖 **Step M0（`HK-CORE-007` 前置基线恢复短门禁）** 范围，不代表 M1 新内核（`Kernel/`）代码、正式牌/技能、UI、Shipping 或发行包已验收。
- 第 1 轮非阻塞备注仍有效：建议执行者在提交 M0 基线快照时同步刷新 `.claude/contexts/00-index.md`（对齐已采纳 85 验收点与 M1 顺序），随后在 `.claude/Plan.md` 勾销 M0 并正式启动 **M1 1 周最小骨架试点**。

---

## Step M0｜第 1 轮独立复审（`HK-CORE-007` 前置基线恢复短门禁｜Review Tier: `L1`）

- **日期／审核者**　2026-12-23／Codex
- **工作树／分支／送审基线**　`D:\TEmp\HeroKill-ArchitectureEval`／`codex/architecture-eval`／`b5e5d3805c3e684ae2baa880d3d44325e5c8c9f2`
- **结论**　`REJECTED`（1 项 P1 文档采纳归档阻断；工具修复、原型移出与 174 项基线均通过）
- **范围**　007 采纳归档、测试原型移出、`BuildPanelServer.py` 小修及基线复验。按 L1 尺度审核，未实施 M1，未修改生产代码、工具或任何已批准测试。

### 独立核对与实测

1. **实际差异**　读取 CRDocs 全套活动文件、正式 Plan 中 M0 门禁、007 采纳状态及第三轮终审约束。`git diff -- Source Content Config` 无差异，已批准 174 项测试代码原样保留；工具差异仅 [BuildPanelServer.py](../Tools/Scripts/BuildPanelServer.py#L222) 增加 15 行。原 `HeroKillArchitectureEvalTest.cpp` 不在 `Source/HeroKillTests/Private/`，归档 [HeroKillArchitectureEvalTest.cpp.txt](../PlanDocs/HK-CORE-007/Round-01/HeroKillArchitectureEvalTest.cpp.txt) 存在，包含原三项测试名称。
2. **工具修复判定**　新增 `drain_bounded_body` 只在早期 Host、路径和令牌拒绝分支调用，读取有效 `Content-Length` 且 `0 < length <= 4096` 的已发送请求体，再回 403/404。原合法请求的 Host、X-Panel-Token、白名单、4096 字节限制、任务执行入口和状态码均保留。旧错误在执行者移出原型后的 [120059 报告](../AutomationReports/Run_20261223_120059_f273f4/index.json) 可复核，唯一失败仍为 Host 校验。针对带小请求体的早期拒绝连接关闭竞态，此修复简单且符合正常面板路径。TCP RST 的具体操作系统时序属于根因分析，本轮未做抓包，不将其写作独立抓包证据。
3. **独立 Python 端口测试**　使用当前 `BuildPanelServer.py`，AST 语法解析通过。以 `ThreadingHTTPServer(('127.0.0.1', 0), BuildPanelHandler)` 在随机回环端口运行，用实际 HTTPConnection 客户端按原测试逐项发送带 Host 头的请求，50 轮均得到 `200/200/403/403`，`HOST_STRESS_PASS 50/50`，无 10053。另以真实处理器重复验证错路径、错误令牌、未知白名单任务 20 轮，`POST_REJECTION_PASS 20/20`，响应 `404/403/400`。以仅替换 `start_action` 的记录桩验证合法请求产生一次原样载荷调用与 202 响应（`POST_ACCEPT_MOCK_PASS`）；此为路由级测试，未在桩测试中启动真实构建任务。
4. **独立 UE 编译门禁**　运行 `Tools/Scripts/BuildEditor.bat`，UE 5.4.3 解析到 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，目标 `HeroKillEditor Win64 Development`，UBT `Target is up to date`，退出码 0、执行 1.85 秒，未声称本轮重新链接。执行者的原型移出后重编证据与本轮真实测试发现结果一致。
5. **独立完整无头回归**　`Tools/Scripts/RunHeadlessTests.bat` 退出码 0，真实 [Run_20261223_123423_d8ab59/index.json](../AutomationReports/Run_20261223_123423_d8ab59/index.json) 发现 **174、通过 174、失败 0、警告 0、未运行 0**。逐名与 R3 已复跑报告 [115125](../AutomationReports/Run_20261223_115125_e11301/index.json) 排除原三项原型后的 174 名对比，`NameDiffCount=0`，当前无 `HeroKill.ArchitectureEval.*` 残留。`HeroKill.S19B.Tools.BuildPanelLocalHostGuard`、`HeroKill.S19B.Fuzz.RandomActionsInvariant` 均成功。另独立读取执行者 [120221](../AutomationReports/Run_20261223_120221_63e340/index.json) 与 [120247](../AutomationReports/Run_20261223_120247_4b3584/index.json) 两份报告，均 174/174、0 错/警/漏跑，名字集合一致。
6. **静态与 Git 门禁**　`Tools/Scripts/StaticGuard.bat` 扫描 210 手写文件、最长 993 行、`ERROR 0 / WARN 0 / INFO 38`，退出码 0；`git diff --check` 和 `git diff --cached --check` 无错误（已有 LF/CRLF 转换提示）。未跟踪路径限 007 文档/归档，未见构建产物混入待提交目录。
7. **采纳材料完整性**　[007 STATUS](../PlanDocs/HK-CORE-007/STATUS.md) 为 `ADOPTED`、[PlanDocs STATUS](../PlanDocs/STATUS.md) 为 `IDLE`，[DECISIONS](../PlanDocs/DECISIONS.md) 增加 007 决定及终审调整与 M1 阈值。确有 Round-01/02/03 归档，最终提案及终审正文与 Round-03 对应文件 SHA256 一致。正式 Plan 更新为 85 验收点（32 完成、53 待执行），M0 未提前划为通过。独立将 [174 项迁移台账](../PlanDocs/HK-CORE-007/TEST_MIGRATION_REGISTER.md) 的每个 `fullTestPath` 对照批准报告，174 行、174 唯一名、差异 0，原 732 行验收承接及 M1 Go 决策仍在。第三轮归档入口、正式 Plan 与采纳决定的直接入口可达，最终提案/审核内部引用存在以下实际问题。

### P0／P1／P2 问题及分项核销

| 编号 | 级别 | 状态 | 结论 |
| --- | --- | --- | --- |
| `M0-R1-01` | P1 | `OPEN` | 007 最终提案及终审稿移动后未校正内部相对链接，采纳归档联查失败。 |
| 工具修复及原四项 Host 断言 | — | `RESOLVED` | 独立实测通过，常规正常、拒绝路径均返回预期状态码，未削弱白名单及合法请求流程。 |
| 原型移出、重编、逐名批准基线 | — | `RESOLVED` | 独立 174/174 全绿，无原型发现，无旧测试代码改动，静态及 Git 门禁通过。 |

#### `M0-R1-01`（P1）｜007 采纳归档后最终文档相对链接不可达

**依据与影响**　[PlanDocs/README.md:75](../PlanDocs/README.md#L75) 明确规定采纳后归档各轮、最终提案、对应审核和收口状态，并核对链接后恢复 `IDLE`。本步送审范围明确包含 007 采纳归档。实际在用户经 `DECISIONS` 或 007 `STATUS` 打开最终提案/终审后，正文内大量正常参考链接失效，无法从定稿按引用访问试点设计、源码研究、需求及细化验收和前轮审核。属于本步归档交付的明确契约，故按 L1 判 P1，不涉及扩大工具安全标准。

**实测**　按每份 Markdown 所在目录解析相对本地文件链接（剔除网址与 `#` 锚点），实际 [PROPOSAL.md](../PlanDocs/HK-CORE-007/PROPOSAL.md) 19 个本地链接全部无法解析，[REVIEW.md](../PlanDocs/HK-CORE-007/REVIEW.md) 18 个本地链接中 17 个无法解析，[VALIDATION.md](../PlanDocs/HK-CORE-007/VALIDATION.md) 另有 1 个链接指向已移出的原型源文件。`STATUS.md` 11 个本地链接、顶层 PlanDocs 状态和 DECISIONS 的本地链接均可达，正文及归档文件实际存在。因原文来自顶层 `PlanDocs/`，相对路径移动后语义变了。示例包括：

- `HK-CORE-007/KERNEL_DESIGN.md` 在 007 最终提案目录下多嵌套一级，实际应为 `KERNEL_DESIGN.md`；`HK-CORE-007/Round-02/REVIEW.md` 应为 `Round-02/REVIEW.md`。
- `../.claude/Rules.md`、`../Source/HeroKillTests/Private/...`、`../AutomationReports/...` 在 007 终审文档所在目录下少回退一级，应该指向上两级的项目根。`DECISIONS.md` 应指向父目录，006 相对链接同理。
- `VALIDATION.md` 的 `../../Source/HeroKillTests/Private/HeroKillArchitectureEvalTest.cpp` 应改指保存完整原型的 `Round-01/HeroKillArchitectureEvalTest.cpp.txt`，确保原型移出后仍能追溯依据及测试源码。

**最小整改**　纠正 007 最终定稿可浏览文件内的本地相对链接并实际核验存在性，确保采纳状态、定稿、终审、设计、验证、三轮归档及原型均可联查。历史轮次原始快照如要求字节原样保全，可通过定位正确的归档索引说明原始链接上下文或另建可浏览导航，保留原结论、轮次、证据内容与文件本身。仅处理文档引用路径，无需修改 M0 工具修复、正式方案规则、旧测试或业务代码。整改后重点复核链接与 Git 差异；若仅改引用且代码/测试保持一致，现有独立 174/174 报告继续作为基线证据。

### 非阻塞备注（L1）

- `drain_bounded_body` 限制读取字节数，客户端故意发送不完整 body 时仍可能等待读完。此服务仅监听本机回环、完整正常浏览器 POST 已实测，极端不完整或流式请求不属于本步 L1 门禁，不据此打回。未做恶意并发或公网攻击测试。
- `.claude/contexts/00-index.md` 仍记原 90 个验收点及 28C-01 当前焦点。建议在 M0 收口计划勾销、提交快照时同步刷新模块索引，使其与已采纳 85 点和 M1 顺序一致；当前正式 Plan/SessionBrief 与采纳状态已更新。
- 迁移台账的名字全集已核对。`S28B.Review.PindianLeakDyingOrder` 等跨观察者/生命业务的首次完整核销应按 007-R3-01 的「全部前提具备」执行。M4 可验证生命链，M5 补齐脱敏断言后才登记整项完整核销；不得以阶段标签提前代替实际验收。此为后续实施口径，不阻塞 M0 工具基线。

### 证据边界及下一步

当前 **0 P0／1 P1／0 P2 阻断**。M0 的业务基线与工具修复验证闭合，归档引用仍有 37 处实测不可达。将任务交执行者完成 `M0-R1-01` 仅文档整改后重新送审。M0 完整通过、收口提交之前，保持 M1 未启动。无新 `Kernel/` 内核代码或任何正式牌/技能、UI、Shipping 或发行测试的验收结论。原 Step 28C-01 和 Step 29 保全候选本轮未作变更。

历史审核见 [归档总索引](archive/INDEX.md) 与 [Step 28B 第 7～9 轮](archive/2026-12-21_Step28B_第7至9轮整改与终审通过审核/INDEX.md)。
