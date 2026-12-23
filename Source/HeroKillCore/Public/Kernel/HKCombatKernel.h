// 版权与工程归属：HeroKill
// 职责：声明新原生 C++ 战斗内核 FHKCombatKernel 公开契约，落实唯一外层推进循环、强类型帧栈与池、四段式原子窗、带身份唯一请求、256 根预算预留与观察者零泄密视图。
// 依赖：仅依赖 UE Core、HKEventFrame.h、HKPilotRules.h 及已验收纯值底座（CardZoneManager / PlayerState / BattleRng / Permyriad）。
// 生命周期边界：纯 C++ 值/对象内核，完全隔离于旧 FHeroKillBattle，零修改旧战斗代码，热路径零 UObject 分配。

#pragma once

#include "CoreMinimal.h"
#include "Decks/HeroKillCardZoneManager.h"
#include "Kernel/HKEventFrame.h"
#include "Kernel/HKPilotRules.h"
#include "Players/HeroKillPlayerState.h"
#include "Probability/HeroKillBattleRng.h"
#include "Probability/HeroKillPermyriad.h"

/**
 * 原生 C++ 战斗内核（M1 最小骨架试点实现）。
 * 职责：托管单一事件帧栈、按类型分池的局部上下文、唯一状态写点与唯一推进循环 Advance()。
 */
class HEROKILLCORE_API FHKCombatKernel
{
public:
	/** 判断处理号是否属于测试保留命名空间（普通开局一律拒绝，继承 006-05.26）。 */
	static bool IsReservedTestHandlerId(const FString& HandlerId);

	/**
	 * 公开生产开局入口。
	 * 参数：Config - 开局配置；OutError - 失败原因。
	 * 返回值：校验通过并初始化成功返回 true；传入任何测试保留处理号或非法配置时零副作用返回 false。
	 */
	bool TryStart(const FHKStartConfig& Config, FString& OutError);

#if WITH_DEV_AUTOMATION_TESTS
	/**
	 * 受限测试开局入口（仅 WITH_DEV_AUTOMATION_TESTS 编译期可用）。
	 * 职责：凭显式许可令牌允许注入 M1 最小隔离规则定义与测试保留处理号，仍执行完整常规校验。
	 */
	bool TryStartWithTestPrivilege(
		const FHKStartConfig& Config,
		const FHKTestPrivilegeToken& Privilege,
		FString& OutError);

	/** 仅测试使用：在活跃对局中以唯一移牌入口把指定实体移入弃牌堆或再移回手牌，用于验证离区重返令牌刷新。 */
	bool TestOnly_MoveCard(
		int32 EntityCardId,
		const FHeroKillCardLocation& ToLocation,
		const FString& ReasonTag,
		FString& OutError);

	/** 仅测试使用：动态调整本局预算上限（仅受限测试开局生效），用于构造恰足/缺一边界。 */
	bool TestOnly_SetMaxRootBudget(int32 NewMaxBudget, FString& OutError);
#endif

	/**
	 * 公开根行动提交入口。
	 * 参数：Action - 根操作请求；OutError - 失败原因。
	 * 返回值：成功开启新根事件并推进至挂起或结清返回 true；存在开放请求、已终局或参数非法时零副作用拒绝。
	 */
	bool SubmitAction(const FHKActionRequest& Action, FString& OutError);

	/**
	 * 公开唯一交互应答入口。
	 * 参数：Submission - 带五元组身份与不透明令牌的应答；OutError - 失败原因。
	 * 返回值：校验通过并推进成功返回 true；任意身份/种类/序号/令牌不匹配均零副作用拒绝并保留原开放请求。
	 */
	bool SubmitDecision(const FHKDecisionSubmission& Submission, FString& OutError);

	/**
	 * 唯一外层推进循环。
	 * 职责：驱动栈顶帧直至需要等待外部输入、全栈清空、终局或故障封口；挂起等待期间重复调用零副作用。
	 */
	EHKStepOutcome Advance();

	/**
	 * 构造面向指定观察席的零泄密裁剪视图（UI 与 AI 共用）。
	 * 参数：ViewerSeat - 观察者座位号。
	 * 返回值：脱敏裁剪视图，非应答席不暴露他人暗手牌及盲选底层实体 ID。
	 */
	FHKObserverView BuildObserverView(int32 ViewerSeat) const;

