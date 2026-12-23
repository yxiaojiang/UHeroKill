// 版权与工程归属：HeroKill
// 职责：实现 M2 统一原子内核骨架 FHKAtomicKernel，整合 164 项原子时刻、HKSourceRegistry、HKWindowScheduler、12 类强类型帧、双点实时重验、严格父子结果门禁、256 根预算预留与公开业务事实包入口。
// 依赖：UE Core、HKEventFrame.h、HKWindowScheduler.h、HeroKillCardZoneManager.h、HeroKillBattleRng.h、HeroKillSingleHeroLoadout.h。
// 生命周期边界：纯 C++ 值/对象内核，完全隔离于旧 FHeroKillBattle，零修改旧战斗代码，热路径零 UObject 分配。

#pragma once

#include "CoreMinimal.h"
#include "Decks/HeroKillCardZoneManager.h"
#include "Kernel/HKEventFrame.h"
#include "Kernel/HKWindowScheduler.h"
#include "Players/HeroKillPlayerState.h"
#include "Probability/HeroKillBattleRng.h"
#include "Seals/HeroKillSingleHeroLoadout.h"

/** 28C-05 覆盖的全量 12 类强类型帧枚举（新窗口使用 AtomicWindow，Generic 仅兼容原骨架）。 */
enum class EHKAtomicFrameKind : uint8
{
	None = 0,
	Generic,
	TurnPhase,
	DelayedCard,
	Judgment,
	Strike,
	Damage,
	Dying,
	Trick,
	SkillTrigger,
	CardSelect,
	Interaction,
	AtomicWindow,
	UnknownProbe = 250
};

/** 技能单段效果指令（支持主效果与追加效果序列，供 05.14/05.15/05.26/05.27 验收）。 */
struct HEROKILLCORE_API FHKAtomicEffectStep
{
	FString HandlerId;
	int32 PublishTestKind = 0;
	int32 IntTag = 0;
	EHKAtomicFrameKind PushChildFrameKind = EHKAtomicFrameKind::None;
	bool bAskChoiceBeforeFinish = false;
	bool bExemptSourceDeathB289 = false;
};

/** 绑定到来源实例的可执行效果序列配置（区分主效果与追加效果、费用需求与运行条件）。 */
struct HEROKILLCORE_API FHKAtomicSourceBehavior
{
	FHKSourceRegistrationSpec Registration;
	TArray<FHKAtomicEffectStep> MainEffects;
	TArray<FHKAtomicEffectStep> AppendedEffects;
	bool bAskConfirm = false;
	bool bRequiresPayment = false;
	int32 RequiredCostCards = 0;
	bool bConditionMet = true;
};

/** FHKAtomicKernel 开局配置（含 2～7 席配置、专项依赖边、来源行为与可选单将配装一致性输入）。 */
struct HEROKILLCORE_API FHKAtomicStartConfig
{
	uint64 BattleId = 1ULL;
	uint64 BattleSeed = 1ULL;
	int32 TurnOwnerSeat = 0;
	int32 MaxRootBudget = FHKBudgetState::DefaultMaxRootBudget;
	FHeroKillDeckDefinition Deck;
	TArray<FHKSeatStartConfig> Seats;
	TArray<FHKSpecialDepEdge> SpecialDependencies;
	TArray<FHKAtomicSourceBehavior> SourceBehaviors;
	TMap<int32, TArray<int32>> InitialHandBySeat;
	TOptional<FHeroKillSingleHeroLoadoutInput> SingleHeroLoadoutInput;
};

/** 单次请求提交载荷（附带预期帧种类以校验 05.18 同种请求不同帧的路由隔离）。 */
struct HEROKILLCORE_API FHKAtomicDecisionSubmission
{
	uint64 BattleId = 0ULL;
	uint64 RequestSeq = 0ULL;
	int32 ResponderSeat = INDEX_NONE;
	EHKRequestKind Kind = EHKRequestKind::None;
	EHKAtomicFrameKind ExpectedFrameKind = EHKAtomicFrameKind::None;
	bool bAccept = false;
	bool bCancelPayment = false;
	uint64 ChosenToken = 0ULL;
	TArray<uint64> OrderedInstanceIds;
};

