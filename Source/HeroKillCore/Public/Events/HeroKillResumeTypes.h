// 版权与工程归属：HeroKill
// 职责：定义 Step 28A 轻量纯 C++ 值类型续体（真实四步判定、延时结算生命周期、六阶段挂起窗口与伤害转伤帧）。
// 依赖：UE Core、HeroKillEventTypes.h、HeroKillJudgment.h、HeroKillTurnPhase.h。零 UObject、零动态字典、零堆分配节点。
// 生命周期边界：均由 FHeroKillBattle 持有，按 EventId 绑定到权威事件栈，出栈收尾后立即 Reset。

#pragma once

#include "CoreMinimal.h"
#include "Effects/HeroKillJudgment.h"
#include "Events/HeroKillEventTypes.h"
#include "Turns/HeroKillTurnPhase.h"

/**
 * 攻击目标标记（B222 / B273）。
 * 职责：保存当前目标独立求值后的防御、强命与破盾标记；转移或接管时必须按新目标重新计算，严禁继承旧目标结果。
 * 依赖：无。
 * 生命周期边界：隶属于单次攻击续体。
 */
struct HEROKILLCORE_API FHeroKillStrikeTargetMarks
{
	/** 当前标记所针对的目标座位号。 */
	int32 EvaluatedTargetSeat = -1;

	/** 是否已为当前目标完成求值。 */
	bool bEvaluated = false;

	/** 是否忽略目标防具判定。 */
	bool bIgnoreArmor = false;

	/** 是否跳过目标双盾与精准检查（例如强命/锁定结果）。 */
	bool bForceHit = false;

	/** 是否命中锁结果（豹头类规则标记，按当前目标独立重算，B222/B273）。 */
	bool bStrongHitLocked = false;

	/** 是否命中精准破盾标记（按当前目标独立重算，B222/B273）。 */
	bool bPreciseActive = false;

	/** 目标当前是否存在需要触发的防具防御判定。 */
	bool bArmorJudgeAvailable = false;

	/** 目标本次防御机会是否已因翻前取消而禁重判（B192；下次独立机会重置）。 */
	bool bArmorJudgeConsumedThisOpportunity = false;

	void Reset()
	{
		EvaluatedTargetSeat = -1;
		bEvaluated = false;
		bIgnoreArmor = false;
		bForceHit = false;
		bStrongHitLocked = false;
		bPreciseActive = false;
		bArmorJudgeAvailable = false;
		bArmorJudgeConsumedThisOpportunity = false;
	}
};

/**
 * 攻击有序目标项（Step 28A：支持同席重叠两刀绝不去重）。
 */
struct HEROKILLCORE_API FHeroKillStrikeTargetItem
{
	int32 TargetSeat = -1;
	int32 BaseDamage = 1;
	bool bResolved = false;
};

/**
 * 单次伤害与实伤前整笔转伤续体（Step 28A）。
 * 职责：按 EventId 保存伤害来源、原目标、最终目标与转伤窗口状态，支持嵌套反击与濒死后精确恢复。
 * 依赖：UE Core。
 * 生命周期边界：由 FHeroKillBattle 的活跃槽/挂起栈持有，伤害结算完成后弹出。
 */
struct HEROKILLCORE_API FHeroKillDamageContinuation
{
	bool bActive = false;
	uint64 EventId = 0ULL;
	int32 SourceSeat = -1;
	int32 OriginalTargetSeat = -1;
	int32 FinalTargetSeat = -1;
	int32 BaseDamage = 0;
	int32 SourceModifier = 0;
	int32 TargetModifier = 0;
	/** 是否允许在扣血前触发整笔转伤询问。 */
	bool bAllowWholeTransfer = false;
	bool bTransferAsked = false;
	/** B289 单技能豁免：仅在未终局时允许发起者阵亡后继续收尾特例。 */
	bool bContinueAfterActorDeath = false;
	/** S28A-R1-02：true 表示已进入 Apply 结算（可能挂起濒死或技能），收尾时弹出 Damage 帧一次。 */
	bool bWaitingApplyCompletion = false;
	/** 本次伤害是否源于延时牌（例如手捧雷）。 */
	bool bFromDelayedCard = false;
	uint64 ParentDelayedEventId = 0ULL;

