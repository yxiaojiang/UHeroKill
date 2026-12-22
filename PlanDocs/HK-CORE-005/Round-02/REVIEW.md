# HK-CORE-005｜第 2 轮独立复审

2026-12-22 · Review Tier `L2` · **CHANGES_REQUESTED** · [本轮提案](PROPOSAL.md) · [上轮审核](HK-CORE-005/Round-01/REVIEW.md) · [状态](STATUS.md)

## 本轮核对了什么

按[交接规则](README.md)、[项目规则](../.claude/Rules.md)、[执行计划](../.claude/Plan.md)、[已采纳决定](DECISIONS.md)与[最新玩法纪要](../.claude/contexts/requirements-2026-12-18.md)复审。对照第 1 轮原件逐份核对[全部 39 张任务单](HK-CORE-005/README.md)、[GUIDE](HK-CORE-005/GUIDE.md)、[TRACE](HK-CORE-005/TRACE.md)和七条回应。用户已裁定 B437，整套计划尚未采纳。下列核销仅针对方案。

本机 Windows / PowerShell / Python 3.13.14，main，HEAD `e9f2c18`。检查 Git 混合工作树、Content/GameData 正式四表、Source 下 Core 的效果、技能和配印，Data 的加载和存储，Tests 的 S27、S29，以及 Tools/Scripts。核对本机 D:/Ga/UEEngine/UnrealEngine-5.4.3-release 的 Build.version 和 UnrealEditor-Cmd.exe。三个门禁脚本存在，[定向与全量参数](../Tools/Scripts/Ue5Tool.py#L422)与 GUIDE 一致。

## 属实

独立复算结果如下。

- [上轮校验清单](HK-CORE-005/Round-01/SHA256.txt) 45 份原件全部匹配。逐文件提取到 155、81、157、170 行，合计 **563** 个不同编号。前置、下一步、前缀、索引及停点行数一致。当前轮相对链接目标存在。
- [28B 报告](../AutomationReports/Run_20261221_195234_6cc6bb/index.json)的 174 个名称与 TRACE 分配的 12 个旧 S29 名称并集，精确等于[历史 186 项](../AutomationReports/Run_20261221_224731_7b18cb/index.json)。12 项也与三个 S29 源文件的注册名一致。牌堆展开 106 张、30 个 ID，逐项份数与 TRACE 一致，七对装备授予及 Equipment 来源与 GUIDE 一致。
- [原审计](../CRDocs/REVIEW.md) A01～A12 均保留主责及复验去向。A08 原记录中的少弃诉求已由用户新裁定取代。其余原审计项的业务核销仍归 CRDocs。

| 原意见 | 复审结论 | 核销依据 |
| --- | --- | --- |
| 005-R1-01 | 已核销 | [31I](HK-CORE-005/Steps/31I.md) 第 09、16 行及停点统一为本人出牌阶段、每本人回合一次，四技三印，谪仙专属。31J 精确反查 30 枚主印。 |
| 005-R1-02 | 已核销 | 29A 分离四表、加载和旧测试依赖。29B 先走无中，C/D/E/G 分模式补验。29F 先走主动杀与烽火，G/H/I/J 补借刀、实装、双底牌、追杀。29L-12 逐名收齐。旧 [S29:204～275](../Source/HeroKillTests/Private/HeroKillS29OfficialCardsTest.cpp#L204) 可分出加载断言，29G 预置武器与 29H 自然装配职责已分开。 |
| 005-R1-03 | 已核销 | 29A-12 与 31A-11～13 分开七对装备、扩表全集和来源。开放技能共用 ID，与 [SealJson:355](../Source/HeroKillData/Private/StaticData/HeroKillSealJson.cpp#L355) 的授予限制和 [SingleHeroLoadout:337](../Source/HeroKillCore/Private/Seals/HeroKillSingleHeroLoadout.cpp#L337) 的禁重判断相容。31B 首验，五个专属均有删定义反例，32J-16 验 67 项及前批投影。 |
| 005-R1-04 | 已核销 | 30A 固定 11 组、55 档，30B～F 分交 15/10/5/15/10 档。30F 验 2750 个阈值，31B、32J 换真实宿主。商品按档引用、库存按实例区分，符合 [ProgressionJson:486～503](../Source/HeroKillData/Private/StaticData/HeroKillProgressionJson.cpp#L486) 与 [购买入口](../Source/HeroKillData/Private/Storage/HeroKillProgressionService.cpp#L901)。 |
| 005-R1-05 | 已核销 | [32K](HK-CORE-005/Steps/32K.md) 已承担经济表、正式字典、建档与迁移事务，明确替代[固定 500/50](../Source/HeroKillData/Private/Storage/HeroKillStorageProgression.cpp#L226)。验 39 人、非空赠品、失败回滚重试、旧档隔离、110 笔增量与重开分账。未定价格不得按示例签收。 |
| 005-R1-06 | 已核销 | 29C-13、31B-18、31C-15、31G-16～18、31H-17～18、32D-16、32F-17～18、32G-15～16 补齐三区、上限、范围、红颜、转移和反击。实表借刀为梅花 Q/K，黑桃改由奸雄提供。32I-10/15 与 32H-05 分局验专属。32J 五项特例仍在。 |
| 005-R1-07 | 部分核销，保留原号 | 发动前放弃、三区空禁发、确认即防伤、两次选择均禁取消、手牌盲选、装判明选、同区跨区、解绑与终局均已明确。初始仅一张但首弃后补牌时，实施顺序与验收行仍给出相反结果。 |

## 不成立或说重了

**005-R1-07 仍未闭合。** [29K 实施顺序第 2 条](HK-CORE-005/Steps/29K.md#L24) 把应弃数固定为确认时可弃数与 2 的较小值，[29K-04](HK-CORE-005/Steps/29K.md#L42) 要求唯一牌弃掉即结束。[29K-16](HK-CORE-005/Steps/29K.md#L55) 却要求恢复后有牌继续。[现行 B437](../.claude/contexts/requirements-2026-12-18.md#L403) 明定每弃一张按实际剩余候选继续，确认时锁定的是防伤。初始数量不能决定子事件后的候选是否耗尽。

可达反例为目标有强运，只有一张手牌，装备、判定区为空，牌堆至少两张，无其他效果或终局。攻击者确认龙鳞刀并弃掉该手牌。[B339～345](../.claude/contexts/requirements-2026-12-18.md#L319) 要求强运立即摸二，依 B74 先结子事件。按固定应弃数会停在一弃、目标手牌两张。按 B437 应重新签发第二次盲选，弃满二后目标手牌一张，全程零伤害。此差异直接影响正常对局和 Terra 的验收判断。

## 遗漏

**005-R1-07 最小修订**。29K 保留上限 2、已成功弃置数与防伤状态。每次移牌及其子事件完整结清后，在未中断且已弃不足二时重建三区候选，有牌继续，无牌收尾。29K-04 限定为无补牌，29K-08/16 明列从一张变为两张的反例。29K 用合法子事件夹具，[32C](HK-CORE-005/Steps/32C.md) 用正式强运复跑，TRACE 与 32J 对账。断言旧令牌失效、新请求不可取消、两次各弃一张、强运仅一次、防伤不回滚。无需重新裁定主动零弃。

**非阻塞备注**。26 张任务单原矩阵与新增行之间留有空行。按连续 Markdown 表格读取只能收齐 508 行，另 55 行仍在原文。建议去掉表内空行或补第二段表头，避免只按表格提取时漏过 29K-13～18 和 32K-13～19 等新增行。

## 顺序

**不改**。按 GUIDE 从含采纳文档的基线逐步构建，同一候选回归、送审及提交。每步独立通过后再进入下一步。

1. 29A → 29B → 29C → 29D → 29E → 29F → 29G → 29H → 29I → 29J → 29K → 29L。
2. 30A → 30B → 30C → 30D → 30E → 30F。
3. 31A → 31B → 31C → 31D → 31E → 31F → 31G → 31H → 31I → 31J。
4. 32A → 32B → 32C → 32D → 32E → 32F → 32G → 32H → 32I → 32J → 32K，再按原计划 33 → 34 → 35 → 36 → 37 → 38 → 39。

31J-13 当步冻结前批并验独立输入，后批投影按 TRACE 交 32A-11、32J-16。30A-12 核对预期键，真实商品交 32K。按此边界无需提前实现后批英雄或交易。

## 未核实

本轮完成静态核对与数据复算。反例为规则推演。现有[龙鳞刀实现](../Source/HeroKillCore/Private/Effects/HeroKillOfficialEquipment.cpp#L57)仍按固定顺序取牌，[旧测试](../Source/HeroKillTests/Private/HeroKillS29OfficialCardsTest.cpp#L738)只验确认后终态。未切分构建候选、运行 Terra、StaticGuard 或 UE 自动化，未验证正式存档、手游牌面或发布包。32K 具体价格及礼包按提案留待签收前确认。

## 结论

**CHANGES_REQUESTED**。六项核销，唯一阻断为 005-R1-07 的动态候选规则。请提案方保存第 2 轮完整材料，在第 3 轮同步 29K、32C、TRACE 和索引，交独立终审。整套方案未采纳，[业务 Step 29](../CRDocs/STATUS.md) 仍为 BLOCKED。
