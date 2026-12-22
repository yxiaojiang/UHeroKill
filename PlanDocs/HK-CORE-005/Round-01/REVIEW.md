# HK-CORE-005｜第 1 轮独立方案审核

2026-12-22 · Review Tier `L2` · **CHANGES_REQUESTED** · [提案](PROPOSAL.md) · [任务目录](HK-CORE-005/README.md) · [交接状态](STATUS.md)

## 本轮核对了什么

用户要求保留玩法、理顺依赖、补齐验收并保证 Terra 能单步执行。本轮仅审方案。以 [项目规则](../.claude/Rules.md)、[原计划 29～32](../.claude/Plan.md)、[003、004 决定](DECISIONS.md)、[玩法纪要](../.claude/contexts/requirements-2026-12-18.md) 为准，逐份核对提案、[GUIDE](HK-CORE-005/GUIDE.md)、[TRACE](HK-CORE-005/TRACE.md)、29A～32K 全部任务单及 [原审计](../CRDocs/REVIEW.md)。核对 [003 定稿](HK-CORE-003/PROPOSAL.md) 的正式目录与迁移约束，按当前 CRDocs 确认工作状态。

独立检查环境为本机 Windows、PowerShell、Python 3.13.14，main 的 HEAD 为 `e9f2c18`。用 Git 核对索引、已跟踪差异与未跟踪文件，用 Python 从任务单提取行号、前后步、测试前缀及索引计数，检查相对路径，按 count 展开 JSON 并与 TRACE 比较，读取历史报告。检索 Source 下 Core 事件、效果、技能、配印、概率，Data 静态加载与存储，Tests 的 S27/S29 及 Tools/Scripts。下文源码位置按当前混合工作树计。

## 属实