	void Reset()
	{
		bActive = false;
		EventId = 0ULL;
		SourceSeat = -1;
		OriginalTargetSeat = -1;
		FinalTargetSeat = -1;
		BaseDamage = 0;
		SourceModifier = 0;
		TargetModifier = 0;
		bAllowWholeTransfer = false;
		bTransferAsked = false;
		bContinueAfterActorDeath = false;
		bWaitingApplyCompletion = false;
		bFromDelayedCard = false;
		ParentDelayedEventId = 0ULL;
	}
};

/**
 * 判定改判独立来源描述符（Step 28A / S28A-R1-06）。
 * 职责：以“持有者座位 + 独立来源标识”唯一表达一次改判机会，支持同席多来源与异席同名来源。
 * 依赖：UE Core。
 * 生命周期边界：值类型，随判定续体持有与释放。
 */
struct HEROKILLCORE_API FHeroKillJudgmentModifySource
{
	int32 OwnerSeat = -1;
	FString SourceId;
};

/** 构造改判独立来源去重键（Format: "Seat:SourceId"，空来源归一为 DEFAULT）。 */
inline FString MakeJudgmentModifySourceKey(int32 OwnerSeat, const FString& SourceId)
{
	const FString NormalizedSource = SourceId.IsEmpty() ? TEXT("DEFAULT") : SourceId;
	return FString::Printf(TEXT("%d:%s"), OwnerSeat, *NormalizedSource);
}

/**
 * 真实四步翻牌判定续体（Step 28A：仅作用于翻牌判定，不进入拼点与概率判定）。
 * 职责：依次保存翻前取消、翻牌入结算区、翻后逐人改判与按实际判定者重算花色及最终牌去向的进度。
 * 依赖：HeroKillEventTypes.h、HeroKillJudgment.h。
 * 生命周期边界：按 EventId 绑定到 Judgment 事件帧，收尾后 Reset。
 */
struct HEROKILLCORE_API FHeroKillJudgmentContinuation
{
	bool bActive = false;
	uint64 EventId = 0ULL;
	int32 JudgeSeat = -1;
	EHeroKillJudgmentSourceKind SourceKind = EHeroKillJudgmentSourceKind::Delayed;
	/** 来源标识：延时牌名、技能实例/定义键或防具标识。 */
	FString SourceId;
	/** 关联的技能实例号（用于 Skill 来源取消时封锁至回合末）。 */
	uint64 SkillInstanceId = 0ULL;
	FHeroKillJudgmentPredicate Predicate;
	/** 0=待翻前取消，1=待翻牌，2=待改判，3=待求值与收尾，4=已完成。 */
	int32 Step = 0;
	/** 逆时针询问列表（自实际判定者起）。 */
	TArray<int32> AskOrder;
	int32 AskIndex = 0;
	/** 本次翻前取消是否已支付（首次支付立即停止）。 */
	bool bCancelledBeforeFlip = false;
	/** S28A-R1-06：随本判定帧独立保存的改判候选座位，防止嵌套跨帧污染。 */
	TArray<int32> ModifyEligibleSeats;
	/** S28A-R1-06：随本判定帧独立保存的改判来源实例列表（true 表示启用严格来源实例校验）。 */
	bool bHasExplicitModifySources = false;
	TArray<FHeroKillJudgmentModifySource> ModifyEligibleSources;
	/** S28A-R1-06：按逆时针排好序的翻后改判询问队列（保留同席多来源相对顺序）。 */
	TArray<FHeroKillJudgmentModifySource> ModifyAskOrder;
	/** S28A-R1-06：已完成改判的独立来源键（Format: "Seat:SourceId"，每独立来源至多一次）。 */
	TSet<FString> ModifiedSources;
	/** 当前暂驻本判定事件结算区的翻牌/改判牌实体 ID。 */
	int32 CurrentFlippedEntityId = 0;
	/** 判定结果：0=Success，1=Fail，2=NoJudgmentCard，3=Cancelled。 */
	uint8 OutcomeStatus = 0;
	/** 隔离夹具用：对实际判定者重算花色时的覆盖花色（None 表示不覆盖）。 */
	EHeroKillCardSuit EffectiveSuitOverride = EHeroKillCardSuit::None;
	/** 为 true 时在收尾阶段保留最终牌并触发取牌窗口或直接交给 TakeTargetSeat。 */
	bool bAllowTakeFinalCard = false;
	int32 TakeTargetSeat = -1;
	/** 父延时事件号（非延时判定为 0）。 */
	uint64 ParentDelayedEventId = 0ULL;
	/** 父防御进攻事件号（非防具判定为 0）。 */
	uint64 ParentStrikeEventId = 0ULL;

