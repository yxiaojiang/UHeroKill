# 独立审核记录（REVIEW）

> 本文件仅保留当前任务最近 3 轮独立审核/整改交接，最新在前。超过 3 轮前须先归档最旧轮次至 [`archive/INDEX.md`](../INDEX.md)。

## 第 3 轮独立审核 · Step 01（2026-12-13）

- **结论**　`APPROVED`，审核等级 `L1`。`S01-01`（P1）为 `RESOLVED`，无新增问题。`S01-02` 沿用第 2 轮的 `RESOLVED` 结论。
- **审核者与基线**　Codex（Reviewer），`main` / `e51ecf9` 加送审工作区。由实际批处理入口复验 [第 3 轮整改](IMPLEMENTATION.md)。

### S01-01 · P1 · RESOLVED · Git 门禁完整扫描未跟踪路径并保护真实索引

[Ue5Tool.py](../../../Tools/Scripts/Ue5Tool.py) 的 `cmd_git_check` 用 `git rev-parse --git-path index` 定位已有索引，复制至临时目录，并在后续 Git 子进程使用 `GIT_INDEX_FILE` 和 `GIT_OPTIONAL_LOCKS=0`。未跟踪路径由 `git ls-files -z --others --exclude-standard` 按 NUL 拆分，保留中文和空格。检查将正常的差异退出码 `1` 与空白诊断、读取错误区分，并传播索引定位、差异检查、枚举或状态查询的失败。

在 Windows Git 2.54.0 与 Python 3.13.14 下，通过实际入口 `Tools/Scripts/GitDiffCheck.bat` 独立复验。

| 用例 | 结果 |
| --- | --- |
| 中文、空格、中文加空格的干净未跟踪文件 | 同一夹具覆盖三类路径，退出 `0`。 |
| 三类文件名分别包含行尾空格和文件尾空行 | 每次均定位到实际文件及两处诊断，均退出 `3`。 |
| 未跟踪文件被 Windows 独占锁阻止读取 | `ls-files -z` 仍枚举到文件。门禁报告无法读取并退出 `1`，解锁后退出 `0`。 |
| 非 Git 目录、损坏索引分别触发定位和枚举失败 | 均退出 `128`，均有对应诊断。 |
| 干净的已跟踪文件仅修改 mtime，使索引 stat 缓存过期 | 门禁退出 `0`。真实索引 SHA-256 和 `mtime_ns` 前后完全一致。随后在同一夹具直接执行原生 `git diff --check`，索引 SHA-256 改变，验证过期缓存确实触发刷新。 |
| 工作区和暂存区各自出现已跟踪文件空白违规 | 对应检查分别退出 `2`，原索引 SHA-256 和 `mtime_ns` 均不变。新建无索引仓库运行干净检查后也没有生成索引。 |

[独立复验汇总](../../../AutomationReports/Reviewer_S01_R3_ovjsh_b4/GitReviewSummary.json) · [锁定文件诊断](../../../AutomationReports/Reviewer_S01_R3_ovjsh_b4/UnreadableUntrackedFile.log) · [枚举失败诊断](../../../AutomationReports/Reviewer_S01_R3_ovjsh_b4/InvalidIndexEnumerationError.log)

### 全量差异和停止点

- **提交差异**　从 HEAD 初始化临时索引，使用独立对象目录，按路径纳入 8 个已修改文件和 22 个未跟踪文件。核对暂存差异与全部 30 个拟提交文件一致，`git diff --check` 与 `git diff --cached --check` 均退出 `0`，生成物未混入。直接在真实工作区运行批处理也退出 `0`，真实索引 SHA-256 和 `mtime_ns` 保持一致，暂存差异为空，HEAD 未移动。[全量清单与退出码](../../../AutomationReports/Reviewer_S01_R3_ovjsh_b4/GitReviewSummary.json)
- **回归证据**　两份 Python 脚本通过语法检查，`Ue5Tool.py` 为 445 行。本轮复核 Git 门禁，Editor 编译、实际链接和两次无头测试沿用第 2 轮独立实测。复查了两份报告和完成日志，并确认当前三份配置 SHA-256 与第 2 轮一致。
- **停止点**　只回写审核记录及状态。Step 01 仍待用户验收和核销，Step 02 仍未勾选，送审差异无 Step 02 实现，未暂存或提交。[详细计划](../../../.claude/Plan.md) · [当前状态](STATUS.md)

---

## 第 2 轮独立审核 · Step 01（2026-12-13）

- **结论**　`REJECTED`，审核等级 `L1`。P0 0 项，P1 `S01-01` 继续 `OPEN`，P2 `S01-02` 为 `RESOLVED`。送审配置、30 个文件的 Git 双检、全量编译及两次无头测试均通过。交付的 Git 门禁脚本仍会漏检中文文件名，并会在默认运行时刷新索引。
- **审核者与基线**　Codex（Reviewer），`main` / `e51ecf9` 加送审工作区。按 [Step 01 五项门禁](../../../.claude/Plan.md)和[第 2 轮整改记录](IMPLEMENTATION.md)复核。