/** 强类型原子内核帧头（值类型，支持 12 类帧与严格父子号一次性结果消费）。 */
struct HEROKILLCORE_API FHKAtomicStackFrame
{
	uint64 RootEventId = 0ULL;
	uint64 ParentEventId = 0ULL;
	uint64 EventId = 0ULL;
	uint64 ExpectedChildEventId = 0ULL;
	EHKAtomicFrameKind Kind = EHKAtomicFrameKind::None;
	int32 ContextIndex = INDEX_NONE;
	uint16 Step = 0U;
	int32 OwnerSeat = INDEX_NONE;
	bool bPendingChildValid = false;
	uint64 PendingChildEventId = 0ULL;
	bool bPendingChildConsumed = false;
	bool bExitCleaned = false;
	bool bAbortCleaned = false;
	bool bNoProgressProbe = false;
};

/**
 * M2 统一栈顶推进与受控嵌套内核。
 * 职责：唯一外层 Advance() 循环、12 类强类型帧（全下标访问零悬空引用）、双点实时重验、
 * 持久化机会去重、严格父子结果门禁、256 根预算写入前预留与公开业务事实包派发。
 */
class HEROKILLCORE_API FHKAtomicKernel
{
public:
	/** 公开生产开局入口：锁定 256 预算、拒绝运行中重开、拒绝任何测试保留项与成环专项依赖。 */
	bool TryStart(const FHKAtomicStartConfig& Config, FString& OutError);

	/**
	 * 公开业务事实包提交入口（单包多投影共占 1 格根预算，同包前冻结全场候选）。
	 * 严格拒绝 TestControlledFact 与非法业务载荷。
	 */
	bool SubmitBusinessFactPackage(const TArray<FHKAtomicFactRecord>& Projections, FString& OutError);

	/** 单条业务事实提交便捷入口。 */
	bool SubmitBusinessFact(const FHKAtomicFactRecord& Fact, FString& OutError);

	/** 单将双模式配装与新内核开局一致性校验（同时验证配装与真实注册至新内核）。 */
	static bool ValidateSingleHeroLoadoutConsistency(
		const FHeroKillSingleHeroLoadoutInput& LoadoutInput,
		FHeroKillSingleHeroLoadoutResult& OutLoadoutResult,
		FString& OutError);

	/** 唯一外层推进循环。 */
	EHKStepOutcome Advance();

	/** 提交外部交互应答（校验五元组、帧种类、支付令牌并执行第二次实时重验）。 */
	bool SubmitDecision(const FHKAtomicDecisionSubmission& Submission, FString& OutError);

	/** 实际子结果交付门禁（校验父号、期望子号与防重复交付）。 */
	bool TryDeliverChildResult(uint64 TargetParentEventId, uint64 ChildEventId, FString& OutError);

#if WITH_DEV_AUTOMATION_TESTS
	/** 受限测试开局入口：凭显式许可令牌允许注入 EFF_TEST_PUBLISH_FACT 与受控测试种类 1..16。 */
	bool TryStartWithTestPrivilege(
		const FHKAtomicStartConfig& Config,
		const FHKTestPrivilegeToken& Privilege,
		FString& OutError);

	bool TestOnly_SubmitControlledRootFact(
		int32 TestKind,
		int32 IntTag,
		const FHKFactParticipants& Participants,
		FString& OutError);

	bool TestOnly_StartTypedRootFrame(
		EHKAtomicFrameKind RootKind,
		int32 ActorSeat,
		int32 TargetSeat,
		int32 ControlledTestKindToEmit,
		bool bNoProgressProbe,
		FString& OutError);

	void TestOnly_ForceTerminal(EHKBattleOutcome TerminalOutcome, const FString& Reason);
	void TestOnly_MarkSeatDeadNonTerminal(int32 Seat);
	bool TestOnly_SetMaxRootBudget(int32 NewMaxBudget, FString& OutError);
	bool TestOnly_MoveCard(int32 EntityCardId, const FHeroKillCardLocation& ToLocation, FString& OutError);
	bool TestOnly_StartCardSelectFrame(int32 ResponderSeat, int32 TargetSeat, bool bAllowYield, FString& OutError);
	bool TestOnly_TryYieldWithChildFact(int32 ChildTestKind, FString& OutError);
	bool TestOnly_TryParallelPhaseAdvance(FString& OutError);
	bool TestOnly_SetBehaviorCondition(uint64 SourceInstanceId, bool bConditionMet);
	bool TestOnly_RegisterMidMatchSource(const FHKSourceRegistrationSpec& Spec, uint64& OutId, FString& OutError);
#endif

