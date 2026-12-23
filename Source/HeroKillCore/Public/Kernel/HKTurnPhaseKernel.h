// 版权与工程归属：HeroKill
// 职责：实现 M3 回合六阶段显式续点状态机、256 根预算预留、唯一移牌写点集成、C01/C02/C03 出牌提交链、B132 死亡中断、100 轮限/双空和局及双弃三区选择内核 FHKTurnPhaseKernel。
// 依赖：UE Core、HKCardMoveWritePoint.h、HKPrecheckService.h、HKWindowScheduler.h、HKEventFrame.h、HeroKillTurnPhase.h。
// 生命周期边界：纯 C++ 原生战斗内核，完全隔离于旧 FHeroKillBattle，热路径零 UObject、零浮点、零 I/O。

#pragma once

#include "CoreMinimal.h"
#include "Kernel/HKCardMoveWritePoint.h"
#include "Kernel/HKEventFrame.h"
#include "Kernel/HKPrecheckService.h"
#include "Kernel/HKWindowScheduler.h"
#include "Turns/HeroKillTurnPhase.h"

/**
 * 扩展终局原因枚举（严格区分胜负、同死、双空无进展、满轮与超预算/故障封口）。
 */
enum class EHKMatchEndKind : uint8
{
	InProgress = 0,
	AllyWin,
	EnemyWin,
	TieDeath,
	DrawExhausted,
	DrawRoundLimit,
	Faulted
};

/**
 * 回合/阶段显式步进续点枚举（保证任一窗口挂起后均可无损恢复主流程，不丢摸牌、不提前换席）。
 */
enum class EHKTurnResumeStep : uint8
{
	None = 0,
	Opening_AfterG02,
	Opening_AfterG03,
	Opening_AfterG04,
	Round_AfterG05,
	Turn_AfterT01,
	Turn_AfterT10,
	Turn_AfterT02,
	Phase_AfterT03,
	Phase_AfterT07,
	Phase_AfterT04,
	Draw_AfterD01,
	Draw_AfterD03,
	Draw_AfterD04,
	Play_AfterC02,
	Discard_AfterMove,
	Phase_AfterT05,
	Phase_AfterT06,
	Turn_AfterT08,
	Turn_AfterT09,
	Turn_AfterT11,
	Turn_AfterS09,
	Round_AfterG06
};

/**
 * 回合/局内状态项（用于验证 T01 到点过期、T09 回合末清理、B132 死亡过点清理与跨回合状态保留）。
 */
struct HEROKILLCORE_API FHKTurnScopedStatus
{
	FString StatusId;
	int32 OwnerSeat = INDEX_NONE;
	int32 AnchorSeat = INDEX_NONE;
	bool bClearAtTurnEnd = true;
	bool bExpireOnAnchorTurnArrive = false;
	bool bPersistAcrossTurns = false;
};

/**
 * M3 触发监听回调动作配置（纯值数据，驱动开局/阶段/摸牌/移牌/空手等窗口的真实业务响应与挂起）。
 */
enum class EHKTurnHookActionKind : uint8
{
	None = 0,
	SuspendConfirmOnly,       // 挂起等待确认（用于开局/阶段/结束选人挂起验证）
	ReplaceNormalDraw,        // D01 替代正常摸牌（全局互斥，成立后同窗其余替摸自动跳过）
	ModifyNormalDrawDelta,    // D03 修正正常摸数（+N 或 -N，仅作用于正常摸牌）
	ExtraDrawCards,           // 触发额外摸牌（独立批次，不套用 D03）
	LuckyEmptyHandDrawTwo,    // 强运：响应非排除原因的 M07 正变零摸 2 张
	ClaimDiscardedCard,       // 争抢弃牌堆中的目标弃牌（实时重验牌仍在弃牌堆）
	EndPhaseBonusDraw,        // 结束阶段额外摸牌（配合 RequiredPhase=End 在真实结束阶段触发）
	ScheduleSkipSeatFullTurn  // 结束阶段选目标席位跳过其下一整回合（用于 S28A.Phases）
};

