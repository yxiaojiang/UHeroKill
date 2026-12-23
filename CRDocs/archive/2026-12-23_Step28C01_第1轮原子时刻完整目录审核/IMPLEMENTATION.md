# Step 28C-01 第 1 轮实施与自测记录（完整归档）

## Step 28C-01 第 1 轮送审（2026-12-22）

- **任务**　Step 28C-01｜原子时刻完整目录
- **Review Tier**　`L2`
- **批准基线**　`b5e5d38`（`Source`/`Content`/`Tools` 树哈希与已验收 `e9f2c18` 一致）
- **候选工作树**　`D:\TEmp\HeroKill-28C01`，分支 `step-28c-01`，尚未提交
- **原工作树**　`D:\TEmp\HeroKill` 保持 Step 29 混合差异，未清理、未覆盖
- **本步范围**　目录快照、写点清单、分类测试与差异台账。不实现 28C-02 运行期事件类型，不迁移业务。

### Step 29 保全隔离

- 保全副本：`D:\TEmp\HeroKill-S29-preserve-20261222`
- 归档：[Step 29 BLOCKED 保全归档](../2026-12-22_Step29_正式牌库未审BLOCKED保全归档/INDEX.md)
- 原 `BLOCKED`、`S29-A01`～`A12`、历史 186/186 自测记录原样保留，不核销
- 候选不含未审正式 JSON、OfficialEquipment/TrickPlay、S29 测试
- `HeroKill_Bundle.md` 与 `Tools/pack_project.py` 仍只留在原工作树

### 实施摘要

1. 测试模块冻结 13 族 164 项独立期望：编号、类别、单位、必含字段、生产入口、旧通知、下一动作、首验步、正式复验步。
2. 按批准基线盘点写点、恢复点、旧通知和旁路，见 [写点清单](../../../docs/S28C01_WritePointInventory.md)。
3. 建立发布责任与差异台账，见 [差异台账](../../../docs/S28C01_GapLedger.md)。
4. 用独立名单核对 39 人 60 技能、55 可授 5 禁授、11 组辅印、30 种 106 张、15 种 17 件装备、7 项授予技能。不读取未审正式 JSON，不从运行期注册表自证。
5. 复活、承接、获牌回血标夹具。旧 005 `28C-01`～`28C-30` 全部给出主责与 `12.12` 再验点。

### 01.01～01.10 验收证据

报告目录相对隔离工作树。定向：[Run_20261222_170200_6f851d](../../../AutomationReports/Run_20261222_170200_6f851d/index.json)。全量终态：[Run_20261222_170251_acbae6](../../../AutomationReports/Run_20261222_170251_acbae6/index.json)。

| 行号 | 测试名 | 断言位置 | 实际结果 | 未验证边界 |
| --- | --- | --- | --- | --- |
| 01.01 | `HeroKill.S28C01.Catalog.CompleteAndMissingId` | `HeroKillS28C01CatalogTest.cpp:45-56`，缺项定位 `HeroKillS28C01Validate.cpp:72-80` | 通过。完整 164 项通过，删除 G04 后按编号报错 | 未实现运行期目录枚举 |
| 01.02 | `HeroKill.S28C01.Catalog.DuplicateUnitAndDanglingRef` | `HeroKillS28C01CatalogTest.cpp:75-89` | 通过。同号冲突定位原编号，悬空 `Z99` 定位对象与引用 | 未做运行期订阅解析 |
| 01.03 | `HeroKill.S28C01.Catalog.FourCategoryDispatchDuty` | `HeroKillS28C01CatalogTest.cpp:120-165` | 通过。前后 144 有派发职责，查记 20 零发动；记录旧零伤跳过伤后派发 | 未接通全场监听，不把旧缺陷写成期望 |
| 01.04 | `HeroKill.S28C01.WritePoints.RootResumeAndDirectEffect` | `HeroKillS28C01CatalogTest.cpp:186-213` | 通过。根命令、恢复、直接效果均追到写点；`ResumeTopFrame` 非唯一发布者 | 恢复路径尚未迁入统一调度 |
| 01.05 | `HeroKill.S28C01.WritePoints.DrawDealReplaceDeathClear` | `HeroKillS28C01CatalogTest.cpp:236-264` | 通过。直接摸、发牌、装备替换、死亡清区均有提交与旧通知位置 | 旁路仍待 06/07 统一采集 |
| 01.06 | `HeroKill.S28C01.Mapping.HeroesSkillsAndGrantFlags` | `HeroKillS28C01MappingTest.cpp:45-62` | 通过。39/60/55/5，禁授无主印正例 | 正式英雄数据留给 31A/32A |
| 01.07 | `HeroKill.S28C01.Mapping.SupportSealFiveStarsEach` | `HeroKillS28C01MappingTest.cpp:78-96` | 通过。11 组各五档，组键不重复 | 正式辅印装配留给 30A |
| 01.08 | `HeroKill.S28C01.Mapping.DeckDefinitionsAndEquipment` | `HeroKillS28C01MappingTest.cpp:111-137` | 通过。30/106、装备 15/17、授予 7 | 未装载未审 official JSON；B439 逐张点数仍待实机 |
| 01.09 | `HeroKill.S28C01.Mapping.ReviveUndertakeAndGainHealAreFixtures` | `HeroKillS28C01MappingTest.cpp:163-184` | 通过。L12 与承接/获牌回血标夹具，不入正式定义 | 夹具轨迹留给 28C-12 |
| 01.10 | `HeroKill.S28C01.Trace.OldThirtyRequirementsOwned` | `HeroKillS28C01MappingTest.cpp:199-221` | 通过。旧 30 行均有主责和 12.12 再验；旧 28C-01 不误认本步 | 旧 30 行业务复验留给对应 06～12 |

测试数量 10 不能代替上表覆盖。全量 184 = 28B 的 174 旧名 + 本步 10 名。

### 五项门禁

1. **中文注释与职责**：新增测试文件均有中文职责、依赖与生命周期说明。生产 Core 未改。
2. **StaticGuard**：退出码 0。末两行：`扫描 217 个手写文件，最长 993 行（Source/HeroKillTests/Private/HeroKillS19ARegressionTest.cpp）。` / `ERROR 0 / WARN 0 / INFO 38`
3. **UE 5.4.3 编译**：`D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，VS 2022 14.38.33145，Windows SDK 10.0.19041.0，BuildEditor 退出 0，未见警告。
4. **自动化**：定向 10/10，退出 0。全量第一次 183/184，唯一失败为既有 `HeroKill.S19B.Tools.BuildPanelLocalHostGuard` 的 Python `WinError 10053`，见 [Run_20261222_170214_8f9d05](../../../AutomationReports/Run_20261222_170214_8f9d05/index.json)。立即重跑 184/184，含全部 174 旧名与 `HeroKill.S19B.Fuzz.RandomActionsInvariant`。该 Host 失败与 2026-12-21 历史记录同类，根因未再扩大。
5. **Git**：`git diff --check` 与 `git diff --cached --check` 无错误。未跟踪仅为 28C-01 测试/文档与 Step 29 归档。`Binaries/`、`Intermediate/`、`Saved/`、`AutomationReports/` 未纳入候选。

### 未验证边界

- 运行期事件类型、全场监听、调度器、业务迁移分别留给 28C-02～11。
- 正式英雄、技能、主辅印、106 张牌的真实来源留给 29A～32K。
- 未验证 UI、Shipping 剔除或发布包。
- 本步不核销正式 Plan，不启动 28C-02。