	bool IsStarted() const { return bStarted; }
	uint64 GetBattleId() const { return BattleId; }
	int32 GetTurnOwnerSeat() const { return TurnOwnerSeat; }
	EHKBattleOutcome GetOutcome() const { return Outcome; }
	const FHKDecisionRequest& GetOpenRequest() const { return OpenRequest; }
	const FHKBudgetState& GetBudgetState() const { return Budget; }
	const FHKFaultInfo& GetFaultInfo() const { return FaultInfo; }
	const FHeroKillCardZoneManager& GetZones() const { return Zones; }
	const FHeroKillBattleRng& GetRng() const { return Rng; }
	const FHeroKillNaturalRollStats& GetNaturalRollStats() const { return NaturalRollStats; }
	const TArray<FHKTraceEntry>& GetCanonicalTrace() const { return TraceLog; }
	int32 GetFrameStackDepth() const { return FrameStack.Num(); }
	int32 GetMaxObservedFrameDepth() const { return MaxObservedFrameDepth; }
	int32 GetPeakBudgetUsed() const { return PeakBudgetUsed; }
	int32 GetActiveContextCount() const;
	const FHeroKillPlayerState* FindPlayer(int32 Seat) const;

private:
	/** 运行时注册来源实例（含稳定实例号与世代号，支持双点重验）。 */
	struct FRuntimeSource
	{
		uint64 StableInstanceId = 0ULL;
		uint32 Generation = 1U;
		bool bPresent = true;
		FHKPilotSourceDef Def;
	};

	/** 攻击命中帧上下文。 */
	struct FAttackStrikeContext
	{
		bool bActive = false;
		uint32 Generation = 0U;
		int32 AttackerSeat = INDEX_NONE;
		int32 TargetSeat = INDEX_NONE;
		int32 DamageAmount = 1;
		bool bDamagePrevented = false;
		bool bBeforeWindowAsked = false;
		int32 PendingDiscardCount = 0;
		uint64 ReplaceSourceInstanceId = 0ULL;
	};

	/** 连续三区弃牌帧上下文。 */
	struct FSequentialDiscardContext
	{
		bool bActive = false;
		uint32 Generation = 0U;
		int32 ActorSeat = INDEX_NONE;
		int32 TargetSeat = INDEX_NONE;
		int32 MaxDiscardCount = 0;
		int32 CompletedDiscards = 0;
		bool bWaitingDiscardChoice = false;
		TMap<uint64, int32> TokenToEntityId;
	};

	/** 批量主动弃牌根帧上下文。 */
	struct FBatchDiscardContext
	{
		bool bActive = false;
		uint32 Generation = 0U;
		int32 ActorSeat = INDEX_NONE;
		TArray<int32> EntityCardIds;
	};

	/** 承接弃牌并回复体力子帧上下文（使移牌与回复均经由统一写点并独立结清子树）。 */
	struct FInheritAndHealContext
	{
		bool bActive = false;
		uint32 Generation = 0U;
		int32 OwnerSeat = INDEX_NONE;
		int32 HealAmount = 1;
		FString SourceKey;
		TArray<int32> DiscardedCardIds;
	};

	/** 不可变事实载荷。 */
	struct FFactPayload
	{
		uint64 FactEventId = 0ULL;
		EHKTriggerMoment Moment = EHKTriggerMoment::None;
		int32 SubjectSeat = INDEX_NONE;
		int32 ActorSeat = INDEX_NONE;
		EHeroKillCardZone ToZone = EHeroKillCardZone::DiscardPile;
		TArray<int32> CardIds;
		int32 NumericValue = 0;
		FString ReasonTag;
	};

