// 版权与工程归属：HeroKill
// 职责：定义 Step M4 原生 C++ 攻防、伤害濒死、四步判定与锦囊全链内核的纯值数据结构、枚举、配置与诊断载体。
// 依赖：UE Core、HKAtomicEventModel.h、HKCardMoveWritePoint.h、HKEventFrame.h、HKPrecheckService.h、HKSourceRegistry.h。
// 生命周期边界：纯 C++ 值类型头文件，热路径零 UObject、零浮点、零 I/O，完全隔离于旧 FHeroKillBattle。

#pragma once

#include "CoreMinimal.h"
#include "Kernel/HKEffectiveSuit.h"
#include "Kernel/HKAtomicEventModel.h"
#include "Kernel/HKCardMoveWritePoint.h"
#include "Kernel/HKEventFrame.h"
#include "Kernel/HKLoadoutAssembly.h"
#include "Kernel/HKPrecheckService.h"
#include "Kernel/HKProbabilityRuntime.h"
#include "Kernel/HKSealLinkage.h"
#include "Kernel/HKSourceRegistry.h"
#include "Kernel/HKWindowScheduler.h"
#include "Turns/HeroKillTurnPhase.h"

/**
 * M4 强类型业务事件帧种类（统一帧栈，支持跨类型混栈与精确子帧恢复）。
 */
enum class EHKFlowFrameKind : uint8
{
	None = 0,
	StrikeAttack,        // 攻击杀全链（目标锁定/转移/强命/闪避/防伤/伤害/追杀）
	DamageApply,         // 伤害结算（防伤/增伤/转移/扣血/濒死/伤后全场窗）
	VitalityLoseHp,      // 体力流失（非伤害扣血，可濒死）
	DyingRescue,         // 濒死救援（诀别/B81 多轮求药/吕雉鸩杀/死亡确认）
	DeathFinalize,       // 死亡确认（先判 B83 终局，非终局先专属交接后清余牌）
	JudgmentFourStep,    // 四步判定（翻前取消/翻牌/逐人改判/有效花色求值/取牌去向）
	DelayedSettle,       // 延时锦囊结算（无懈链/四步判定/留置/传递/防死循环）
	TrickResolve,        // 锦囊主帧（普通/群攻/决斗/借刀/五谷）
	NullifyChain,        // 多层无懈反制链（逐层重开/奇偶结算）
	SequentialDiscard,   // 顺次多弃（防伤替换双弃等，每弃结清子树后重查三区）
	PostEventWindow,     // 全场后置监听窗（三分离订阅/席优先/自选序/取消范围）
	SpecialInteraction   // 特殊交互（暗拼点/攻心暂存/舍身直接分配）
};

/**
 * 杀的来源用途分类（严格区分主动计额杀、额外受限杀与响应杀）。
 */
enum class EHKStrikeUsageKind : uint8
{
	ActivePlay = 0,      // 出牌阶段主动杀（消耗额度、开攻击链）
	CollateralEmbed,     // 借刀内嵌杀（不计主额度、禁止扩目标）
	CounterStrike,       // 反击杀（无视距离、不计主额度、禁止扩目标）
	FollowupSlash,       // 追杀（盘龙棍等，新建独立攻击号、禁止扩目标）
	FinishOffSlash,      // 补刀杀（回合外额外杀、禁止扩目标）
	DuelResponse,        // 决斗响应杀（仅响应、不计额、不开攻击链）
	GroupTrickResponse   // 烽火等群攻响应杀（仅响应、不计额、不开攻击链）
};

/**
 * 伤害来源分类（严禁靠扣血差值反推类型，随转移完整保留）。
 */
enum class EHKDamageCategory : uint8
{
	Strike = 0,          // 杀伤害（攻击杀）
	Duel,                // 决斗伤害（非杀伤害，可触发反击）
	GroupTrick,          // 群攻锦囊伤害（烽火/万箭）
	IndependentSkill,    // 独立技能伤害（复仇/伤之仇/攻心/绝击等，不可触发反击）
	DelayedThunder       // 无源雷电延时伤害（无来源、不索牌、不可触发反击）
};

/**
 * 四步判定强类型结果枚举（杜绝把翻前取消或双空无牌误判为成功虚闪）。
 */