### S01-01 · P1 · OPEN · Git 门禁仍存在漏检和索引写入

- **配置复验通过**　[HeroKill.uproject](../../../HeroKill.uproject) 显式设置 `AndroidFileServer.Enabled=false`。核准范围仅含 [DefaultEngine.ini](../../../Config/DefaultEngine.ini)、[DefaultGame.ini](../../../Config/DefaultGame.ini)、[DefaultInput.ini](../../../Config/DefaultInput.ini)。逐份检查均无 `SecurityToken`、AndroidFileServer 设置段和文件尾空行，均保留末尾换行。隔离副本在编译后及每次无头测试后三份配置 SHA-256 与原工作区初始值完全一致，`Config/` 文件清单保持 3 项。[配置哈希](../../../AutomationReports/Reviewer_S01_R2_wqix97yj/ConfigHashes.json)
- **提交差异复验通过**　从 HEAD 初始化临时索引及独立对象目录，按路径纳入 8 个已修改文件和 22 个未跟踪文件，核对暂存差异恰为全部 30 个拟提交文件。`git diff --check` 与 `git diff --cached --check` 均退出 `0`。生成物忽略规则命中，临时索引中无已跟踪的忽略项。[文件清单和退出码](../../../AutomationReports/Reviewer_S01_R2_wqix97yj/GitReviewSummary.json)
- **门禁漏检**　[Ue5Tool.py](../../../Tools/Scripts/Ue5Tool.py) 的 `cmd_git_check` 在第 294–309 行按行解析 `git ls-files` 的默认输出。用 Windows Git 2.54.0 在隔离仓库运行 `GitDiffCheck.bat`，带尾空格和文件尾空行的 `review-中文.txt` 被 Git 转义引号包裹，`git diff --no-index --check` 错把转义结果当路径并报 `Could not access`、返回 `1`，脚本仍报告通过并退出 `0`。直接将实际路径交给 Git 会报告两条空白错误并返回 `3`。含空格的 ASCII 文件作对照，正常文件返回 `0`，含相同空白错误的文件使脚本返回 `3`。[中文文件名复现](../../../AutomationReports/Reviewer_S01_R2_wqix97yj/GitLocalizedWhitespace.log) · [Git 直接对照](../../../AutomationReports/Reviewer_S01_R2_wqix97yj/GitFixtureDetails.log)
- **默认运行有副作用**　在隔离仓库只改一个干净已跟踪文件的 mtime，使缓存的 stat 信息过期，运行原版 `GitDiffCheck.bat` 后索引 SHA-256 发生变化，文件内容及空的暂存差异保持一致。分别在新夹具中单跑 `git diff --check` 和 `git status --short`，两者均可刷新索引。真实工作区复验给 Git 子进程设置 `GIT_OPTIONAL_LOCKS=0`，该次检查退出 `0`，实际索引 SHA-256 和 mtime 均保持一致。[隔离索引复现](../../../AutomationReports/Reviewer_S01_R2_wqix97yj/GitIndexRefreshVerified.log)

**判级与最小整改**　中文文件名属于正常开发路径，把未读到的文件报告为门禁通过违反全覆盖验收，默认索引写入也违反只读要求。沿用 Git 门禁问题 `S01-01`。请按 NUL 分隔读取未跟踪路径，正确传播枚举或读取失败，并在该门禁的 Git 子进程中禁用可选索引写入。复跑中文文件名、空白违规和过期索引元数据夹具，再用临时索引覆盖送审差异。

### S01-02 · P2 · RESOLVED · 实际链接日志替换字符为 0

[Ue5Tool.py](../../../Tools/Scripts/Ue5Tool.py) 的 `cmd_build` 只向编译子进程传入 `VSLANG=1033`。审核从父环境移除 `VSLANG` 后，通过隔离副本的 `BuildEditor.bat` 全量编译，实际链接 `UnrealEditor-HeroKillCore.dll`、`UnrealEditor-HeroKillTests.dll`、`UnrealEditor-HeroKill.dll`。三份 DLL 均生成，编译输出和本次 UBT 日志的 `U+FFFD` 分别为 `0` 和 `0`，链接器输出英文。未跟踪文件扫描的独立复验见 `S01-01`。[完整编译输出](../../../AutomationReports/Reviewer_S01_R2_wqix97yj/BuildEditor.log) · [本次 UBT 日志](../../../AutomationReports/Reviewer_S01_R2_wqix97yj/UnrealBuildTool.log)

### 五项门禁与停止点

