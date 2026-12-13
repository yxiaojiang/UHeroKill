# HeroKill Windows 单机版核心玩法与开发顺序独立审核

- **Topic ID**　HK-CORE-001
- **Round**　2
- **Review Tier**　`L2`（中等级，用户指定）
- **提案方**　Codex
- **审核方**　Antigravity
- **日期**　2026-12-13
- **交接入口**　[STATUS.md](STATUS.md) · [审核规则](README.md) · [本轮提案](PROPOSAL.md) · [第 1 轮提案](HK-CORE-001/Round-01/PROPOSAL.md) · [第 1 轮审核](HK-CORE-001/Round-01/REVIEW.md) · [已采纳决定](DECISIONS.md)

## 本轮核对了什么

1. **文档、流程与历史快照核对**
   - 读取项目记忆与协作基线：[`SessionBrief.md`](../.claude/SessionBrief.md)、[`Plan.md`](../.claude/Plan.md)、[`Rules.md`](../.claude/Rules.md)。
   - 读取当前轮材料与首轮快照：[`PlanDocs/README.md`](README.md)、[`STATUS.md`](STATUS.md)、[`PROPOSAL.md`](PROPOSAL.md)、[`DECISIONS.md`](DECISIONS.md)，以及归档快照 [`HK-CORE-001/Round-01/PROPOSAL.md`](HK-CORE-001/Round-01/PROPOSAL.md)、[`HK-CORE-001/Round-01/REVIEW.md`](HK-CORE-001/Round-01/REVIEW.md)、[`HK-CORE-001/Round-01/STATUS.md`](HK-CORE-001/Round-01/STATUS.md)。确认首轮三份快照完整保存、当前 `DECISIONS.md` 仍无已采纳记录。
2. **工作区只读边界核查（`D:\TEmp\HeroKill` 全目录递归）**
   - 递归列出 `D:\TEmp\HeroKill` 全部文件并执行 `git -C "D:\TEmp\HeroKill" status --short`：实测除 `PlanDocs/HK-CORE-001/Round-01/` 归档与顶层 `PlanDocs/` 更新外，提案方未提前创建任何 `.git`、`.uproject`、业务代码或修改 `Tools/`，严格遵守了「提问与实施分离」只读边界。
3. **本轮新增 UE 5.4.3 引擎源码与发布组件独立核查（`D:\Ga\UEEngine\UnrealEngine-5.4.3-release`）**
   - **命令行与自动化参数解析核查**：
     - 读取 `Engine/Source/Runtime/Engine/Private/ParseExecCommands.cpp`（第 11～55 行）：核实 `-ExecCmds=` 顶层仅按英文逗号 `,` 切分命令，**不按分号 `;` 切分**，因此 `"-ExecCmds=Automation RunTests StartsWith:HeroKill;Quit"` 会整串传入 `Automation` 处理器，不会误触发顶层立即退出。
     - 读取 `Engine/Source/Developer/AutomationController/Private/AutomationCommandline.cpp`（第 146～161、298～323、422～456、519～693 行）：核实 `Automation` 内部按 `;` 顺序入队；`StartsWith:HeroKill` 会自动补齐末尾点号匹配 `HeroKill.` 前缀（而星号 `*` 在该解析器中并非通配符）；当匹配用例数为 `0` 时调用 `LogCommandLineError` 记入 `Errors`；队列末尾 `Quit` 在测试完成后检查 `ReportsHaveErrors() || Errors.Num()`，有失败或零匹配均将 `GIsCriticalError` 置真并以退出码 `-1` 退出，全部通过则以 `0` 退出。
     - 读取 `Engine/Source/Developer/AutomationController/Private/AutomationControllerManager.cpp`（第 172～199、1064 行）：核实引擎通过 `FParse::Value(..., TEXT("ReportExportPath="), ...)` 解析 `-ReportExportPath=` 并导出 `index.json` 报告。
   - **内置数据库、打包与先决组件核查**：
     - 读取 `Engine/Plugins/Runtime/Database/SQLiteCore/SQLiteCore.uplugin`（第 1～25 行）：核实 `"EnabledByDefault": false`，模块 `SQLiteCore` 类型为 `"Runtime"`、`LoadingPhase` 为 `"PreDefault"`。
     - 检索 `Engine/Config/BaseEngine.ini`（第 3160～3165 行）：核实 `[/Script/WindowsTargetPlatform.WindowsTargetSettings]` 同时配置了 `+D3D12TargetedShaderFormats=PCD3D_SM5` 与 `+D3D11TargetedShaderFormats=PCD3D_SM5`。
     - 检查 `Engine/Extras/Redist/en-us/UEPrereqSetup_x64.exe`：实测文件存在。
     - 检索 `Engine/Source/Developer/DeveloperToolSettings/Classes/Settings/ProjectPackagingSettings.h`（第 603～610 行）：核实 `DirectoriesToAlwaysStageAsNonUFS` 支持将 `Content/` 下子目录在启用 `.pak` 时以散文件复制到发布目录（供非 UFS 只读校验与抽文件故障演练使用）。