/**
 * M3 监听来源行为绑定（支持按具体阶段定向过滤）。
 */
struct HEROKILLCORE_API FHKTurnHookBehavior
{
	FHKSourceRegistrationSpec Registration;
	EHKTurnHookActionKind ActionKind = EHKTurnHookActionKind::None;
	int32 IntParam = 0;
	int32 TargetSeatParam = INDEX_NONE;
	TOptional<EHeroKillTurnPhase> RequiredPhase;
	bool bAskConfirm = false;
	bool bCancelJudgeAfterReplace = false;
	bool bFilterOutExcludedEmptyHand = false;
	bool bAllowZeroBacking = false;
};

/**
 * M3 开局配置（支持 2～7 席双阵营环、任意先手、版本与英雄快照、100 轮限、专项依赖与触发钩子）。
 */
struct HEROKILLCORE_API FHKTurnKernelStartConfig
{
	uint64 BattleId = 1ULL;
	uint64 BattleSeed = 1ULL;
	FString RuleSetId = TEXT("RULE_V1_DEMO");
	FString ContentVersion = TEXT("0.1.0-demo");
	int32 FirstActiveSeat = 0;
	int32 OpeningCardsPerSeat = 4;
	int32 BaseDrawPerTurn = 2;
	int32 HandLimitOverride = INDEX_NONE;
	int32 MaxRounds = 100;
	int32 MaxRootBudget = FHKBudgetState::DefaultMaxRootBudget;
	FHeroKillDeckDefinition Deck;
	TArray<FHKSeatStartConfig> Seats;
	TArray<FHeroKillHeroDefinition> SeatHeroes;
	TMap<FString, FHKCardEquipRuleInfo> EquipRulesByCardId;
	TArray<FHKTurnHookBehavior> HookBehaviors;
	TArray<FHKSpecialDepEdge> SpecialDependencies;
};

/**
 * 出牌意图暂存（贯通 C01 模拟支付预检与 C02/C03 真实出牌提交）。
 */
struct HEROKILLCORE_API FHKPlayIntentDraft
{
	bool bActive = false;
	int32 ActorSeat = INDEX_NONE;
	TArray<int32> BackingCardIds;
	TArray<int32> CostCardIds;
	TArray<int32> TargetSeats;
	FString EffectiveCardId;
	FString SourceKey;
	bool bIsStrikeIntent = false;
	bool bRequireAttackRange = false;
	bool bAllowEquipmentZone = true;
	int32 TriggeringEquipEntityId = FHeroKillEntityCard::InvalidEntityCardId;
};

/**
 * 观察者裁剪后的三区可选牌项（暗牌仅给不透明令牌，绝不向非应答席或盲选暴露底层实体 ID）。
 */
struct HEROKILLCORE_API FHKMaskedSelectCandidate
{
	uint64 OpaqueToken = 0ULL;
	EHeroKillCardZone Zone = EHeroKillCardZone::Hand;
	int32 OwnerSeat = INDEX_NONE;
	bool bIsBlind = true;
	int32 PublicEntityCardId = FHeroKillEntityCard::InvalidEntityCardId;
	FString PublicCardId;
};

/**
 * M3 决策提交载荷（支持确认/放弃、选牌令牌与同席同级自选序）。
 */
struct HEROKILLCORE_API FHKTurnDecisionSubmission
{
	uint64 BattleId = 0ULL;
	uint64 RequestSeq = 0ULL;
	int32 ResponderSeat = INDEX_NONE;
	EHKRequestKind Kind = EHKRequestKind::None;
	bool bAccept = false;
	uint64 ChosenToken = 0ULL;
	TArray<uint64> OrderedInstanceIds;
	bool bCancelPayment = false;
};

/**
 * M3 原生 C++ 回合与牌区内核（承接 28C-06、28C-07、M2-D01 及 M3 11 项既有测试迁入核销）。
 */
