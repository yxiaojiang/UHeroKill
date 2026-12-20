# HK-CORE-004 第 1 轮独立审核

- **Topic ID**　`HK-CORE-004` · 正式内容接入前的局部重构与验收顺序
- **Round**　1
- **Review Tier**　`L2`（中等级，默认）
- **提案方／审核方**　Codex ／ Antigravity
- **日期**　2026-12-20
- **结论**　`CHANGES_REQUESTED`，交提案方修订第 2 轮。赞同局部重构路线、单将配装提前至 Step 27 及增设 `28A`／`28B` 停审点，需补齐可挂起判定与阶段窗口嵌套契约、模拟移出装备预检与响应转化载荷，并显式锁回 `HK-CORE-003` 必留验收项与大文件防超限边界。

## 本轮核对了什么

- **规则、记忆与话题材料**　按 [项目规则](../../../.claude/Rules.md) 依次读取 [SessionBrief.md](../../../.claude/SessionBrief.md)、[Plan.md](../../../.claude/Plan.md)、[ProjectMemory.md](../../../.claude/ProjectMemory.md)、[模块索引](../../../.claude/contexts/00-index.md)、[A～E 全组定稿需求纪要](../../../.claude/contexts/requirements-2026-12-18.md)（逐一对照全部 39 位英雄 60 技能、106 张牌、12 种锦囊、17 件装备、11 种独立辅印及五大全局防崩坏特例），以及 [PlanDocs/README.md](../../README.md)、[STATUS.md](STATUS.md)、[PROPOSAL.md](PROPOSAL.md)、[DECISIONS.md](../../DECISIONS.md)（`HK-CORE-001`～`003` 已采纳基线）与 [CRDocs/STATUS.md](../../../CRDocs/STATUS.md)、[CRDocs/REVIEW.md](../../../CRDocs/REVIEW.md)。
- **工作区源码、环境与报告独立核查（Windows x64 / PowerShell）**
  - Git 与引擎定位：HEAD 为 `fa2218d`（业务验收基线 `9483ed2`，工作区保留未提交的 Step 26 挂起改动）。执行 `python -B Tools/Scripts/Ue5Tool.py locate`，实测注册表 GUID `{EE0914CA-4ABD-7312-EF97-09983D199F71}` 正常解析至 `D:\Ga\UEEngine\UnrealEngine-5.4.3-release`（UE `5.4.3`，`Build.bat` 与 `UnrealEditor-Cmd.exe` 均在位）。
  - 历史测试报告复核：独立解析 `AutomationReports/Run_20261220_171207_27950f/index.json`（总计 139 项：原 138 项通过，独立探针 `HeroKill.ReviewR5.Backup` 失败 1 项共 9 条日志记录）与 `AutomationReports/Run_20261220_171239_83e71c/index.json`（138/138 全绿，含 8 项 `S26` 与 `S19B.Fuzz`）。
  - 源码逐行核查与行数扫描：扫描 `Source/`、`Tools/` 下手写 `.h/.cpp/.cs/.py/.bat` 文件（按换行数加 1 计编辑器末行），前六大文件依次为 `HeroKillS19ARegressionTest.cpp`（993 行）、[`HeroKillSkillRegistry.cpp`](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillRegistry.cpp)（982 行）、[`HeroKillSkillExecutor.cpp`](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillExecutor.cpp)（980 行）、`HeroKillS19BFuzzTest.cpp`（950 行）、[`HeroKillStorageService.cpp`](../../../Source/HeroKillData/Private/Storage/HeroKillStorageService.cpp)（917 行）、[`HeroKillEventStack.cpp`](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp)（910 行）、[`HeroKillStorageRecovery.cpp`](../../../Source/HeroKillData/Private/Storage/HeroKillStorageRecovery.cpp)（902 行）。重点核查 [`HeroKillBattle.h`](../../../Source/HeroKillCore/Public/Battle/HeroKillBattle.h)、[`HeroKillEventTypes.h`](../../../Source/HeroKillCore/Public/Events/HeroKillEventTypes.h)、[`HeroKillEventStack.cpp`](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp)、[`HeroKillTurnFlow.cpp`](../../../Source/HeroKillCore/Private/Turns/HeroKillTurnFlow.cpp)、[`HeroKillStrikePlay.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillStrikePlay.cpp)、[`HeroKillDamagePlay.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp)、[`HeroKillTrickPlay.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillTrickPlay.cpp)、[`HeroKillJudgment.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillJudgment.cpp)、[`HeroKillDelayedPlay.h`](../../../Source/HeroKillCore/Public/Effects/HeroKillDelayedPlay.h)／[`.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillDelayedPlay.cpp)、[`HeroKillEquipmentPlay.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillEquipmentPlay.cpp)、[`HeroKillCardPlayDispatcher.cpp`](../../../Source/HeroKillCore/Private/Effects/HeroKillCardPlayDispatcher.cpp)、[`HeroKillSkillEffects.cpp`](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillEffects.cpp)、[`HeroKillSkillChain.cpp`](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillChain.cpp)、[`HeroKillVirtualCardConvert.cpp`](../../../Source/HeroKillCore/Private/Skills/HeroKillVirtualCardConvert.cpp)、[`HeroKillSealLoadout.cpp`](../../../Source/HeroKillCore/Private/Seals/HeroKillSealLoadout.cpp)、[`HeroKillSealBinding.cpp`](../../../Source/HeroKillCore/Private/Seals/HeroKillSealBinding.cpp)、[`HeroKillSealRuntime.cpp`](../../../Source/HeroKillCore/Private/Seals/HeroKillSealRuntime.cpp) 及 [`HeroKillLoadoutValidator.cpp`](../../../Source/HeroKillData/Private/Storage/HeroKillLoadoutValidator.cpp)。
