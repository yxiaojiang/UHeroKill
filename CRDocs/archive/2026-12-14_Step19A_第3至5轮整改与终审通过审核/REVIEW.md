# 独立审核记录（REVIEW）

> 本文件仅保留当前任务最近 3 轮独立审核/整改交接，最新在前。超过 3 轮前须先归档最旧轮次至 [归档索引](../INDEX.md)。

## Step 19A 第 5 轮独立审核

- **结论**　`APPROVED`，`L2`，2026-12-14。`S19A-R1-02` 已 `RESOLVED`，`S19A-R1-01`、`S19A-R1-03`、`S19A-R3-01` 维持 `RESOLVED`。无未关闭的 P0、P1 或 P2。
- **范围**　`main` 工作区第 5 轮送审改动，`HEAD=f4afc85`，Step 19 代码基线 `e7e213e`。本轮按定稿 §2 和第 4 轮恢复条件复核正式入参、预算诊断、既有用例及第 2 轮归档。 [定稿](../../../PlanDocs/HK-CORE-002/PROPOSAL.md#L40-L86) · [第 4 轮审核](#step-19a-第-4-轮独立审核) · [实施记录](IMPLEMENTATION.md)

### S19A-R1-02　名单逐字符编码保留内嵌零字符与元素边界（`RESOLVED`）

- `FormatQuotedStringList` 按 `Item.Len()` 逐字符读取 `TCHAR`。内嵌 `U+0000` 编码为 `\u0000`，输入中的字面反斜杠编码为 `\\`，所以字面量 `\u0000` 的输出是 `\\u0000`。引号、回车和换行均逐项转义，未转义的引号只用于元素定界。编码结果无零字符，可完整写入杀与锦囊的根命令，元素数量、顺序及边界均可恢复。两条正式入口仍使用原始数组判定交牌。 [格式化器](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L102) · [杀入口](../../../Source/HeroKillCore/Private/Effects/HeroKillStrikePlay.cpp#L123) · [锦囊入口](../../../Source/HeroKillCore/Private/Effects/HeroKillTrickPlay.cpp#L106)
- 独立运行第 5 轮定向用例。相同开局、种子和预算 1 下，普通项允许提交闪或抵消牌并由子事件预算拦截，内嵌零字符项拒绝交牌且保留请求。提交相同的 `Pass` 或 `Resolve` 时，在扣血前停于 `BudgetExceeded`，`RootCommand`、`OperationInputs` 和 `InputSequence` 保留零字符后的 `X`，并能区分普通项、内嵌零字符项和字面转义项。第 4 轮曾失败的同一份独立探针重新编译后通过，其中原有四条截断断言及逗号、引号、反斜杠、回车、换行断言均通过。 [第 5 轮定向报告](../../../AutomationReports/S19A_R5_Reviewer_20261214/targeted/index.json) · [第 4 轮探针复跑](../../../AutomationReports/S19A_R5_Reviewer_20261214/round4-probe/index.json)
- 全量复验保留同种子不同伤害、跨挂起根命令与响应按序各一次、独立同参数提交，以及原有判定、浅栈、跨挂起累计、预算重置和移牌、扣血、重洗抽数前拦截用例。 [最终全量报告](../../../AutomationReports/S19A_R5_Reviewer_20261214/final/index.json)

### 第 2 轮归档复核

- 第 2 轮审核、实施正文和根归档索引均已核对，保留 `L2`、`REJECTED`、原问题结论与验证边界。42 个归档相对链接均可解析。两份实施报告和两份审核报告均为 61/61 通过，原独立探针报告仍记录两项失败。活动区保留第 3 至第 5 轮。 [根归档索引](../INDEX.md) · [第 2 轮归档](../2026-12-13_Step19A_第2轮整改与独立复审审核/INDEX.md)

### 五项硬门禁

| 门禁 | 结果 | 独立证据 |
| --- | --- | --- |
| 中文注释 | 通过 | 复核 35 个送审手写文件的 764 条注释，格式化器及新用例采用中文说明。 |
| 1000/1500 行数 | 通过 | `Source/` 与 `Tools/` 的 108 个手写源码文件均低于 1000 行，最长为 `HeroKillS19ARegressionTest.cpp` 的 992 行。 |
| UE 5.4.3 Editor 编译 | 通过 | `Tools\Scripts\BuildEditor.bat` 使用 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release` 重编 23 个送审 C++ 编译单元，`HeroKillEditor Win64 Development` 完成 28/28 个动作，退出码 `0`，零错误、零警告。工具链为 VS2022 14.38.33145 / MSVC 14.38.33130 / SDK 10.0.19041.0。移除临时探针后重链通过。 [构建日志](../../../AutomationReports/S19A_R5_Reviewer_20261214/build.log) · [重链日志](../../../AutomationReports/S19A_R5_Reviewer_20261214/final-build.log) |
| HeroKill 无头全量回归 | 通过 | 使用 `Tools\Scripts\RunHeadlessTests.bat` 运行 `StartsWith:HeroKill`。两次独立全量运行均为 65/65 通过，退出码及完成码 `0`，失败、漏跑、警告和进行中均为 0。原 52 项基线和第 4 轮全部 64 项均在，仅新增第 5 轮定向用例。最终报告未发现审核探针，三份 `Config/*.ini` 的 SHA-256 前后一致。 [首次全量报告](../../../AutomationReports/S19A_R5_Reviewer_20261214/full/index.json) · [最终全量报告](../../../AutomationReports/S19A_R5_Reviewer_20261214/final/index.json) |
| Git 洁净 | 通过 | `git diff --check`、`git diff --cached --check` 与 `Tools\Scripts\GitDiffCheck.bat` 均返回 `0`。核对了未跟踪文件，构建产物和审核报告均在忽略目录。 [Git 门禁日志](../../../AutomationReports/S19A_R5_Reviewer_20261214/git-final.log) |

- **证据边界**　Windows Editor 构建、Core 无头用例及送审源码。数据派发、技能扣费计次和发布包实机仍按定稿的后续步骤验收。

## Step 19A 第 4 轮独立审核

- **结论**　`REJECTED`，`L2`，2026-12-14。`S19A-R1-02` 仍为 P1 `OPEN`，`S19A-R3-01` 已 `RESOLVED`。`S19A-R1-01`、`S19A-R1-03` 的既有核销结论经全量回归复验。P0、P2 无未关闭项。
- **范围**　`main` 工作区第 4 轮送审改动，`HEAD=f4afc85`，Step 19 代码基线 `e7e213e`。以定稿 §2、第 3 轮恢复条件和开发计划的五项硬门禁为准。 [定稿](../../../PlanDocs/HK-CORE-002/PROPOSAL.md#L40-L86) · [第 3 轮审核](#step-19a-第-3-轮独立审核) · [第 4 轮实施记录](IMPLEMENTATION.md)

### S19A-R1-02　含零字符的白名单项仍会在超限诊断中被截断（P1 `OPEN`）

- **已复核**　杀和锦囊均调用 `FormatQuotedStringList`，按元素数和逐项转义记录名单。送审用例与独立探针均证实两条路径可以区分含逗号或引号的单项与双项，反斜杠、回车和换行也按预期编码。同种子基础伤害 3 和 4 仍可区分。跨挂起超限时根命令和响应在两条输入序列中按顺序各记录一次，独立同参数提交仍保留两条。原有浅栈 `N/N+1`、跨挂起累计、下一操作重置、多张判定恰好完成、翻牌和弃牌前拦截、扣血前拦截及回收重洗抽数前拦截均通过。 [杀](../../../Source/HeroKillCore/Private/Effects/HeroKillStrikePlay.cpp#L123) · [锦囊](../../../Source/HeroKillCore/Private/Effects/HeroKillTrickPlay.cpp#L106) · [第 4 轮用例](../../../Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp#L875) · [既有预算用例](../../../Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp#L238) · [输入顺序用例](../../../Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp#L682)
- **剩余阻塞**　`FormatQuotedStringList` 使用 `FString::Printf(TEXT("\"%s\""), *Escaped)` 形成引号项，遇到内嵌 `U+0000` 会丢失后续字符。正式入口接受带长度的 `FString` 名单项，响应逐项匹配时仍考虑长度。预算为 1 的独立探针将普通 `CARD_DEMO_DODGE` 与 `CARD_DEMO_DODGE` 后接 `U+0000` 和 `X` 分别作为两局的唯一名单项。普通项允许交闪，提交后触发子事件超限，带后缀项拒绝同一张闪并保持请求挂起。锦囊使用 `CARD_DEMO_NULLIFY` 得到同样结果。 [格式化器](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L102) · [杀防御预检](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L331) · [锦囊抵消预检](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L380)
- **诊断证据**　保持相同开局、种子及预算，提交相同的 `Pass`（杀）或 `Resolve`（锦囊），两份名单均在扣血前超限，目标体力保持 3。两份诊断中的 `RootCommand`、`OperationInputs` 和 `InputSequence` 完全相同。独立探针 1 项失败，只有该截断场景的 4 条诊断断言失败，自动化完成码 `-1`，Windows 进程退出码 `255`。 [探针报告](../../../AutomationReports/S19A_R4_Reviewer_20261214/probe-verified/index.json) · [本机探针源码](../../../AutomationReports/S19A_R4_Reviewer_20261214/HeroKillS19AR4ReviewerProbe.cpp)
- **恢复条件**　按实际字符串长度编码正式入口接受的名单项并保留其内容，或在分配事件前明确拒绝含零字符的名单项且保证零变更。补杀与锦囊的定向回归，保留逗号、引号、提交顺序、独立同参数提交及全部既有预算拦截断言。

### S19A-R3-01　送审源码中文注释（`RESOLVED`）

- 第 3 轮指出的英文发牌说明已改为中文。对 34 个送审手写源码文件提取并复核 754 条注释，两份 `S19A` 测试及格式化器的说明均通过。 [加固用例发牌说明](../../../Source/HeroKillTests/Private/HeroKillS19AHardeningTest.cpp#L697) · [回归用例发牌说明](../../../Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp#L798) · [格式化器说明](../../../Source/HeroKillCore/Public/Battle/HeroKillBattle.h#L383)

### 第 1 轮归档复核

- 第 1 轮审核与实施正文已从活动区移入归档，保留 `L2`、`REJECTED`、三项原始 P1 问题、实测证据及验证边界。根索引、归档索引和 51 个归档相对链接均可解析，含两份执行者 58 项全量报告、独立 58 项全量报告、两份探针报告和 52 项基线。活动区回写后保留第 2 至第 4 轮。 [归档索引](../INDEX.md) · [第 1 轮归档](../2026-12-13_Step19A_第1轮行动响应预算与异常封口审核/INDEX.md)

### 五项硬门禁

| 门禁 | 结果 | 独立证据 |
| --- | --- | --- |
| 中文注释 | 通过 | `S19A-R3-01` 已核销。 |
| 1000/1500 行数 | 通过 | `Source/` 与 `Tools/` 中 107 个手写源码文件均低于 1000 行，最长为 `HeroKillS19ARegressionTest.cpp` 的 992 行。 |
| UE 5.4.3 Editor 编译 | 通过 | `Tools\Scripts\BuildEditor.bat` 使用 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release` 重编送审的 22 个 C++ 编译单元，`HeroKillEditor Win64 Development` 完成 27/27 个动作，零错误、零警告，退出码 `0`。工具链为 VS2022 14.38.33145 / MSVC 14.38.33130 / SDK 10.0.19041.0。移除临时探针后调用引擎 `Build.bat -NoUBTMakefiles` 重链通过。 [构建日志](../../../AutomationReports/S19A_R4_Reviewer_20261214/build.log) · [重链日志](../../../AutomationReports/S19A_R4_Reviewer_20261214/final-build.log) |
| HeroKill 无头全量回归 | 通过 | 两次通过 `Tools\Scripts\RunHeadlessTests.bat` 独立运行 `StartsWith:HeroKill`。均为 64/64，退出码和完成码均为 `0`，失败、漏跑、警告及进行中均为 0。原 52 项基线和第 3 轮的 63 项均在，仅新增 `HeroKill.S19A.R4.WhitelistBoundaryDiagnostics`。最终报告未发现临时探针，三份 `Config/*.ini` 的 SHA-256 前后一致。 [首次全量报告](../../../AutomationReports/S19A_R4_Reviewer_20261214/index.json) · [最终全量报告](../../../AutomationReports/S19A_R4_Reviewer_20261214/final/index.json) |
| Git 洁净 | 通过 | `git diff --check`、`git diff --cached --check` 与 `Tools\Scripts\GitDiffCheck.bat` 均返回 `0`。已核对未跟踪文件，构建产物与审核报告均在忽略目录。 [Git 门禁日志](../../../AutomationReports/S19A_R4_Reviewer_20261214/git-final.log) |

- **证据边界**　Windows Editor、Core 无头用例和送审源码。零字符场景已在 Step 19A 正式 Core 入参复现。数据派发、技能扣费计次及发布包实机按原计划验收。

## Step 19A 第 3 轮独立审核

- **结论**　`REJECTED`，`L2`，2026-12-14。`S19A-R1-01` 已 `RESOLVED`，`S19A-R1-03` 维持 `RESOLVED`，`S19A-R1-02` 仍为 P1 `OPEN`。P0 无，另记录一项中文注释门禁偏差 `S19A-R3-01`（P2 `OPEN`）。
- **范围**　`main` 工作区第 3 轮送审改动，`HEAD=f4afc85`，Step 19 代码基线 `e7e213e`。依据为定稿 §2、Step 19A 五项硬门禁及第 2 轮恢复条件。 [定稿](../../../PlanDocs/HK-CORE-002/PROPOSAL.md#L40-L86) · [五项硬门禁](../../../.claude/Plan.md#L11) · [第 2 轮归档](../2026-12-13_Step19A_第2轮整改与独立复审审核/REVIEW.md)

### S19A-R1-01　正式用药验证本局回复牌定义（`RESOLVED`）

- `TryStart` 仍接受空 `CardsById`。`TryUseRecoverCard` 在建立根操作和分配 `EventId` 前依次检查定义表非空、实体牌定义存在、定义已启用且含 `EFF_HEAL_HP`，四种拒绝均有明确原因。源码调用链和无头回归核对了拒绝时体力、牌区、移牌序号、事件栈、操作预算、输入历史与三路随机流零变更。合法用药一次消费、回血并完成根事件收尾，既有挂起拒绝和下一合法命令用例均通过。 [开局](../../../Source/HeroKillCore/Private/Battle/HeroKillBattle.cpp#L80) · [正式用药](../../../Source/HeroKillCore/Private/Effects/HeroKillVitality.cpp#L45) · [定向回归](../../../Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp#L532)

### S19A-R1-02　超限诊断丢失防御与抵消白名单的元素边界（P1 `OPEN`）

- **已通过**　同种子、预算 1 时，基础伤害 3 和 4 的超限记录可区分，两种记录中的根命令和触发超限的 `Pass` 都按顺序各出现一次。独立操作重复提交相同的阶段推进仍记录两次。锦囊逐目标参数、延时牌谓词与效果值、回合弃牌实体序列、响应区和槽位均已接入诊断。既有预算用例完整保留，覆盖浅栈 `N/N+1`、跨挂起累计、下一操作重置、多张延时牌恰好结算、第二张翻牌和弃置前拦截、扣血前拦截及空堆回收洗牌抽数前拦截。 [提交与超限记账](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L63) · [诊断顺序用例](../../../Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp#L682) · [判定预算用例](../../../Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp#L238) · [跨挂起预算用例](../../../Source/HeroKillTests/Private/HeroKillS19AHardeningTest.cpp#L508)
- **剩余阻塞**　杀与锦囊直接用 `FString::Join(..., ",")` 记录传入的名单数组。正式入口接受 `{"CARD_DEMO_DODGE,CARD_OTHER"}` 和 `{"CARD_DEMO_DODGE", "CARD_OTHER"}`，两者生成相同的名单文本。响应预检逐项匹配，后一组允许提交 `CARD_DEMO_DODGE`，前一组会拒绝。锦囊的 `CARD_DEMO_NULLIFY` 同样可复现。清单文档约定大写下划线 ID，Core 正式入口目前接受含逗号的名单项，且实际使用该数组判定响应。 [杀名单](../../../Source/HeroKillCore/Private/Effects/HeroKillStrikePlay.cpp#L123) · [锦囊名单](../../../Source/HeroKillCore/Private/Effects/HeroKillTrickPlay.cpp#L106) · [响应预检](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L314) · [清单约定](../../../docs/ManifestSchema.md#L22)
- **独立复现**　相同开局、种子和预算 1 下，交牌时单项名单被预检拒绝并保留请求，双项名单通过预检并在子事件前超限。改用相同的 `Pass`（杀）或 `Resolve`（锦囊）后，两种名单均在扣血前超限且目标仍有 3 点体力，`RootCommand`、`InputSequence` 和 `OperationInputs` 却分别完全相同。独立探针 1 项失败，只有杀、锦囊各三条诊断保真断言失败，自动化结束码为 `-1`，Windows 进程退出码为 `255`。临时探针已移出测试模块。 [探针报告](../../../AutomationReports/S19A_R3_Reviewer_20261214/probe/index.json) · [本机探针源码](../../../AutomationReports/S19A_R3_Reviewer_20261214/HeroKillS19AR3ReviewerProbe.cpp)
- **恢复条件**　对正式入口接受的白名单保留可无歧义恢复的元素边界，或者在根操作开始前按明确的 ID 契约拒绝不可接受的输入并保证零变更。补杀、锦囊的定向回归，并保留同种子伤害区分、根命令和响应的顺序与单次记录、重复参数的独立提交，以及全部既有预算拦截断言。

### S19A-R1-03　延时牌前置预检与部分提交封口（`RESOLVED`）

- 全量回归复验了非法谓词与负摸牌数在移牌前拒绝、下一回合可推进，以及前序判定已提交后发生内部错误时封口。 [延时牌回归](../../../Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp#L386)

### 五项硬门禁

| 门禁 | 结果 | 独立证据 |
| --- | --- | --- |
| 中文注释 | 未通过 | `S19A-R3-01`（P2 `OPEN`）。新测试仍有英文发牌说明，如 `Seat0 hand` 和 `1 -> Seat0 (Delay)`。将送审文件里的此类说明改为中文，保留必要的代码标识符。 [加固用例](../../../Source/HeroKillTests/Private/HeroKillS19AHardeningTest.cpp#L697) · [第 3 轮用例](../../../Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp#L799) |
| 1000/1500 行数 | 通过 | 扫描 `Source/` 与 `Tools/` 中 107 个手写源码文件，最长为 `HeroKillGameDataLoader.cpp` 的 977 行。34 个送审手写文件中最长为 `HeroKillS19ARegressionTest.cpp` 的 875 行，均低于 1000 行预警线。 |
| UE 5.4.3 Editor 编译 | 通过 | `Tools\Scripts\BuildEditor.bat` 解析到 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`。移除审核探针后重编送审的 22 个 C++ 编译单元，`HeroKillEditor Win64 Development` 完成 27/27 个动作，退出码 `0`，零编译错误和警告。工具链为 VS2022 14.38.33145 / MSVC 14.38.33130 / SDK 10.0.19041.0。 [构建日志](../../../AutomationReports/S19A_R3_Reviewer_20261214/final-build.log) |
| HeroKill 无头全量回归 | 通过 | 两次以 `Tools\Scripts\RunHeadlessTests.bat --report-dir <独立目录>` 运行 `StartsWith:HeroKill`，均为 63/63 通过、退出码和完成码均为 `0`。两份用例清单与顺序相同，原 52 项全在，第 2 轮的 61 项全在，仅新增送审的两个第 3 轮用例。失败、漏跑、警告、进行中和最终报告中的审核探针均为 0。三份 `Config/*.ini` 的 SHA-256 前后一致。 [首次报告](../../../AutomationReports/S19A_R3_Reviewer_20261214/index.json) · [最终报告](../../../AutomationReports/S19A_R3_Reviewer_20261214/final/index.json) |
| Git 洁净 | 通过 | `git diff --check`、`git diff --cached --check` 和 `Tools\Scripts\GitDiffCheck.bat` 均返回 `0`。核对了未跟踪的送审源码、归档文档和原有 `Temps/P1.txt`，构建产物与审核报告均在忽略目录中。 [Git 门禁日志](../../../AutomationReports/S19A_R3_Reviewer_20261214/git-final.log) |

- **证据边界**　Windows Editor 构建、Core 无头自动化和送审源码复核。Step 19B、Step 20 和发布包实机按原计划验收。

- Step 19A 第 2 轮完整审核记录已按三轮规则归档：[Step 19A 第 2 轮归档](../2026-12-13_Step19A_第2轮整改与独立复审审核/REVIEW.md)
- Step 19A 第 1 轮完整审核记录已按三轮规则归档：[Step 19A 第 1 轮归档](../2026-12-13_Step19A_第1轮行动响应预算与异常封口审核/REVIEW.md)
- Step 19 已验收归档：[Step 19 归档](../2026-12-13_Step19_技能定义加载多来源注册与出队动态重验审核/INDEX.md)
