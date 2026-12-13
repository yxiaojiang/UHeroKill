# 执行者实施与自测记录（IMPLEMENTATION）

> 本文件仅保留当前任务最近 3 轮执行记录、验证证据和未验证边界，最新在前。超过 3 轮前须先归档最旧轮次至 [`archive/INDEX.md`](../INDEX.md)。

## 第 1 轮实施记录 · Step 09（2026-12-13）

- **对应任务**：`Plan.md` Step 09（加载英雄基础定义与双座位对局初始化）
- **前置交接**：Step 08 已于提交 `fb58ac6` 独立收口。其第 1 轮完整审核记录已归档至 [`archive/2026-12-13_Step08_跨末尾弃牌回收五区隔离与十万次守恒压测审核/INDEX.md`](../2026-12-13_Step08_跨末尾弃牌回收五区隔离与十万次守恒压测审核/INDEX.md)，并登记于 [`archive/INDEX.md`](../INDEX.md)。归档正文与提交时的活动区一致，仅把相对链接多抬一层。
- **Review Tier**：`L2`（中等级：英雄整批校验、双座位隔离、开局发牌守恒）

### 实际改动清单

1. **英雄运行时模型放在 Core，JSON 放在 Data**：
   - [`HeroKillHeroDefinition.h`](../../../Source/HeroKillCore/Public/Heroes/HeroKillHeroDefinition.h) / [`.cpp`](../../../Source/HeroKillCore/Private/Heroes/HeroKillHeroDefinition.cpp)：`Validate` 拒绝体力上限 `<= 0`、初始体力越出 `1..MaxHp`、负数印槽，以及非「字母、数字、下划线」的技能 ID。
   - [`HeroKillPlayerState.h`](../../../Source/HeroKillCore/Public/Players/HeroKillPlayerState.h) / [`.cpp`](../../../Source/HeroKillCore/Private/Players/HeroKillPlayerState.cpp)：座位、英雄快照、体力、存活标志、持续状态、回合计数，以及指向共享牌区的手牌/判定/装备视图。
   - [`HeroKillBattle.h`](../../../Source/HeroKillCore/Public/Battle/HeroKillBattle.h) / [`.cpp`](../../../Source/HeroKillCore/Private/Battle/HeroKillBattle.cpp)：`TryStart` 深拷贝牌表和双方英雄，展开共享牌堆，并调用已有的 `DealOpeningHands`。失败不替换当前对局。回合计数保持 0，没有六阶段。
   - `HeroKillCore` 的构建文件未改，仍只依赖 UE `Core`。
2. **整批英雄校验**：
   - 默认批次增加 `Heroes/demo_heroes.json`。解析在 [`HeroKillHeroJson.cpp`](../../../Source/HeroKillData/Private/StaticData/HeroKillHeroJson.cpp)。路径解析拆到 [`HeroKillGameDataPath.cpp`](../../../Source/HeroKillData/Private/StaticData/HeroKillGameDataPath.cpp)，使 [`HeroKillGameDataLoader.cpp`](../../../Source/HeroKillData/Private/StaticData/HeroKillGameDataLoader.cpp) 保持 919 行。
   - 任一英雄诊断失败则整批不发布新快照，存储层旧快照不变。
   - [`HeroKillS04GameDataLoaderTest.cpp`](../../../Source/HeroKillTests/Private/HeroKillS04GameDataLoaderTest.cpp) 的临时目录补复制英雄文件，避免旧负例因为缺这份默认文件而提前返回。
3. **冻结 Schema 与演示文件的差异**：
   - 没有修改 `docs/ManifestSchema.md`，也没有修改 `Content/GameData/Heroes/demo_heroes.json`。
   - 必填字段仍是 `heroId`、`name`、`maxHp`、`initialHp`、`innateSkillIds`、`enabled`。
   - 计划里的阵营、主印槽、辅印槽、资源路径在模型里存在。JSON 没写时分别缺省为空字符串、`0`、`0`、空字符串，所以旧演示文件仍能整批通过。写出来则按严格类型读入，负数槽位被拒绝。
4. **无头回归** [`HeroKillS09HeroAndBattleTest.cpp`](../../../Source/HeroKillTests/Private/HeroKillS09HeroAndBattleTest.cpp)：
   - `HeroKill.S09.HeroJson.LoadAndRejectIllegalFields`
   - `HeroKill.S09.Battle.DualSeatIsolationAndDealConservation`

### 实测验证证据

1. **UE 5.4.3 Editor 编译门禁**：
   - 命令：`Tools\Scripts\BuildEditor.bat`（引擎 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，工具链 VS2022 14.38.33145 / MSVC 14.38.33130 / WinSDK 10.0.19041.0）。
   - 16/16 动作完成，耗时 `12.68s`，退出码 `0`，日志无错误行、无警告行。
2. **连续两次独立无头自动化测试与配置不变性**：
   - `Tools\Scripts\RunHeadlessTests.bat --report-dir AutomationReports\S09_R1_Run1` 与 `AutomationReports\S09_R1_Run2`：两次进程退出码均为 `0`，均输出 `**** TEST COMPLETE. EXIT CODE: 0 ****`。
   - 两份 `index.json` 均为 `succeeded=24, failed=0, notRun=0, inProcess=0, succeededWithWarnings=0`。[第一次报告](../../../AutomationReports/S09_R1_Run1/index.json) · [第二次报告](../../../AutomationReports/S09_R1_Run2/index.json)
   - 两次运行前后三份配置 SHA-256 相同：`DefaultEngine.ini` = `DC7B5493EEBB3706649F2AA49650715D62BD0A60A4BB51EB5198A0F044260CA9`，`DefaultGame.ini` = `57A6E2062B1D8DC10FA90CAD5BDEC7A98E7A2E8DD2B5B043EF32F24BE2D86AF2`，`DefaultInput.ini` = `640A118BBB5F7744E4F214A3DEDA7ABB70492FBBD486F32E4CFDE73F829B5C53`。
3. **物理行数、全中文注释与 Git 洁净门禁**：
   - 本步手写源码最大文件是 `HeroKillGameDataLoader.cpp`，919 行。英雄解析 221 行，路径解析 94 行，对局实现 94 行，Step 09 测试 277 行。均低于 1000 行预警线与 1500 行硬上限。公开类型和方法使用中文注释。
   - 回写本记录后 `Tools\Scripts\GitDiffCheck.bat` 退出码 `0`。未纳入构建目录和 `AutomationReports/`。本步代码与活动记录均未提交。

### 未验证边界

- 技能 ID 只校验格式和同一英雄内不重复，不在本步加载技能 JSON 做跨文件存在性核对。Step 02 夹具测试仍覆盖演示文件里的技能引用。
- 回合计数和整局计数只是初值 0。没有六阶段、回合末清理或操作权限，这些留在 Step 10。
- 发布包留在 Step 35。