- **四类边界区分**
  - **用户要求**：独立审核 `HK-CORE-004` 第 1 轮 `L2` 提案；结合全部 39 位英雄及最新定稿玩法规则，重点评估重构范围是否充分、是否存在过度设计、事件嵌套架构能否支撑全部正式机制、实施顺序是否合理；讨论期不改业务代码。
  - **源码与报告事实**：对局对象对 `Strike/Dying/Trick/SelectTarget` 仅存单例成员，`Judgment` 与 `TurnFlow/DelayedPlay` 为无挂起能力的同步函数，`ValidateDecision` 与 `ValidateSkillCostCards` 写死手牌单牌交牌，5 个核心业务 `.cpp` 已达 `902～982` 行。
  - **实测结果**：本机 UE 5.4.3 工具链定位正常；既有两份无头报告数据与提案描述一致；本轮严守只读审核边界，未重编或改写源码。
  - **方案假设**：在 Step 28 与 Step 29 之间插入 `28A`、`28B` 两个 `L2` 停审点，并将单将配装规则提取提前至 Step 27 前半段、技能职责拆分提前至 `28～28B` 分步完成。

## 属实

1. **采用「局部重构」而非「原样硬顶 003」或「从头重写」的工程判断成立，且无架构级过度设计**
   - 唯一移牌入口、结算区按 `EventId` 归属、三路 `PCG32` 拒绝采样、槽位无关 `int64` 定点概率、`(BattleId, RequestSeq)` 防重入及跨挂起事件预算已由 130 项基线（含 `S19B.Fuzz`）充分验证，重写只会破坏既有不变量。提案明确不引入脚本引擎、GAS、每帧整局深拷贝或额外数据库依赖，遵循了最小实现原则。