	/** 后置全场监听窗帧上下文（单事实包承载多视角投影，同包多投影零额外预算）。 */
	struct FAfterWindowContext
	{
		bool bActive = false;
		uint32 Generation = 0U;
		TArray<FFactPayload> Projections;
		int32 CurrentProjectionIndex = 0;
		bool bProjectionCandidatesCollected = false;
		TArray<uint64> CandidateInstanceIds;
		TArray<uint32> CandidateGenerations;
		int32 NextIndex = 0;
		TSet<int32> CancelledOptionalSeatsThisOpportunity;
		TSet<uint64> ResolvedInstanceIds;
		bool bWaitingOrderChoice = false;
		int32 OrderChoiceSeat = INDEX_NONE;
		int32 OrderChoicePriority = 0;
		TMap<uint64, uint64> TokenToInstanceId;
		bool bWaitingConfirm = false;
		bool bWaitingPayment = false;
		uint64 ActiveCandidateId = 0ULL;
		uint32 ActiveCandidateGen = 0U;

		const FFactPayload& GetCurrentFact() const
		{
			return Projections[CurrentProjectionIndex];
		}
	};

	/** 伤害帧上下文。 */
	struct FDamageContext
	{
		bool bActive = false;
		uint32 Generation = 0U;
		int32 SourceSeat = INDEX_NONE;
		int32 TargetSeat = INDEX_NONE;
		int32 Amount = 1;
		bool bHpCommitted = false;
		bool bAfterDamageReserved = false;
	};

	/** B81 濒死多轮救援帧上下文。 */
	struct FDyingContext
	{
		bool bActive = false;
		uint32 Generation = 0U;
		int32 SourceSeat = INDEX_NONE;
		int32 DyingSeat = INDEX_NONE;
		int32 RescueRound = 1;
		int32 CursorOffset = 0;
		bool bAnyRecoverThisRound = false;
		bool bWaitingRescue = false;
		int32 WaitingSaverSeat = INDEX_NONE;
	};

	/** 正常收尾 / 非终局中止演示帧上下文（验证 ExitClean vs AbortClean 与 N2 结算区底牌归属）。 */
	struct FSettlementTestContext
	{
		bool bActive = false;
		uint32 Generation = 0U;
		int32 ActorSeat = INDEX_NONE;
		bool bAbortNonTerminal = false;
		bool bCleanupDispatched = false;
	};

	/** 256 根预算测试帧上下文。 */
	struct FLoopBudgetContext
	{
		bool bActive = false;
		uint32 Generation = 0U;
		int32 ActorSeat = INDEX_NONE;
		int32 RemainingSteps = 0;
	};

	bool TryStartInternal(const FHKStartConfig& Config, bool bAllowTestPrivileges, FString& OutError);
	bool TryReserveBudget(int32 RequiredSlots, FString& OutReason);
	void ReleaseBudgetReservation(int32 Slots);
	bool TryPushFrame(
		EHKFrameKind Kind,
		uint64 ParentEventId,
		int32 PoolIndex,
		uint32 PoolGeneration,
		bool bConsumeReserved,
		uint64& OutEventId);
	void ReleaseFrameContext(const FHKEventFrame& Frame);
	void ExecuteTerminalAbortClean(EHKBattleOutcome TerminalOutcome, const FString& Reason);
	void SealFault(EHKFaultCode Code, const FString& LastSourceKey, const FString& Reason);

	EHKStepOutcome StepTopFrame();
	EHKStepOutcome StepAttackStrike(int32 FrameIndex);
	EHKStepOutcome StepBatchDiscard(int32 FrameIndex);
	EHKStepOutcome StepSequentialDiscard(int32 FrameIndex);
	EHKStepOutcome StepAfterWindow(int32 FrameIndex);
	EHKStepOutcome StepInheritAndHeal(int32 FrameIndex);
	EHKStepOutcome StepDamage(int32 FrameIndex);
	EHKStepOutcome StepDying(int32 FrameIndex);
	EHKStepOutcome StepSettlementTest(int32 FrameIndex);
	EHKStepOutcome StepLoopBudgetTest(int32 FrameIndex);
	EHKStepOutcome TryRunExitClean(int32 FrameIndex);
	void InvalidateAndRefreshOpenRequest();