enum class EHKJudgmentOutcome : uint8
{
	Unmatched = 0,          // 正常翻牌且不满足条件
	Matched = 1,            // 正常翻牌且满足条件（仅此值可计防具虚闪成功）
	CancelledBeforeFlip = 2,// 翻前被取消（如天香），不翻牌不改判
	NoCardB112 = 3          // 摸牌与弃牌双空（B112），不改判不算失败
};

/**
 * 攻击目标单项防御结算结果。
 */
enum class EHKStrikeTargetOutcome : uint8
{
	Pending = 0,
	NegatedByShield,     // 被红/黑杀盾整张免杀（无闪无追）
	FullyDodged,         // 完全闪避（满足全部闪需求）
	PartiallyDodged,     // 部分防御（三板斧等：交了部分闪但未满需求）
	HitPrevented,        // 命中但被防伤替换（B437 龙鳞刀等锁 0 伤）
	HitDamaged,          // 命中并进入真实伤害
	SkippedByRule        // 因发起者阵亡（B76）或目标已死跳过
};

/**
 * M4 扩展交互请求种类（全部归入全局唯一 FHKDecisionRequest 身份校验体系）。
 */
enum class EHKFlowRequestKind : uint8
{
	None = 0,
	StrikeDodge,             // 响应出闪或发动防具判定
	StrikeArmorJudge,        // 防具零底牌判定确认
	StrikeTargetTransfer,    // 门神接管或沉鱼转移目标
	StrikeAfterDodgeChoice,  // 完全闪避后同窗选择（追杀/强行命中）
	DamagePreventConfirm,    // 命中防伤替换确认（B437）
	DamageTransferChoice,    // 实伤前整笔转移选择（曼舞等）
	DamageRevengeChoice,     // 复仇二选一（受伤或整批弃 2 手牌）
	DyingFarewell,           // 求药前诀别窗口
	DyingRescue,             // B81 求药/谪仙/吕雉鸩杀窗口
	JudgeBeforeCancel,       // 判定翻前取消（天香等）
	JudgeModifyCard,         // 逐人改判窗口
	JudgeTakeCard,           // 最终判定牌取牌窗口
	NullifyRespond,          // 无懈可击反制窗口
	DuelResponseSlash,       // 决斗交替出杀窗口
	CollateralStrikeOrYield, // 借刀内嵌出杀或交武器
	GroupTrickRespond,       // 烽火出杀 / 万箭出闪
	HarvestPickCard,         // 五谷丰登公开池选牌
	SequentialDiscardSelect, // 三区选牌弃置（盲选暗牌用不透明令牌）
	PindianSubmitCard,       // 暗拼点封存选牌
	GongxinGuessSuit,        // 攻心猜花色
	DirectAssignSelect,      // 舍身直接分配选目标
	WindowSkillConfirm,      // 监听窗可选技能确认/支付
	WindowSkillOrder,        // 同席同级可选技能自选序
	LoadoutEffectTargetSelect // 配装技能判定成功后、效果执行前选择目标
};

/**
 * M4 预算超限与故障诊断详情（满足 M2-D02 白名单边界与嵌入 U+0000 无碰撞保真要求）。
 */
struct HEROKILLCORE_API FHKFlowDiagnostic
{
	uint64 BattleId = 0;
	TArray<uint64> ChargedEvents;
	TArray<uint64> ParentEvents;
	TArray<FString> TriggerTrace;
	TArray<int32> SeatHp;
	TArray<int32> HandCounts;
	int32 DrawPileCount = 0;
	bool bValid = false;
	EHKFaultCode Code = EHKFaultCode::None;
	uint64 BattleSeed = 0ULL;
	uint64 RootEventId = 0ULL;
	uint64 ParentEventId = 0ULL;
	uint64 EventId = 0ULL;
	int32 UsedBudget = 0;
	int32 MaxBudget = FHKBudgetState::DefaultMaxRootBudget;
	EHKFlowFrameKind FrameKind = EHKFlowFrameKind::None;
	uint16 FrameStep = 0U;
	FString LastSource;
	FString Reason;
	FString RootCommand;
	TArray<FString> OperationInputs;
	TArray<FString> InputSequence;
};

/**
 * 锦囊类型分类。
 */