class HEROKILLCORE_API FHKTurnPhaseKernel
{
public:
	/** 公开开局入口：失败零副作用、不暴露半局、不发布 G01～G04；成功按显式续点推进 G01→G02→G03→G04→首轮。 */
	bool TryStart(const FHKTurnKernelStartConfig& Config, FString& OutError);

	/** 推进当前阶段（出牌阶段或存在挂起请求时拒绝；弃牌阶段超限时拒绝）。 */
	bool TryAdvancePhase(FString& OutError);

	/** 出牌阶段主动结束出牌，进入弃牌阶段。 */
	bool TryEndPlay(int32 Seat, FString& OutError);

	/** 弃牌阶段提交精确超额手牌弃置，整批提交并发布 T14（空手排除强运）。 */
	bool TryDiscardForTurn(int32 Seat, const TArray<int32>& EntityCardIds, FString& OutError);

	/** 出牌意图设置（基础版：校验去重、区域与目标）、取消（零副作用）与正式提交（贯通 C01/C02/C03 与杀次数递增）。 */
	bool TrySetPlayIntent(int32 Seat, const TArray<int32>& BackingCardIds, const TArray<int32>& TargetSeats, const FString& EffectiveCardId, FString& OutError);

	/** 出牌意图设置（完整支付版：支持杀意图、攻击范围、装备区底牌、另列费用牌与触发装备防弃自身校验）。 */
	bool TrySetPlayIntentWithPayment(const FHKPlayIntentDraft& Draft, FString& OutError);

	bool TryCancelPlayIntent(int32 Seat, FString& OutError);
	bool TryCommitPlayIntent(int32 Seat, uint64& OutRootEventId, FString& OutError);

	/** 结束指定出牌根事件并回收仍归属该 EventId 的结算区底牌（已被取走的跳过默认弃置）。 */
	bool TryFinishPlayEvent(uint64 RootEventId, FString& OutError);

	/** 只读查询指定座位的手牌上限（T12，零副作用）。 */
	int32 QueryHandLimit(int32 Seat) const;

	/** 只读执行 0..N 模拟支付预检（C01/A01/M01，失败零副作用）。 */
	FHKPaymentPrecheckResult RunPaymentPrecheck(const FHKPaymentPrecheckInput& Input) const;

	/** 经唯一移牌写点执行受检整批移动、转化用牌、偷取、赠送、装卸、换装、等换或取判定牌（写入前预留预算）。 */
	bool TryCommitMoveBatch(FHKCardMoveWriteInput Input, FHKCardMoveWriteResult& OutResult, FString& OutError);

	/** 经唯一摸牌写点执行普通/额外/直接分配/五谷亮牌摸牌（参数与预算校验前置至 D04 之前）。 */
	bool TryCommitDraw(FHKDrawWriteInput Input, FHKCardMoveWriteResult& OutResult, FString& OutError);

	/** 启动顺次多弃（如两笔各 1 张三区选牌），每笔结清子树后再重查三区并重签新令牌。 */
	bool TryStartSequentialDiscard(int32 ActorSeat, int32 TargetSeat, int32 MaxDiscardCount, FString& OutError);

	/** 提交挂起窗口/选择决策（校验五元组、bAccept 门禁与二次实时重验，失败零副作用并保留原请求）。 */
	bool SubmitDecision(const FHKTurnDecisionSubmission& Submission, FString& OutError);

	/** 计划跳过指定席位的某阶段（如画地为牢跳出牌阶段）或整个下一回合。 */
	bool ScheduleSkipPhase(int32 Seat, EHeroKillTurnPhase Phase, const FString& Reason, FString& OutError);
	bool ScheduleSkipFullTurn(int32 Seat, const FString& Reason, FString& OutError);

	/** 挂载状态项（支持回合末清理、跨回合保留、到点到期）与延时绑定。 */
	bool TryAddStatus(const FHKTurnScopedStatus& Status, FString& OutError);
	bool TryAddDelayedBinding(int32 EntityCardId, int32 OwnerSeat, const FString& EffectiveCardId, FString& OutError);

