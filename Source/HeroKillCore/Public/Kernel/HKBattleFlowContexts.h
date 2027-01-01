// 版权与工程归属：HeroKill
// 职责：定义 FHKBattleFlowKernel 帧栈各业务子系统的纯值上下文结构（攻防、伤害、濒死、死亡、判定、延时、锦囊、无懈、顺次弃牌、监听窗、特殊交互）。
// 依赖：UE Core、HKBattleFlowTypes.h、HKLoadoutAssembly.h、HKProbabilityRuntime.h、HKSealLinkage.h、HKWindowScheduler.h。
// 生命周期边界：纯 C++ 值类型，归属 FHKBattleFlowKernel 内部对象池，热路径零 UObject、零浮点、零 I/O。

#pragma once

#include "CoreMinimal.h"
#include "Kernel/HKBattleFlowTypes.h"
#include "Kernel/HKFramePool.h"

/** 可挂起摸牌请求的阶段与五态结果（不新增第 13 种业务帧）。 */
enum class EHKDrawRequestPhase : uint8
{
	None = 0,
	WaitingD04,
	WaitingPostWin,
	Completed,
	Aborted,
	Faulted
};

/** 单次摸牌请求回执：仅值数据，跨挂起安全，父方一次消费后清空。 */
struct FHKDrawReceipt
{
	uint64 BusinessBatchId = 0ULL;
	uint64 EventId = 0ULL;
	EHKDrawRequestPhase Outcome = EHKDrawRequestPhase::None;
	bool bRecycled = false;
	bool bDrawPileExhausted = false;
	TArray<int32> DrawnEntityIds;
	EHeroKillDrawAvailability Availability = EHeroKillDrawAvailability::Exact;
};

/** 发起帧或根续点持有的独立摸牌值状态（子树退出后按世代重取，严禁悬垂引用）。 */
struct FHKPendingDrawRequest
{
	bool bActive = false;
	EHKDrawRequestPhase Phase = EHKDrawRequestPhase::None;
	bool bPushPostWindow = true;
	bool bHasReceipt = false;
	uint64 BattleId = 0ULL;
	uint64 OwnerFrameEventId = 0ULL;
	EHKFlowFrameKind OwnerFrameKind = EHKFlowFrameKind::None;
	int32 OwnerFramePoolIdx = INDEX_NONE;
	uint32 OwnerFramePoolGen = 0U;
	FHKDrawWriteInput Input;
	FHKDrawReceipt Receipt;