- 39 张单共 **508** 个不同矩阵编号，分组 136/77/143/152，步内连续，逐步前后指向及提案行数一致，所查相对链接的目标文件均存在。43−4+39=78，尚余 46。矩阵行数不能代表测试覆盖。
- [牌堆](../Content/GameData/Decks/official_deck.json) 的 30 个 ID 和 TRACE 逐项份数一致，符合 B438 的 53+36+17，花色为 ♠26/♣26/♥27/♦27。♠2、♣2 各二，♥Q、♦Q 各三。A10 按用户暂用表保留实机标记。TRACE 前后两批分别为 20/32/30/2 和 19/28/25/3。32J-03～08 覆盖五大特例，-09 另验 B388，32K 按 55+55 核算商品并隔离复购，方向成立。
- A01→29D，A02→29F/G/I，A03→29F/J，A04→29K/30E，A05→29H/31D，A06→29B/L/31E/32F，A07→29B 及各模式，A08→29K，A09→29A/L，A10→29A，A11→29E，A12→29B/G，均有主责。保留 TRACE 的后续正式来源复验。借刀仍见 [TrickModes:344～377](../Source/HeroKillCore/Private/Effects/HeroKillTrickModes.cpp#L344) 先弃杀再开子攻击。决斗 [Dispatcher:493](../Source/HeroKillCore/Private/Effects/HeroKillCardPlayDispatcher.cpp#L493) 已传单项列表，29G 要验内容有效和坏配置在支付前拒绝。
- [历史报告](../AutomationReports/Run_20261221_224731_7b18cb/index.json) 记录 186 成功、0 失败，含 12 个 S29 和 S19B 随机不变量。脚本入口齐，RunHeadlessTests.bat 转发参数，[Ue5Tool.py](../Tools/Scripts/Ue5Tool.py#L422) 支持 --filter。本机 D:\Ga\UEEngine\UnrealEngine-5.4.3-release 的 Build.version 为 5.4.3，存在 UnrealEditor-Cmd.exe。强制注入与自然分母的区分符合 [Funnel:42～53](../Source/HeroKillCore/Private/Probability/HeroKillFunnel.cpp#L42)。

## 不成立或说重了

**005-R1-01｜31I 少交一枚主印。** [31I 停点](HK-CORE-005/Steps/31I.md#L61) 写“四技两印”，按 B283～298 和 TRACE 应为四技三印。明确刺秦★3、绝击★4、妙笔★3 各做原生、跨装、同名拒绝及卸下复验，谪仙只验原生及禁装。31I-09 改为本人出牌阶段、每本人回合一次。31J 反查 30 个不同主印 ID，不能到汇总时才补第三枚。

**005-R1-02｜29B、29F 提前要求后步完整入口。** 29B 要逐模式真实挂起，29C/D/E/G 才交各牌，29F-08/09 又在 29G/J 前要求决斗、借刀和追杀。现有 [TrickModes:34～80](../Source/HeroKillCore/Private/Effects/HeroKillTrickModes.cpp#L34) 已把无懈后分流与选牌、摸牌、五谷、决斗、借刀相连，[Dispatcher:578～591](../Source/HeroKillCore/Private/Effects/HeroKillCardPlayDispatcher.cpp#L578) 直接依赖未跟踪的 OfficialTrickPlay。仅隔离工作树不能证明这些切片独立。

最小修正为在 29A 交出按差异块、头文件、实现、数据和测试划分的依赖清单。29B 明确一个可编译的真实基准路径（建议前移无中最小派发与无懈），验层数、换号和恢复。其余模式在 29C/D/E/G 首次接线时各补 29B 原号、子事件前后动作与支付次数，29L 对账。29F 先验既有主动杀、烽火和共用底牌契约，29G/I/J 分别补真实特殊入口。不得借入整份后步实现或以空处理器过关。旧聚合测试标出首次可运行步，保留 28B 基线及此前已接入的全部断言，29L 反查旧 12 项。

**005-R1-03｜一个技能批次不能同时按总数 7 和新增英雄验收。** [加载器:117～166](../Source/HeroKillData/Private/StaticData/HeroKillGameDataLoader.cpp#L117) 读取一份技能表并校验装备引用。[旧 S29:22～31、225](../Source/HeroKillTests/Private/HeroKillS29OfficialCardsTest.cpp#L225) 关闭英雄和印仍读 official_skills.json，断言整表恰 7。31A 要保留装备并扩表，沿用旧总数必然冲突。29A 固定七个装备技能 ID 及授予关系，首个扩表步按 Equipment 子集精确比较，另验总集合无多漏，或保留独立旧批次快照。31J 的 20 人回归与 32A 合批同样明确输入边界，不能改成数量下限。

同时，[SealJson:349～355](../Source/HeroKillData/Private/StaticData/HeroKillSealJson.cpp#L349) 要求授予技能为 MainSeal，[SingleHeroLoadout:335～339](../Source/HeroKillCore/Private/Seals/HeroKillSingleHeroLoadout.cpp#L335) 按技能 ID 查原生重复。31A 需写清原生与授权如何共用业务身份，避免拆 ID 后绕过禁重。补删掉仅由原生专属引用的技能也拒载的反例，不能只靠主印反查。31B 以首个真实对象走通注册、跨装、拒重和卸印，再扩批。

## 遗漏

**005-R1-04｜30A 到 32K 缺少辅印分档契约。** [SealJson:496～508](../Source/HeroKillData/Private/StaticData/HeroKillSealJson.cpp#L496) 支持 star、supportGroupId，[ProgressionJson:483～503](../Source/HeroKillData/Private/StaticData/HeroKillProgressionJson.cpp#L483) 按 itemId 查定义、核对星级并拒绝重号，[购买服务:893～901](../Source/HeroKillData/Private/Storage/HeroKillProgressionService.cpp#L893) 同样按 ID 查找。只交 11 行而让一条定义对应五个同 ID 商品会失败。

建议 30A 固定 11 个组和 55 个唯一分档 ID，每组五档，商品引用对应定义，实例号另计。30B～F 各交真实来源，30F 对账 11 组、55 档、每档 1～50 级公式与异星禁重。30A-02/08 若先用最小持有者，标明正式模式下的夹具边界，31B 首次用真实英雄复跑，32J 再总验。32K 验缺档、错星、重复及购后回读同组互斥。若采用其他键，须说明三个入口如何一致。

**005-R1-05｜32K 缺正式经济数据和建档实现的交付责任。** 当前 Content/GameData 只有四份 official JSON，没有正式养成价表。[ProgressionJson:138、424](../Source/HeroKillData/Private/StaticData/HeroKillProgressionJson.cpp#L138) 是独立解析入口，[S27 经济测试:23～26](../Source/HeroKillTests/Private/HeroKillS27EconomyAndSettlementTest.cpp#L23) 手工加商品。[StorageProgression:186～226](../Source/HeroKillData/Private/Storage/HeroKillStorageProgression.cpp#L186) 建表后以固定 500/50 置福利标志，该段没有按目录初始化 39 人或发体验印。32K 从“用正式 GameData 建档”起步，零赠品且重复打开仍为零也可能通过 -02。

32A 预列商品，32J 交真实 ID。32K 先交外置经济表及带真实主辅印字典的加载路径，列清 B440 配方、B441 福利及 D7 价格的来源和未定值，再接正式建库事务。按 [003 定稿](HK-CORE-003/PROPOSAL.md#L45) 验首次写入名册、约定货币与体验印、福利标志同成同败，失败后重开恰发一次。区分旧档保留与配置赠品，保留 S27 无赠品夹具，不从旧配装臆造库存。禁用测试 Upsert 补名册。先固定开档期望集合与余额，再调试补资、逐笔购入、释放连接重开比对。正式数值未定时列为待裁定，不能以示例值充当事实。

**005-R1-06｜补齐可判定的玩法反例。** 以下是已定规则或正式组合的验收缺口，需写进对应任务及 TRACE。

| 任务 | 最少补验 |
| --- | --- |
| 29C-07、31B-05/06、32D-09 | B137 分测探囊取手、装、判定的归属及撤销。B252～257 设当前体力 1、上限 4、手牌 5，无其他修正弃至 4，再换上限 3 的持印者。起义穿透轻敏、控局、鲁莽，不开无懈。 |
| 31C-05、31G-10～12 | B153 拼赢后选原本不满足豹头的目标，验证无限范围使其强命且探囊距离不变。B226～234 红颜分别弃手牌或装备，空费拒绝，同本人回合再发拒绝，费用不覆盖奸雄、不受洞察、不可集权，32F 用真实来源补验。 |
| 31H-09/14、32G | B436 同一反击场景对比双红与红黑枪，混色不强命、双盾不抽、可正常交闪。B240、B248、B318 验沉鱼后醉酒增伤保留，实伤补新目标，完全闪避强征新目标。 |
| 32F-13、32I-10 | 现表两张借刀均梅花，黑桃借刀主目标禁选应经奸雄换黑桃底牌，另验原生梅花可选。诀别与谪仙分属两名专属英雄，禁止拼在同一濒死者身上。32I 实测诀别截断普通救援与鸩杀，谪仙中断引用 32H-05，另验两专属不可跨装。 |

**005-R1-07｜29K 的首次弃牌与取消缺提交边界。** B437 只明确三区空禁发和至多两张。提案已识别主动零弃待裁定，但 [29K](HK-CORE-005/Steps/29K.md) 先固定防伤再选牌，未规定首选前取消的结果。现有 [装备实现:57～76](../Source/HeroKillCore/Private/Effects/HeroKillOfficialEquipment.cpp#L57) 直接取首项，[旧测试:738～742](../Source/HeroKillTests/Private/HeroKillS29OfficialCardsTest.cpp#L738) 在 Activate 后立即验弃空，不能证明选择权。

29K 前单列用户裁定。若至少弃一，首选合法提交才锁防伤，首选前取消与发动前放弃按 B65/B71 分验剩余询问及原伤害。若允许零弃，单测明确确认零弃与取消的差别。两路均验首弃后提前停止、候选失效重建、旧令牌重试与防伤不回滚。旧测试改走真实选择并保留终态断言。未裁定只阻断相应分支，不默认批准任何一项。

## 顺序

**不改 39 步相对顺序，调整各步交付边界。** 采纳并获准切换后，先保全混合工作树、归档旧 BLOCKED 及原号，确认候选基线含已采纳文档。由同一候选完成构建、测试、审核和提交，下一步从该提交继续。

1. 29A → 29B → 29C → 29D → 29E → 29F → 29G → 29H → 29I → 29J → 29K → 29L。按 02 分配首条路径及复跑，K 前裁定 07。
2. 30A → 30B → 30C → 30D → 30E → 30F。先定分档身份，再收齐行为与目录。
3. 31A → 31B → 31C → 31D → 31E → 31F → 31G → 31H → 31I → 31J。先验扩表兼容与首个真实授权，I 交三印。
4. 32A → 32B → 32C → 32D → 32E → 32F → 32G → 32H → 32I → 32J → 32K。J 收齐正式替换和五大特例，K 完成配置、初始化、交易与重开，均独立通过再进入原 33 → 34 → 35 → 36 → 37 → 38 → 39。

## 未核实

本轮为文档、静态调用链和数据复算，未切候选、运行 UE 构建、StaticGuard 或无头回归，未验证 Terra 实际执行、正式库交易、手游牌面或发布包。A07/A11/A12 需按 TRACE 给出可达轨迹或具体反证。既有实机待核项延续，未将其升级为本轮阻断。

## 结论

**CHANGES_REQUESTED**。问题集中在独立候选能否回归、正式数据能否连通及玩法断言能否判定。请提案方保留本轮正文和附件，下一轮按 005-R1-01～07 逐项回应并同步 GUIDE、TRACE、任务单与索引计数。用户决定是否采纳。当前 [业务 Step 29](../CRDocs/STATUS.md) 仍为 BLOCKED，未授权启动实施。