	void Reset()
	{
		bActive = false;
		EventId = 0ULL;
		JudgeSeat = -1;
		SourceKind = EHeroKillJudgmentSourceKind::Delayed;
		SourceId.Reset();
		SkillInstanceId = 0ULL;
		Predicate = FHeroKillJudgmentPredicate();
		Step = 0;
		AskOrder.Reset();
		AskIndex = 0;
		bCancelledBeforeFlip = false;
		ModifyEligibleSeats.Reset();
		bHasExplicitModifySources = false;
		ModifyEligibleSources.Reset();
		ModifyAskOrder.Reset();
		ModifiedSources.Reset();
		CurrentFlippedEntityId = 0;
		OutcomeStatus = 0;
		EffectiveSuitOverride = EHeroKillCardSuit::None;
		bAllowTakeFinalCard = false;
		TakeTargetSeat = -1;
		ParentDelayedEventId = 0ULL;
		ParentStrikeEventId = 0ULL;
	}
};

/**
 * 延时锦囊单牌结算续体（Step 28A）。
 * 职责：保存延时牌从无懈链→四步判定→伤害/濒死/救回→取牌窗口→留置/传递/弃置的完整生命周期。
 * 依赖：HeroKillJudgment.h。
 * 生命周期边界：延时牌生效期间暂驻 Settlement(EventId)，未被取走才执行最终归宿。
 */
struct HEROKILLCORE_API FHeroKillDelayedActiveContinuation
{
	bool bActive = false;
	uint64 EventId = 0ULL;
	int32 HolderSeat = -1;
	int32 EntityCardId = 0;
	FString CardName;
	FHeroKillJudgmentPredicate Predicate;
	int32 DrawOnSuccess = 0;
	bool bSkipPlayOnFail = false;
	bool bTransferOnFailOrNoCard = false;
	int32 OriginSeat = -1;
	bool bDamageDelayed = false;
	int32 DamageAmount = 0;
	bool bAllowTakeAfterRescue = false;
	int32 TakeCardSeat = -1;
	/** 0=待无懈，1=待判定，2=待伤害/濒死，3=待取牌窗口，4=待最终归宿。 */
	int32 Stage = 0;
	/** 判定结果快照：0=Success，1=Fail，2=NoJudgmentCard，3=Cancelled。 */
	uint8 JudgmentStatus = 0;
	/** 上一次判定翻出/改判后的实体 ID（供救回后取牌窗口使用）。 */
	int32 JudgmentResultCardId = 0;
	/** 致伤延时牌无合法接收者绕场返回原主后，标记本判定阶段停止继续判雷。 */
	bool bStopPhaseAfterResolve = false;
	/** 无懈链已叠加层数（偶数生效、奇数抵消）。 */
	int32 NullifyCount = 0;
	/** S28A-R1-05：延时无懈允许的牌种白名单（校验防错牌误抵消）。 */
	TArray<FString> NullifyCardIds;
	TArray<int32> NullifyAskOrder;
	int32 NullifyAskIndex = 0;
	/** S28A-R1-07：已触发绕场无合法接收者并停判的传递型延时牌名集合（不截断其他非同名延时牌）。 */
	TSet<FString> StoppedTransferCardNames;
	/** 本判定阶段尚待结算的延时牌快照队列（后放先判）。 */
	TArray<int32> PendingDelayedQueue;
	int32 PendingQueueIndex = 0;
	/** S28A-R1-07：判定阶段开始时的原始判定区顺序快照（用于翻前取消原位留置保序）。 */
	TArray<int32> InitialJudgmentOrder;