	void Reset() { *this = FHKPendingDrawRequest(); }
	SIZE_T GetInnerAllocatedBytes() const { return Receipt.DrawnEntityIds.GetAllocatedSize(); }
};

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
	bool bAttackClosed = false;
	bool bCardClosed = false;
	int32 TargetEndCursor = 0;
	int32 A02Cursor = 0;
	int32 LastSpecifiedSeat = INDEX_NONE;
	int32 LastChangedSeat = INDEX_NONE;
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
	FHKPendingDrawRequest PendingDraw;

	void FinishTarget(EHKStrikeTargetOutcome Result)
	{
		Targets[CurrentTargetIdx].Outcome = Result;
		++CurrentTargetIdx;
		LastSpecifiedSeat = INDEX_NONE;
		LastChangedSeat = INDEX_NONE;
		AppendedEffectCursor = 0;
		PendingDraw.Reset();
	}

	SIZE_T GetInnerAllocatedBytes() const { return Targets.GetAllocatedSize() + PendingDraw.GetInnerAllocatedBytes(); }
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
	bool bCreatedPublished = false;
	int32 CheckedTargetCount = 0;
	bool bFinalAmountLocked = false;
	bool bFinishedPublished = false;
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
	uint64 RevengeSourceInstanceId = 0ULL;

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
	FHKPendingDrawRequest PendingDraw;
	FHKProbJudgmentRecord PendingDrawGreedRecord;
	bool bPendingDrawGreedValid = false;

	SIZE_T GetInnerAllocatedBytes() const
	{
		SIZE_T Bytes = TransferChainSeats.GetAllocatedSize() + LockedPostDamageProjections.GetAllocatedSize() + FrozenPostDamageCandidatesByProj.GetAllocatedSize()
			+ PostDamageStageItems.GetAllocatedSize() + PendingDeferredProbKeys.GetAllocatedSize() + PendingDeferredProbTargets.GetAllocatedSize()
			+ PendingDraw.GetInnerAllocatedBytes();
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
	bool bRescuePrepared = false;
	bool bRoundStarted = false;
	bool bRoundEnded = false;
	bool bRescueFailed = false;
	bool bRescueSucceeded = false;
	int32 LastAskedOffset = INDEX_NONE;
	int32 LastHealer = INDEX_NONE;
	int32 LastRecovery = 0;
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
/** 改判候选来源快照（支持同席多来源按稳定注册序依次询问，并按实例号防重复使用）。 */
struct FHKJudgeModifyCandidate
{
	int32 Seat = INDEX_NONE;
	uint64 SourceInstanceId = 0ULL; // 0 表示兼容旧 SeatProfile.bHasJudgeModify
	uint32 SourceGeneration = 0U;
	FString SourceKey;
};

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
	bool bJudgeRequested = false;
	int32 BeforeFlipCursor = 0;
	int32 BeforeModifyCursor = 0;
	int32 CancelCursorOffset = 0;
	int32 ModifyCursorOffset = 0;
	TSet<int32> ModifiedSeats;
	TArray<FHKJudgeModifyCandidate> ModifyCandidates;
	bool bModifyCandidatesBuilt = false;
	TSet<uint64> ModifiedSourceIds;
	FHKJudgeModifyCandidate WaitingModifyCandidate;
	bool bWaitingDecision = false;
	int32 WaitingResponderSeat = INDEX_NONE;
	bool bWaitingDiscardSubtree = false;
	bool bPendingJ04AfterFlip = false;
	bool bHasReservedJ04 = false;
	bool bPendingJ06AfterModify = false;
	int32 PendingJ06ActorSeat = INDEX_NONE;
	int32 PendingJ06NewCardId = FHeroKillEntityCard::InvalidEntityCardId;
	bool bHasReservedJ06 = false;
	FHKPendingDrawRequest PendingDraw;

	SIZE_T GetInnerAllocatedBytes() const { return ModifiedSeats.GetAllocatedSize() + ModifyCandidates.GetAllocatedSize() + ModifiedSourceIds.GetAllocatedSize() + PendingDraw.GetInnerAllocatedBytes(); }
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
	bool bThunderPassPending = false;
	bool bWaitingNullify = false;
	bool bWaitingJudge = false;
	bool bWaitingThunderDamage = false;
	bool bPendingThunderDamage = false;
	bool bPendingDelayedPostDiscard = false;
	EHKJudgmentOutcome PendingDelayedJudgeOutcome = EHKJudgmentOutcome::CancelledBeforeFlip;
	FHKPendingDrawRequest PendingDraw;

	SIZE_T GetInnerAllocatedBytes() const { return ProcessedEntityIds.GetAllocatedSize() + PendingDraw.GetInnerAllocatedBytes(); }
};

/** 锦囊结算帧上下文：承载普通、群攻、决斗、借刀、五谷与休养的逐目标推进状态。 */
struct FHKTrickContext
{
	bool bActive = false;
	FHKTrickActionInput Input;
	FString ResolvedEffectiveCardId;
	int32 DerivedAmount = 1;
	// 由牌定义指定的逐项摸牌量，随目标改写和免疫过滤同步锁定。零表示沿用主效果。
	TArray<int32> TargetDrawCounts;
	bool bDerivedStealToActor = false;
	bool bDerivedCanBeNullified = true;
	// 受限白名单夹具可显式要求空手询问，正式白名单只校验响应牌种。
	bool bAskEmptyHand = false;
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
	int32 TargetStartCursor = 0;
	int32 TargetEndCursor = 0;
	int32 RewriteCursor = 0;
	TArray<TPair<int32, int32>> RewrittenTargets;
	bool bCardClosed = false;
	int32 N01Cursor = 0;
	int32 N06Cursor = 0;
	int32 N07Cursor = 0;
	int32 DuelRound = 0;
	int32 PublishedDuelRound = 0;
	int32 HarvestPickCursor = 0;
	bool bHarvestPoolDrawn = false;
	bool bHarvestRevealed = false;
	bool bHarvestClosed = false;
	bool bCollateralAsked = false;
	bool bCollateralClosed = false;
	bool bGroupPowerPublished = false;
	bool bDeferredUseDispatched = false;
	bool bHasReservedDeferredC03 = false;
	TArray<FHKAtomicFactRecord> DeferredUseCardProjections;
	TArray<TArray<FHKCandidateEntry>> DeferredUseCardCandidates;
	FHKPendingDrawRequest PendingDraw;