| 门禁 | 第 2 轮独立复核 |
| --- | --- |
| 中文注释 | 通过。检查 20 个手写源码与脚本，两份 Python 脚本语法检查通过，四个批处理为 UTF-8 无 BOM、CRLF。 |
| 单文件行数 | 通过。最大为 `Ue5Tool.py` 的 360 行，未触发 1000/1500 行限制。 |
| `Build.bat` | 通过。通过注册表定位 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS2022 14.38.33145（MSVC 14.38.33130）、Windows SDK 10.0.19041.0。HeroKillEditor 构建完成 12/12 个动作，0 错误、0 编译警告，退出 `0`。 |
| 双次无头自动化 | 通过。每次独立启动 `UnrealEditor-Cmd -NullRHI`，写入全新报告目录。各发现 1 个 `HeroKill.S01.CoreLoads`，成功 / 带警告成功 / 失败 / 未跑 / 进行中均为 `1 / 0 / 0 / 0 / 0`，均记录 `TEST COMPLETE`、退出 `0`。[第 1 次报告](../../../AutomationReports/Reviewer_S01_R2_wqix97yj/Headless1/index.json) · [第 2 次报告](../../../AutomationReports/Reviewer_S01_R2_wqix97yj/Headless2/index.json) |
| Git 洁净和代码审核 | 送审文件双检与生成物检查通过。构建面板回环实测首页 200、未知任务 400、错误令牌 403，Git 任务在审核用只读环境返回 `0`。脚本默认运行的未跟踪文件覆盖和只读要求仍未通过，见 `S01-01`。 |

**停止点**　真实暂存区仍为空，索引指纹与 HEAD 保持一致。Step 01 和 Step 02 在计划中仍未勾选，送审差异无 Step 02 实现。仅回写本记录与 [STATUS.md](STATUS.md)。GUI 编辑器和客户端打包沿用后续验收范围。

---

## 第 1 轮独立审核 · Step 01（2026-12-13）

- **结论**　`REJECTED`，审核等级 `L1`，P0 0 项、P1 1 项、P2 1 项。仅 `S01-01` 阻塞。Editor 编译和两次无头测试均通过。
- **审核者与基线**　Codex（Reviewer），`main` / `e51ecf9` 加送审工作区。对照 [Step 01 与五项门禁](../../../.claude/Plan.md)、[实施记录](IMPLEMENTATION.md)和 [L1 规则](../../README.md)。本轮为首次独立审核，无需归档。

### S01-01 · P1 · OPEN · 新增工程配置纳入提交后，Git 门禁失败

送审时 `git status --short --branch -uall` 显示 7 个已修改文件、22 个未跟踪文件，真实暂存区为空。直接运行 `git diff --check` 和 `git diff --cached --check` 均返回 0，未覆盖新增文件。用临时索引和独立对象目录从 HEAD 读取基线，纳入送审的 29 个文件后，`git diff --cached --check` 返回 **2**。

| 路径 | Git 诊断 | 复核 |
| --- | --- | --- |
| [Config/DefaultEngine.ini](../../../Config/DefaultEngine.ini) 第 26 行 | `new blank line at EOF` | Step 01 明确要求的配置，即使不提交 DefaultInput.ini 也会失败 |
| [Config/DefaultInput.ini](../../../Config/DefaultInput.ini) 第 86 行 | `new blank line at EOF` | 未列入执行记录，最小配置首次无头启动可复现生成 |

两文件也可分别用 `git diff --no-index --check -- NUL Config/DefaultEngine.ini` 和 `git diff --no-index --check -- NUL Config/DefaultInput.ini` 只读复现。隔离副本首次运行还会将 AndroidFileServer 设置及本机生成的 SecurityToken 写入 DefaultEngine.ini。该行为与普通构建缓存分开核对，提交前须甄别配置，避免顺带提交本机令牌。

**判级与最小整改**　[计划](../../../.claude/Plan.md)明确要求完整交付差异通过两项 Git 检查。当前必交配置有可复现的非零结果，属于 L1 明确契约未达标。核实需要纳入的配置，移除多余文件尾空行，保留正常末尾换行。勿整体忽略 Config 或关闭空白检查。隔离副本保留配置内容、仅规范文件末尾后再跑无头测试，三个 ini 均未再次变化。整改后用真实或临时索引覆盖全部拟提交文件，提交两条检查的退出码和文件清单，确认复跑后无意外新增配置。无需提前提交。

### S01-02 · P2 · OPEN · 完整链接时面板仍有中文乱码（非阻塞）

增量构建显示 `Target is up to date`，无法验证链接消息。无 Binaries、Intermediate 的隔离副本经面板执行 `ue-build`，12 个动作全部完成，但 6 行链接器消息共含 72 个 Unicode 替换字符。引擎 `Engine/Programs/UnrealBuildTool/Log-backup-2026.12.13-06.01.31.txt` 内也有相同的 72 个替换字符，损失已发生在面板解码前。中文任务名、路径错误、Git 与无头日志可读，编译结果及退出码正确，按 L1 不阻塞。