	bool HandleDecisionForTopFrame(const FHKDecisionSubmission& Submission, FString& OutError);
	bool TryCommitCardMoveAndEmitFacts(
		const FHeroKillCardMoveBatchRequest& MoveReq,
		int32 SubjectSeat,
		int32 ActorSeat,
		uint64 ParentEventId,
		EHeroKillCardZone PrimaryToZone,
		bool bEmitFactWindow,
		FString& OutError,
		bool& bOutPushedChild,
		uint64& OutChildEventId);
	bool TryCommitDrawAndEmitFacts(
		int32 Seat,
		int32 DrawCount,
		uint64 ParentEventId,
		FString& OutError,
		bool& bOutPushedChild,
		uint64& OutChildEventId);
	bool TryCommitHealAndEmitFacts(
		int32 Seat,
		int32 HealAmount,
		uint64 ParentEventId,
		const FString& SourceKey,
		FString& OutError,
		bool& bOutPushedChild,
		uint64& OutChildEventId);
	bool TryExecuteSourceEffect(
		const FRuntimeSource& Source,
		const FFactPayload& Fact,
		uint64 WindowEventId,
		bool& bOutPushedChild,
		uint64& OutChildEventId,
		bool& bOutFaulted);

	void CollectAndSortCandidates(FAfterWindowContext& Ctx) const;
	bool IsSourceEligibleNow(uint64 InstanceId, uint32 ExpectedGen, const FFactPayload& Fact) const;
	int32 GetSeatOrderDistanceFromTurnOwner(int32 Seat) const;
	const FRuntimeSource* FindSourceById(uint64 InstanceId) const;
	uint64 IssueNextOpaqueToken();
	uint64 IssueNextRequestSeq();
	bool TryGetFrameIdentity(uint64 EventId, uint64& OutRootId, uint64& OutParentId) const;
	void AppendTrace(
		uint64 RootEventId,
		uint64 ParentEventId,
		uint64 EventId,
		const FString& Tag,
		int32 ActorSeat,
		int32 TargetSeat,
		int32 Value,
		const FString& Detail);
	void AppendPublicLog(const FString& Line);
	bool CheckFactionWipeOutcome(EHKBattleOutcome& OutOutcome) const;

	int32 AllocAttackStrikeContext(uint32& OutGen);
	int32 AllocBatchDiscardContext(uint32& OutGen);
	int32 AllocSequentialDiscardContext(uint32& OutGen);
	int32 AllocAfterWindowContext(uint32& OutGen);
	int32 AllocInheritAndHealContext(uint32& OutGen);
	int32 AllocDamageContext(uint32& OutGen);
	int32 AllocDyingContext(uint32& OutGen);
	int32 AllocSettlementTestContext(uint32& OutGen);
	int32 AllocLoopBudgetContext(uint32& OutGen);

	bool bStarted = false;
	bool bTestPrivilegesGranted = false;
	uint64 BattleId = 0ULL;
	int32 TurnOwnerSeat = 0;
	EHKBattleOutcome Outcome = EHKBattleOutcome::InProgress;

	uint64 NextEventId = 1ULL;
	uint64 NextRequestSeq = 1ULL;
	uint64 NextOpaqueToken = 1001ULL;
	uint64 NextTraceSeq = 1ULL;
	uint32 NextContextGen = 1U;
	int32 MaxObservedFrameDepth = 0;
	int32 PeakBudgetUsed = 0;

	FHeroKillCardZoneManager Zones;
	FHeroKillBattleRng Rng;
	FHeroKillNaturalRollStats NaturalRollStats;
	TArray<FHeroKillPlayerState> Players;
	TArray<FRuntimeSource> Sources;

	TArray<FHKEventFrame> FrameStack;
	TArray<FAttackStrikeContext> AttackStrikePool;
	TArray<FBatchDiscardContext> BatchDiscardPool;
	TArray<FSequentialDiscardContext> SequentialDiscardPool;
	TArray<FAfterWindowContext> AfterWindowPool;
	TArray<FInheritAndHealContext> InheritAndHealPool;
	TArray<FDamageContext> DamagePool;
	TArray<FDyingContext> DyingPool;
	TArray<FSettlementTestContext> SettlementTestPool;
	TArray<FLoopBudgetContext> LoopBudgetPool;

	FHKDecisionRequest OpenRequest;
	FHKBudgetState Budget;
	FHKFaultInfo FaultInfo;
	TArray<FHKTraceEntry> TraceLog;
	TArray<FString> PublicLogs;
};