enum class EHKTrickKind : uint8
{
	NormalDraw = 0,     // 无中生有等
	NormalDamage,       // 单体伤害锦囊
	NormalDiscardOrSteal, // 釜底/探囊
	Duel,               // 决斗（交替双响应，非杀伤）
	Collateral,         // 借刀杀人（内嵌攻击杀或交武器）
	GroupSavage,        // 烽火狼烟（逐人出杀）
	GroupArrows,        // 万箭齐发（逐人出闪）
	Harvest,            // 五谷丰登（公开亮牌池）
	PeachGarden,        // 休养生息（群体回血）
	DelayedSkipPlay,    // 画地为牢
	DelayedThunder      // 手捧雷（黑桃 2..9 炸 3 无源伤，绕场传递）
};

/**
 * 特殊交互类型分类（暗拼点、攻心、舍身直接分配）。
 */
enum class EHKSpecialInteractionKind : uint8
{
	Pindian = 0,       // 暗拼点（双方封存后同时揭示，平局未赢）
	Gongxin,           // 攻心（猜花色暂存结算区，目标死后退回）
	DirectAssignDraw   // 舍身直接分配（直入目标手牌，不中转手牌，不触发空手）
};

/**
 * M4 攻防/伤害/判定/锦囊通用监听触发动作配置（纯值配置，不硬编码正式英雄 ID）。
 */
enum class EHKFlowListenerAction : uint8
{
	None = 0,
	SuspendConfirmOnly,      // 挂起等待确认（用于第三方旁听实伤/弃牌等阻塞父流程测试）
	DrawCards,               // 摸 IntParam 张牌（含强运/曼舞尾摸/集权等）
	RecoverHp,               // 回复 IntParam 点体力
	DealSkillDamage,         // 发起独立技能伤害（如复仇/伤之仇）
	CounterStrikeBack,       // 实伤后反击出杀（支持红杀强命、无视距离）
	FollowupBonusSlash,      // 补刀杀（排在反击之后）
	RevengeChoiceOrDamage,   // 复仇：判定后二选一（受伤或整批弃 2）
	InheritDiscardedCards,   // 承接弃牌并可触发后续
	ClaimSettlementBaseCard, // 取走结算区底牌（测试 N2 不误弃）
	ModifyDamageDelta,       // 伤害来源增伤/减伤（IntParam）
	DisableSourceThisTurn,   // 本回合封锁指定来源（如天香封锁技能）
	ReplaceNormalDraw,       // D01 替代正常摸牌（全局互斥）
	DrawOnTrickUse,          // 妙计仅随原生或仿用非延时锦囊发动
	ScheduleSkipSeatFullTurn, // T08 确认时指定存活席跳过下次整回合
	ModifyNormalDrawDelta,   // D03 修正正常摸牌张数（+N/-N）
	BeginTrick,              // 监听嵌套发起锦囊子帧（继承根预算，不外部插队）
	BeginSpecialInteraction, // 监听嵌套发起特殊交互子帧（拼点/攻心/分配，继承根预算）
	JudgmentDraw,            // 伤后判定匹配时摸牌
	DiscardHitEquipment,     // 命中后弃置受伤席的装备
	LoadoutSkill             // 配装技能：触发时按实际配装解析有效定义并结算（仅由配装装配层生成）
};

/**
 * 回合/局内状态项（用于 T01 到点过期、T09 回合末清理、B132 死亡清理与跨回合保留）。
 */
struct HEROKILLCORE_API FHKFlowTurnStatus
{
	FString StatusId;
	int32 OwnerSeat = INDEX_NONE;
	int32 AnchorSeat = INDEX_NONE;
	bool bClearAtTurnEnd = true;
	bool bExpireOnAnchorTurnArrive = false;
	bool bPersistAcrossTurns = false;
};

/**
 * M4 监听来源行为绑定（三分离：订阅关系 / 效果目标 / 触发动作）。
 */
