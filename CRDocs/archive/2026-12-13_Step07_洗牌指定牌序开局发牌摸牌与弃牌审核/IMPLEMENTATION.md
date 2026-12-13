# 执行者实施与自测记录（IMPLEMENTATION）

> 本文件仅保留当前任务最近 3 轮执行记录、验证证据和未验证边界，最新在前。超过 3 轮前须先归档最旧轮次至 [`archive/INDEX.md`](../INDEX.md)。

## 第 1 轮实施记录 · Step 07（2026-12-13）

- **对应任务**：`Plan.md` Step 07（实现洗牌、测试态指定牌序、开局发牌、摸牌与弃牌）
- **前置交接**：Step 06 已于提交 `6496784` 独立收口。其第 1～2 轮完整审核记录已归档至 [`archive/2026-12-13_Step06_实体牌虚拟牌七大区域与唯一移牌入口审核/INDEX.md`](../2026-12-13_Step06_实体牌虚拟牌七大区域与唯一移牌入口审核/INDEX.md)，并登记于 [`archive/INDEX.md`](../INDEX.md)。归档正文与提交时的活动区一致，仅把相对链接多抬一层。
- **Review Tier**：`L2`（中等级：洗牌可复现、发牌与摸弃经唯一移牌入口、重复弃置不得制造重号）

### 实际改动清单

1. **洗牌与指定牌序**（仍在 `FHeroKillCardZoneManager` 上扩展，未新建垃圾桶类）：
   - [`HeroKillCardZoneManager.h`](../../../Source/HeroKillCore/Public/Decks/HeroKillCardZoneManager.h) 与 [`HeroKillCardZoneManager.cpp`](../../../Source/HeroKillCore/Private/Decks/HeroKillCardZoneManager.cpp)。
   - `ShuffleDrawPile` 只使用 `FHeroKillBattleRng` 的洗牌流，对当前摸牌堆做从末尾向前的 Fisher-Yates。每步用 `TryNextUniform(i + 1)` 得到闭区间 `[0, i]` 的无偏整数并交换，不用浮点截断。抽样先走流副本，成功后才写回摸牌堆和正式洗牌流。技能流与电脑决策流不读取、不推进。洗牌前后实体牌集合不变，牌仍在摸牌堆，只刷新区内顺序。不足两张时不消费随机流。
   - `TryInjectFixedDrawOrder` 是测试/固定夹具路径：指定序列必须与当前摸牌堆同一集合，否则整次拒绝且原序不变。本方法不接收随机管理器，因此跳过洗牌、不推进任何随机流。
2. **开局发牌、摸牌与弃牌**（跨区移动全部经 `MoveCards`）：
   - `DealOpeningHands` 按轮次、每轮从座位 0 到末座各发一张，插入手牌末尾。牌顶先到座位 0。整批一次提交。张数不足以发满时整批拒绝、局面零变更，不发残局，也不回收弃牌堆。
   - `DrawCards` 从索引 0 起按序摸。牌顶第一张先入手牌末尾，摸牌堆余量精确减去实得张数。请求 `K` 而当时只剩 `M < K` 时，只移走这 `M` 张，并把 `Availability` 标为 `EHeroKillDrawAvailability::ShortfallNoRecycle`。这是 Step 07 的最小行为：不重洗弃牌堆，不从手牌、结算区、装备区、判定区、移出区补牌。`Exhausted` / `RecycleDisabled` 与跨末尾补摸留给 Step 08。
   - `DiscardCards` 只接受指定座位的手牌、装备区或判定区。已在弃牌堆的再次请求整批拒绝，诊断写明该牌已不在手牌，弃牌堆不产生重号。
   - 公开结果类型：`FHeroKillOpeningDealResult`、`FHeroKillDrawResult`、`FHeroKillDiscardResult`，以及枚举 `EHeroKillDrawAvailability`。
   - `HeroKillCore.Build.cs` 未改，模块仍只依赖 UE `Core`。