	SIZE_T GetInnerAllocatedBytes() const
	{
		SIZE_T DeferredBytes = DeferredUseCardProjections.GetAllocatedSize() + DeferredUseCardCandidates.GetAllocatedSize();
		for (const auto& List : DeferredUseCardCandidates) DeferredBytes += List.GetAllocatedSize();
		return ResolvedTargets.GetAllocatedSize() + TargetDrawCounts.GetAllocatedSize() + RewrittenTargets.GetAllocatedSize()
			+ HarvestOrderSeats.GetAllocatedSize() + HarvestPoolCardIds.GetAllocatedSize() + DeferredBytes + PendingDraw.GetInnerAllocatedBytes();
	}
};

/** 多层无懈反制链帧上下文：维护当前反制层数、询问游标与本层放弃席位集。 */
struct FHKNullifyContext
{
	bool bActive = false;
	int32 OriginActorSeat = INDEX_NONE;
	int32 TargetSeat = INDEX_NONE;
	FString TargetCardId;
	TArray<FString> AllowedNullifyCardIds;
	bool bAskEmptyHand = false;
	int32 LayerCount = 0;
	int32 PublishedLayer = 0;
	int32 PendingResponder = INDEX_NONE;
	int32 LastResponder = INDEX_NONE;
	bool bClosePublished = false;
	int32 CursorOffset = 0;
	bool bWaitingDecision = false;
	int32 WaitingResponderSeat = INDEX_NONE;
	uint64 PendingRecycleNullifyEventId = 0ULL;
	int32 PendingRecycleNullifySeat = INDEX_NONE;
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
class FHKBattleFlowKernel;

/** 窗口结束时恢复已预检的操作。只保存值输入，恢复时按当前局面重验。 */
struct FHKWindowContext
{
	TFunction<bool(FHKBattleFlowKernel&, FString&)> ResumeAfterWindow;
	FString SettlingSkill;
	FHKFactParticipants SkillParticipants;
	uint64 SkillSourceId = 0;
	bool bSkillApplied = false;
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
	FHKPendingDrawRequest PendingDraw;
	bool bPendingDrawIsLoadout = false;
	FHKCandidateEntry PendingDrawListenerCand;
	bool bPendingDrawCountOnSuccessOnly = false;
	bool bPendingDrawQuotaReserved = false;