struct HEROKILLCORE_API FHKFlowListenerSpec
{
	FHKSourceRegistrationSpec Registration;
	EHKFlowListenerAction Action = EHKFlowListenerAction::None;
	int32 IntParam = 0;
	EHeroKillCardColor JudgmentColor = EHeroKillCardColor::None;
	bool bAskConfirm = false;
	bool bAllowOnStrikeDamageOnly = false;
	bool bAllowOnStrikeOrDuelOnly = false;
	bool bExcludeSelfDamage = false;
	bool bRequireSourceAlive = false;
	bool bScaleByMissingHp = false;      // 曼舞尾摸按实时已损体力
	bool bScaleByRemainingBaseCards = false; // 集权按剩余底牌数
	bool bIsRedStrongHitCounter = false; // 反击红杀强命
	bool bNeedEmptyHandNonExcluded = false;
	bool bRequireDiscardCost = false;    // 确认发动时须支付本人 1 张手牌或装备牌
	bool bCountOnSuccessOnly = false;    // 仅实际结算成功时消耗限次（区分发动耗次与成功耗次）
	TOptional<EHeroKillTurnPhase> RequiredPhase; // 仅在指定阶段生效的阶段监听过滤
	EHKTrickKind NestedTrickKind = EHKTrickKind::NormalDraw; // BeginTrick 嵌套子帧使用的锦囊种类
	FString NestedEffectiveCardId;                           // BeginTrick 嵌套子帧使用的具体生效牌名
	EHKSpecialInteractionKind NestedSpecialKind = EHKSpecialInteractionKind::Pindian; // BeginSpecialInteraction 嵌套子帧种类
	FString Tag;
};

/**
 * 局内牌定义参数覆盖（用于真实数据驱动验证 Damage / DrawCount / Heal / DiscardCount，防外部自报篡改）。
 */
struct HEROKILLCORE_API FHKCardEffectParamOverride
{
	bool bEnabled = true;   // false 表示牌定义已禁用，主动出牌与回复均写前零副作用拒绝
	EHKCardRole Role = EHKCardRole::None; // 显式强类型卡牌角色声明（非 None 时优先于精确 ID 映射）
	int32 Damage = 0;       // >0 覆盖杀或伤害锦囊基础伤害
	int32 DrawCount = 0;    // >0 覆盖摸牌锦囊摸牌张数
	int32 Heal = -1;        // >=0 覆盖药牌回复量（0 表示非法回复定义，>0 表示合法回复量）
	int32 DiscardCount = 0; // 非 0 时必须为 1（弃取锦囊非法数量定义写前拒绝）
	bool bIsDelayedTrick = false;   // 显式声明为合法延时锦囊牌定义
	bool bIsDelayedThunder = false; // 延时锦囊是否为手捧雷类型
};

/**
 * 出牌阶段主动技能定义（供真实主动技能入口校验目标、费用与每回合限次重置）。
 */
struct HEROKILLCORE_API FHKActiveSkillSpec
{
	FString SkillId;
	int32 OwnerSeat = INDEX_NONE;
	int32 LimitPerTurn = 1;
	int32 CostDiscardCount = 1;
	int32 DrawCount = 2;
	bool bSelfTargetOnly = true;
	bool bMandatory = false;
};

/**
 * 攻击目标项声明与实时状态（按目标项号固定，支持门神重叠、沉鱼改目标与豹头快照）。
 */
struct HEROKILLCORE_API FHKStrikeTargetItem
{
	uint64 TargetItemId = 0ULL;
	int32 OriginalTargetSeat = INDEX_NONE;
	int32 CurrentTargetSeat = INDEX_NONE;
	TArray<int32> TransferVisitedSeats;

	// 指定时快照（豹头：首人响应前按指定时快照锁定，换目标才重算）
	bool bSnapshotForceHit = false;
	bool bPrecisionForceHit = false;
	bool bIgnoreArmor = false;
	bool bNegatedByColorShield = false;

	// 闪避需求与防具状态
	int32 RequiredDodgeCount = 1;
	int32 ProvidedDodgeCount = 0;
	bool bArmorTriedThisOpportunity = false;
	bool bIsThreeAxeStrike = false;      // 三板斧：0/1/2 闪对应 2/1/0 伤
	bool bThreeAxeSelfCostPaid = false;

	// 伤害修正与防伤替换
	int32 BaseDamage = 1;
	int32 SourceDamageBonus = 0;
	bool bMenShenChecked = false;
	bool bDefenseDeclared = false;
	bool bDamageReplacePublished = false;
	bool bStrikeHitPublished = false;
	bool bTargetStarted = false;
	bool bTargetNullified = false;
	bool bTransferWindowPublished = false;
	bool bTargetLockedPublished = false;
	bool bForceCheckPublished = false;
	bool bShieldCheckPublished = false;
	bool bShieldResultPublished = false;
	bool bDodgeFailed = false;
	bool bDodgeFailurePublished = false;
	int32 DodgeAsked = 0;
	int32 DodgeProvided = 0;
	bool bChenYuChecked = false;
	bool bAfterDodgeAsked = false;
	bool bPreventAsked = false;
	bool bEmpowerProbEvaluated = false;
	bool bDamagePreventedLocked = false;
	bool bFullDodgeLocked = false;     // 完全闪避已最终确定，不会再改判命中
	bool bFullDodgeDispatched = false; // 本目标项的完全闪避事实已发布
	bool bB289SurviveSourceDeath = false; // B289 单项绝击特例（仅非终局允许继续）
	EHKStrikeTargetOutcome Outcome = EHKStrikeTargetOutcome::Pending;
};