3. **无头回归** [`HeroKillS07ShuffleDealDrawDiscardTest.cpp`](../../../Source/HeroKillTests/Private/HeroKillS07ShuffleDealDrawDiscardTest.cpp)：
   - `HeroKill.S07.Shuffle.SameSeedOrderReproducible`
   - `HeroKill.S07.FixedOrder.OpeningDealHandsAndRemainder`
   - `HeroKill.S07.Draw.TopThreeOrderAndRemainder`
   - `HeroKill.S07.Discard.RepeatDiscardRejected`

### 实测验证证据

1. **UE 5.4.3 Editor 编译门禁**：
   - 命令：`Tools\Scripts\BuildEditor.bat`（引擎 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`，工具链 VS2022 14.38.33145 / MSVC 14.38.33130 / WinSDK 10.0.19041.0）。
   - 区域管理器与首版测试一起编译时为 8/8 动作，耗时 `26.10s`，退出码 `0`，日志无错误行、无警告行。
   - 补上「开局余牌不足整批拒绝」断言后，对最终源码再跑同一脚本：4/4 动作（重编并重链测试模块，核心对象已是最新），耗时 `5.98s`，退出码 `0`，日志无错误行、无警告行。
2. **连续两次独立无头自动化测试与配置不变性**（对应上述最终测试二进制）：
   - `Tools\Scripts\RunHeadlessTests.bat --report-dir AutomationReports\S07_R1_Run1` 与 `AutomationReports\S07_R1_Run2`：两次进程退出码均为 `0`，均输出 `**** TEST COMPLETE. EXIT CODE: 0 ****`。
   - 两份 `index.json` 均为 `succeeded=19, failed=0, notRun=0, inProcess=0, succeededWithWarnings=0`，发现的 19 项与源码声明的 `HeroKill.S01.*`～`HeroKill.S07.*` 一致。[第一次报告](../../../AutomationReports/S07_R1_Run1/index.json) · [第二次报告](../../../AutomationReports/S07_R1_Run2/index.json)
   - 两次运行前后三份配置 SHA-256 相同：`DefaultEngine.ini` = `DC7B5493EEBB3706649F2AA49650715D62BD0A60A4BB51EB5198A0F044260CA9`，`DefaultGame.ini` = `57A6E2062B1D8DC10FA90CAD5BDEC7A98E7A2E8DD2B5B043EF32F24BE2D86AF2`，`DefaultInput.ini` = `640A118BBB5F7744E4F214A3DEDA7ABB70492FBBD486F32E4CFDE73F829B5C53`。
3. **物理行数、全中文注释与 Git 洁净门禁**：
   - 本步触及的手写源码物理行数：`HeroKillCardZoneManager.h` 394 行，`HeroKillCardZoneManager.cpp` 788 行，`HeroKillS07ShuffleDealDrawDiscardTest.cpp` 304 行。最大 788 行，低于 1000 行预警线与 1500 行硬上限。类、结构体与公开方法使用中文注释，写明职责、依赖、生命周期或用途、参数、返回值与错误。
   - 回写本记录后 `Tools\Scripts\GitDiffCheck.bat` 退出码 `0`。未纳入 `Binaries/`、`Intermediate/`、`Saved/`、`DerivedDataCache/`、`AutomationReports/`。本步代码与活动记录均未提交。

### 未验证边界

- 摸牌余量不足时，本步只保证实得当时牌顶的牌、余量精确，并返回 `ShortfallNoRecycle`。不重洗弃牌堆，不实现 `Exhausted` / `RecycleDisabled`，也不做五区隔离补摸。
- 开局发牌在张数不够时整批拒绝。它不改成部分发牌，也不把弃牌堆洗回摸牌堆。
- 跨末尾弃牌回收、五区隔离与 10 万次移牌守恒压力回归属于 Step 08。发布包属于 Step 35。本步没有这些代码。