	bool IsStarted() const { return bStarted; }
	uint64 GetBattleId() const { return BattleId; }
	EHKBattleOutcome GetOutcome() const { return Outcome; }
	const FHKDecisionRequest& GetOpenRequest() const { return OpenRequest; }
	EHKAtomicFrameKind GetOpenRequestFrameKind() const { return OpenRequestFrameKind; }
	const FHKBudgetState& GetBudgetState() const { return Budget; }
	const FHKFaultInfo& GetFaultInfo() const { return FaultInfo; }
	const FHKSourceRegistry& GetRegistry() const { return Registry; }
	const FHeroKillBattleRng& GetRng() const { return Rng; }
	const FHeroKillCardZoneManager& GetZones() const { return Zones; }
	const TArray<FHKTraceEntry>& GetTraceLog() const { return TraceLog; }
	const FHeroKillSingleHeroLoadoutResult& GetLastLoadoutResult() const { return LastLoadoutResult; }
	int32 GetFrameStackDepth() const { return FrameStack.Num(); }
	int32 GetActivePoolCount() const;
	int32 GetSuspendedRequestCount() const { return SuspendedRequestFrameIds.Num(); }
	int32 GetEffectExecCount(const FString& Key) const;
	int32 GetDeathZoneClearCount() const { return DeathZoneClearCount; }
	uint64 GetLastDeliveredChildEventId() const { return LastDeliveredChildEventId; }
	uint64 GetLastDeliveredParentEventId() const { return LastDeliveredParentEventId; }

private:
	struct FWindowFrameCtx
	{
		bool bActive = false;
		TArray<FHKAtomicFactRecord> Projections;
		TArray<TArray<FHKCandidateEntry>> FrozenCandidatesPerProjection;
		int32 CurrentProjectionIdx = 0;
		bool bSchedulerInitialized = false;
		FHKWindowScheduler Scheduler;
		bool bWaitingOrderChoice = false;
		bool bWaitingConfirm = false;
		bool bWaitingPayment = false;
		FHKCandidateEntry ActiveCandidate;
		TMap<uint64, uint64> TokenToInstanceId;
	};

	struct FSkillExecFrameCtx
	{
		bool bActive = false;
		uint64 SourceInstanceId = 0ULL;
		uint32 SourceGeneration = 0U;
		int32 OwnerSeat = INDEX_NONE;
		FString SkillId;
		int32 MainEffectIndex = 0;
		int32 AppendedEffectIndex = 0;
		bool bInAppendedPhase = false;
		bool bWaitingChoice = false;
		bool bChoiceAccepted = false;
		bool bHistoricalDeathException = false;
		bool bWaitingChildReturn = false;
		int32 PaidCount = 0;
	};

	struct FTypedBusinessFrameCtx
	{
		bool bActive = false;
		EHKAtomicFrameKind Kind = EHKAtomicFrameKind::None;
		int32 ActorSeat = INDEX_NONE;
		int32 TargetSeat = INDEX_NONE;
		int32 ControlledTestKindToEmit = 0;
		bool bChildEmitted = false;
		bool bWaitingConfirm = false;
		int32 ResumeCount = 0;
	};

	struct FCardSelectFrameCtx
	{
		bool bActive = false;
		int32 ResponderSeat = INDEX_NONE;
		int32 TargetSeat = INDEX_NONE;
		bool bAllowYield = false;
		bool bNeedRefresh = false;
		TMap<uint64, int32> TokenToEntityId;
	};

	bool TryStartInternal(const FHKAtomicStartConfig& Config, bool bAllowTestPrivilege, FString& OutError);
	bool TryReserveBudget(int32 RequiredSlots, FString& OutReason);
	bool TryPushFrame(
		EHKAtomicFrameKind Kind,
		uint64 ParentEventId,
		int32 ContextIndex,
		int32 OwnerSeat,
		bool bConsumeReserved,
		uint64& OutEventId,
		bool bSealFaultOnBudgetFailure = true);
	void ReleaseFrameContext(const FHKAtomicStackFrame& Frame);
	void ExecuteTerminalAbortClean(EHKBattleOutcome TerminalOutcome, const FString& Reason);
	void SealFault(EHKFaultCode Code, const FString& LastSource, const FString& Reason);