2. **Step 26 剩余备份恢复缺陷定位准确，单独收口不夹带重构完全合理**
   - 核对 [`HeroKillStorageRecovery.cpp:800-818`](../../../Source/HeroKillData/Private/Storage/HeroKillStorageRecovery.cpp#L800-L818) 与 [`556-566`](../../../Source/HeroKillData/Private/Storage/HeroKillStorageRecovery.cpp#L556-L566) 属实：恢复候选扫描把文件锁/共享冲突等「暂时无法读取」归入无效备份跳过并回退旧快照；备份发布仅在确认 `HigherVersion` 时拦截，目标体检读失败时仍调用 `ReplaceFileW` 覆盖高版本目标。统一体检四态分流即可闭合 `S26-R1-03`。
3. **将单将配装规则提前至 Step 27 前半段抽入 `HeroKillCore` 确有必要**
   - 核对 [`HeroKillLoadoutValidator.cpp:74-113`](../../../Source/HeroKillData/Private/Storage/HeroKillLoadoutValidator.cpp#L74-L113) 与 [`HeroKillSealLoadout.cpp:31-116`](../../../Source/HeroKillCore/Private/Seals/HeroKillSealLoadout.cpp#L31-L116) 属实：当前 Data 层与 Core 层已重复实现一套槽位/互斥/同名校验，且预览靠构造 `Seat0Hero = Hero; Seat1Hero = Hero` 虚构双人局获取孤儿诊断。Step 27 新增星级槽位解锁、辅印禁超英雄等级、主印禁重自带技能、原生专属禁装及电脑虚拟配装校验，提前在 Step 27 抽出纯单将规则可彻底避免在 Data 层写第三套校验及后续全场禁重时静默吞掉诊断。
4. **单例续体阻碍多人与跨英雄嵌套交互、须早于 Step 29 解耦的判断属实**
   - 核对 [`HeroKillBattle.h:645-648`](../../../Source/HeroKillCore/Public/Battle/HeroKillBattle.h#L645-L648) 与 [`HeroKillStrikePlay.cpp:121-129`](../../../Source/HeroKillCore/Private/Effects/HeroKillStrikePlay.cpp#L121-L129) 属实：单例 `Strike/Dying/Trick/SelectTarget` 不仅阻塞 Step 31 的「秦琼【反击】结清后恢复原掉血窗口再问关羽【补刀】（`B250`）」，也会直接阻塞 Step 29 的【借刀杀人】（锦囊结算中途嵌套发起完整攻击【杀】`B438`）与【盘龙棍】追杀。将 `28A/28B` 置于 Step 29 之前顺序合理。

## 不成立或说重了

本轮未发现足以推翻局部重构路线或 `28/28A/28B` 拆步的事实错误，提案整体**不存在过度设计**；但为防止 `28A/28B` 实施期滑向过度抽象，须在方案中锁定一条实施边界，并修正一处非阻塞行号引用：

- **防过度设计收紧边界（并入 `004-R1-01/02` 修订约束）**：提案第 24～25 行提出「按需关联类型化状态」「增加暗选、分配、多人目标和受限选择」。修订稿须明确：**严禁引入动态键值字典状态包（如 `TMap<FString, FVariant>`）或带堆分配的多态脚本节点，亦严禁在 `28A/28B` 提前塞入具体正式英雄的硬编码业务分支**；事件帧仅通过固定枚举 `FrameKind` 关联轻量纯 C++ 值类型续体结构（维持热路径零 `UObject` 分配），仅用最小隔离夹具验证共用机制。
- **非阻塞行号勘误**：提案第 43 行引用「战斗对象有父技能触发栈」指向 [`HeroKillBattle.h#L645`](../../../Source/HeroKillCore/Public/Battle/HeroKillBattle.h#L645)（该行为 `FHeroKillStrikeContinuation Strike;`），`ParentSkillTriggerStack` 实际位于第 [`663`](../../../Source/HeroKillCore/Public/Battle/HeroKillBattle.h#L663) 行。

## 遗漏

### `004-R1-01`｜事件嵌套架构遗漏了「可挂起判定续体」「六阶段可挂起推进窗口」与「按栈顶帧类型统一恢复路由 + 延时牌结算区暂驻」，仅迁移五类状态不足以支撑 39 英雄与 106 牌
- **影响步骤**：建议决定「战斗」节、Step `28`、`28A`、`29`、`31～32`。
- **源码与规则证据**：
  1. **判定当前为纯同步直通**：[`FHeroKillJudgment::TryFlip`](../../../Source/HeroKillCore/Private/Effects/HeroKillJudgment.cpp#L88-L212) 无任何续体结构且一次性翻牌入弃牌堆。但在正式规则中，所有真实翻牌判定（画地、手捧雷、实体【玉如意】`B435`、小乔【国色】`B194`、李逵【复仇】`B260`、荆轲【刺秦】`B285`、铁木真【强征】`B320`、张飞【斗神】`B326`）均为**可嵌套在攻防/受伤内部的四段可挂起流程**：① 翻牌前逆时针挂起询问小乔【天香】（弃手牌/装备可能嵌套触发朱元璋【强运】；取消则延时牌原位留置 `B189`、英雄技能当回合封锁该来源 `B191`、防具仅取消本次判定不封锁 `B192` 并回到外层防御请求允许继续打手牌闪）→ ② 翻牌入结算区（双空 `NoJudgmentCard` 不开放变法 `B112`）→ ③ 翻牌后逆时针挂起询问商鞅【变法】替换（`B408`，原牌即弃，替换亦可能触发【强运】）→ ④ 按实际判定角色读李师师【红妆】有效花色求值（`B201/B407`），收尾除默认弃置外须支持张飞【斗神】取回手牌（`B327`）。
  2. **阶段推进当前为局部循环同步直通，且延时牌提前入弃牌堆破坏【集权】与留置/传递**：[`HeroKillTurnFlow.cpp:145-236`](../../../Source/HeroKillCore/Private/Turns/HeroKillTurnFlow.cpp#L145-L236) 与 [`HeroKillDelayedPlay.cpp:102-231`](../../../Source/HeroKillCore/Private/Effects/HeroKillDelayedPlay.cpp#L102-L231) 用局部 `for` 循环同步结算整个判定阶段、直接执行 `DrawCards` 与 `Phase = End`，且第 179 行在结算伤害前已将延时牌移入弃牌堆，[`FHeroKillDelayedBinding`](../../../Source/HeroKillCore/Public/Effects/HeroKillDelayedPlay.h#L19-L32) 亦无生效牌名字段。这会导致：① 【手捧雷】炸 3 血挂起濒死后局部循环丢失，且嬴政存活后无法按 `B357` 从结算区发动【集权】夺取【手捧雷】；西施【魅惑】/曹操【奸雄】转化或仿用延时牌无法按生效牌名禁重（`B110/B208`）；② 摸牌阶段无法挂起询问武松【醉酒】少摸、张飞【斗神】/陈胜【起义】放弃摸牌替代（`B326/B361`）；弃牌阶段弃牌后无法挂起询问刘彻【睿德】换牌（`B335`）；结束阶段无法挂起询问陈圆圆【楚楚】、秦琼【门神】选目标、吕雉【蓄谋】跳回合（`B234/B272/B393`）。
  3. **父事件恢复仍靠硬编码探测全局标志**：[`FHeroKillDamagePlay::CompleteDeferredParent`](../../../Source/HeroKillCore/Private/Effects/HeroKillDamagePlay.cpp#L54-L74) 与 [`FinishSkillTriggerContinuation`](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillExecutor.cpp#L968-L974) 直接硬编码检查 `Battle.Strike.bActive` 与 `Battle.Trick.bWaitingDamage`，无法通用支撑【借刀杀人】（`Trick` 帧内压入 `Strike` 帧）、【决斗】/【红颜】/【鲁莽】（原位转决斗及双方交替出杀/霸王双杀）、【五谷丰登】公共亮牌池选牌与韩信【攻心】猜花色暂冻结算区等混合多层嵌套。
- **最小修正**：在 `28A` 明确：① 将**可挂起判定续体（`Judgment`）**与**六阶段可挂起推进游标/阶段窗口（判定逐延时牌、摸牌修正/替代、弃牌后、结束阶段）**一并纳入事件帧状态；`FHeroKillDelayedBinding` 记录生效牌名，延时牌结算生效期间暂驻对应事件结算区，结清后按留置原位/传递下一家/仍在结算区入弃牌堆分流；② 建立**按栈顶事件帧 `FrameKind + EventId + ResumeCursor` 统一派发恢复**机制，移除硬编码全局续体探测，并在 `28A` 增补「防御请求中嵌套可挂起判定（含取消留置/改判）后恢复原攻防帧」夹具验收。

### `004-R1-02`｜`28B` 缺少「`B116` 模拟移出装备/费用后的合法性预检」「响应窗口转化/多底牌/装备牌统一载荷」及「唯一移牌批次空手钩子与同人同级可选技选序」
- **影响步骤**：建议决定「来源与交互」节、Step `28B`、`29`、`31～32`。
- **源码与规则证据**：
  1. **模拟支付后状态预检缺失**：[`ValidateSkillCostCards`](../../../Source/HeroKillCore/Private/Skills/HeroKillSkillEffects.cpp#L207-L210) 写死费用牌仅限手牌区。正式规则中，褒姒【烽火】、小乔【天香】、曹操【奸雄】、西施【魅惑/沉鱼】、陈圆圆【红颜】、荆轲【绝击】、澹台名【傲剑】、刘邦【驭人】、商鞅【变法】、扁鹊【回春】及【博浪锤】均涉及装备区选牌/付费；且 `B116/B93/B437` 强制要求**模拟移出拟消耗装备/手牌后再校验目标距离、攻击范围与出杀次数**（如唯一【虎符】在已出杀后禁当杀或作费用打出；弃武器/进攻马发【沉鱼/绝击/傲剑】按移除后新距离验目标；【博浪锤】禁弃当前发动的自身；【狼牙棒】按杀入结算区瞬间手牌变空锁 `1～3` 目标后再触发强运）。
  2. **被动响应载荷仅支持手牌单张原牌**：[`ValidateDecision`](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp#L509-L579) 与 [`FHeroKillResponse`](../../../Source/HeroKillCore/Public/Events/HeroKillEventTypes.h#L223-L234) 仅支持从手牌交单张 `EntityCardId`。无法表达 Step 29～32 必需的被动响应提交：【芦叶枪】整批交 `2` 张手牌合成红/黑/无色【杀】（`B436`）、岳飞【武穆】杀闪互转、澹台名【傲剑】/扁鹊【回春】用装备区红牌响应、李自成【勇闯】任意手牌当决斗杀、【玉如意/国色】`0` 底牌触发防具判定，以及濒死窗口的吕雉原生实体药【鸩杀】（严禁回春转化 `B426`）、李白【谪仙】与求药前虞姬【诀别】。
  3. **移牌批次空手触发与同人同级可选技选序未收口**：朱元璋【强运】（`B339～B345`）在任意整批手牌离手使手牌数从 `>0` 变 `0` 瞬间强制摸 2 张（排除正常弃牌阶段、死亡清区、睿德换牌、宋江【疏财】`B367`），须由唯一移牌入口批次提交统一产出空手事件以保证与【狼牙棒/驭人/图强/蝶魂】的精确时序；同时 `B68/B72` 要求同一持有者同优先级多个可选技（如反击+复仇、强征+盘龙棍）由持有者自选发动顺序（禁按槽位硬排），并落实 `B65/B71` 选牌取消关闭本人当前窗口剩余可选技、单项放弃继续问下一项的交互边界。
- **最小修正**：在 `28B` 补入：① 支持手牌+装备区的模拟移出只读预检器（`B116`）；② 支持原生单牌、`0..N` 底牌转化响应及濒死专属动作的统一响应载荷；③ 唯一移牌入口的「整批离手变空 + 移牌原因」钩子，以及同持有者同级可选技选序与 `B65/B71` 取消边界夹具验收。

### `004-R1-03`｜原 `HK-CORE-003` 的部分关键验收口径与 5 个 `900+` 行大文件的前置防超限拆分未显式锁回
- **影响步骤**：Step `26`、`27`、`28`、`28A`、`28B`。
- **源码与基线证据**：
  1. **5 个核心文件逼近 `1000` 行门禁**：实测 `HeroKillSkillRegistry.cpp`（982 行）、`HeroKillSkillExecutor.cpp`（980 行）、`HeroKillStorageService.cpp`（917 行）、`HeroKillEventStack.cpp`（910 行）、`HeroKillStorageRecovery.cpp`（902 行）。提案仅拆分技能注册与执行，遗漏了 [`HeroKillEventStack.cpp`](../../../Source/HeroKillCore/Private/Events/HeroKillEventStack.cpp)（910 行，承载 `ValidateDecision` 与 `TrySubmitResponse`，在 `28/28A/28B` 连续加帧路由与暗选校验必超 1000 行）和 [`HeroKillStorageService/Recovery.cpp`](../../../Source/HeroKillData/Private/Storage/HeroKillStorageService.cpp)（在 `26/27` 加恢复分流与 V2 迁移必超 1000 行）的独立编译单元拆分约束。
  2. **Step 26 归档前置与 Step 27 已采纳口径缩写缺项**：当前 [`CRDocs/STATUS.md`](../../../CRDocs/STATUS.md) 活动区已满第 3、4、5 三轮，Step 26 送第 6 轮前须先归档第 3 轮；Step 27 提取入 `HeroKillCore` 的单将配装判定须显式接收英雄养成态（`Star 1..5` 对应 `0/0..2/2` 槽位、`Level 1..50` 限辅印等级、`InnateSkillIds` 禁重、`bInnateExclusive` 原生专属禁装、辅印跨星禁同种叠装）与「正式规则／演示兼容」模式（保障 `S24/S26` 孤儿诊断与演示同印双槽不退化）；且 Step 27 缩写中须完整保留 [`HK-CORE-003` 已采纳决定](../../DECISIONS.md#L108-L115) 的单一版本真值源（`CurrentSchemaVersion = SupportedSchemaVersion = 2` 同步生产 `PRAGMA user_version` 字面值）、`HeroKillS26*` 启动与在途高版本测试动态化（两路拒 `V3` 且主库和备份字节不变）、分版本验表、仅剩 V1 快照恢复升 V2、迁移失败原 V1 可读、`StarterGrantApplied` 单次幂等、`34→35 金币 / 35→36 元宝` 边界、`SealInstanceId UNIQUE`、`QueryNextBattleId()` 及败局/两类平局零奖零扣费、模拟局隔离真人存档；同时明确保留四项已采纳首版主印星级拟值（轻敏 1、飞贼 2、神偷 3、豹头 4 星）。
- **最小修正**：在 Step 26、27、28～28B 及 31 中逐项写回上述 `HK-CORE-003` 必留验收口径，明确 Step 27 存储新业务落独立编译单元、`28A/28B` 将 `HeroKillEventStack.cpp` 的请求校验/观察者脱敏视图拆出独立编译单元，确保每步单文件稳定 `< 1000` 行。

## 顺序

赞同保留 `Step 26～39` 主编号并将 Step 28 拆为 `28 → 28A → 28B`（共 **16 个独立 `L2` 验收提交点**）。补齐 `004-R1-01～03` 后的完整调整顺序如下：

1. **Step 26**　先按 `CRDocs` 规则归档第 3 轮，仅外科式修复 `S26-R1-03`（区分已验证可用、已确认损坏、高版本、暂不可读：最新备份被锁/拒绝访问/I/O 失败时保留待恢复状态严禁回退旧快照，释放后普通重启读回新值；备份发布目标体检读失败时停止替换保留高版本字节），保留混合版本、仅剩旧快照与重置回滚回归。独立通过五项门禁与 `L2` 复审后提交停下，严禁夹带重构。
2. **Step 27**　前半段在 `HeroKillCore` 提取带养成态（星级槽位 `0/0..2/2`、辅印禁超英雄等级、禁重自带技能、`bInnateExclusive` 原生专属禁装、辅印跨星禁同种叠装）与正式/演示双模式的纯单将配装校验与绑定诊断（无需启动虚构双人局，预览、开局、Data 落库与电脑虚拟配装共用同一规则结论，保留 `S24/S26` 孤儿诊断与演示策略全绿）；后半段在独立编译单元（防 `StorageService/Recovery.cpp` 超 1000 行）按 `HK-CORE-003` 完成单一版本真值源 `SchemaVersion = 2`（同步生产 `PRAGMA` 字面值）、分版本验表、纯 V1 十表双方案夹具迁移（只读保留旧表不臆造发印、`StarterGrantApplied` 幂等、仅剩 V1 快照恢复升 V2、迁移失败原 V1 可读）、动态化 `S26` 启动/在途高版本测试拒 `V3`、隔离经济/商店/拆印（`34→35 金币 / 35→36 元宝`、`SealInstanceId UNIQUE`）/B30 调试及 `QueryNextBattleId()` + `SettleAndRecordBattleOutcome` 单事务幂等结算（含败局/两类平局零奖零扣费、模拟局隔离）。
3. **Step 28**　扩展 `HeroKillCore` 至 `2～7` 人双公开阵营拓扑（全场正式禁重、任意指定先手、存活逆时针环、全体存活各完一回合计 1 轮默认 `MaxRounds = 100`、存活环形最短距离叠加装备光环最低 1、实体/转化默认目标清扫、非法座位零副作用拒绝、真人阵亡即负并中止死亡移牌 `B83/C6`、`B81` 多轮求药、`B132` 回合归属者非终局死亡收尾、跨回合过点到期时钟）；同步按职责拆分 982 行 `HeroKillSkillRegistry.cpp`（提取注册、限次、封锁单元），保留双席兼容与七人局（座位 6 发起、座位 2 响应）贯通用例。
4. **Step 28A**　将单例活动状态迁移为按 `EventId` 归属的轻量值类型事件帧续体，**完整覆盖攻击（含多目标游标与单目标锁定/转移链）、伤害（含受实际伤前转移窗口）、濒死（求药前窗口 + 多轮求药/打断）、锦囊（含多层无懈、决斗轮询、借刀内嵌出杀、五谷亮牌池）、选牌、可挂起判定（天香→翻牌→变法→有效花色与特殊去向；延时牌生效期暂驻结算区）及六阶段可挂起推进窗口（判定逐延时牌、摸牌修正/替代、弃牌后、结束阶段）**；建立按栈顶帧 `FrameKind + EventId + ResumeCursor` 统一恢复路由，同步拆分 910 行 `HeroKillEventStack.cpp` 的请求预检/路由职责与攻防转移/受伤濒死技能职责。用隔离夹具核销重叠两刀、反击后恢复原掉血窗口补刀、防御内嵌可挂起判定恢复、伤害转移、修订版 `B76` 来源死即停、`B289` 非终局例外与跨挂起预算累计。
5. **Step 28B**　完成转化与有效花色光环（原始牌面不变、按持有者求有效花色）、主动交互技能职责拆分（保持全部技能与事件文件 `< 1000` 行）；落地**来源与三态语义**（原生／奸雄仿用／技能转化 `B414`、攻击杀／响应杀 `B388`、伤害／体力流失／支付体力、唯一移牌入口整批手牌非空变空钩子及移牌原因排除 `B367`）、**`B116` 模拟移出装备/费用后的只读合法性预检**、**支持 `0..N` 底牌转化响应（含手牌/装备底牌）与濒死专属动作（`B426` 禁回春发鸩杀）的统一响应载荷**、**同持有者同级可选技自选顺序与 `B65/B71` 取消边界**，以及按观察者脱敏的请求与可见视图（暗拼点双盲封存同时揭示、五谷亮牌选牌、攻心暂冻结算区、舍身摸牌直接多目标分配不入己手），复核原 Step 28 全部验收项。
6. **Step 29**　基于 `28A/28B` 落盘 106 张正式实体牌表（`♠26/♣26/♥27/♦27`：基本 53 + 锦囊 36 + 装备 17），完整核销 12 种锦囊与 11 种共 17 件装备及全部边界（玉如意每请求一判、芦叶枪红黑混色无色杀绕双盾、虎符模拟移出验次、鱼肠剑、龙鳞刀、盘龙棍、博浪锤禁弃自身、狼牙棒离手空手锁 3 目标、霸王弓、手捧雷绕场防死循环等）。
7. **Step 30**　复核技能五类职责单元与事件模块行数均符合设计余量（内部目标 `< 800` 行，硬门禁 `< 1000` 行），全量落盘并核销 11 种正式独立辅印（`1～5 星 × 1～50 级`，精准优先破双盾、强化原伤 `+1` 不重入杀之贪、吸血仅攻击杀掉血且满血跳过、杀之卸/伤之卸/伤之仇严格仅限【杀】实际伤害、无色杀与空装跳过不计分母、等价换槽零差异）。
8. **Step 31**　落盘并核销第 01～20 名英雄（时迁至铁木真：32 技能 / 30 开放主印含轻敏 1/飞贼 2/神偷 3/豹头 4/天香 5 星 + 锁定门神/谪仙 2 原生专属），用正式英雄复验 `28A/28B` 跨角联动。
9. **Step 32**　落盘并核销第 21～39 名英雄（张飞至扁鹊：28 技能 / 25 开放主印 + 锁定鸩杀/变法/诀别 3 原生专属）、五大全局防崩坏特例专项联调，以及基于正式 `Content/GameData/` 的 39 人 1 星 1 级空装新档 + 55 主印 + 11×5 档辅印（110 商品）直购回读与 5 专属排除全目录联验。
10. **Step 33 ～ Step 39**　保持 `HK-CORE-003` 原编号与全部验收标准不变：33 复用 `28B` 观察者可见视图落地零作弊两档战术 AI 与代控真人席即死判负 → 34 `UHeroKillSessionSubsystem`（`QueryNextBattleId()` 单调防撞号与未结算重开作废旧回调）、D3D11/D3D12 兼容、6 大路由与设置 → 35 养成配印（B61 拆印元宝二次确认）、仓库商店与 B30 调试台 → 36 2～7 人战前房间（C9 预设/E3 种子）与环形牌桌暗牌隔离 → 37 局内专属交互面板、实时脱敏中文战报、倍速、复用 `SettleAndRecordBattleOutcome` 终局结算与战绩回查 → 38 千局压测、确定性重放与四类正式清单 100% 签收（严拒 `DEMO/PENDING` 充抵） → 39 Win64 `BuildCookRun` 独立离线包、干净环境故障演练与端到端闭环终验。

## 未核实

- 本轮严格遵守方案讨论期只读纪律，仅执行了源码逐行审查、文件行数扫描、UE 5.4.3 路径定位与既有 `AutomationReports/*.json` 报告解析，未执行 C++ 编译、未重跑 `UnrealEditor-Cmd` 无头测试或新增探针。
- 七人局多层混合嵌套结算（含反击套补刀、防御内嵌天香/变法判定、借刀内嵌攻击杀）、V1→V2 真实文件迁移耗时、千局 39 英雄压测性能与峰值内存、多分辨率 UMG 布局及干净机双 RHI / VC++ 离线演练均待后续对应步骤实测留证。
- 沿用 [`HK-CORE-003` 四项未决假设](../../DECISIONS.md#L130-L135)（146 项 + `B202` 实机考证清单、旧库两处版本元数据同步、单进程局号分配前提、干净机演练环境）。

## 结论

- **审核结论**：`CHANGES_REQUESTED`
- **当前轮次／等级**：Round 1 ／ `L2`（中等级）
- **下一位负责人**：提案方（Codex）
- **交接要求**：提案方按 [PlanDocs/README.md](../../README.md) 保存第 1 轮提案与本审核稿至 `PlanDocs/HK-CORE-004/Round-01/`，轮次升为第 2 轮，逐条回应 `004-R1-01`、`004-R1-02`、`004-R1-03`（含防过度设计值类型帧约束）后交第 2 轮 `L2` 独立复审。在用户明确采纳前，继续冻结业务源码、[`.claude/Plan.md`](../../../.claude/Plan.md) 与 Step 26 代码整改。