	void Reset()
	{
		bActive = false;
		EventId = 0ULL;
		HolderSeat = -1;
		EntityCardId = 0;
		CardName.Reset();
		Predicate = FHeroKillJudgmentPredicate();
		DrawOnSuccess = 0;
		bSkipPlayOnFail = false;
		bTransferOnFailOrNoCard = false;
		OriginSeat = -1;
		bDamageDelayed = false;
		DamageAmount = 0;
		bAllowTakeAfterRescue = false;
		TakeCardSeat = -1;
		Stage = 0;
		JudgmentStatus = 0;
		JudgmentResultCardId = 0;
		bStopPhaseAfterResolve = false;
		NullifyCount = 0;
		NullifyCardIds.Reset();
		NullifyAskOrder.Reset();
		NullifyAskIndex = 0;
		StoppedTransferCardNames.Reset();
		PendingDelayedQueue.Reset();
		PendingQueueIndex = 0;
		InitialJudgmentOrder.Reset();
	}
};

/**
 * 六阶段挂起窗口配置（Step 28A 隔离夹具开关）。
 * 职责：允许无头夹具显式启用摸牌替代/修正、弃牌后换牌、结束阶段摸牌/选人挂起，不影响旧同步用例。
 * 依赖：UE Core。
 * 生命周期边界：由 FHeroKillBattle 持有，按回合消费或由测试重置。
 */
struct HEROKILLCORE_API FHeroKillPhaseHookConfig
{
	/** 摸牌阶段是否挂起询问摸牌替代/修正（DrawReplace / DrawModify / NormalDraw）。 */
	bool bEnableDrawWindow = false;

	/** 弃牌阶段完成弃牌后是否挂起询问换牌（Swap / Pass）。 */
	bool bEnablePostDiscardWindow = false;

	/** 结束阶段是否挂起询问摸牌/选人/跳回合（EndDraw / EndSelect / Pass）。 */
	bool bEnableEndWindow = false;

	/** 判定阶段是否使用完整四步异步挂起流程（默认 false 保持旧用例同步兼容）。 */
	bool bEnableInteractiveJudgment = false;

	/** 判定阶段允许的翻前取消座位列表（空表示不询问）。 */
	TArray<int32> JudgmentCancelEligibleSeats;

	/** 判定阶段允许的改判座位列表（空表示不询问）。 */
	TArray<int32> JudgmentModifyEligibleSeats;

	/** 延时牌是否先询问无懈链的座位列表（空表示跳过无懈询问）。 */
	TArray<int32> DelayedNullifyEligibleSeats;

	/** S28A-R1-05：延时牌无懈链允许使用的牌种白名单（缺省 CARD_NULLIFY）。 */
	TArray<FString> DelayedNullifyCardIds;

	/** 判定有效花色覆盖（测试夹具验证按实际判定者重算花色且不改实体牌面）。 */
	EHeroKillCardSuit EffectiveSuitOverride = EHeroKillCardSuit::None;

	/** 判定成功后是否保留最终牌并开放取牌（用于救回后取牌窗口验证）。 */
	bool bAllowTakeJudgmentCard = false;

	/** 五谷丰登优先结算座位钩子（威强类规则，-1 表示默认从出牌者起逆时针）。 */
	int32 HarvestPrioritySeat = -1;

	/** 群体锦囊免效改暗摸 1 张座位钩子（蝶魂类规则，覆盖烽火/万箭/五谷/休养）。 */
	TArray<int32> GroupTrickSkipDrawSeats;