	bool TryBeginCandidateExecution(int32 StackIdx, const FHKCandidateEntry& Candidate, bool bPaid, FString& OutError);
	bool RecheckCandidateRealtime(
		const FHKCandidateEntry& Entry,
		bool& bOutTransientShortage,
		FString& OutReason) const;
	bool TryPushFactPackageWindow(
		uint64 ParentEventId,
		TArray<FHKAtomicFactRecord> Projections,
		uint64& OutWindowEventId,
		FString& OutError,
		bool bSealFaultOnBudgetFailure = true);
	bool TryPushControlledFactWindow(
		uint64 ParentEventId,
		int32 TestKind,
		int32 IntTag,
		const FHKFactParticipants& Participants,
		uint64& OutWindowEventId,
		FString& OutError,
		bool bSealFaultOnBudgetFailure = true);

	EHKStepOutcome StepTopFrame();
	EHKStepOutcome StepAtomicWindow(int32 StackIdx);
	EHKStepOutcome StepSkillTrigger(int32 StackIdx);
	EHKStepOutcome StepTypedBusiness(int32 StackIdx);
	EHKStepOutcome StepCardSelect(int32 StackIdx);

	bool ConsumePendingChildAt(int32 StackIdx);
	bool RebuildCardSelectRequest(int32 StackIdx);
	void OpenRequestForFrame(
		uint64 SourceEventId,
		EHKAtomicFrameKind SourceFrameKind,
		int32 ResponderSeat,
		EHKRequestKind Kind,
		bool bCanDecline,
		const FString& PromptKey,
		TArray<FHKRequestOption> Options);
	void AppendTrace(
		uint64 RootId,
		uint64 ParentId,
		uint64 EventId,
		const FString& Tag,
		int32 ActorSeat,
		int32 TargetSeat,
		int32 Value,
		const FString& Detail);

	bool bStarted = false;
	bool bTestPrivilegeGranted = false;
	uint64 BattleId = 0ULL;
	int32 TurnOwnerSeat = 0;
	int32 SeatCount = 2;
	EHKBattleOutcome Outcome = EHKBattleOutcome::InProgress;

	uint64 NextEventId = 1ULL;
	uint64 NextFactId = 1ULL;
	uint64 NextCommitSeq = 1ULL;
	uint64 NextRequestSeq = 1ULL;
	uint64 NextOpaqueToken = 2001ULL;
	uint64 NextTraceSeq = 1ULL;
	uint64 LastDeliveredChildEventId = 0ULL;
	uint64 LastDeliveredParentEventId = 0ULL;
	int32 DeathZoneClearCount = 0;

	FHeroKillCardZoneManager Zones;
	FHeroKillBattleRng Rng;
	TArray<FHeroKillPlayerState> Players;
	FHKSourceRegistry Registry;
	TMap<uint64, FHKAtomicSourceBehavior> BehaviorByInstanceId;
	TMap<FHKOpportunityKey, EHKOpportunityStatus> GlobalOpportunityStates;
	TMap<uint64, FHKAtomicFactRecord> PublishedBusinessFacts;
	TMap<FString, int32> EffectExecCounts;
	FHeroKillSingleHeroLoadoutResult LastLoadoutResult;

	TArray<FHKAtomicStackFrame> FrameStack;
	TArray<FWindowFrameCtx> WindowPool;
	TArray<FSkillExecFrameCtx> SkillExecPool;
	TArray<FTypedBusinessFrameCtx> TypedBusinessPool;
	TArray<FCardSelectFrameCtx> CardSelectPool;
	TArray<uint64> SuspendedRequestFrameIds;

	FHKDecisionRequest OpenRequest;
	EHKAtomicFrameKind OpenRequestFrameKind = EHKAtomicFrameKind::None;
	FHKBudgetState Budget;
	FHKFaultInfo FaultInfo;
	TArray<FHKTraceEntry> TraceLog;
};
