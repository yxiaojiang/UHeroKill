# 执行者实施与自测记录（IMPLEMENTATION）

> 本文件仅保留当前任务最近 3 轮执行记录、验证证据和未验证边界，最新在前。超过 3 轮前须先归档最旧轮次至 [`archive/INDEX.md`](../INDEX.md)。

## 第 5 轮实施记录 · Step 19A 白名单内嵌零字符无截断编码整改（2026-12-14）

- **对应任务**：`Plan.md` Step 19A（按 [`CRDocs/REVIEW.md`](REVIEW.md#step-19a-第-4-轮独立审核) 第 4 轮独立审核的恢复条件，仅整改剩余的 `S19A-R1-02`（P1）；第 2 轮已按三轮规则完整归档至 [`archive/2026-12-13_Step19A_第2轮整改与独立复审审核/INDEX.md`](../2026-12-13_Step19A_第2轮整改与独立复审审核/INDEX.md)）
- **Review Tier**：`L2`（中等级）

### 逐项整改清单

1. **S19A-R1-02｜按 `FString` 实际长度逐字符编码白名单项，杜绝内嵌 `U+0000` 截断与转义碰撞**：
   - [`HeroKillBattle.h`](../../../Source/HeroKillCore/Public/Battle/HeroKillBattle.h) / [`HeroKillEventStack.cpp`](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp)：重写 `FHeroKillBattle::FormatQuotedStringList`，不再调用按 C 风格零终止字符串处理的 `FString::Printf(TEXT("\"%s\""), ...)`；改为按每个元素的 `Item.Len()` 逐字符遍历，将 `\`、`"`、`\r`、`\n` 及内嵌 `TCHAR(0)`（`U+0000`）分别无歧义转义为 `\\`、`\"`、`\r`、`\n`、`\u0000`，并直接拼接为 `元素个数:[逐项转义引号]`。输出字符串不含任何内嵌零字符，因此杀与锦囊后续经 `FString::Printf` 拼入 `CommandTag` 时不会截断，且原样含字面量 `\u0000` 的字符串因反斜杠双倍转义为 `\\u0000` 也不会与内嵌零字符发生碰撞。

### 新增定向回归用例

- 为避免已有 [`HeroKillS19ARegressionTest.cpp`](../../../Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp)（992 行）突破 1000 行预警线，保持该文件全部 64 项既有回归用例完整不动，新增独立测试文件 [`HeroKillS19AWhitelistDiagTest.cpp`](../../../Source/HeroKillTests/Private/HeroKillS19AWhitelistDiagTest.cpp)（188 行，全量累计 `65` 项），新增 1 项 `HeroKill.S19A.R5.WhitelistEmbeddedZeroDiagnostics`：
  - 覆盖杀与锦囊两条正式入口在同开局、同种子、预算 1 下的完整对照：普通白名单项（`CARD_DEMO_DODGE` / `CARD_DEMO_NULLIFY`）允许交牌并在子事件前超限；带内嵌 `U+0000` 与后缀 `X` 的白名单项被预检拒绝且保持请求挂起。
  - 在提交 `Pass`（杀）或 `Resolve`（锦囊）于扣血前触发超限（目标体力保持 3）时，验证普通项、含内嵌零字符项（编码含 `\u0000X`）与字面量 `\u0000X` 项（编码含 `\\u0000X`）三者的 `RootCommand`、`OperationInputs` 与 `InputSequence` 均两两可区分。

### 第 5 轮实测验证证据

1. **UE 5.4.3 Editor 编译门禁**：
   - 命令：`cmd /c Tools\Scripts\BuildEditor.bat`（解析引擎 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，工具链 VS2022 14.38.33145 / MSVC 14.38.33130 / Windows SDK 10.0.19041.0）。
   - 编译 27/27 动作完成（耗时 `19.17s`），退出码 `0`，日志零错误、零警告。
2. **连续两次独立无头全量回归与配置不变性**：
   - 命令：`cmd /c Tools\Scripts\RunHeadlessTests.bat --report-dir AutomationReports\S19A_R5_Run1` 与 `cmd /c Tools\Scripts\RunHeadlessTests.bat --report-dir AutomationReports\S19A_R5_Run2`。
   - 两次进程退出码均为 `0`，均输出 `**** TEST COMPLETE. EXIT CODE: 0 ****`。
   - 两份 `index.json` 均为 `succeeded=65, failed=0, notRun=0, inProcess=0, succeededWithWarnings=0`（原 52 项 + S19A 第 1～4 轮 12 项 + 第 5 轮新增 1 项，用例集与顺序逐项一致）。[第 5 轮第一次报告](../../../AutomationReports/S19A_R5_Run1/index.json) · [第 5 轮第二次报告](../../../AutomationReports/S19A_R5_Run2/index.json)
   - 三份 `Config/*.ini` 运行前后 SHA-256 保持不变：`DefaultEngine.ini` = `DC7B5493EEBB3706649F2AA49650715D62BD0A60A4BB51EB5198A0F044260CA9`，`DefaultGame.ini` = `57A6E2062B1D8DC10FA90CAD5BDEC7A98E7A2E8DD2B5B043EF32F24BE2D86AF2`，`DefaultInput.ini` = `640A118BBB5F7744E4F214A3DEDA7ABB70492FBBD486F32E4CFDE73F829B5C53`。
3. **五项硬门禁与 Git 洁净检查**：
   - 物理行数：`Source/` 与 `Tools/` 全部 108 个手写源码文件均低于 1000 行预警线与 1500 行硬上限（最长为 `HeroKillS19ARegressionTest.cpp` 992 行、`HeroKillEventStack.cpp` 617 行、`HeroKillBattle.h` 490 行、新增 `HeroKillS19AWhitelistDiagTest.cpp` 188 行）。
   - 全中文注释：本次修改与新增文件中的全部注释均采用中文，并写明职责、依赖与生命周期边界。
   - Git 差异门禁：归档第 2 轮并回写 CRDocs 后运行 `Tools\Scripts\GitDiffCheck.bat`、`git diff --check` 与 `git diff --cached --check` 均返回 `0`，无构建脏产物纳入跟踪，本步未自行写入 `APPROVED`。

### 未验证边界

- 统一数据驱动派发（`FHeroKillCardPlayDispatcher::TryPlayCard`）、暗手牌脱敏选牌（`SelectTargetCard`）、加载器按职责拆分、技能双点实时重验及 30 局固定种子无头随机回归属于 **Step 19B**（待 19A 独立审核通过后再推进）。
- 主动取消扣费、锁定技、可选概率技确认与真实扣费计次属于 **Step 20**；发布包实机验收属于 **Step 35**。

---

## 第 4 轮实施记录 · Step 19A 白名单边界与中文注释整改（2026-12-14）

- **对应任务**：`Plan.md` Step 19A（按 [`CRDocs/REVIEW.md`](REVIEW.md#step-19a-第-3-轮独立审核) 第 3 轮独立审核的恢复条件，仅整改剩余的 `S19A-R1-02`（P1）与 `S19A-R3-01`（P2）；第 1 轮已按三轮规则完整归档至 [`archive/2026-12-13_Step19A_第1轮行动响应预算与异常封口审核/INDEX.md`](../2026-12-13_Step19A_第1轮行动响应预算与异常封口审核/INDEX.md)）
- **Review Tier**：`L2`（中等级）

### 逐项整改清单

1. **S19A-R1-02｜杀与锦囊超限诊断无歧义保留白名单元素边界**：
   - [`HeroKillBattle.h`](../../../Source/HeroKillCore/Public/Battle/HeroKillBattle.h) / [`HeroKillEventStack.cpp`](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp)：新增静态辅助函数 `FHeroKillBattle::FormatQuotedStringList`，将白名单字符串数组无歧义序列化为 `元素个数:["转义项1","转义项2"]`（转义 `\`、`"`、`\r`、`\n`），从数学上彻底杜绝含逗号或引号的单项与多项白名单发生序列化碰撞。
   - [`HeroKillStrikePlay.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillStrikePlay.cpp) / [`HeroKillTrickPlay.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillTrickPlay.cpp)：将 `Responses=` 与 `Nullify=` 统一改为调用 `FHeroKillBattle::FormatQuotedStringList`，保留原有同种子伤害区分、跨挂起根命令与响应按顺序各记一次、独立操作同参数不误去重以及全部预算拦截语义。
2. **S19A-R3-01｜送审测试英文发牌注释全面改为中文**：
   - [`HeroKillS19AHardeningTest.cpp`](../../../Source/HeroKillTests/Private/HeroKillS19AHardeningTest.cpp) / [`HeroKillS19ARegressionTest.cpp`](../../../Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp)：将两份送审测试中全部英文发牌说明（如 `Seat0 hand`、`1 -> Seat0 (Delay)`、`Opening=2`、`DrawPile` 等）统一改为规范中文注释，仅保留必要代码标识符，并全量复扫送审 `Source/` 文件确认无残留英文说明注释。

### 新增定向回归用例

- 在 [`HeroKillS19ARegressionTest.cpp`](../../../Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp) 保留既有全部 63 项用例（含全部判定预算、跨挂起预算与输入顺序断言），新增 1 项 `HeroKill.S19A.R4.WhitelistBoundaryDiagnostics`（全量累计 `64` 项）：
  - 分别对杀与锦囊在同种子、预算 1 下对比单项含逗号名单（`{"CARD_DEMO_DODGE,CARD_OTHER"}` / `{"CARD_DEMO_NULLIFY,CARD_OTHER"}`）、双项名单（`{"CARD_DEMO_DODGE","CARD_OTHER"}` / `{"CARD_DEMO_NULLIFY","CARD_OTHER"}`）与含引号单项名单（`{"CARD_DEMO_DODGE\",\"CARD_OTHER"}`），验证单项含逗号名单预检拒绝真实闪/抵消牌并保留挂起请求，且放弃防御/放行致命伤害在扣血前超限拦截时，`RootCommand`、`OperationInputs`、`InputSequence` 均无歧义区分元素边界。

### 第 4 轮实测验证证据

1. **UE 5.4.3 Editor 编译门禁**：
   - 命令：`cmd /c Tools\Scripts\BuildEditor.bat`（解析引擎 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，工具链 VS2022 14.38.33145 / MSVC 14.38.33130 / Windows SDK 10.0.19041.0）。
   - 全量相关变更编译 26/26 动作完成（耗时 `17.94s`），退出码 `0`，日志零错误、零警告。
2. **连续两次独立无头全量回归与配置不变性**：
   - 命令：`cmd /c Tools\Scripts\RunHeadlessTests.bat --report-dir AutomationReports\S19A_R4_Run1` 与 `cmd /c Tools\Scripts\RunHeadlessTests.bat --report-dir AutomationReports\S19A_R4_Run2`。
   - 两次进程退出码均为 `0`，均输出 `**** TEST COMPLETE. EXIT CODE: 0 ****`。
   - 两份 `index.json` 均为 `succeeded=64, failed=0, notRun=0, inProcess=0, succeededWithWarnings=0`（原 52 项 + S19A 第 1 轮 6 项 + 第 2 轮 3 项 + 第 3 轮 2 项 + 第 4 轮新增 1 项，用例集与顺序逐项一致）。[第 4 轮第一次报告](../../../AutomationReports/S19A_R4_Run1/index.json) · [第 4 轮第二次报告](../../../AutomationReports/S19A_R4_Run2/index.json)
   - 三份 `Config/*.ini` 运行前后 SHA-256 保持不变：`DefaultEngine.ini` = `DC7B5493EEBB3706649F2AA49650715D62BD0A60A4BB51EB5198A0F044260CA9`，`DefaultGame.ini` = `57A6E2062B1D8DC10FA90CAD5BDEC7A98E7A2E8DD2B5B043EF32F24BE2D86AF2`，`DefaultInput.ini` = `640A118BBB5F7744E4F214A3DEDA7ABB70492FBBD486F32E4CFDE73F829B5C53`。
3. **五项硬门禁与 Git 洁净检查**：
   - 物理行数：全部改动及新增手写文件均低于 1000 行预警线与 1500 行硬上限（`HeroKillS19ARegressionTest.cpp` 992 行、`HeroKillS19AHardeningTest.cpp` 862 行、`HeroKillEventStack.cpp` 587 行、`HeroKillBattle.h` 489 行）。
   - 全中文注释：全量扫描全部送审手写 `Source/` 文件，英文发牌说明已彻底清零。
   - Git 差异门禁：归档第 1 轮并回写 CRDocs 后运行 `Tools\Scripts\GitDiffCheck.bat`、`git diff --check` 与 `git diff --cached --check` 均返回 `0`，无构建脏产物纳入跟踪，本步未自行写入 `APPROVED`。

### 未验证边界

- 统一数据驱动派发（`FHeroKillCardPlayDispatcher::TryPlayCard`）、暗手牌脱敏选牌（`SelectTargetCard`）、加载器按职责拆分、技能双点实时重验及 30 局固定种子无头随机回归属于 **Step 19B**（待 19A 独立审核通过后再推进）。
- 主动取消扣费、锁定技、可选概率技确认与真实扣费计次属于 **Step 20**；发布包实机验收属于 **Step 35**。

---

## 第 3 轮实施记录 · Step 19A 剩余 P1 整改（2026-12-13）

- **对应任务**：`Plan.md` Step 19A（按 [`Step 19A 第 2 轮归档`](../2026-12-13_Step19A_第2轮整改与独立复审审核/REVIEW.md) 第 2 轮独立审核的恢复条件，仅整改剩余两项 P1：`S19A-R1-01` 与 `S19A-R1-02`；第 2 轮已核销的 `S19A-R1-03` 随全量回归复验）
- **Review Tier**：`L2`（中等级）

### 逐项整改清单

1. **S19A-R1-01｜保留空 `CardsById` 开局兼容性，正式用药强制校验已启用回复牌定义**：
   - [`HeroKillBattle.cpp`](../../../Source/HeroKillCore/Private/Battle/HeroKillBattle.cpp)：保持 `TryStart` 对空 `Request.CardsById` 的开局兼容性不变。
   - [`HeroKillVitality.h`](../../../Source/HeroKillCore/Public/Effects/HeroKillVitality.h) / [`HeroKillVitality.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillVitality.cpp)：移除 `TryUseRecoverCard` 中仅在 `CardsById.Num() > 0` 时才校验定义的放行分支；在 `BeginRootOperation` 与 `TryAllocateEventId` 之前强制确认 `CardsById` 非空、实体牌定义存在、`bEnabled == true` 且包含 `EFF_HEAL_HP`。空定义表、查不到定义、已禁用定义或非回复牌均明确返回中文错误原因，且体力、牌区、移牌序号、事件预算、输入历史与三路随机流零变更。
2. **S19A-R1-02｜超限诊断完整保留影响结算的实际输入参数与真实提交顺序**：
   - [`HeroKillBattle.h`](../../../Source/HeroKillCore/Public/Battle/HeroKillBattle.h) / [`HeroKillEventStack.cpp`](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp)：新增状态标志 `bCurrentRootCommandRecorded` 并在 `RecordCommittedInput(Entry, bIsRootCommand)` 中无条件追加本局提交历史（允许两个独立操作合法提交相同参数）。`CheckEventBudget` 仅在 `!bCurrentRootCommandRecorded` 时补录当前根命令，彻底消除跨挂起响应触发超限时重复追加根命令的问题，并保证 `OperationInputs` 与 `InputSequence` 中根命令与触发超限的响应按发生顺序各出现一次（响应位于根命令之后）。`TrySubmitResponse` 同步补充记录 `Zone` 与 `Slot` 参数。
   - [`HeroKillStrikePlay.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillStrikePlay.cpp)：`Strike` 命令记录补齐 `BaseDamage`、`Limit` 与 `Responses=[...]` 白名单，并以 `bIsRootCommand = true` 提交记录。
   - [`HeroKillTrickPlay.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillTrickPlay.cpp)：`Trick` 命令记录补齐逐目标 `(Seat,Kind,Amount,EffectSeat)` 明细与 `Nullify=[...]` 白名单，并以 `bIsRootCommand = true` 提交记录。
   - [`HeroKillDelayedPlay.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillDelayedPlay.cpp)：`DelayPlace` 命令记录补齐判定谓词全部字段（`MatchSuit/Suit/MatchColor/Color/MatchRank/Rank`）与效果参数（`SkipPlay/Draw`），并以 `bIsRootCommand = true` 提交记录。
   - [`HeroKillTurnFlow.cpp`](../../../Source/HeroKillCore/Private/Turns/HeroKillTurnFlow.cpp)：`TryDiscardForTurn` 改为记录实际弃置的实体 ID 列表 `Cards=[...]`。
   - [`HeroKillEquipmentPlay.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillEquipmentPlay.cpp) / [`HeroKillVitality.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillVitality.cpp)：根命令提交统一传入 `bIsRootCommand = true`。

### 新增定向回归用例

- 在 [`HeroKillS19ARegressionTest.cpp`](../../../Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp) 保留既有全部 61 项用例（含全部判定预算与前置拦截用例），新增 2 项 `HeroKill.S19A.R3.*` 定向回归（全量累计 `63` 项）：
  1. `HeroKill.S19A.R3.RecoverRequiresEnabledHealDefinition`：验证空 `CardsById` 兼容开局但正式用药拒绝杀与桃且体力/牌区/移牌序号/事件计数/操作预算/输入历史/三路随机流零变更；非空定义表下查不到定义、已禁用回复牌与非回复牌均拒绝且零变更；已启用回复牌正例一次消费、回血并收尾。
  2. `HeroKill.S19A.R3.BudgetDiagnosticInputFidelityAndOrder`：验证同种子、预算 1 下以基础伤害 3 与 4 打出杀并经正式响应 `Pass` 在扣血前触发超限，两局 `RootCommand` 与 `InputSequence` 可明确区分，且根命令与触发超限的响应在 `InputSequence` 与 `OperationInputs` 中均按发生顺序恰好各出现一次（响应为末条）；同时验证延时牌谓词/效果参数、锦囊目标明细与抵消白名单、回合弃牌具体实体 ID 均完整记录，以及两个独立操作合法提交相同参数均保留不误去重。

### 第 3 轮实测验证证据

1. **UE 5.4.3 Editor 编译门禁**：
   - 命令：`cmd /c Tools\Scripts\BuildEditor.bat`（解析引擎 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，工具链 VS2022 14.38.33145 / MSVC 14.38.33130 / Windows SDK 10.0.19041.0）。
   - 相关变更编译（26/26 动作，耗时 `20.65s`）与用例夹具修正增量编译（4/4 动作，耗时 `3.90s`）退出码均为 `0`，日志零错误、零警告。
2. **连续两次独立无头全量回归与配置不变性**：
   - 命令：`cmd /c Tools\Scripts\RunHeadlessTests.bat --report-dir AutomationReports\S19A_R3_Run1` 与 `cmd /c Tools\Scripts\RunHeadlessTests.bat --report-dir AutomationReports\S19A_R3_Run2`。
   - 两次进程退出码均为 `0`，均输出 `**** TEST COMPLETE. EXIT CODE: 0 ****`。
   - 两份 `index.json` 均为 `succeeded=63, failed=0, notRun=0, inProcess=0, succeededWithWarnings=0`（原 S01～S19 52 项 + S19A 第 1 轮 6 项 + 第 2 轮 3 项 + 第 3 轮新增 2 项，用例集与顺序逐项一致）。[第 3 轮第一次报告](../../../AutomationReports/S19A_R3_Run1/index.json) · [第 3 轮第二次报告](../../../AutomationReports/S19A_R3_Run2/index.json)
   - 三份 `Config/*.ini` 运行前后 SHA-256 保持不变：`DefaultEngine.ini` = `DC7B5493EEBB3706649F2AA49650715D62BD0A60A4BB51EB5198A0F044260CA9`，`DefaultGame.ini` = `57A6E2062B1D8DC10FA90CAD5BDEC7A98E7A2E8DD2B5B043EF32F24BE2D86AF2`，`DefaultInput.ini` = `640A118BBB5F7744E4F214A3DEDA7ABB70492FBBD486F32E4CFDE73F829B5C53`。
3. **五项硬门禁与 Git 洁净检查**：
   - 物理行数：全部改动及新增手写文件均低于 1000 行预警线与 1500 行硬上限（`HeroKillS19ARegressionTest.cpp` 821 行、`HeroKillS19AHardeningTest.cpp` 806 行、`HeroKillEventStack.cpp` 555 行、`HeroKillBattle.h` 420 行、`HeroKillTrickPlay.cpp` 313 行）。
   - 全中文注释：本轮新增与修改的字段、方法、逻辑分支与回归用例均已编写全中文注释。
   - Git 差异门禁：回写 CRDocs 后运行 `Tools\Scripts\GitDiffCheck.bat`、`git diff --check` 与 `git diff --cached --check` 均返回 `0`，无构建脏产物纳入跟踪，本步未自行写入 `APPROVED`。

### 未验证边界

- 统一数据驱动派发（`FHeroKillCardPlayDispatcher::TryPlayCard`）、暗手牌脱敏选牌（`SelectTargetCard`）、加载器按职责拆分、技能双点实时重验及 30 局固定种子无头随机回归属于 **Step 19B**（待 19A 独立审核通过后再推进）。
- 主动取消扣费、锁定技、可选概率技确认与真实扣费计次属于 **Step 20**；发布包实机验收属于 **Step 35**。

---

- Step 19A 第 2 轮完整实施记录已按三轮规则归档至：[Step 19A 第 2 轮归档](../2026-12-13_Step19A_第2轮整改与独立复审审核/IMPLEMENTATION.md)
- Step 19A 第 1 轮完整实施记录已按三轮规则归档至：[Step 19A 第 1 轮归档](../2026-12-13_Step19A_第1轮行动响应预算与异常封口审核/IMPLEMENTATION.md)