	void Reset()
	{
		bEnableDrawWindow = false;
		bEnablePostDiscardWindow = false;
		bEnableEndWindow = false;
		bEnableInteractiveJudgment = false;
		JudgmentCancelEligibleSeats.Reset();
		JudgmentModifyEligibleSeats.Reset();
		DelayedNullifyEligibleSeats.Reset();
		DelayedNullifyCardIds.Reset();
		EffectiveSuitOverride = EHeroKillCardSuit::None;
		bAllowTakeJudgmentCard = false;
		HarvestPrioritySeat = -1;
		GroupTrickSkipDrawSeats.Reset();
	}
};

/**
 * 六阶段挂起窗口续体（Step 28A）。
 * 职责：保存当前正在挂起的阶段类型与已完成子步骤，恢复后不重复摸弃、不跳过下一张延时牌。
 * 依赖：HeroKillTurnPhase.h。
 * 生命周期边界：由 FHeroKillBattle 持有，阶段推进完成后 Reset。
 */
struct HEROKILLCORE_API FHeroKillTurnPhaseContinuation
{
	bool bActive = false;
	uint64 EventId = 0ULL;
	int32 TurnSeat = -1;
	EHeroKillTurnPhase PendingPhase = EHeroKillTurnPhase::None;
	/** true 表示摸牌阶段已被替代，恢复后不再补常规摸牌。 */
	bool bDrawReplaced = false;
	/** 摸牌修正增减值（未替代时叠加到 DrawPerTurn）。 */
	int32 DrawDelta = 0;
	/** true 表示本阶段窗口已完成，可直接切到下一阶段。 */
	bool bWindowResolved = false;

	void Reset()
	{
		bActive = false;
		EventId = 0ULL;
		TurnSeat = -1;
		PendingPhase = EHeroKillTurnPhase::None;
		bDrawReplaced = false;
		DrawDelta = 0;
		bWindowResolved = false;
	}
};

/**
 * 自减体力后延迟结算的独立技能伤害续体（S28A-R1-03 / B289）。
 * 职责：记录自减血触发濒死期间挂起的独立技能伤害；终局始终中断，否则按救活或 B289 非终局豁免结清一次。
 * 依赖：UE Core。
 * 生命周期边界：由 FHeroKillBattle 持有，对应濒死收尾时一次性消费并 Reset。
 */
struct HEROKILLCORE_API FHeroKillDeferredSkillDamage
{
	bool bActive = false;
	uint64 ParentEventId = 0ULL;
	int32 SourceSeat = -1;
	int32 TargetSeat = -1;
	int32 DamageAmount = 0;
	/** B289 单技能豁免：仅在未终局时允许发起者阵亡后继续造成技能伤害。 */
	bool bContinueAfterActorDeath = false;

	void Reset()
	{
		bActive = false;
		ParentEventId = 0ULL;
		SourceSeat = -1;
		TargetSeat = -1;
		DamageAmount = 0;
		bContinueAfterActorDeath = false;
	}
};

/**
 * 扩展锦囊模式枚举（Step 28A）。
 * 职责：在单一 FHeroKillTrickContinuation 上区分普通多目标锦囊、决斗、借刀内嵌攻击与五谷亮牌池。
 * 依赖：无。
 * 生命周期边界：编译期枚举常量。
 */
enum class EHeroKillTrickMode : uint8
{
	/** 普通多目标锦囊（兼容原有 TryBegin）。 */
	Standard = 0,

	/** 决斗：双方交替响应出杀，每方各自记录剩余响应数。 */
	Duel,

	/** 借刀杀人：目标要么对指定受害者发起内嵌攻击，要么放弃并交出武器。 */
	BorrowKnife,

	/** 五谷丰登：公共亮牌池逐人选取，收尾弃置剩余池牌。 */
	HarvestPool,

	/** 群体响应锦囊：烽火狼烟（出杀）或万箭齐发（出闪/玉如意），未响应受非杀伤害。 */
	AoeRespond,

	/** 群体回复锦囊逐目标结算。 */
	Recuperate,

	/** 普通锦囊无懈后选择目标区域的牌。 */
	SelectTarget,

	/** 正式摸牌锦囊先经过完整无懈环。 */
	FormalDraw
};