**建议**　可在 [Ue5Tool.py](../../../Tools/Scripts/Ue5Tool.py) 的 `cmd_build` 调用 `run_streaming_command` 时仅对子进程设置 `VSLANG=1033`。本机临时环境对照重编后，链接消息改为英文，面板与 UBT 日志替换字符均为 0。无需全局修改环境。复验时确保实际发生链接。

### 独立复核证据

1. **源码与差异**　检查工作区及暂存区差异，逐文件读取未跟踪的 Source、Config、工程描述及脚本。核对 .claude 两份流程文档的改动，未见 Step 02 实现。[工程描述](../../../HeroKill.uproject)使用注册 GUID，两个 Runtime 模块加一个 Editor 模块。[Game 目标](../../../Source/HeroKill.Target.cs)只列运行时模块，[Editor 目标](../../../Source/HeroKillEditor.Target.cs)另列 HeroKillTests。[核心依赖](../../../Source/HeroKillCore/HeroKillCore.Build.cs)只有 Core，健康检查经 ModuleManager 读取启动标记，无场景或界面对象依赖。[用例](../../../Source/HeroKillTests/Private/HeroKillS01CoreLoadsTest.cpp)实际断言模块加载、健康状态、版本和诊断标识。
2. **面板与定位**　Windows x64、Python 3.13.14。导入 [BuildPanelServer.py](../../../Tools/Scripts/BuildPanelServer.py)，用实际处理器在 127.0.0.1 随机端口发 HTTP 请求。首页 200，三个按钮与服务端固定白名单一致，未知任务 400，错误令牌 403。三个合法任务均经对应批处理执行，Git 返回 0。无效 `UE5_ROOT` 时编译和测试均将脚本退出码 1 回传至面板，无回退。有效环境变量与未设变量时的注册表分别命中 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`。临时目录夹具逐测版本文件缺失、5.4.2、缺 Build.bat、缺 UnrealEditor-Cmd.exe，均报明原因并返回 1。
3. **注释、编码与行数**　检查 Source 与 Tools 下 20 个手写源码和脚本，另核对 HTML。注释使用中文，公开健康检查和测试的用途及结果可核对。两份 Python 源码编译检查通过，四个批处理均为 UTF-8 无 BOM、CRLF，切换代码页 65001。最大文件 Ue5Tool.py 为 337 个换行符，计末尾空行共 338 行，未触发 1000/1500 行限制。
4. **编译**　面板 → [BuildEditor.bat](../../../Tools/Scripts/BuildEditor.bat) → Ue5Tool → `Build.bat HeroKillEditor Win64 Development -Project=… -WaitMutex -UTF8Output`。原目录增量退出 0。另复制送审源码、配置、工程和工具至无项目缓存的隔离目录，UBT 创建新 makefile，VS2022 14.38.33145、MSVC 14.38.33130、Windows SDK 10.0.19041.0，12/12 动作完成、零编译错误、三个模块 DLL 齐全，退出 0。
5. **无头自动化**　连续两次从面板调用 [RunHeadlessTests.bat](../../../Tools/Scripts/RunHeadlessTests.bat)，使用 `-NullRHI`、`-ddc=NoZenLocalFallback` 和 `Automation RunTests StartsWith:HeroKill;Quit`。核验两个不同进程、本次新目录、完成日志及 index.json，结果如下。原 S01_Run1、S01_Run2 报告另行比对，结果一致。
6. **仓库边界**　`git check-ignore -v` 命中 Binaries、Intermediate、DerivedDataCache、Saved、AutomationReports、.vs、*.sln 与 Python 缓存，`git ls-files -ci --exclude-standard` 为空。临时副本与索引已清理，原工作区三份 ini 哈希不变，未改真实暂存区。待处理的配置差异见 S01-01。

| 本机 AutomationReports 下的新报告 | 进程号 | 唯一用例 | 成功 / 失败 / 未跑 / 进行中 | 完成日志及退出码 |
| --- | --- | --- | --- | --- |
| `Run_20261213_140006_e5e705/index.json` | 26316 | `HeroKill.S01.CoreLoads` | 1 / 0 / 0 / 0 | TEST COMPLETE，0 |
| `Run_20261213_140020_2eda72/index.json` | 4740 | `HeroKill.S01.CoreLoads` | 1 / 0 / 0 / 0 | TEST COMPLETE，0 |

**边界**　临时副本无 Content 目录时出现目录监听警告，用例正常通过。未人工点击浏览器界面，未验 GUI 编辑器、Game 目标打包或干净机发布。后续阶段不作为本轮打回依据。仅回写本审核及[状态](STATUS.md)，未改工程与业务代码。
