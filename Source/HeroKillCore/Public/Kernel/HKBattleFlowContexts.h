// 版权与工程归属：HeroKill
// 职责：定义 FHKBattleFlowKernel 帧栈各业务子系统的纯值上下文结构（攻防、伤害、濒死、死亡、判定、延时、锦囊、无懈、顺次弃牌、监听窗、特殊交互）。
// 依赖：UE Core、HKBattleFlowTypes.h、HKLoadoutAssembly.h、HKProbabilityRuntime.h、HKSealLinkage.h、HKWindowScheduler.h。
// 生命周期边界：纯 C++ 值类型，归属 FHKBattleFlowKernel 内部对象池，热路径零 UObject、零浮点、零 I/O。

#pragma once

#include "CoreMinimal.h"
#include "Kernel/HKBattleFlowTypes.h"

/** 攻击杀帧上下文：维护目标列表、转移链路、防御快照、防具判定与追加子效果游标。 */
struct FHKStrikeContext
{
	bool bActive = false;
	FHKStrikeActionInput Input;
	EHeroKillCardColor EffectiveColor = EHeroKillCardColor::None;
	TArray<FHKStrikeTargetItem> Targets;
	int32 CurrentTargetIdx = 0;
	bool bTargetsLocked = false;
	bool bA02Dispatched = false;
	int32 A02Cursor = 0;
	bool bWaitingDecision = false;
	bool bWaitingArmorJudge = false;
	bool bArmorJudgeSuccess = false;
	int32 PendingDodgeSlotIndex = 0;
	uint64 ActiveArmorJudgeEventId = 0ULL;
	uint64 ActiveDamageEventId = 0ULL;
	uint64 ActivePreventDiscardEventId = 0ULL;
	FHKSealEffectiveSnapshot ConfirmedSealSnapshot;
	int32 AppendedEffectCursor = 0;
	bool bEmpowerProbEvaluated = false;
	int32 CachedEmpowerBonus = 0;

	void FinishTarget(EHKStrikeTargetOutcome Result)
	{
		Targets[CurrentTargetIdx].Outcome = Result;
		++CurrentTargetIdx;
		AppendedEffectCursor = 0;
	}

	SIZE_T GetInnerAllocatedBytes() const { return Targets.GetAllocatedSize(); }
};

/** 伤害结算帧上下文：维护防伤、增伤、转移链、实际扣血、濒死与伤后概率分阶段游标。 */
struct FHKDamageContext
{
	bool bActive = false;
	uint64 DamageId = 0ULL;
	FHKDamageInput Input;
	int32 CurrentTargetSeat = INDEX_NONE;
	int32 FinalAmount = 0;
	TArray<int32> TransferChainSeats;
	bool bPrevented = false;
	bool bSourceBonusApplied = false;
	bool bModifyDispatched = false;
	bool bTransferAsked = false;
	bool bHpCommitted = false;
	bool bWaitingDecision = false;
	bool bWaitingDying = false;
	bool bPostDamageDispatched = false;
	int32 ActualHpLoss = 0;
	TArray<FHKAtomicFactRecord> LockedPostDamageProjections;
	TArray<TArray<FHKCandidateEntry>> FrozenPostDamageCandidatesByProj;
	bool bHasReservedPostWindow = false;
	bool bHasReservedDying = false;
	bool bWaitingRevengeJudge = false;
	bool bWaitingRevengeChoice = false;
	int32 RevengeActorSeat = INDEX_NONE;
	int32 RevengeTargetSeat = INDEX_NONE;

	struct FPostDamageStageItem
	{
		EHKProbHookKind HookKind = EHKProbHookKind::None;
		FString SkillId;
		uint64 SourceInstanceId = 0ULL;
		uint32 SourceGeneration = 0U;
		FHKProbJudgmentRecord Record;
	};

	bool bPostDamageProbEvaluated = false;
	int32 PostDamageProbStage = 0;
	bool bPostDamageStagePrepared = false;
	int32 PostDamageStageCursor = 0;
	TArray<FPostDamageStageItem> PostDamageStageItems;
	TArray<FString> PendingDeferredProbKeys;
	TArray<int32> PendingDeferredProbTargets;

	SIZE_T GetInnerAllocatedBytes() const
	{
		SIZE_T Bytes = TransferChainSeats.GetAllocatedSize() + LockedPostDamageProjections.GetAllocatedSize() + FrozenPostDamageCandidatesByProj.GetAllocatedSize()
			+ PostDamageStageItems.GetAllocatedSize() + PendingDeferredProbKeys.GetAllocatedSize() + PendingDeferredProbTargets.GetAllocatedSize();
		for (const TArray<FHKCandidateEntry>& List : FrozenPostDamageCandidatesByProj) { Bytes += List.GetAllocatedSize(); }
		return Bytes;
	}
};