4. **四类事实边界区分**
   - **用户要求**：Windows 本机单人游玩；优先验证逐牌功能、英雄技能搭配、主辅印联动与触发概率；强制采用 **UE5** 技术栈；`L2` 审核尺度；采纳后首次仅实施第 01 步，测完即停交用户验收。
   - **源码事实与实测结果**：上述 `ParseExecCommands.cpp`、`AutomationCommandline.cpp`、`AutomationControllerManager.cpp`、`SQLiteCore.uplugin`、`BaseEngine.ini`、`ProjectPackagingSettings.h`、`UEPrereqSetup_x64.exe` 及 `BuildPanelServer.py` 的行为均已逐文件核实。
   - **方案假设**：双座位人机 V1 边界、相对概率修正采用「加算（`10000 + Σr`）」、`MaxRounds = 200` 平局阈值、虚拟牌 `0..N` 底牌花色颜色派生细则及演示 ID 均为提案默认值，待用户采纳或后续冻结正式内容清单时确认。

## 属实

1. **首轮 `R1-01`～`R1-07` 七项阻塞问题已全部实质闭环**：
   - **`R1-01`（切换 UE5 与解耦边界）**：已全面切换至本机源码版 `UE 5.4.3`，拆分为纯 C++ `HeroKillCore`（仅依赖 UE `Core`，无 `UWorld`/`AActor`/`UUserWidget`，热路径零 `UObject` 分配，明确排除 GAS）、`HeroKillData`（`Json` + 第 26 步显式启用 `SQLiteCore`）、`HeroKill`（`UGameInstanceSubsystem` + UMG/Slate）与 Editor 专属 `HeroKillTests`。
   - **`R1-02`（Git 基线与构建面板修复）**：第 01 步明确先建 Git 仓库与 UE5 `.gitignore`，修复 `BuildPanelServer.py` 两处 `False` 字面量，并按 `UE5_ROOT` 环境变量 → 注册表 GUID `{EE0914CA-4ABD-7312-EF97-09983D199F71}` 解析引擎路径。
   - **`R1-03`（概率确认时点、顺序无关流水线与 PCG32 拒绝采样）**：可选技能已改为「先询问是否发动，放弃不扣费、不扣次、不抽数、不入有效判定分母」，消除了先抽数后弹窗的剧透与分母污染；`int64` 定点公式 `(b + Σd) × (10000 + Σr) / 10000` 单次远离零四舍五入、上下限冲突检测与稳定键覆盖决胜消除了槽位顺序依赖（算例 `5000 / 3600 / 3000 / 2000 / 6000 / 4200` 及 `44% / 6%` 独立验算全部正确）；PCG32 拒绝采样在 `n = 10000` 下 `L = 4294960000`、每桶恰有 `429496` 个原像，验算无误。
   - **`R1-04`（36 步依赖顺序与原 108 项追溯）**：第 02 步前置冻结清单结构与最小 JSON 夹具（做到机制进度与正式内容解耦核算）；花色点数前置于卡牌模型；七区与统一移牌入口前置于洗发摸弃；纯属性装备（第 15 步）与共用触发入口的技能型装备（第 22 步）分层验收；第 26 步单事务一次建齐 V1 全表；原 `01~108` 验收点无遗漏映射，且严格保留第 01 步测完即停。
   - **`R1-05`（虚拟牌 `0..N` 底牌、结算区归属校验与空堆平局）**：`0 / 1 / 2+` 底牌的花色、颜色、点数派生表自洽（无点数不作 `0` 比较）；结算收尾严格限制为「仍在结算区且归属本次结算事件 ID」的实体底牌；弃牌重洗明确隔离其余五区；补齐了判定无牌 `NoJudgmentCard`、`DrawExhausted`（双空且整轮无局面变化）与 `DrawRoundLimit` 两类规则平局，并与异常循环预算超限严格区分。
   - **`R1-06`（辅印四维修正、孤儿辅印诊断与出队重验）**：辅印通过 `Scope + Target + Kind + Parameter + Op + Value + Priority + ModifierId` 覆盖概率、数值参数、限次/费用/条件、追加子效果四类修正；本套无匹配目标技能时返回 `Inactive: TargetSkillMissing` 并在 UI 与日志显式提示；同时点队列在**出队与等待返回提交前**双重重验存活、在位、未禁用、条件、费用与限次。
   - **`R1-07`（项目代码规范与 L2 离线环境门禁）**：第 7 节已将全中文注释、单文件 1000 行预警 / 1500 行硬上限、`Build.bat`、`UnrealEditor-Cmd` 报告核对、`git diff --check`（含 `--cached` 与未跟踪文件核查）列为每步必过门禁，并在第 27、35 步补齐了 D3D11/D3D12 SM5 启动入口与干净机 `UEPrereqSetup_x64.exe` 先决检查演练。