	SIZE_T GetInnerAllocatedBytes() const
	{
		SIZE_T Bytes = SettlingSkill.GetAllocatedSize() + PendingLoadoutJudgment.GetAllocatedSize() + Projections.GetAllocatedSize() + FrozenCandidatesByProj.GetAllocatedSize() + TokenToInstanceId.GetAllocatedSize() + LoadoutQueue.GetAllocatedSize() + PendingDraw.GetInnerAllocatedBytes();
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
	FHKPendingDrawRequest PendingDraw;

	SIZE_T GetInnerAllocatedBytes() const { return PendingDrawnIds.GetAllocatedSize() + ChosenAssignTargets.GetAllocatedSize() + PendingDraw.GetInnerAllocatedBytes(); }
};

/** 回合阶段显式续点枚举（保证任一阶段/摸牌/轮末窗口挂起后均可无损按序恢复）。 */
enum class EHKFlowTurnResumeStep : uint8
{
	None = 0,
	Discard_AfterT14,
	Phase_AfterT05,
	Phase_AfterT06,
	Phase_AfterT07,
	Phase_AfterT03,
	Phase_AfterT04,
	Draw_AfterD01,
	Draw_AfterD03,
	Draw_AfterD04,
	Turn_AfterT08,
	Turn_AfterT09,
	Turn_AfterT11,
	Turn_AfterS09,
	Round_AfterG06,
	Round_AfterG05,
	Turn_AfterT01,
	Turn_AfterT10,
	Turn_AfterT02
};

/** 主动实体药同根续点枚举（先结算支付子树，再执行回复与 H15 子树，最后唯一收尾）。 */
enum class EHKFlowPeachResumeStep : uint8
{
	None = 0,
	AfterPayment,
	AfterRecover
};

/** 主动判定摸牌同根续点枚举（先结算支付子树，再执行判定与摸牌子树，最后唯一收尾）。 */
enum class EHKFlowJudgmentDrawResumeStep : uint8
{
	None = 0,
	AfterPayment,
	AfterJudgment
};

/** 帧栈单帧轻量头（按类型索引独立池槽并校验世代号）。 */
struct FHKFlowFrame
{
	uint64 RootEventId = 0ULL;
	uint64 ParentEventId = 0ULL;
	uint64 EventId = 0ULL;
	uint64 ExpectedChildEventId = 0ULL;
	EHKFlowFrameKind Kind = EHKFlowFrameKind::None;
	int32 PoolIndex = INDEX_NONE;
	uint32 PoolGeneration = 0U;
	uint16 Step = 0U;
	uint8 FaultProbeMode = 0U; // 0=常规；1=停滞探针；2=空等待探针（仅测试入口置位）
	bool bExitCleaned = false;
	bool bAbortCleaned = false;
	bool bHasChildResult = false;
	uint64 ChildResultEventId = 0ULL;
	bool bChildSucceeded = false;
	bool bChildAborted = false;
	int32 ChildNumericValue = 0;
};

/** 根续点值状态：归组主动技、实体药、判中补摸与回合生命周期的跨挂起续点，统一重置与待办判定。 */
struct FHKRootContinuationState
{
	bool bCurrentTurnInterruptedByDeath = false;
	bool bInTurnLifecycleRoot = false;
	bool bPendingDrawReplaced = false;
	int32 PendingDrawModifierDelta = 0;
	EHKFlowTurnResumeStep TurnResumeStep = EHKFlowTurnResumeStep::None;
	EHeroKillTurnPhase PendingPhaseTarget = EHeroKillTurnPhase::Start;
	int32 PendingRoundStartSeat = INDEX_NONE;
	bool bPendingActiveSkillStart = false;
	uint64 PendingActiveSource = 0ULL;
	bool bPendingActiveSkillDraw = false;
	int32 PendingActiveSkillActor = INDEX_NONE;
	int32 PendingActiveSkillTarget = INDEX_NONE;
	int32 PendingActiveSkillDrawCount = 0;
	FString PendingActiveSkillId;
	FHKSealEffectiveSnapshot PendingActiveSkillSnap;
	int32 PendingActiveSkillAppendedCursor = 0;
	EHKFlowPeachResumeStep PeachResumeStep = EHKFlowPeachResumeStep::None;
	int32 PendingPeachActorSeat = INDEX_NONE;
	int32 PendingPeachHealAmount = 0;
	uint64 PendingPeachUseEventId = 0ULL;
	FString PendingPeachReasonTag;
	EHKFlowJudgmentDrawResumeStep JudgmentDrawResumeStep = EHKFlowJudgmentDrawResumeStep::None;
	int32 PendingJudgmentDrawActorSeat = INDEX_NONE;
	int32 PendingJudgmentDrawCount = 0;
	uint64 PendingJudgmentDrawUseEventId = 0ULL;
	FString PendingJudgmentDrawReasonTag;
	FHKPendingDrawRequest PendingDraw;

	bool HasPendingActiveOrCardContinuation() const
	{
		return PendingDraw.bActive || PendingActiveSource != 0ULL || bPendingActiveSkillDraw
			|| PendingActiveSkillAppendedCursor < PendingActiveSkillSnap.OrderedAppendedEffectIds.Num()
			|| PeachResumeStep != EHKFlowPeachResumeStep::None
			|| JudgmentDrawResumeStep != EHKFlowJudgmentDrawResumeStep::None;
	}
	bool HasAnyPending() const { return HasPendingActiveOrCardContinuation() || TurnResumeStep != EHKFlowTurnResumeStep::None; }

	void Reset() { *this = FHKRootContinuationState(); }
};

/** 开放请求与序号生命周期状态：统一管理公开/私密请求号、盲选令牌流及当前唯一开放请求。 */
struct FHKFlowRequestState
{
	uint64 NextRequestSeq = 1ULL;
	uint64 NextPrivateRequestSeq = 1000001ULL;
	uint64 NextOpaqueToken = 9001ULL;
	uint64 LastClosedRequestSeq = 0ULL;
	FHKDecisionRequest OpenRequest;
	EHKFlowRequestKind OpenFlowRequestKind = EHKFlowRequestKind::None;