/**
 * 发起攻击杀的统一提交参数。
 */
struct HEROKILLCORE_API FHKStrikeActionInput
{
	int32 AttackerSeat = INDEX_NONE;
	EHKStrikeUsageKind UsageKind = EHKStrikeUsageKind::ActivePlay;
	TArray<int32> BackingCardIds;
	TArray<int32> CostCardIds;
	TArray<int32> TargetSeats;
	FString EffectiveCardId = TEXT("CARD_STRIKE");
	FString SourceKey;
	uint64 SourceInstanceId = 0ULL;
	uint32 SourceGeneration = 0U;
	EHeroKillCardColor OverrideColor = EHeroKillCardColor::None; // 混色芦叶枪可为无色
	bool bUseOverrideColor = false;
	int32 BaseDamage = 1;
	int32 RequiredDodgeCount = 1;
	bool bIgnoreDistance = false;
	bool bIgnoreArmor = false;
	bool bForceHitByCard = false;        // 刺秦红/红杀反击等按张强命
	bool bIsThreeAxe = false;
	bool bEnablePreventReplace = false;  // 目标命中时提供 B437 防伤替换双弃机会
	int32 PreventReplaceMaxDiscard = 2;
	bool bAllowFollowupOnFullDodge = false;
	bool bAllowForceHitOnFullDodge = false;
	int32 ForceHitExtraDamage = 0;
	bool bB289SingleTargetExempt = false;
	int32 TriggeringEquipEntityId = FHeroKillEntityCard::InvalidEntityCardId;
	TArray<FString> AllowedResponseCardIds; // 合法响应牌白名单（支持 M2-D02 边界保真）
};

/**
 * 独立伤害发起参数。
 */
struct HEROKILLCORE_API FHKDamageInput
{
	int32 SourceSeat = INDEX_NONE;
	bool bExplicitSourceless = false;
	int32 TargetSeat = INDEX_NONE;
	EHKDamageCategory Category = EHKDamageCategory::IndependentSkill;
	int32 BaseAmount = 1;
	int32 SourceBonus = 0;
	bool bIgnoreArmor = false;
	TArray<int32> BackingCardIds;
	uint64 ParentEventId = 0ULL;
	bool bEnablePreventBeforeDamage = false;
	TArray<int32> AllowedTransferTargets; // 曼舞等可转伤目标席列表
};

/**
 * 四步判定发起参数。
 */
struct HEROKILLCORE_API FHKJudgmentInput
{
	int32 JudgeSeat = INDEX_NONE;
	FString ReasonTag;
	EHeroKillCardSuit RequiredSuit = EHeroKillCardSuit::None;
	EHeroKillCardColor RequiredColor = EHeroKillCardColor::None;
	int32 MinRank = 0; // 0 表示不限点数
	int32 MaxRank = 0;
	bool bIsDelayedTrick = false;
	int32 DelayedEntityCardId = FHeroKillEntityCard::InvalidEntityCardId;
	bool bAllowBeforeCancel = true;
	bool bAllowModify = true;
	bool bAllowTakeFinalCard = false;
	int32 TakeFinalCardSeat = INDEX_NONE;
	int32 DrawOnMatchCount = 0; // >0 时判定匹配收尾后为判定席摸指定张数（如判定摸牌示范牌）
	uint64 SourceInstanceId = 0ULL; // 技能来源实例号（B191 翻前取消时本回合封锁该来源，防具与延时为 0）
	uint64 ParentEventId = 0ULL;
};

/**
 * 锦囊发起参数。
 */