	/** 触发指定座位阵亡（拒绝重复死亡；清理非终局归属者悬空请求与意图后走 B132）。 */
	bool TryMarkSeatDead(int32 Seat, FString& OutError);

	/** 构造面向指定观察席的当前三区盲/明选择候选视图（零泄密）。 */
	TArray<FHKMaskedSelectCandidate> BuildMaskedSelectCandidates(int32 ViewerSeat) const;

	// 只读状态查询
	bool IsStarted() const { return bStarted; }
	uint64 GetBattleId() const { return BattleId; }
	const FString& GetRuleSetId() const { return RuleSetId; }
	const FString& GetContentVersion() const { return ContentVersion; }
	EHKMatchEndKind GetMatchEndKind() const { return MatchEndKind; }
	const FHKFaultInfo& GetFaultInfo() const { return FaultInfo; }
	int32 GetActiveSeat() const { return ActiveSeat; }
	EHeroKillTurnPhase GetPhase() const { return CurrentPhase; }
	int32 GetRoundNumber() const { return RoundNumber; }
	int32 GetCompletedRounds() const { return CompletedRounds; }
	int32 GetTurnNumber() const { return TurnNumber; }
	int32 GetStrikesUsedThisTurn() const { return StrikesUsedThisTurn; }
	bool IsWaitingForStartWindow() const { return bWaitingOpeningWindow; }
	bool HasOpenRequest() const { return OpenRequest.bOpen; }
	const FHKDecisionRequest& GetOpenRequest() const { return OpenRequest; }
	const FHeroKillCardZoneManager& GetZones() const { return Zones; }
	const FHeroKillBattleRng& GetRng() const { return Rng; }
	const FHKSourceRegistry& GetRegistry() const { return Registry; }
	const FHKBudgetState& GetBudget() const { return Budget; }
	const FHeroKillPlayerState* FindPlayer(int32 Seat) const { return Players.IsValidIndex(Seat) ? &Players[Seat] : nullptr; }
	const TArray<FHKAtomicFactRecord>& GetPublishedFacts() const { return PublishedFacts; }
	const TArray<FHKTurnScopedStatus>& GetActiveStatuses() const { return ActiveStatuses; }
	const TMap<int32, FHKDelayedCardBinding>& GetDelayedBindings() const { return DelayedBindings; }
	const TArray<FString>& GetSettlementSkipNotes() const { return SettlementSkipNotes; }
	const TArray<FString>& GetExecutionLog() const { return ExecutionLog; }
	int32 GetSequentialDiscardSuccessCount() const { return LastSequentialDiscardSuccessCount; }
	int32 GetActiveRootPlayEventCount() const { return ActivePlayEventIds.Num(); }
	uint64 GetLastCommittedPlayParentEventId() const { return LastCommittedPlayParentEventId; }
	uint64 GetLastCommittedPlayRootEventId() const { return LastCommittedPlayRootEventId; }
	int32 CountFactsByMoment(EHKAtomicMoment Moment) const;
	bool IsRootBudgetOpen() const { return bRootBudgetOpen; }

#if WITH_DEV_AUTOMATION_TESTS
	bool TestOnly_SetSeatHp(int32 Seat, int32 NewHp, FString& OutError);
	bool TestOnly_SetMaxRootBudget(int32 NewBudget, FString& OutError);
	bool TestOnly_MoveCardsDirect(const FHeroKillCardMoveBatchRequest& Req, FString& OutError);
	void TestOnly_ResetRoundProgressFlag() { bAnyProgressThisRound = false; }
	bool TestOnly_RegisterMidMatchSource(const FHKTurnHookBehavior& Hook, uint64& OutSourceId, FString& OutError);
	bool TestOnly_AddDisableToken(uint64 SourceId, const FString& Token, FString& OutError);
#endif

private:
	struct FWindowWaitState
	{
		bool bActive = false;
		TArray<FHKAtomicFactRecord> Projections;
		TArray<TArray<FHKCandidateEntry>> FrozenCandidatesPerProjection;
		int32 ProjIdx = 0;
		bool bSchedulerInitialized = false;
		FHKWindowScheduler Scheduler;
		bool bWaitingOrderChoice = false;
		bool bWaitingConfirm = false;
		FHKCandidateEntry WaitingCand;
		TMap<uint64, uint64> TokenToInstanceId;
	};