	void ResetOpen()
	{
		OpenRequest.Reset();
		OpenFlowRequestKind = EHKFlowRequestKind::None;
	}
	void ResetForNewBattle() { *this = FHKFlowRequestState(); }
};

/** 最近一次根结算与交互只读摘要：供观察、仿用判断与回归断言查询，新局开局统一清空。 */
struct FHKBattleLastSummary
{
	FString LastSettledGroupCard;
	int32 LastGroupTurn = INDEX_NONE;
	int32 LastGroupActor = INDEX_NONE;
	uint64 LastAttackEventId = 0ULL;
	EHKJudgmentOutcome LastJudgmentOutcome = EHKJudgmentOutcome::Unmatched;
	int32 LastPindianWinnerSeat = INDEX_NONE;
	TArray<int32> LastRevealedPindianCardIds;
	int32 LastRevealedGongxinCardId = FHeroKillEntityCard::InvalidEntityCardId;
	bool bLastNullifyNegated = false;
	TArray<FString> LastAppendedEffectsExecuted;
	FString LastAppendedEffectsStopReason;

	void Reset() { *this = FHKBattleLastSummary(); }
};

/** 战斗内核 11 类业务帧上下文槽位池集合：统一重置与内存遥测口径。 */
struct FHKBattleFramePools
{
	THKFrameContextPool<FHKStrikeContext> Strike;
	THKFrameContextPool<FHKDamageContext> Damage;
	THKFrameContextPool<FHKDyingContext> Dying;
	THKFrameContextPool<FHKDeathContext> Death;
	THKFrameContextPool<FHKJudgmentContext> Judgment;
	THKFrameContextPool<FHKDelayedSettleContext> Delayed;
	THKFrameContextPool<FHKTrickContext> Trick;
	THKFrameContextPool<FHKNullifyContext> Nullify;
	THKFrameContextPool<FHKSeqDiscardContext> SeqDiscard;
	THKFrameContextPool<FHKWindowContext> Window;
	THKFrameContextPool<FHKSpecialInterContext> SpecialInter;

	void ResetAll()
	{
		Strike.Reset(); Damage.Reset(); Dying.Reset(); Death.Reset();
		Judgment.Reset(); Delayed.Reset(); Trick.Reset(); Nullify.Reset();
		SeqDiscard.Reset(); Window.Reset(); SpecialInter.Reset();
	}

	int32 GetActiveSlotCount() const
	{
		return Strike.GetActiveCount() + Damage.GetActiveCount() + Dying.GetActiveCount() + Death.GetActiveCount()
			+ Judgment.GetActiveCount() + Delayed.GetActiveCount() + Trick.GetActiveCount() + Nullify.GetActiveCount()
			+ SeqDiscard.GetActiveCount() + Window.GetActiveCount() + SpecialInter.GetActiveCount();
	}

	int32 GetCapacityTotal() const
	{
		return Strike.GetSlotCapacity() + Damage.GetSlotCapacity() + Dying.GetSlotCapacity() + Death.GetSlotCapacity()
			+ Judgment.GetSlotCapacity() + Delayed.GetSlotCapacity() + Trick.GetSlotCapacity() + Nullify.GetSlotCapacity()
			+ SeqDiscard.GetSlotCapacity() + Window.GetSlotCapacity() + SpecialInter.GetSlotCapacity();
	}

	int32 GetPeakActiveCount() const
	{
		return Strike.GetPeakActiveCount() + Damage.GetPeakActiveCount() + Dying.GetPeakActiveCount() + Death.GetPeakActiveCount()
			+ Judgment.GetPeakActiveCount() + Delayed.GetPeakActiveCount() + Trick.GetPeakActiveCount() + Nullify.GetPeakActiveCount()
			+ SeqDiscard.GetPeakActiveCount() + Window.GetPeakActiveCount() + SpecialInter.GetPeakActiveCount();
	}

	SIZE_T GetAllocatedBytes() const
	{
		return Strike.GetAllocatedBytes() + Damage.GetAllocatedBytes() + Dying.GetAllocatedBytes() + Death.GetAllocatedBytes()
			+ Judgment.GetAllocatedBytes() + Delayed.GetAllocatedBytes() + Trick.GetAllocatedBytes() + Nullify.GetAllocatedBytes()
			+ SeqDiscard.GetAllocatedBytes() + Window.GetAllocatedBytes() + SpecialInter.GetAllocatedBytes();
	}
};