struct HEROKILLCORE_API FHKTrickActionInput
{
	int32 ActorSeat = INDEX_NONE;
	EHKTrickKind Kind = EHKTrickKind::NormalDraw;
	TArray<int32> BackingCardIds;
	TArray<int32> TargetSeats;
	int32 CollateralVictimSeat = INDEX_NONE; // 借刀中内杀目标
	FString EffectiveCardId = TEXT("CARD_TRICK");
	FString SourceKey;
	uint64 SourceInstanceId = 0ULL;
	uint32 SourceGeneration = 0U;
	int32 Amount = 1;
	bool bCanBeNullified = true;         // 红颜决斗等为 false
	TArray<int32> ImmuneSeats;           // 免疫本锦囊的席位
	int32 RewriteTargetFromSeat = INDEX_NONE; // 鲁莽改写原目标
	int32 RewriteTargetToSeat = INDEX_NONE;   // 鲁莽改写新目标
	int32 PriorityHarvestSeat = INDEX_NONE;   // 五谷威强优先席
	TArray<FString> AllowedNullifyCardIds;    // 无懈白名单（支持 M2-D02 边界保真）
};

/**
 * 特殊交互发起参数（暗拼点、攻心、舍身直接分配）。
 */
struct HEROKILLCORE_API FHKSpecialInteractionInput
{
	EHKSpecialInteractionKind Kind = EHKSpecialInteractionKind::Pindian;
	int32 ActorSeat = INDEX_NONE;
	int32 TargetSeat = INDEX_NONE;
	TArray<int32> AssignTargetSeats;
	int32 DrawCount = 2;
	int32 GongxinHeldEntityId = FHeroKillEntityCard::InvalidEntityCardId;
	FString SourceKey;
	uint64 SourceInstanceId = 0ULL;
	uint32 SourceGeneration = 0U;
};

/**
 * M4 统一决策提交载荷（校验身份五元组 + 动作载荷，非法零副作用拒绝）。
 */
struct HEROKILLCORE_API FHKFlowDecisionSubmission
{
	uint64 BattleId = 0ULL;
	uint64 RequestSeq = 0ULL;
	int32 ResponderSeat = INDEX_NONE;
	EHKFlowRequestKind Kind = EHKFlowRequestKind::None;
	bool bAccept = false;
	bool bCancelPayment = false;
	int32 ChosenEntityCardId = FHeroKillEntityCard::InvalidEntityCardId;
	TArray<int32> ChosenEntityCardIds;
	int32 ChosenTargetSeat = INDEX_NONE;
	TArray<int32> ChosenTargetSeats; // 舍身直接分配按牌序指定的合法存活接收席位数组
	uint64 ChosenToken = 0ULL;
	EHeroKillCardSuit ChosenSuit = EHeroKillCardSuit::None;
	FString ChosenActionKey;
	uint64 ChosenSourceInstanceId = 0ULL;
	uint32 ChosenSourceGeneration = 0U;
	TArray<uint64> OrderedInstanceIds;
	TArray<uint64> OrderedTokens;
	bool bUseArmorZeroBacking = false;
	bool bUseVirtualConvert = false;
	bool bIsLvZhiPoisonKill = false;
};

/** 单席当前被动修正，由对局来源和有效技能定义即时汇总，仅在本次查询内使用。 */
struct HEROKILLCORE_API FHKAuraTotals
{
	int32 Range = 0;
	int32 Offensive = 0;
	int32 Defensive = 0;
	int32 HandLimit = 0;
	int32 Strikes = 0;
	int32 DealDamage = 0;
	int32 TakeDamage = 0;
	bool bIgnoreArmor = false;
};

/**
 * M4 座位静态规则能力覆盖（隔离测试夹具配置豹头/精准/红黑杀盾/玉如意/改判/天香等，零硬编码英雄 ID）。
 */