	struct FSequentialDiscardState
	{
		bool bActive = false;
		int32 ActorSeat = INDEX_NONE;
		int32 TargetSeat = INDEX_NONE;
		int32 MaxCount = 0;
		int32 CompletedCount = 0;
		uint64 RootEventId = 0ULL;
		TMap<uint64, int32> TokenToEntityId;
	};

	struct FPendingDrawCommit
	{
		bool bActive = false;
		bool bBudgetConsumed = false;
		bool bCountTurnDraw = false;
		uint64 BeforeEventId = 0ULL;
		FHKDrawWriteInput Input;
	};

	struct FPendingPlayCommit
	{
		bool bActive = false;
		int32 Seat = INDEX_NONE;
		uint64 BeforeEventId = 0ULL;
		uint64 RootEventId = 0ULL;
	};

	struct FPendingDiscardTurn
	{
		bool bActive = false;
		int32 Seat = INDEX_NONE;
	};

	void BeginRootBudgetScope(uint64 RootEventId);
	void CloseRootBudgetIfIdle();
	bool TryReserveAndConsumeBudgetSlot(const FString& SourceTag, FString& OutError);
	void SealFault(EHKFaultCode Code, const FString& LastSource, const FString& Reason);
	bool HasBlockingWindow() const;
	bool IsFactWindowStillOpen(uint64 EventId) const;
	void ResetPendingBusiness();
	void CollectAllowedZeroBackingSources(int32 ActorSeat, TArray<FString>& OutKeys) const;
	void NormalizePlayIntentRules(FHKPlayIntentDraft& Draft) const;
	bool FinishDrawWrite(FHKCardMoveWriteResult& OutResult, FString& OutError);
	bool FinishPlayCommit(int32 Seat, uint64& OutRootEventId, FString& OutError);
	void TryCompletePendingBusiness();

	bool RecordAndDispatchFactPackage(const TArray<FHKAtomicFactRecord>& Projections, uint64 ParentEventId, bool bChargeBudget = true);
	bool DispatchSingleFact(
		EHKAtomicMoment Moment,
		EHKUnitKind UnitKind,
		uint64 UnitIndex,
		int32 ActorSeat,
		int32 AffectedSeat,
		int32 Amount,
		const FString& ReasonTag,
		bool bChargeBudget = true,
		uint64 ExplicitEventId = 0ULL,
		uint64 ExplicitRootEventId = 0ULL,
		uint64 ExplicitParentEventId = 0ULL);
	bool RecheckHookCandidateRealtime(const FHKCandidateEntry& Cand, const FHKAtomicFactRecord& Fact, FString& OutReason) const;
	bool TryAdvancePendingWindows();
	void ExecuteHookAction(const FHKCandidateEntry& Cand, const FHKTurnHookBehavior& Behavior, const FHKAtomicFactRecord& Fact);
	void ResumeAfterAllWindowsCleared();
	void PumpTurnStateMachine();

	void BeginNewRound();
	void ArriveTurnForSeat(int32 Seat);
	void EnterPhase(EHeroKillTurnPhase Phase);
	void ExitPhase(EHeroKillTurnPhase Phase);
	void FinishCurrentTurnAndRotate();
	void EvaluateRoundEndAndOutcome();
	bool CheckImmediateDeathOutcome();
	int32 FindNextAliveSeatAfter(int32 Seat) const;
	bool ExpireStatusesOnTurnArrive(int32 Seat);
	bool ClearTurnEndStatuses(int32 Seat);
	bool BuildPlayPrecheckInput(int32 Seat, FHKPaymentPrecheckInput& OutInput) const;
	void StepSequentialDiscard();
	void OpenRequestInternal(uint64 SourceEventId, int32 ResponderSeat, EHKRequestKind Kind, bool bCanDecline, const FString& PromptKey, TArray<FHKRequestOption> Options);