2. **本轮第 01 步无头测试命令比首轮建议更严谨**：提案方依据 `AutomationCommandline.cpp` 选用 `StartsWith:HeroKill;Quit` 配合 `-ReportExportPath=$Report` 校验 `index.json`，规避了 UE 自动化命令行不把 `*` 当通配符的隐患，经源码复核完全准确。

## 不成立或说重了

无（第 1 轮指出的 `R1-01`～`R1-04` 已在本轮全部修正；本轮提案新增的引擎源码依据、概率定点算式、PCG32 拒绝采样参数及自动化命令经独立核查均成立，无过度设计或超 `L2` 负担）。

## 遗漏

无 `L2` 阻塞级遗漏（第 1 轮指出的 `R1-05`～`R1-07` 已全部补齐；3 项具体编码落地时的引擎配置细节放入文末「非阻塞备注」，不影响方案收敛与第 01 步启动）。

## 顺序

**不改**。同意本轮提案「建议顺序」节定义的第 01 步交付停点及八阶段 36 步完整实施顺序。

## 未核实

1. **本机 UE 5.4.3 实际工程编译与 `UnrealEditor-Cmd.exe` 冷启动执行尚未实跑**：审核阶段保持工作区零业务改动，实际 UBT 编译、`HeroKill.S01.CoreLoads` 两次无头运行与 `index.json` 产出将在用户采纳并授权第 01 步后实测留证。
2. **正式业务内容清单与提案默认规则参数待用户确认**：首版正式卡牌表、英雄列表、主辅印数值及来源尚未定稿；相对概率修正按「加算」、双空无进展平局与 `MaxRounds` 上限等为提案默认值，待用户在采纳或第 02 步清单冻结时拍板。
3. **干净 Windows x64 目标机实机验证待第 35 步执行**：打包态下的 D3D11/D3D12 启动表现、先决组件检查及 `SQLiteCore` 文件锁恢复需在产出 Win64 独立目录包后实测。

## 结论

- **审核结论**：`CONVERGED`（方案已收敛，可交由用户决定是否采纳）
- **当前轮次**：Round 2（`L2` 中等级）
- **下一位负责人**：用户（决定是否采纳方案；采纳后按用户授权仅执行第 01 步，测完即停等待验收）

### 非阻塞备注（实施期细节提醒，不阻塞采纳）

1. **`HeroKillTests` 模块在 `.uproject` 中的类型声明（对应第 01、35 步）**：在 `HeroKill.uproject` 的 `Modules` 列表中，建议将 `HeroKillTests` 的 `"Type"` 设为 `"Editor"`（或 `"UncookedOnly"`），这样 `HeroKillEditor` 目标（`UnrealEditor-Cmd.exe`）会自动加载并注册 `HeroKill.S01.CoreLoads`，而第 35 步 `BuildCookRun` 打包 Win64 独立客户端时会自动剔除该测试模块，无需额外手工剥离。
2. **`BuildPanelServer.py` 跑批处理脚本的控制台编码对齐（对应第 01 步）**：现有 [`Tools/Scripts/BuildPanelServer.py`](../Tools/Scripts/BuildPanelServer.py) 第 74 行对 `kind == "bat"` 默认使用 `"mbcs"` 解码，而 UBT / `UnrealEditor-Cmd.exe`（尤其带 `-UTF8Output` 时）可能输出 UTF-8 日志；第 01 步封装编译与无头测试脚本时建议统一脚本输出编码与服务端读取编码，防止面板中文日志乱码。
3. **`NonUFS` 配置路径相对基准（对应第 04、35 步）**：按 `ProjectPackagingSettings.h`（第 606～609 行 `RelativeToGameContentDir` 元数据），`Config/DefaultGame.ini` 中 `[/Script/UnrealEd.ProjectPackagingSettings]` 的 `+DirectoriesToAlwaysStageAsNonUFS` 应填写相对 `Content/` 的子路径 `(Path="GameData")`（而非 `"Content/GameData"`），运行时统一通过 `FPaths::ProjectContentDir() / TEXT("GameData")` 定位即可同时兼容编辑器态与离线包态。