struct HEROKILLCORE_API FHKSeatCombatProfile
{
	bool bImmuneToThunder = false; // 传雷时跳过免疫席，绕回自身也须检查。
	bool bStrikeForbidden = false; // 当前规则禁止出杀，供公开资格检查。
	int32 MaxStrikeTargets = 1;          // 合法主动杀目标上限（默认 1，狼牙棒末手/特殊授权可扩）
	bool bStrikeIgnoreDistance = false;  // 规则能力：出杀无视攻击距离
	bool bStrikeIgnoreArmor = false;     // 规则能力：出杀无视防具（如鱼肠剑）
	bool bStrikeForceHitByCard = false;  // 规则能力：按张强命（如刺秦红）
	int32 StrikeRequiredDodgeCount = 1;  // 规则能力：出杀所需闪数（默认 1）
	bool bStrikeThreeAxe = false;        // 规则能力：三板斧（需 2 闪，0/1/2 闪对应 2/1/0 伤）
	bool bStrikeEnablePreventReplace = false; // 规则能力：命中时提供 B437 防伤替换双弃机会
	int32 StrikePreventReplaceMaxDiscard = 2; // 规则能力：防伤替换最多弃牌数
	bool bStrikeAllowFollowupOnFullDodge = false; // 规则能力：完全闪避后允许追杀（如盘龙棍）
	bool bStrikeAllowForceHitOnFullDodge = false; // 规则能力：完全闪避后允许强行命中
	int32 StrikeForceHitExtraDamage = 0; // 规则能力：闪避后强行命中额外加伤
	bool bImmuneToTricks = false;        // 规则能力：免疫锦囊目标结算
	int32 TrickRewriteTargetSeat = INDEX_NONE; // 规则能力：被锦囊指定时自动改写目标至该存活席
	bool bHasHarvestPriority = false;    // 规则能力：五谷丰登优先选牌
	bool bHasBaoTouSnapshot = false;     // 豹头：目标手牌 <= 指定阈值时指定即强命
	int32 BaoTouHandThreshold = 2;
	bool bHasPrecision = false;          // 精准：判定是否强命
	bool bPrecisionSucceeds = true;      // 隔离可控结果（无概率表提前硬编码）
	bool bHasRedStrikeShield = false;    // 红杀盾免杀
	bool bHasBlackStrikeShield = false;  // 黑杀盾免杀
	bool bHasArmorDodgeJudge = false;    // 玉如意/国色：每次需闪独立防具判定
	bool bHasMenShenTakeover = false;    // 门神接管能力（需依法绑定保护对象）
	int32 MenShenProtectedSeat = INDEX_NONE; // 门神绑定保护对象（非 INDEX_NONE 时强制接管）
	int32 MenShenBoundBySeat = INDEX_NONE;   // 门神绑定指定者（到期/死亡时清理绑定）
	bool bHasChenYuTransfer = false;     // 沉鱼转移
	bool bChenYuRequiresCard = true;     // 沉鱼须支付本人一张手牌或装备牌（B216~221）
	bool bHasB289SingleTargetExempt = false; // 绝击单项 B289 豁免能力授权
	bool bHasDamageTransfer = false;     // 曼舞等实伤前整笔转移能力授权
	bool bDamageTransferRequiresCard = false; // 伤害转移是否要求支付本人手牌或装备牌
	bool bHasFinalDamagePrevent = false; // 最终受伤方防御重验减免（如藤甲/防伤免除）
	bool bHasFarewellBeforeRescue = false; // 求药前诀别
	bool bHasLvZhiPoisonKill = false;    // 吕雉鸩杀（仅收原生实体药，拒转化，打断求药）
	bool bHasZheXianSelfRescue = false;  // 轮到本人时谪仙
	bool bHasBeforeJudgeCancel = false;  // 翻前取消判定（天香）
	bool bBeforeJudgeCancelRequiresCard = true; // 翻前取消须支付本人 1 张手牌或装备牌费用
	bool bHasJudgeModify = false;        // 改判能力
	bool bHasDuelDoubleSlash = false;    // 决斗双响应能力（对手每轮须出 2 杀）
	bool bHasUnnullifiableDuel = false;  // 决斗不可无懈能力（如红颜）
	EHeroKillCardSuit EffectiveSuitOverride = EHeroKillCardSuit::None; // 有效花色光环（不改原牌面）
};

/**
 * M4 开局配置。
 */