/** 濒死救援帧上下文：维护诀别、B81 多轮求药、吕雉鸩杀与支付后恢复续点。 */
struct FHKDyingContext
{
	bool bActive = false;
	int32 DyingSeat = INDEX_NONE;
	int32 OriginalSourceSeat = INDEX_NONE;
	bool bExplicitSourceless = false;
	bool bFarewellAsked = false;
	bool bFarewellTriggered = false;
	bool bPoisonKilled = false;
	int32 RescueRound = 1;
	int32 CursorOffset = 0;
	bool bAnyRecoverThisRound = false;
	bool bWaitingDecision = false;
	int32 WaitingResponderSeat = INDEX_NONE;
	bool bPendingRecoverAfterPay = false;
	int32 PendingRecoverRescuerSeat = INDEX_NONE;
	int32 PendingRecoverAmount = 1;
	TSet<int32> DeclinedThisRound;

	SIZE_T GetInnerAllocatedBytes() const { return DeclinedThisRound.GetAllocatedSize(); }
};

/** 死亡确认帧上下文：记录濒死席位、致死来源与确认进度。 */
struct FHKDeathContext
{
	bool bActive = false;
	int32 DyingSeat = INDEX_NONE;
	int32 KillerSeat = INDEX_NONE;
	bool bConfirmed = false;
};

/** 四步判定帧上下文：维护翻前取消、翻牌、逐人改判、最终判定结果与取牌去向。 */
struct FHKJudgmentContext
{
	bool bActive = false;
	FHKJudgmentInput Input;
	int32 FlippedEntityCardId = FHeroKillEntityCard::InvalidEntityCardId;
	bool bCancelledBeforeFlip = false;
	bool bNoCardAvailable = false;
	bool bMatched = false;
	TOptional<EHKJudgmentOutcome> FinalOutcome;
	bool bFinalCardTaken = false;
	int32 CancelCursorOffset = 0;
	int32 ModifyCursorOffset = 0;
	TSet<int32> ModifiedSeats;
	bool bWaitingDecision = false;
	int32 WaitingResponderSeat = INDEX_NONE;
	bool bWaitingDiscardSubtree = false;
	bool bPendingJ04AfterFlip = false;
	bool bHasReservedJ04 = false;
	bool bPendingJ06AfterModify = false;
	int32 PendingJ06ActorSeat = INDEX_NONE;
	int32 PendingJ06NewCardId = FHeroKillEntityCard::InvalidEntityCardId;
	bool bHasReservedJ06 = false;

	SIZE_T GetInnerAllocatedBytes() const { return ModifiedSeats.GetAllocatedSize(); }
};

/** 延时锦囊结算帧上下文：维护后放先判已处理列表、无懈、判定与雷伤挂起态。 */
struct FHKDelayedSettleContext
{
	bool bActive = false;
	int32 OwnerSeat = INDEX_NONE;
	TArray<int32> ProcessedEntityIds;
	FHKDelayedCardBinding CurrentBinding;
	uint64 ItemEventId = 0;
	bool bPendingNullify = false;
	bool bWaitingNullify = false;
	bool bWaitingJudge = false;
	bool bWaitingThunderDamage = false;

	SIZE_T GetInnerAllocatedBytes() const { return ProcessedEntityIds.GetAllocatedSize(); }
};

/** 锦囊结算帧上下文：承载普通、群攻、决斗、借刀、五谷与休养的逐目标推进状态。 */
struct FHKTrickContext
{
	bool bActive = false;
	FHKTrickActionInput Input;
	FString ResolvedEffectiveCardId;
	int32 DerivedAmount = 1;
	bool bDerivedStealToActor = false;
	bool bDerivedCanBeNullified = true;
	TArray<int32> ResolvedTargets;
	int32 CurrentTargetIdx = 0;
	bool bCurrentTargetNegated = false;
	bool bWaitingNullify = false;
	bool bWaitingSubFrame = false;
	bool bWaitingDecision = false;
	int32 DuelTurnSeat = INDEX_NONE;
	int32 DuelOtherSeat = INDEX_NONE;
	int32 DuelRequiredSlash = 1;
	int32 DuelProvidedSlash = 0;
	int32 CollateralTargetSeat = INDEX_NONE;
	int32 CollateralVictimSeat = INDEX_NONE;
	int32 CollateralWeaponId = FHeroKillEntityCard::InvalidEntityCardId;
	TArray<int32> HarvestOrderSeats;
	int32 HarvestOrderIdx = 0;
	TArray<int32> HarvestPoolCardIds;
	bool bGroupProbEvaluated = false;

	SIZE_T GetInnerAllocatedBytes() const { return ResolvedTargets.GetAllocatedSize() + HarvestOrderSeats.GetAllocatedSize() + HarvestPoolCardIds.GetAllocatedSize(); }
};

/** 多层无懈反制链帧上下文：维护当前反制层数、询问游标与本层放弃席位集。 */
struct FHKNullifyContext
{
	bool bActive = false;
	int32 OriginActorSeat = INDEX_NONE;
	int32 TargetSeat = INDEX_NONE;
	FString TargetCardId;
	TArray<FString> AllowedNullifyCardIds;
	int32 LayerCount = 0;
	int32 CursorOffset = 0;
	bool bWaitingDecision = false;
	int32 WaitingResponderSeat = INDEX_NONE;
	TSet<int32> DeclinedCurrentLayer;

