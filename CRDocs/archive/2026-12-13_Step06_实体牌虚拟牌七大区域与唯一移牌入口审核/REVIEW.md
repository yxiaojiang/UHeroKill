# 独立审核记录（REVIEW）

> 本文件仅保留当前任务最近 3 轮独立审核/整改交接，最新在前。超过 3 轮前须先归档最旧轮次至 [归档索引](../INDEX.md)。

## 第 2 轮独立审核

- **任务、日期与基线**　Step 06 · 2026-12-13 · `main` 上以 `becb5bd` 为基线的待提交改动。
- **审核等级与结论**　L2 · `APPROVED`。S06-01、S06-02 均已 `RESOLVED`，本轮未发现新增分级问题。Step 06 待用户验收核销。

### S06-01 · P1 · `RESOLVED` · 未定义的插入位置导致非法批次提交

`MoveCards` 在阶段 1 逐项要求 `InsertPosition` 只能为 `Back` 或 `Front`。该判断位于任何区域移除、插入和 `MoveSeq` 递增之前。其他底层值立即返回：成功标志保持失败，记录列表保持为空，诊断写明失败请求项的索引和枚举数值。阶段 2 才从源位置移除并插入目标。顺序容器的追加分支在前置校验之后执行，并以 `check` 固定插入位置为 `Back`。[前置校验](../../../Source/HeroKillCore/Private/Decks/HeroKillCardZoneManager.cpp#L256-L265) · [提交阶段](../../../Source/HeroKillCore/Private/Decks/HeroKillCardZoneManager.cpp#L287-L304) · [插入分支](../../../Source/HeroKillCore/Private/Decks/HeroKillCardZoneManager.cpp#L157-L166)

混合批次回归在 `HeroKill.S06.SingleMoveEntry.AtomicBatchRejection`。布阵移出实体牌 1、2、3、7 后，摸牌堆按展开顺序重排为 `[4, 5, 6, 8]`。下一批次的首项以 `Back` 把实体牌 4 从摸牌堆声明移入座位 0 手牌，次项把实体牌 5 的插入位置设为底层值 `2`。用例断言整批失败、诊断同时包含「第 1 项」和「2」、记录数为 0，并核对摸牌堆、座位 0/1 手牌、弃牌堆、座位 0 武器槽、`MoveSeq` 与全局守恒保持布阵快照。实体牌 4 和 5 的归属仍是摸牌堆，区内顺序分别为 0 和 1。[混合批次](../../../Source/HeroKillTests/Private/HeroKillS06CardsAndZonesTest.cpp#L388-L408)

`Front` 与 `Back` 的顺序语义仍由 `HeroKill.S06.EntityInstantiation.UniqueIdsAndSeatIsolation` 锁定。弃牌堆已有实体牌 1 时，同批以 `Front` 插入实体牌 7，结果为 `[7, 1]`，区内顺序为 0 和 1。座位 0 出牌并摸牌后手牌为 `[2, 6]`，该顺序依赖默认 `Back` 追加。两次无头运行中这两项用例均为 Success，条目错误数和警告数均为 0。[Front 断言](../../../Source/HeroKillTests/Private/HeroKillS06CardsAndZonesTest.cpp#L163-L178) · [Back 手牌顺序](../../../Source/HeroKillTests/Private/HeroKillS06CardsAndZonesTest.cpp#L119-L131)

### S06-02 · P2 · `RESOLVED` · 移牌数据结构的中文注释缺少依赖和生命周期

`EHeroKillZoneInsertPosition`、`FHeroKillCardMoveItem`、`FHeroKillCardMoveBatchRequest`、`FHeroKillCardMoveRecord`、`FHeroKillCardMoveResult` 与 `FSeatPrivateZones` 均写明职责、依赖和生命周期边界。依赖所列类型与字段及所在类一致：请求项依赖实体牌、位置和插入枚举，批次与结果依赖对应记录类型和 UE 容器，座位容器依赖装备槽枚举，并声明为管理器私有嵌套值、随管理器创建与销毁。[移牌数据结构](../../../Source/HeroKillCore/Public/Decks/HeroKillCardZoneManager.h#L12-L118) · [座位容器](../../../Source/HeroKillCore/Public/Decks/HeroKillCardZoneManager.h#L207-L218)

### 五项门禁

| 门禁 | 独立复核结果 |
| --- | --- |
| 全中文注释 | 五个新增源码文件的注释使用中文。S06-02 所列类型及插入位置枚举已补齐职责、依赖和生命周期。追加分支说明了该路径须已由前置校验限定为 `Back`。 |
| 手写源码行数 | 五个新增源码文件按物理行分别为 261、487、221、247、411 行，最大 487 行，低于 1000 行预警线及 1500 行硬上限，与第 2 轮实施记录一致。[核对日志](../../../AutomationReports/Reviewer_S06_R2/Evidence.log) |
| UE 5.4.3 Editor 编译 | 工作区 `BuildEditor.bat` 退出 0，目标已是最新，两份目标对象文件的写入时间不早于对应源码。删除这两个对象文件后重编，7/7 个动作完成，日志无错误行、无警告行，退出 0。引擎为 `D:/Ga/UEEngine/UnrealEngine-5.4.3-release`，工具链为 VS2022 14.38.33145、MSVC 14.38.33130、Windows SDK 10.0.19041.0。[首次日志](../../../AutomationReports/Reviewer_S06_R2/Build.log) · [重编日志](../../../AutomationReports/Reviewer_S06_R2/Rebuild.log) |
| 无头自动化回归 | 两次 `RunHeadlessTests.bat` 均使用新报告目录，进程退出 0，并输出完成标记。与源码声明逐名核对为同一组 15/15 通过，0 失败、0 漏跑、0 带警告，条目错误数为 0。三份 `Config/*.ini` 的 SHA-256 在两次运行前后相同。[第一次报告](../../../AutomationReports/Reviewer_S06_R2/Run1/index.json) · [第二次报告](../../../AutomationReports/Reviewer_S06_R2/Run2/index.json) · [核对日志](../../../AutomationReports/Reviewer_S06_R2/Evidence.log) |
| Git 洁净 | 13 个候选路径均纳入临时索引双检。`git add -N -A` 后 `git diff --check` 退出 0；独立临时索引 `git add -A` 后 `git diff --cached --check` 退出 0。`GitDiffCheck.bat` 退出 0。真实索引哈希、修改时间及空暂存区保持一致，候选路径无构建生成物。[全量双检](../../../AutomationReports/Reviewer_S06_R2/TempIndex.log) · [项目门禁](../../../AutomationReports/Reviewer_S06_R2/GitDiffCheck.log) |

证据覆盖 Windows Editor 编译和无头纯 C++ 复核。洗牌、发牌与摸弃由 Step 07 验证，弃牌回收与 10 万次守恒压力回归由 Step 08 验证，发布包由 Step 35 验证。本轮仅回写审核文档。

---

## 第 1 轮独立审核

- **任务、日期与基线**　Step 06 · 2026-12-13 · `main` 上以 `becb5bd` 为基线的待提交改动。
- **审核等级与结论**　L2 · `REJECTED`。0 项 P0、1 项 P1、1 项 P2，均按下列记录处置。Step 06 待整改复审。

### 审核问题

#### S06-01 · P1 · OPEN · 未定义的插入位置导致非法批次提交

`FHeroKillCardMoveItem::InsertPosition` 声明 `Back`、`Front` 两种合法值。`MoveCards` 前置校验逐项检查源/目标位置与装备槽占用，遗漏这个字段。提交时，非 `Front` 的值进入追加分支。因插入位置决定目标区域牌序，错误值会被当作有效移动写入局面与移牌记录。[请求字段](../../../Source/HeroKillCore/Public/Decks/HeroKillCardZoneManager.h#L12-L40) · [前置校验](../../../Source/HeroKillCore/Private/Decks/HeroKillCardZoneManager.cpp#L204-L253) · [插入分支](../../../Source/HeroKillCore/Private/Decks/HeroKillCardZoneManager.cpp#L155-L170)

隔离 UE 自动化复现从同一摸牌堆移两张牌到座位 0 手牌。首项合法，次项 `InsertPosition` 底层值为 `2`。实际返回成功，错误原因为空，两张牌均进入手牌，摸牌堆发生变化，产出 2 条记录且 `MoveSeq` 从 0 增至 2。此行为违反 Step 06 对非法请求整批零变更的契约。[验收基线](../../../.claude/Plan.md) · [复现源码](../../../AutomationReports/Reviewer_S06_R1/IsolatedProject/Source/HeroKillTests/Private/HeroKillS06ReviewerTest.cpp) · [复现报告](../../../AutomationReports/Reviewer_S06_R1/IsolatedRunWithFixtures/index.json)

**复审验收**　在任何区域或序号变更前拒绝未定义插入位置，诊断定位请求项及非法值。将混合批次纳入 `HeroKill.S06.*` 回归，验证失败标志、非空诊断、空记录和归属、区内顺序、`MoveSeq` 均不变，并保留 `Front` 与 `Back` 的有效语义。

#### S06-02 · P2 · OPEN · 移牌数据结构的中文注释缺少依赖和生命周期

`FHeroKillCardMoveItem`、`FHeroKillCardMoveBatchRequest`、`FHeroKillCardMoveRecord`、`FHeroKillCardMoveResult` 与内部的 `FSeatPrivateZones` 已有中文用途说明，仍需补齐各自依赖和生命周期边界，以满足项目注释门禁。[移牌数据结构](../../../Source/HeroKillCore/Public/Decks/HeroKillCardZoneManager.h#L24-L107) · [座位容器](../../../Source/HeroKillCore/Public/Decks/HeroKillCardZoneManager.h#L195-L202)

### 核心契约复核

| 范围 | 独立复核结果 |
| --- | --- |
| 实体牌实例与唯一 ID | 先校验牌表，在临时管理器按份数展开并依次分配从 1 开始的 ID，通过守恒检查后提交初始状态。同定义、同花色、同点数副本 ID 不同。既有回归覆盖失败初始化及合法流转后的守恒。[实例化源码](../../../Source/HeroKillCore/Private/Decks/HeroKillCardZoneManager.cpp#L36-L89) · [用例](../../../Source/HeroKillTests/Private/HeroKillS06CardsAndZonesTest.cpp#L61) |
| 虚拟牌 `0..N` | 工厂校验所引用实体存在、底牌 ID 无重复、定义及技能 ID 非空、绑定事件非零。0 张为无花色、无色、无点数且无需实体移牌，1 张完整继承，多张逐一比较，只有全同花色或全同颜色才继承对应属性，点数始终为空。构造只读注册表，实体牌数不变。[派生源码](../../../Source/HeroKillCore/Private/Cards/HeroKillRuntimeCards.cpp#L165-L261) · [用例](../../../Source/HeroKillTests/Private/HeroKillS06CardsAndZonesTest.cpp#L195) |
| 七大区域隔离 | 区域容器为私有成员，公开查询返回只读引用、只读指针或值。手牌和判定按座位隔离，装备按座位与槽位隔离，结算以归属事件过滤。既有回归覆盖七区流转、座位 0 手牌变动后座位 1 牌序不变、同批卸旧装新和守恒。[容器声明](../../../Source/HeroKillCore/Public/Decks/HeroKillCardZoneManager.h#L195-L230) · [守恒源码](../../../Source/HeroKillCore/Private/Decks/HeroKillCardZoneManager.cpp#L317-L428) |
| 唯一移牌入口 | 已验证重复 ID、错源区、错源座、未知实体、槽位冲突、无效目标结算事件及同位移牌等已覆盖输入的整批拒绝。合法批次先移出再插入，记录源区原始索引与目标区最终索引。未定义插入位置的原子拒绝失败，见 S06-01。[提交源码](../../../Source/HeroKillCore/Private/Decks/HeroKillCardZoneManager.cpp#L173-L315) · [既有负例](../../../Source/HeroKillTests/Private/HeroKillS06CardsAndZonesTest.cpp#L286) |

### Step 05 归档完整性

归档的 `STATUS.md`、`REVIEW.md`、`IMPLEMENTATION.md` 与 `becb5bd` 的原文件逐份比对，正文一致，迁移后的链接指向对应归档文件或同一证据。归档内链接和根索引入口共核验 35 条本地链接，含锚点，全部有效。任务索引保留第 1 轮 L2 `APPROVED`、日期、提交号和检索关键词，原审核结论及证据边界完整。[Step 05 归档](../2026-12-13_Step05_PCG32随机源拒绝采样与三路流隔离审核/INDEX.md) · [核对日志](../../../AutomationReports/Reviewer_S06_R1/Evidence.log)

### 五项门禁

| 门禁 | 独立复核结果 |
| --- | --- |
| 全中文注释 | 五个新增源码文件的注释使用中文。移牌数据结构的依赖及生命周期说明不完整，见 S06-02。 |
| 手写源码行数 | 五个新增源码文件按物理行分别为 261、474、221、231、387 行，最大 474 行，低于 1000 行预警线及 1500 行硬上限。实施记录的计数偏低，本轮以物理行统计为准。[核对日志](../../../AutomationReports/Reviewer_S06_R1/Evidence.log) |
| UE 5.4.3 Editor 编译 | 工作区重跑 `Tools/Scripts/BuildEditor.bat` 退出 0，目标已是最新。源码哈希一致的隔离副本另加独立复现用例，实际完成 30/30 个编译及链接动作，退出 0，0 编译错误、0 编译警告。引擎为 `D:/Ga/UEEngine/UnrealEngine-5.4.3-release`，工具链为 VS2022 14.38.33145、MSVC 14.38.33130、Windows SDK 10.0.19041.0。[工作区日志](../../../AutomationReports/Reviewer_S06_R1/Build.log) · [隔离编译日志](../../../AutomationReports/Reviewer_S06_R1/IsolatedBuild.log) |
| 无头自动化回归 | 两次工作区 `RunHeadlessTests.bat` 均使用新报告目录，进程退出 0、正常输出完成标记，和源码声明逐名核对均为同一组 15/15 通过，0 失败、0 漏跑、0 带警告。每轮前三份 `Config/*.ini` SHA-256 与运行后相同。隔离首跑漏复制 Step 02 文档夹具，补齐后再跑得到 15 通过、1 失败、0 漏跑，唯一失败项为 S06-01 复现。原子拒绝关键负例未通过。[第一次报告](../../../AutomationReports/Reviewer_S06_R1/Run1/index.json) · [第二次报告](../../../AutomationReports/Reviewer_S06_R1/Run2/index.json) · [隔离复现](../../../AutomationReports/Reviewer_S06_R1/IsolatedRunWithFixtures/index.json) |
| Git 洁净 | `GitDiffCheck.bat`、含新增文件的临时索引 `git diff --check` 与 `git diff --cached --check` 均退出 0。核对全部 13 个候选路径，构建产物均未进入候选集，真实索引哈希、修改时间及暂存内容保持一致。[项目门禁](../../../AutomationReports/Reviewer_S06_R1/GitDiffCheck.log) · [全量双检](../../../AutomationReports/Reviewer_S06_R1/TempIndex.log) |

证据覆盖 Windows Editor 编译和无头纯 C++ 复核。洗牌、发牌与摸弃由 Step 07 验证，弃牌回收与 10 万次守恒压力回归由 Step 08 验证，发布包由 Step 35 验证。本轮仅回写审核文档，复现代码位于 Git 忽略的隔离副本。