struct HEROKILLCORE_API FHKBattleFlowStartConfig
{
	uint64 BattleId = 1ULL;
	uint64 BattleSeed = 1ULL;
	FString RuleSetId = TEXT("RULE_V1_DEMO");
	FString ContentVersion = TEXT("0.1.0-demo");
	int32 FirstActiveSeat = 0;
	int32 OpeningCardsPerSeat = 4;
	int32 BaseDrawPerTurn = 2;
	int32 MaxRounds = 100;
	bool bStartInPlayPhase = true;
	int32 MaxRootBudget = FHKBudgetState::DefaultMaxRootBudget;
	FHeroKillDeckDefinition Deck;
	TArray<FHKSeatStartConfig> Seats;
	TMap<FString, FHKCardEquipRuleInfo> EquipRulesByCardId;
	TMap<FString, FHKCardEffectParamOverride> CardEffectParamsByCardId;
	TArray<FHKActiveSkillSpec> ActiveSkills;
	TMap<int32, FHKSeatCombatProfile> SeatProfiles;
	TArray<FHKFlowListenerSpec> Listeners;
	TArray<FHKSourceRegistrationSpec> AuthSources; // 复用 FHKSourceRegistry 登记的零底牌与转化授权来源
	TMap<FString, TArray<FHKFlowListenerSpec>> EquipListenersByCardId; // 装备牌入槽自动绑定的监听规则（装入即生效、卸换失活、重装新世代）
	TArray<FHKEffectiveSuitRule> EffectiveSuitRules; // 席位/全局有效花色纯派生规则（不改实体牌原牌面）
	TArray<FHKSpecialDepEdge> SpecialDependencies;
	FHKLoadoutCatalog LoadoutCatalog;                   // 配装静态定义（牌、技能、主印、辅印），开局后只读
	TMap<int32, FHKSeatLoadoutConfig> SeatLoadouts;     // 按席英雄与印槽选择，由装配层生成技能来源与监听；同席不得再填 SeatSealLoadouts
	TMap<int32, TArray<FHKSealSlotBinding>> SeatSealLoadouts; // 开局按席原子装载的主辅印四象限配装（任一失败整局开局零副作用拒绝）
	TArray<FHKProbSourceSpec> ProbSources; // 开局登记的战斗概率来源（精准/盾/强化/杀之贪/吸血/杀之卸/霸王弓/伤之仇/伤之卸/群攻等）
};

/** 来源实例当前生效的统一额度仲裁口径（全内核唯一判定源，涵盖静态来源、手工主辅印与正式配装）。 */
struct HEROKILLCORE_API FHKSourceQuotaPolicy
{
	int32 EffectiveTurnLimit = 0;   // 有效回合上限；<=0 且未压零表示不限次
	int32 EffectiveMatchLimit = 0;  // 有效整局上限；<=0 且未压零表示不限次
	bool bTurnLimitZeroed = false;  // 有限回合上限被辅印减至 0，按已耗尽处理
	bool bMatchLimitZeroed = false; // 有限整局上限被辅印减至 0，按已耗尽处理
	EHeroKillSkillResetTiming ResetTiming = EHeroKillSkillResetTiming::Turn;
	EHeroKillSkillCountPolicy CountPolicy = EHeroKillSkillCountPolicy::OnActivate;
};

/** 某席位一次用牌或主动技能动作的统一支付后修正视图（汇聚攻击范围、距离、目标数、限次与伤害修正）。 */
struct HEROKILLCORE_API FHKSeatActionModifiers
{
	int32 ExtraAttackRange = 0;       // 攻击范围修正（来自 Distance/AttackRange 辅印或手工快照）
	int32 ExtraDistanceAllowance = 0; // 锦囊距离上限放宽/收紧量
	int32 TargetCountDelta = 0;       // 目标数量上限增量（负值可将单目标压至 0 并拒绝）
	int32 BaseStrikeLimit = 1;        // 主动出杀基础回合限次
	int32 DamageDelta = 0;            // 附带基础伤害增量
	int32 EffectiveCostDiscardCount = 0;
	FHKSealEffectiveSnapshot LegacySealSnapshot;   // 手工主辅印快照（非正式配装路径兼容）
	TOptional<FHKEffectiveSkill> LoadoutEffective; // 正式配装来源的唯一有效技能定义
};

/** 出牌阶段主动技能意图暂存载荷（先只读预检暂存，再取消零副作用或提交消耗）。 */
struct HEROKILLCORE_API FHKActiveSkillIntent
{
	int32 ActorSeat = INDEX_NONE;
	FString SkillId;
	TArray<int32> CostCardIds;
	int32 TargetSeat = INDEX_NONE;
};

#if WITH_DEV_AUTOMATION_TESTS
/** 测试专用受限延时定义（仅用于验证旧谓词参数拦截、成功补摸与故障注入，不放宽正式放置口径）。 */
struct HEROKILLCORE_API FHKTestDelayedSpec
{
	FString EffectiveCardId;
	bool bHasSuit = false;
	EHeroKillCardSuit MatchSuit = EHeroKillCardSuit::None;
	bool bHasColor = false;
	EHeroKillCardColor MatchColor = EHeroKillCardColor::None;
	bool bHasRankRange = false;
	int32 MinRank = 0;
	int32 MaxRank = 0;
	int32 DrawOnSuccess = 0;
	bool bSkipPlayOnFail = false;
};
#endif