	SIZE_T GetInnerAllocatedBytes() const { return AllowedNullifyCardIds.GetAllocatedSize() + DeclinedCurrentLayer.GetAllocatedSize(); }
};

/** 顺次三区选牌弃置/偷取帧上下文：每次重签暗牌不透明令牌并重查实时区域。 */
struct FHKSeqDiscardContext
{
	bool bActive = false;
	int32 ActorSeat = INDEX_NONE;
	int32 TargetSeat = INDEX_NONE;
	int32 MaxCount = 2;
	int32 CompletedCount = 0;
	bool bStealToActor = false;
	bool bWaitingDecision = false;
	TMap<uint64, int32> TokenToEntityId;

	SIZE_T GetInnerAllocatedBytes() const { return TokenToEntityId.GetAllocatedSize(); }
};

/** 全场后置监听窗帧上下文：维护投影队列、调度器、费用挂起与配装技能锁定效果队列。 */
struct FHKWindowContext
{
	bool bActive = false;
	TArray<FHKAtomicFactRecord> Projections;
	TArray<TArray<FHKCandidateEntry>> FrozenCandidatesByProj;
	bool bUseFrozenCandidates = false;
	int32 ProjIdx = 0;
	bool bSchedulerInit = false;
	FHKWindowScheduler Scheduler;
	bool bWaitingOrder = false;
	bool bWaitingConfirm = false;
	bool bWaitingLoadoutEffectTarget = false;
	int32 PendingLoadoutTargetChooserSeat = INDEX_NONE;
	FString PendingLoadoutTargetRule;
	uint64 PendingLoadoutTargetSourceId = 0ULL;
	uint32 PendingLoadoutTargetSourceGen = 0U;
	FHKCandidateEntry WaitingCand;
	bool bPendingExecuteAfterCost = false;
	FHKCandidateEntry PendingCostCand;
	TMap<uint64, uint64> TokenToInstanceId;
	TOptional<FHKEffectiveSkill> LockedLoadout; // 确认时锁定的配装技能有效定义
	bool bPendingActiveLoadout = false;         // 主动配装技能费用子树结清后待判定
	FHKAtomicFactRecord LoadoutFact;            // 触发事实（主动技能为空事实）
	TArray<FHKLoadoutEffectItem> LoadoutQueue;  // 主效果在前、追加效果在后
	int32 LoadoutCursor = 0;
	FString PendingLoadoutJudgment;             // 自然判定成功后由本窗持有至效果队列结清
	bool bLoadoutApplied = false;
	int32 LoadoutRollCount = 0;                 // 本窗已判定次数，使同一事实的多次机会各有独立判定键
	uint64 RunningLoadoutSourceId = 0ULL;       // 正在结算效果的来源，用于禁止重入

	SIZE_T GetInnerAllocatedBytes() const
	{
		SIZE_T Bytes = PendingLoadoutJudgment.GetAllocatedSize() + Projections.GetAllocatedSize() + FrozenCandidatesByProj.GetAllocatedSize() + TokenToInstanceId.GetAllocatedSize() + LoadoutQueue.GetAllocatedSize();
		for (const TArray<FHKCandidateEntry>& List : FrozenCandidatesByProj) { Bytes += List.GetAllocatedSize(); }
		return Bytes;
	}
};

/** 特殊交互帧上下文：承载暗拼点封存揭示、攻心先猜盲抽与舍身私密暂存直接分配。 */
struct FHKSpecialInterContext
{
	bool bActive = false;
	FHKSpecialInteractionInput Input;
	int32 ActorSealedCardId = FHeroKillEntityCard::InvalidEntityCardId;
	int32 TargetSealedCardId = FHeroKillEntityCard::InvalidEntityCardId;
	bool bActorSubmitted = false;
	bool bTargetSubmitted = false;
	bool bRevealed = false;
	int32 WinnerSeat = INDEX_NONE;
	bool bWaitingDecision = false;
	int32 WaitingSeat = INDEX_NONE;
	// 攻心状态
	int32 GongxinHeldCardId = FHeroKillEntityCard::InvalidEntityCardId;
	EHeroKillCardSuit GongxinGuessedSuit = EHeroKillCardSuit::None;
	bool bGongxinGuessed = false;
	bool bGongxinRevealed = false;
	bool bGongxinGuessMatched = false;
	bool bWaitingGongxinDamage = false;
	// 舍身直接分配状态
	int32 DirectAssignRequestedCount = 0;
	bool bDirectAssignDrawn = false;
	bool bDirectAssignChosen = false;
	TArray<int32> PendingDrawnIds;
	TArray<int32> ChosenAssignTargets;

	SIZE_T GetInnerAllocatedBytes() const { return PendingDrawnIds.GetAllocatedSize() + ChosenAssignTargets.GetAllocatedSize(); }
};