	bool bStarted = false;
	uint64 BattleId = 0ULL;
	FString RuleSetId;
	FString ContentVersion;
	int32 SeatCount = 2;
	int32 FirstActiveSeat = 0;
	int32 ActiveSeat = 0;
	EHeroKillTurnPhase CurrentPhase = EHeroKillTurnPhase::Start;
	EHKMatchEndKind MatchEndKind = EHKMatchEndKind::InProgress;
	EHKTurnResumeStep ResumeStep = EHKTurnResumeStep::None;

	int32 OpeningCardsPerSeat = 4;
	int32 BaseDrawPerTurn = 2;
	int32 HandLimitOverride = INDEX_NONE;
	int32 MaxRounds = 100;
	int32 RoundNumber = 0;
	int32 CompletedRounds = 0;
	int32 TurnNumber = 0;
	int32 StrikesUsedThisTurn = 0;
	bool bAnyProgressThisRound = false;
	bool bWaitingOpeningWindow = false;
	bool bPendingDrawReplaced = false;
	int32 PendingDrawModifierDelta = 0;
	bool bCurrentTurnInterruptedByDeath = false;
	bool bDrawPhaseDoneThisTurn = false;
	bool bAdvancingWindows = false;
	bool bPumpingStateMachine = false;
	int32 PendingRoundStartSeat = INDEX_NONE;
	EHeroKillTurnPhase PendingPhaseTarget = EHeroKillTurnPhase::Start;

	uint64 NextEventId = 1ULL;
	uint64 NextFactId = 1ULL;
	uint64 NextBatchId = 1ULL;
	uint64 NextCommitSeq = 1ULL;
	uint64 NextRequestSeq = 1ULL;
	uint64 NextOpaqueToken = 5001ULL;
	uint64 LastCommittedPlayParentEventId = 0ULL;
	uint64 LastCommittedPlayRootEventId = 0ULL;
	int32 LastSequentialDiscardSuccessCount = 0;
	bool bRootBudgetOpen = false;
	bool bLastPlayCommitSuccess = false;
	FString LastPlayCommitError;
	FHKCardMoveWriteResult LastCompletedDrawResult;
	FString LastCompletedDrawError;

	FHeroKillCardZoneManager Zones;
	FHeroKillBattleRng Rng;
	TArray<FHeroKillPlayerState> Players;
	FHKSourceRegistry Registry;
	TArray<FHKSpecialDepEdge> SpecialDependencies;
	TMap<FHKOpportunityKey, EHKOpportunityStatus> GlobalOpportunityStates;
	TMap<FString, FHKCardEquipRuleInfo> EquipRulesByCardId;
	TMap<uint64, FHKTurnHookBehavior> HookBehaviorBySourceId;
	TMap<int32, uint64> EquipEntityToSourceId;
	TMap<int32, FHKDelayedCardBinding> DelayedBindings;
	TArray<FHKTurnScopedStatus> ActiveStatuses;
	TMap<int32, TSet<EHeroKillTurnPhase>> ScheduledSkipPhases;
	TSet<int32> ScheduledSkipFullTurns;
	TSet<int32> PendingSeatsThisRound;
	TArray<uint64> ActivePlayEventIds;
	FHKPlayIntentDraft PlayIntent;

	TArray<FWindowWaitState> WindowStack;
	FSequentialDiscardState SeqDiscard;
	TArray<FPendingDrawCommit> PendingDrawStack;
	FPendingPlayCommit PendingPlay;
	FPendingDiscardTurn PendingDiscard;
	FHKDecisionRequest OpenRequest;
	FHKBudgetState Budget;
	FHKFaultInfo FaultInfo;
	TArray<FHKAtomicFactRecord> PublishedFacts;
	TArray<FString> SettlementSkipNotes;
	TArray<FString> ExecutionLog;
};
