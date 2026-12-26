// 版权与工程归属：HeroKill
// 职责：声明 Step M4 原生 C++ 全链路战斗内核 FHKBattleFlowKernel，统一承载攻防转移、伤害濒死、四步判定、多层无懈、锦囊与特殊交互帧栈。
// 依赖：UE Core、HKBattleFlowTypes.h、HKWindowScheduler.h、HeroKillCardZoneManager.h、HeroKillPlayerState.h、HeroKillBattleRng.h。
// 生命周期边界：纯 C++ 隔离战斗内核，热路径零 UObject、零浮点、零 I/O，零修改 HeroKillBattle.h 与旧测试。

#pragma once

#include "CoreMinimal.h"
#include "Decks/HeroKillCardZoneManager.h"
#include "Kernel/HKBattleFlowTypes.h"
#include "Kernel/HKFramePool.h"
#include "Kernel/HKLoadoutAssembly.h"
#include "Kernel/HKProbabilityRuntime.h"
#include "Kernel/HKSealLinkage.h"
#include "Kernel/HKWindowScheduler.h"
#include "Players/HeroKillPlayerState.h"
#include "Probability/HeroKillBattleRng.h"
#include "Turns/HeroKillTurnPhase.h"

/**
 * M4 统一战斗内核：单一帧栈 + 唯一外层推进循环 Advance() + 全局唯一开放请求。
 */
class HEROKILLCORE_API FHKBattleFlowKernel
{
public:
	/** 白名单字符串安全编码工具（核销 M2-D02：带长度遍历，完整转义反斜杠、引号与嵌入 U+0000，无截断无碰撞）。 */
	static FString EncodeWhitelistForDiagnostic(const FString& FieldPrefix, const TArray<FString>& Whitelist);

	/** 公开开局入口：失败零副作用，校验 2..7 席双阵营与牌表合法性。 */
	bool TryStart(const FHKBattleFlowStartConfig& Config, FString& OutError);

	/** 同局六阶段推进（Start → Judgment 自动结算延时 → Draw 唯一写点摸牌 → Play → Discard → End 清理并轮转重置杀额度）。 */
	bool TryAdvancePhase(FString& OutError);

	/** 出牌阶段主动结束出牌进入弃牌阶段（存在活跃帧或开放请求时拒绝）。 */
	bool TryEndPlay(int32 Seat, FString& OutError);

	/** 弃牌阶段整批提交超额手牌弃置（经唯一移牌写点，弃空标记排除强运）。 */
	bool TryDiscardForTurn(int32 Seat, const TArray<int32>& EntityCardIds, FString& OutError);

	const TArray<FHKFlowTurnStatus>& GetActiveTurnStatuses() const { return ActiveTurnStatuses; }

	/** 依法绑定/解绑门神保护关系（随指定者死亡或回合到点自动清理）。 */
	bool TryBindMenShenProtection(int32 ProtectorSeat, int32 ProtectedSeat, int32 BinderSeat, FString& OutError);

	/** 出牌阶段主动技能入口（校验阶段/回合席/无开放请求/目标合法性/费用归属与每回合限次，支付子树结清后执行效果）。 */
	bool TryActivateActiveSkill(int32 ActorSeat, const FString& SkillId, const TArray<int32>& CostCardIds, int32 TargetSeat, FString& OutError);

	/** 发起攻击杀（外部仅允许出牌阶段主动杀，受限额外杀由内部规则路径发起；执行模拟支付预检与来源授权校验）。 */
	bool TryBeginStrike(const FHKStrikeActionInput& Input, uint64& OutRootEventId, FString& OutError);

	/**
	 * 只读预检攻击杀意图是否合法（与 TryBeginStrike 共用同一套授权、支付后距离与目标上限判定源）。
	 * 参数：Input - 拟发起的攻击杀输入；OutError - 拒绝时的中文原因。
	 * 返回值：合法返回 true，否则返回 false；全程零写入、零扣牌、零扣次、零抽样。
	 */
	bool PreviewStrikeEligibility(const FHKStrikeActionInput& Input, FString& OutError) const;

	/** 出牌阶段主动使用实体药牌（校验启用与合法回复定义、自身目标、非满血；消费实体产 C03 并回复体力）。 */
	bool TryPlayPeachCard(int32 ActorSeat, int32 EntityCardId, const TArray<int32>& TargetSeats, FString& OutError);

	/** 出牌阶段主动使用判定摸牌示范牌（校验启用与自身目标；消费实体产 C03，执行红色四步判定，成功按牌序摸牌）。 */
	bool TryPlayJudgmentDrawCard(int32 ActorSeat, int32 EntityCardId, const TArray<int32>& TargetSeats, uint64& OutRootEventId, FString& OutError);

	/** 放置延时锦囊到目标判定区（校验回合席、出牌阶段、发起人持牌权与同名禁重，转化延时须具备 DelayedPlace 授权）。 */
	bool TryPlaceDelayedTrick(int32 ActorSeat, int32 TargetSeat, int32 EntityCardId, const FString& EffectiveCardId, bool bIsThunder, FString& OutError,
		const FString& SourceKey = TEXT(""), uint64 SourceInstanceId = 0ULL, uint32 SourceGeneration = 0U);

	/** 发起锦囊（普通/群攻/决斗/借刀/五谷/休养，支持多层无懈、免疫、鲁莽改写与规则推导的不可无懈/双响应）。 */
	bool TryBeginTrick(const FHKTrickActionInput& Input, uint64& OutRootEventId, FString& OutError);

	/** 发起特殊交互（暗拼点、攻心、舍身直接分配）。 */
	bool TryBeginSpecialInteraction(const FHKSpecialInteractionInput& Input, uint64& OutRootEventId, FString& OutError);

	/** 提交全局唯一开放请求应答（校验身份五元组与请求种类，非法零副作用拒绝并保留原请求）。 */
	bool SubmitDecision(const FHKFlowDecisionSubmission& Submission, FString& OutError);

	/** 唯一外层推进循环：驱动栈顶帧直至挂起、全栈结清、终局或故障封口。 */
	EHKStepOutcome Advance();

	/** 构造面向指定观察席的脱敏视图（盲牌/暗拼点/攻心对非授权席严格隐藏）。 */
	FHKObserverView BuildObserverView(int32 ViewerSeat) const;

	// 只读状态查询
	bool IsStarted() const { return bStarted; }
	uint64 GetBattleId() const { return BattleId; }
	int32 GetTurnOwnerSeat() const { return TurnOwnerSeat; }
	EHeroKillTurnPhase GetPhase() const { return CurrentPhase; }
	int32 GetRoundNumber() const { return RoundNumber; }
	int32 GetCompletedRounds() const { return CompletedRounds; }
	int32 GetTurnNumber() const { return TurnNumber; }
	bool WasTurnInterruptedByDeath() const { return bCurrentTurnInterruptedByDeath; }
	EHKBattleOutcome GetOutcome() const { return Outcome; }
	bool HasOpenRequest() const { return OpenRequest.bOpen; }
	const FHKDecisionRequest& GetOpenRequest() const { return OpenRequest; }
	EHKFlowRequestKind GetOpenFlowRequestKind() const { return OpenFlowRequestKind; }
	uint64 GetOpenRequestOwnerEventId() const { return OpenRequest.SourceEventId; }
	uint64 GetTopFrameParentEventId() const { return FrameStack.Num() > 0 ? FrameStack.Last().ParentEventId : 0ULL; }
	int32 GetFrameStackDepth() const { return FrameStack.Num(); }
	int32 GetActiveContextSlotCount() const;
	int32 GetPoolSlotCapacityTotal() const;
	int32 GetPeakActiveContextSlotCount() const;
	SIZE_T GetPoolAllocatedBytes() const;
	const FHKBudgetState& GetBudget() const { return Budget; }
	const FHKFlowDiagnostic& GetDiagnostic() const { return Diagnostic; }
	const FHeroKillCardZoneManager& GetZones() const { return Zones; }
	const FHeroKillBattleRng& GetRng() const { return Rng; }
	const FHKSourceRegistry& GetRegistry() const { return Registry; }
	const FHeroKillPlayerState* FindPlayer(int32 Seat) const { return Players.IsValidIndex(Seat) ? &Players[Seat] : nullptr; }
	const TArray<FHKAtomicFactRecord>& GetPublishedFacts() const { return PublishedFacts; }
	const TArray<FString>& GetExecutionLog() const { return ExecutionLog; }
	int32 GetStrikesUsedThisTurn() const { return StrikesUsedThisTurn; }
	int32 CountFactsByMoment(EHKAtomicMoment Moment) const;
	EHeroKillCardSuit QueryEffectiveSuit(int32 HolderSeat, const FHeroKillEntityCard& Card) const;

	/** 只读读取最近一次攻防/伤害/判定/拼点/五谷结果摘要（便于业务验证与回归断言）。 */
	int32 GetLastAttackId() const { return static_cast<int32>(LastAttackEventId); }
	EHKJudgmentOutcome GetLastJudgmentOutcome() const { return LastJudgmentOutcome; }
	int32 GetLastJudgmentResultCode() const { return static_cast<int32>(LastJudgmentOutcome); }
	int32 GetLastPindianWinnerSeat() const { return LastPindianWinnerSeat; }
	bool WasLastNullifyNegated() const { return bLastNullifyNegated; }
	const TArray<int32>& GetActiveHarvestPool() const { return ActiveHarvestPool; }

#if WITH_DEV_AUTOMATION_TESTS
	/** 以下为规则内部隔离验证入口，仅自动化测试可见，生产包禁止外部玩家直接触发。 */
	bool ScheduleSkipPhase(int32 Seat, EHeroKillTurnPhase Phase, FString& OutError);
	bool ScheduleSkipFullTurn(int32 Seat, FString& OutError);
	bool TryAddTurnStatus(const FHKFlowTurnStatus& Status, FString& OutError);
	bool TryBeginDamage(const FHKDamageInput& Input, uint64& OutRootEventId, FString& OutError);
	bool TryLoseHp(int32 TargetSeat, int32 Amount, const FString& ReasonTag, FString& OutError);
	bool TryPayHp(int32 ActorSeat, int32 Amount, const FString& ReasonTag, FString& OutError);
	bool TryRecoverHp(int32 TargetSeat, int32 Amount, const FString& ReasonTag, int32& OutActualRecovered, FString& OutError);
	bool TryBeginJudgment(const FHKJudgmentInput& Input, uint64& OutRootEventId, FString& OutError);
	bool TryBeginDelayedJudgmentPhase(int32 OwnerSeat, uint64& OutRootEventId, FString& OutError);

	/** 测试专用延时布场入口：经唯一写点将指定实体牌置入目标判定区并建立延时绑定。 */
	bool TestOnly_PlaceDelayedTrickSetup(int32 OwnerSeat, int32 EntityCardId, const FString& EffectiveCardId, bool bIsThunder, FString& OutError);
	/** 测试专用授权来源注册入口：复用 FHKSourceRegistry 注册零底牌/转化授权来源并返回实例号与世代。 */
	bool TestOnly_RegisterAuthSource(const FHKSourceRegistrationSpec& Spec, uint64& OutSourceId, uint32& OutGeneration, FString& OutError);
	/** 测试专用来源失活入口：使指定实例号与世代失效，用于验证过期与重放拒绝。 */
	bool TestOnly_DeactivateSource(uint64 SourceInstanceId, uint32 ExpectedGeneration, FString& OutError);
	/** 测试专用内部反击机会触发入口：经内部反击路径发起受限反击杀，验证距离豁免与主动额度不变。 */
	bool TestOnly_TriggerCounterStrikeOpportunity(int32 AttackerSeat, int32 TargetSeat, const FString& SourceKey, uint64 SourceInstanceId, uint32 SourceGeneration, uint64& OutRootEventId, FString& OutError);
	/** 测试专用受控白名单出杀入口：仅用于隔离验证响应白名单编码与诊断保真，不开放给正式玩家路径。 */
	bool TestOnly_BeginStrikeWithWhitelist(const FHKStrikeActionInput& Input, uint64& OutRootEventId, FString& OutError);
	/** 测试专用受控白名单锦囊入口：仅用于隔离验证无懈白名单编码与诊断保真，不开放给正式玩家路径。 */
	bool TestOnly_BeginTrickWithWhitelist(const FHKTrickActionInput& Input, uint64& OutRootEventId, FString& OutError);
	/** 测试专用受控攻心入口：仅用于测试构造固定目标手牌验证结算区清理与死后退回。 */
	bool TestOnly_BeginGongxinWithHeldCard(const FHKSpecialInteractionInput& Input, uint64& OutRootEventId, FString& OutError);

	/** 仅测试读取事件、事实、批次、提交、请求、伤害、目标项与令牌的下一编号。 */
	TArray<uint64> TestOnly_GetNextIds() const
	{
		return {NextEventId, NextFactId, NextBatchId, NextCommitSeq, NextRequestSeq, NextDamageId, NextTargetItemId, NextOpaqueToken};
	}
	bool TestOnly_SetSeatHp(int32 Seat, int32 NewHp, FString& OutError);
	bool TestOnly_SetTurnOwnerSeat(int32 Seat, FString& OutError);
	bool TestOnly_SetSeatAliveTransition(int32 Seat, bool bAlive, FString& OutError);
	bool TestOnly_SetMaxRootBudget(int32 NewBudget, FString& OutError);
	bool TestOnly_SetSeatProfile(int32 Seat, const FHKSeatCombatProfile& Profile, FString& OutError);
	bool TestOnly_AddListener(const FHKFlowListenerSpec& Spec, uint64& OutSourceId, FString& OutError);
	bool TestOnly_MoveCardDirect(int32 EntityCardId, const FHeroKillCardLocation& ToLoc, FString& OutError);
	bool TestOnly_ForceMarkSeatDeadForTerminal(int32 Seat, FString& OutError);
	bool TestOnly_SetSeatSpecialDeathTransfer(int32 DyingSeat, int32 ReceiverSeat, FString& OutError);
	bool TestOnly_PushFaultProbeFrame(bool bEmptyWaitingInput, FString& OutError);
	int32 TestOnly_GetWindowPoolCapacity() const { return WindowPool.GetSlotCapacity(); }
	int32 TestOnly_GetWindowPoolPeakActive() const { return WindowPool.GetPeakActiveCount(); }
	bool TestOnly_IsPoolSlotValid(EHKFlowFrameKind Kind, int32 PoolIdx, uint32 Generation) const;
	EHKFlowFrameKind TestOnly_GetTopFrameKind() const { return FrameStack.Num() > 0 ? FrameStack.Last().Kind : EHKFlowFrameKind::None; }
	TArray<EHKFlowFrameKind> TestOnly_GetFrameStackKinds() const
	{
		TArray<EHKFlowFrameKind> Kinds;
		for (const FFlowFrame& F : FrameStack) { Kinds.Add(F.Kind); }
		return Kinds;
	}
	bool TestOnly_HasPendingChildResult() const
	{
		for (const FFlowFrame& F : FrameStack) { if (F.bHasChildResult) return true; }
		return false;
	}
	bool TestOnly_HasPendingContinuations() const { return HasPendingRootContinuation() || TurnResumeStep != EFlowTurnResumeStep::None; }
	bool TestOnly_PushDeathFinalizeForTerminalProbe(int32 DyingSeat, int32 KillerSeat, FString& OutError);
	bool TestOnly_PushLoseHpForTerminalProbe(int32 TargetSeat, FString& OutError);
	bool TestOnly_PushDelayedSettleForTerminalProbe(int32 OwnerSeat, FString& OutError);
	/** 仅下一次配装技能判定使用指定强制结果，记为强制测试，不进自然分母。 */
	void TestOnly_ForceNextLoadoutRoll(EHeroKillPermyriadForce Force) { NextLoadoutRollForce = Force; }
	void TestOnly_AddEffectiveSuitRule(const FHKEffectiveSuitRule& Rule) { EffectiveSuitRules.Add(Rule); }
#endif

	/** 统一来源多令牌封锁入口：对该来源附加封锁令牌，跨监听/权限/四象限同步生效。 */
	bool TryDisableSourceByToken(uint64 SourceInstanceId, const FString& Token, FString& OutError);

	/** 统一来源多令牌解封入口：移除指定封锁令牌，全部令牌清空后恢复生效。 */
	bool TryEnableSourceByToken(uint64 SourceInstanceId, const FString& Token, FString& OutError);

	/** 为指定席位原子装载或替换主辅印配装（失败时旧来源、世代、绑定、限次、提交序号与快照零副作用保持不变）。 */
	bool TryBindSeatSealLoadout(int32 OwnerSeat, const TArray<FHKSealSlotBinding>& Bindings, FString& OutError);

	/** 交换指定席位两个等价辅印槽位（仅变更槽位号，业务修正键与概率/结算序保持完全不变）。 */
	bool TrySwapSeatSupportSlots(int32 OwnerSeat, int32 SlotA, int32 SlotB, FString& OutError);

	/**
	 * 修改本席一个印槽（空印 ID 表示卸下，同印改等级沿用原技能实例与计次），失败时配装、来源与监听全部不变。
	 * 允许在请求挂起时调用：待确认的技能会在确认时按新配装重新解析，已锁定的技能不受影响。
	 */
	bool TrySetSeatLoadoutSlot(int32 Seat, const FHeroKillSealSlot& Slot, FHeroKillSealSlotError& OutSlotError);
	bool TrySetSeatLoadoutSlot(int32 Seat, const FHeroKillSealSlot& Slot, FString& OutError);

	/** 整席替换印槽，规则与单槽修改相同；失败时输出结构化槽位错误与冲突槽回指。 */
	bool TrySetSeatLoadoutSlots(int32 Seat, const TArray<FHeroKillSealSlot>& Slots, FHeroKillSealSlotError& OutSlotError);
	bool TrySetSeatLoadoutSlots(int32 Seat, const TArray<FHeroKillSealSlot>& Slots, FString& OutError);

	/** 按当前来源与指定事件目标生成本席辅印绑定诊断；TargetSeat 为 INDEX_NONE 表示没有事件目标。 */
	TArray<FHeroKillSealBindingDiagnostic> GetSeatLoadoutDiagnostics(int32 Seat, int32 TargetSeat = INDEX_NONE) const;

	/** 只读访问配装运行期。 */
	const FHKLoadoutRuntime& GetLoadoutRuntime() const { return LoadoutRuntime; }

	/** 按稳定业务键汇总指定席位宿主技能的四象限有效快照（确认期锁值）。 */
	FHKSealEffectiveSnapshot ResolveSeatSkillSnapshot(
		int32 OwnerSeat,
		const FString& SkillId,
		int32 BaseLimitPerTurn,
		int32 BaseCostDiscardCount,
		bool bIsMandatorySkill) const;

	/** 注册并绑定战斗运行期概率来源至 FHKSourceRegistry（支持封锁、失活、重装新世代与统一概率运行时调用）。 */
	bool TryRegisterCombatProbSource(
		const FHKProbSourceSpec& Spec,
		uint64& OutSourceInstanceId,
		uint32& OutGeneration,
		FString& OutError);

	/** 只读读取最近一次战斗内追加子效果实际执行列表与中止原因（供预算/阵亡截断对账）。 */
	const TArray<FString>& GetLastAppendedEffectsExecuted() const { return LastAppendedEffectsExecuted; }
	const FString& GetLastAppendedEffectsStopReason() const { return LastAppendedEffectsStopReason; }

	/** 纯值派生指定席位对某原始花色的有效花色（结合 EffectiveSuitRules 与席位光环，不改原牌面）。 */
	EHeroKillCardSuit ResolveEffectiveSuitForSeat(EHeroKillCardSuit RawSuit, int32 Seat) const;

	/** 只读/可变访问 M5 统一概率与漏斗运行期。 */
	const FHKProbabilityRuntime& GetProbabilityRuntime() const { return ProbRuntime; }
	FHKProbabilityRuntime& GetMutableProbabilityRuntime() { return ProbRuntime; }

	/** 只读/可变访问 M5 主辅印四象限联动运行期。 */
	const FHKSealLinkageRuntime& GetSealLinkage() const { return SealLinkage; }
	FHKSealLinkageRuntime& GetMutableSealLinkage() { return SealLinkage; }

	/** 只读/可变访问三路隔离随机管理器。 */
	const FHeroKillBattleRng& GetBattleRng() const { return Rng; }
	FHeroKillBattleRng& GetMutableBattleRng() { return Rng; }

private:
	/** 回合阶段显式续点枚举（保证任一阶段/摸牌/轮末窗口挂起后均可无损按序恢复）。 */
	enum class EFlowTurnResumeStep : uint8
	{
		None = 0,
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
	enum class EFlowPeachResumeStep : uint8
	{
		None = 0,
		AfterPayment,
		AfterRecover
	};

	/** 主动判定摸牌同根续点枚举（先结算支付子树，再执行判定与摸牌子树，最后唯一收尾）。 */
	enum class EFlowJudgmentDrawResumeStep : uint8
	{
		None = 0,
		AfterPayment,
		AfterJudgment
	};

	/** 帧栈单帧轻量头（按类型索引独立池槽并校验世代号）。 */
	struct FFlowFrame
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

	struct FStrikeContext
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
		void FinishTarget(EHKStrikeTargetOutcome Result)
		{
			Targets[CurrentTargetIdx].Outcome = Result;
			++CurrentTargetIdx;
			AppendedEffectCursor = 0;
		}
		SIZE_T GetInnerAllocatedBytes() const { return Targets.GetAllocatedSize(); }
	};

	struct FDamageContext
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

	struct FDyingContext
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

	struct FDeathContext
	{
		bool bActive = false;
		int32 DyingSeat = INDEX_NONE;
		int32 KillerSeat = INDEX_NONE;
		bool bConfirmed = false;
	};

	struct FJudgmentContext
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

	struct FDelayedSettleContext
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

	struct FTrickContext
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

	struct FNullifyContext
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

	struct FSeqDiscardContext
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

	struct FWindowContext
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
		int32 LoadoutRollCount = 0;                 // 本窗已判定次数，使同一事实的多次机会各有独立判定键
		uint64 RunningLoadoutSourceId = 0ULL;       // 正在结算效果的来源，用于禁止重入
		SIZE_T GetInnerAllocatedBytes() const
		{
			SIZE_T Bytes = Projections.GetAllocatedSize() + FrozenCandidatesByProj.GetAllocatedSize() + TokenToInstanceId.GetAllocatedSize() + LoadoutQueue.GetAllocatedSize();
			for (const TArray<FHKCandidateEntry>& List : FrozenCandidatesByProj) { Bytes += List.GetAllocatedSize(); }
			return Bytes;
		}
	};

	struct FSpecialInterContext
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
		int32 GongxinHeldCardId = FHeroKillEntityCard::InvalidEntityCardId;
		bool bWaitingGongxinDamage = false;
		int32 AssignCursor = 0;
		TArray<int32> PendingDrawnIds;
		SIZE_T GetInnerAllocatedBytes() const { return PendingDrawnIds.GetAllocatedSize(); }
	};

	// 核心调度与工具方法（HKBattleFlowKernel.cpp）
	bool IsExternalMutationBlocked(FString& OutError) const;
	bool IsFrameAlive(int32 FrameIdx, uint64 ExpectedEventId) const;
	bool HasPushedChildAbove(int32 FrameIdx, uint64 ExpectedEventId) const;
	uint64 ComputeTopFrameProgressFingerprint() const;
	void ResetDiagnosticAndCommand(const FString& CommandStr, const TArray<FString>& Inputs);
	void AppendDiagnosticInput(const FString& StepInput);
	bool TryReserveBudgetSlots(int32 Slots, const FString& SourceTag, FString& OutError);
	void ReleaseReservedBudgetSlots(int32 Slots);
	void ConsumeReservedBudgetSlots(int32 Slots);
	bool TryReserveAndConsumeBudget(int32 Slots, const FString& SourceTag, FString& OutError);
	bool CanSeatPayDiscardCost(int32 Seat, int32 RequiredCount = 1) const;
	int32 GetEffectiveListenerCostCount(const FHKFlowListenerSpec& Spec, const FHKSourceInstance& Inst, const FHKAtomicFactRecord& Fact) const;
	/** 强制监听的有效选牌费用大于 0 时返回 true 并给出原因；收集、重验与执行共用这一处判断。 */
	bool IsMandatoryListenerBlockedByCost(const FHKFlowListenerSpec& Spec, const FHKSourceInstance& Inst, const FHKAtomicFactRecord& Fact, FString& OutReason) const;
	void LogIsolatedListener(const FHKSourceInstance& Inst, const FHKAtomicFactRecord& Fact, const FString& Reason);
	void LogIsolatedCandidate(const FHKCandidateEntry& Entry, const FHKAtomicFactRecord& Fact, const FString& Reason);
	/** 单一锚点与额度重验函数：核对席位/锚点键/实例号/世代、封锁与额度，出队/确认/费用后恢复共用。 */
	bool RevalidateListenerAnchorAndQuota(const FHKCandidateEntry& Entry, const FHKAtomicFactRecord& Fact, const FHKEffectiveSkill* LockedOverride, bool bCheckMandatoryAndCost, bool& bOutTransientShortage, FString& OutReason) const;
	bool IsListenerCandidateCurrentlyExecutable(const FHKCandidateEntry& Entry, const FHKAtomicFactRecord& Fact, bool& bOutTransientShortage, FString& OutReason) const;
	bool HasAnyListenerForMoment(EHKAtomicMoment Moment) const;
	bool HasAnyListenerForAnyMoment(const TArray<EHKAtomicMoment>& Moments) const;
	bool HasAnyExecutableListenerForProjections(const TArray<FHKAtomicFactRecord>& Projections) const;
	void CollectFilteredCandidatesForFact(const FHKAtomicFactRecord& Fact, TArray<FHKCandidateEntry>& OutFiltered, TArray<TPair<uint64, FString>>* OutIsolated = nullptr) const;
	bool PreviewCardMoveNeedsWindow(const FHKCardMoveWriteInput& Input, bool bPushWindow, bool& bOutNeedsWindow, FString& OutError) const;
	bool PreviewDrawNeedsWindow(const FHKDrawWriteInput& Input, bool bPushWindow, bool& bOutNeedsWindow, FString& OutError) const;
	bool HasPendingRootContinuation() const
	{
		return bPendingActiveSkillDraw
			|| PendingActiveSkillAppendedCursor < PendingActiveSkillSnap.OrderedAppendedEffectIds.Num()
			|| PeachResumeStep != EFlowPeachResumeStep::None
			|| JudgmentDrawResumeStep != EFlowJudgmentDrawResumeStep::None;
	}
	bool BeginStrikeInternal(const FHKStrikeActionInput& Input, bool bInternalCall, uint64& OutRootEventId, FString& OutError,
		FTrickContext* PendingCollateral = nullptr, uint64 TrustedOpportunitySeq = 0ULL, bool bSkipAuthQuotaCheck = false);
	bool ValidateStrikePrecheck(const FHKStrikeActionInput& Input, bool bInternalCall, bool bAllowCollateralOpenReq,
		uint64 TrustedOpportunitySeq, bool bSkipAuthQuotaCheck, FString& OutStrikeDefKey, uint64& OutMatchedAuthId,
		FHKSeatActionModifiers& OutMods, FString& OutError) const;
	bool BeginTrickInternal(const FHKTrickActionInput& Input, bool bInternalCall, uint64& OutRootEventId, FString& OutError);
	bool BeginSpecialInteractionInternal(const FHKSpecialInteractionInput& Input, bool bInternalCall, uint64& OutRootEventId, FString& OutError);
	void ExpireSpecialInteractionOpportunities();
	static bool HasExplicitSourceFields(const FHKFlowDecisionSubmission& Sub, bool bIgnoreActionKey = false);
	/** 统一决策提交策略门禁：按请求种类写前校验转化标志、特化标志与来源字段一致性。 */
	static bool ValidateDecisionSubmissionPolicy(const FHKFlowDecisionSubmission& Sub, FString& OutError);
	/** 统一装备监听生命周期同步：装备入槽自动绑定监听与新世代，离槽/替换注销旧实例。 */
	void SyncEquipmentListenersForCardMove(const FHKCardMoveWriteInput& Input);
	/** 统一授权底牌约束校验（数量上下限、装备区许可、有效花色与颜色），供主动转化与响应收集共用。 */
	bool ValidateAuthorizedBackingCardConstraints(
		int32 Seat,
		uint64 MatchedAuthSourceId,
		const TArray<const FHeroKillEntityCard*>& BackingCards,
		FString& OutError) const;
	/** 统一响应底牌收集与授权预检：禁双报、原生仅收单实体牌，授权转化支持单/多底牌整批原子校验。 */
	bool TryCollectAuthorizedResponseBackingCards(
		int32 Seat,
		const FHKFlowDecisionSubmission& Sub,
		EHKCardRole RequiredRole,
		EHKSourceAuthPurpose Purpose,
		const FString& EffectiveCardId,
		bool bAllowEquipmentOnConvert,
		TArray<const FHeroKillEntityCard*>& OutCards,
		uint64& OutMatchedAuthId,
		FString& OutError,
		uint64 ExplicitOpportunitySeq = 0ULL,
		const TArray<FString>* OptionalNativeWhitelist = nullptr) const;
	bool TryResolveDelayedCardDefinition(const FString& CardId, bool& bOutIsThunder) const;
	bool BeginDamageInternal(const FHKDamageInput& Input, bool bInternalCall, uint64& OutRootEventId, FString& OutError);
	bool LoseHpInternal(int32 TargetSeat, int32 Amount, const FString& ReasonTag, bool bInternalCall, FString& OutError);
	bool BeginJudgmentInternal(const FHKJudgmentInput& Input, bool bInternalCall, uint64& OutRootEventId, FString& OutError);
	bool BeginDelayedJudgmentPhaseInternal(int32 OwnerSeat, bool bInternalCall, uint64& OutRootEventId, FString& OutError);
	bool ExecuteRecoverHpInCurrentRoot(int32 TargetSeat, int32 Amount, const FString& ReasonTag, uint64 ParentEventId, int32& OutActualRecovered, FString& OutError);
	bool BeginFreshRootScope(const FString& CommandStr, const TArray<FString>& Inputs, bool bChargeInitialRootBudget, FString& OutError, bool bMarkTurnLifecycle = false);
	void PumpTurnLifecycle();
	void FinishInterruptedTurnIfIdle();
	void RotateToNextAliveTurnOwner();
	void ClearMenShenBindingsForSeat(int32 Seat);
	void CleanupDeadSeatFromRound(int32 DeadSeat);
	void ClearAllPendingContinuations();
	void SealFault(EHKFaultCode Code, const FString& LastSource, const FString& Reason);
	bool PushFrame(EHKFlowFrameKind Kind, uint64 ParentEventId, int32 PoolIdx, uint32 PoolGen, bool bChargeBudget, uint64& OutEventId, FString& OutError, bool bUseReservedSlot = false, bool bUseCurrentRootAsEventId = false);
	void ReleasePoolSlot(EHKFlowFrameKind Kind, int32 PoolIdx, uint32 PoolGen);
	void AbortAllFramesForTerminal(EHKBattleOutcome NewOutcome);
	bool CheckAndTriggerImmediateTerminal();
	void OpenFlowRequest(uint64 SourceEventId, int32 ResponderSeat, EHKFlowRequestKind FlowKind, bool bCanDecline, const FString& PromptKey, TArray<FHKRequestOption> Options);
	bool PublishAndPushWindow(
		const TArray<FHKAtomicFactRecord>& Projections,
		uint64 ParentEventId,
		bool bChargeBudget,
		FString& OutError,
		bool bUseReservedSlot = false,
		const TArray<TArray<FHKCandidateEntry>>* FrozenCandidates = nullptr);
	bool PublishSingleFact(
		EHKAtomicMoment Moment,
		EHKUnitKind UnitKind,
		uint64 UnitIndex,
		const FHKFactParticipants& Participants,
		int32 Amount,
		const FString& ReasonTag,
		uint64 FactParentEventId,
		uint64 ExplicitEventId,
		uint64 ExplicitDamageId,
		bool bPushWindow,
		bool bChargeBudget,
		FString& OutError,
		bool bUseReservedSlot = false,
		uint64 ExplicitWindowParentEventId = 0ULL);
	bool RecycleSettlementCardsForEvent(uint64 OwnerEventId, int32 ActorSeat, FString& OutError, bool bPushWindow = true);
	bool CommitCardMove(FHKCardMoveWriteInput Input, bool bPushWindow, FHKCardMoveWriteResult& OutResult, FString& OutError, bool bUsePreReservedSlot = false);
	bool CommitDrawCards(FHKDrawWriteInput Input, bool bPushWindow, FHKCardMoveWriteResult& OutResult, FString& OutError);
	EHKCardRole ResolveNativeCardRole(const FString& CardId) const;
	bool ValidateSourceAuthorization(
		int32 Seat,
		const FString& SourceKey,
		uint64 SourceInstanceId,
		uint32 SourceGeneration,
		EHKSourceAuthPurpose Purpose,
		EHKCardRole RequiredRole,
		const FString& EffectiveCardId,
		bool bIsZeroBacking,
		uint64 CurrentOpportunitySeq,
		uint64* OutMatchedInstanceId = nullptr,
		bool bCheckQuota = true) const;
	void ConsumeSourceAuthorization(uint64 SourceInstanceId, bool bQuotaHandledByListener = false);
	bool IsConvertSourceAuthorizedForRole(int32 Seat, const FString& SourceKey, EHKCardRole RequiredRole, EHKSourceAuthPurpose Purpose = EHKSourceAuthPurpose::None, uint64 SourceInstanceId = 0ULL, uint32 SourceGeneration = 0U, const FString& EffectiveCardId = TEXT(""), uint64* OutMatchedInstanceId = nullptr, uint64 ExplicitOpportunitySeq = 0ULL) const;
	bool IsCardAuthorizedForRole(int32 Seat, const FHeroKillEntityCard& Card, EHKCardRole RequiredRole, const FString& SourceKey, bool bUseVirtualConvert, EHKSourceAuthPurpose Purpose = EHKSourceAuthPurpose::None, uint64 SourceInstanceId = 0ULL, uint32 SourceGeneration = 0U, const FString& EffectiveCardId = TEXT(""), uint64* OutMatchedInstanceId = nullptr, uint64 ExplicitOpportunitySeq = 0ULL) const;
	static bool IsSupportedListenerAction(EHKFlowListenerAction Action, bool bAllowTestConfirmOnly, FString& OutError);
	/** 监听注册统一校验：动作受支持，且伤害修正只能订阅 H02。 */
	static bool ValidateListenerSpec(const FHKFlowListenerSpec& Spec, bool bAllowTestConfirmOnly, FString& OutError);
	int32 ComputeDuelRequiredSlash(int32 OpponentSeat) const;
	bool CanSeatLvZhiPoisonKill(int32 ResponderSeat, int32 DyingSeat) const;
	bool CanSeatNormalRescue(int32 ResponderSeat, int32 DyingSeat) const;
	int32 GetSeatOffsetOrder(int32 StartSeat, int32 Offset) const;
	bool IsSeatAlive(int32 Seat) const;
	FHKSeatCombatProfile GetProfile(int32 Seat) const;

	// 各子系统帧步进与决策处理（按帧索引访问，禁止跨扩容持有栈或池元素引用）
	EHKStepOutcome StepStrikeFrame(int32 FrameIdx);
	bool HandleStrikeDecision(int32 FrameIdx, const FHKFlowDecisionSubmission& Sub, FString& OutError);
	void LockStrikeTargetSnapshots(FStrikeContext& Ctx);
	void EvaluateStrikeTargetDefenseMarks(FStrikeContext& Ctx, FHKStrikeTargetItem& Item);

	EHKStepOutcome StepDamageFrame(int32 FrameIdx);
	/** 把修正量加到 H02 事实所属、尚未扣血的那笔伤害上；找不到对应伤害帧返回 false。 */
	bool ApplyPendingDamageDelta(const FHKAtomicFactRecord& Fact, int32 Delta, const FString& SkillId);
	bool HandleDamageDecision(int32 FrameIdx, const FHKFlowDecisionSubmission& Sub, FString& OutError);
	EHKStepOutcome StepDyingFrame(int32 FrameIdx);
	bool HandleDyingDecision(int32 FrameIdx, const FHKFlowDecisionSubmission& Sub, FString& OutError);
	EHKStepOutcome StepDeathFrame(int32 FrameIdx);

	EHKStepOutcome StepJudgmentFrame(int32 FrameIdx);
	bool HandleJudgmentDecision(int32 FrameIdx, const FHKFlowDecisionSubmission& Sub, FString& OutError);
	bool PublishDelayedMoment(const FDelayedSettleContext& Ctx, EHKAtomicMoment Moment, uint64 FrameEvent, uint64 ItemEvent);
	bool PassThunder(FDelayedSettleContext& Ctx, uint64 EventId);
	EHKStepOutcome StepDelayedSettleFrame(int32 FrameIdx);

	bool IsInAttackRange(int32 Holder, int32 Victim, const TSet<int32>& Excluded) const;
	bool IsCollateralStillValid(const FTrickContext& Ctx) const;
	bool FinishCollateral(FTrickContext& Ctx, int32 FrameIdx, bool bYield, FString& OutError);
	EHKStepOutcome StepTrickFrame(int32 FrameIdx);
	bool HandleTrickDecision(int32 FrameIdx, const FHKFlowDecisionSubmission& Sub, FString& OutError);
	EHKStepOutcome StepNullifyFrame(int32 FrameIdx);
	bool HandleNullifyDecision(int32 FrameIdx, const FHKFlowDecisionSubmission& Sub, FString& OutError);

	EHKStepOutcome StepSeqDiscardFrame(int32 FrameIdx);
	bool HandleSeqDiscardDecision(int32 FrameIdx, const FHKFlowDecisionSubmission& Sub, FString& OutError);
	EHKStepOutcome StepWindowFrame(int32 FrameIdx);
	bool HandleWindowDecision(int32 FrameIdx, const FHKFlowDecisionSubmission& Sub, FString& OutError);
	bool ExecuteWindowListenerAction(const FHKCandidateEntry& Cand, const FHKFlowListenerSpec& Spec, const FHKAtomicFactRecord& Fact, uint64 WindowEventId);
	static uint64 ResolveSettlementOwnerEventId(const FHKAtomicFactRecord& Fact);

	bool CanStartPindian(const FHKSpecialInteractionInput& Input) const;
	EHKStepOutcome StepSpecialInterFrame(int32 FrameIdx);
	bool HandleSpecialInterDecision(int32 FrameIdx, const FHKFlowDecisionSubmission& Sub, FString& OutError);

	// 多来源四象限与统一概率运行期战斗接入助手（实现于 HKBattleFlowSealsAndProb.cpp 与 HKBattleFlowQuotaAndModifiers.cpp）
	bool InitializeStartSealsAndProb(
		const FHKBattleFlowStartConfig& Config,
		int32 LocalSeatCount,
		FHKSourceRegistry& LocalRegistry,
		const FHKLoadoutRuntime& LocalLoadout,
		const TMap<uint64, FHKFlowListenerSpec>& LocalListeners,
		uint64& InOutLocalCommitSeq,
		FHKSealLinkageRuntime& OutLocalSealLinkage,
		TArray<FHKProbSourceSpec>& OutLocalProbSources,
		FString& OutError) const;
	bool PrepareOpeningStateAndFacts(
		const FHKBattleFlowStartConfig& Config,
		const TArray<FHeroKillPlayerState>& LocalPlayers,
		FHeroKillCardZoneManager& LocalZones,
		FHKSourceRegistry& LocalRegistry,
		uint64& InOutLocalCommitSeq,
		uint64& InOutLocalNextFactId,
		TMap<FString, FHKActiveSkillSpec>& OutActiveSkills,
		TMap<FString, uint64>& OutActiveSkillSourceIds,
		TArray<FHKAtomicFactRecord>& OutOpeningFacts,
		FString& OutError) const;
	bool TryBindAndValidateProbSource(
		const FHKProbSourceSpec& Spec,
		int32 LocalSeatCount,
		FHKSourceRegistry& TargetRegistry,
		const FHKLoadoutRuntime& TargetLoadout,
		const FHKSealLinkageRuntime& TargetSealLinkage,
		const TMap<uint64, FHKFlowListenerSpec>& TargetListeners,
		FHKLoadoutRuntime::FIsSeatAlive IsAlive,
		uint64& InOutCommitSeq,
		const TArray<FHKProbSourceSpec>& ExistingSources,
		FHKProbSourceSpec& OutBound,
		FString& OutError) const;
	static FHKSourceQuotaPolicy ResolveSourceQuotaPolicyWithState(
		const FHKSourceInstance& Inst,
		const FHKSourceRegistry& TargetRegistry,
		const FHKLoadoutRuntime& TargetLoadout,
		const FHKSealLinkageRuntime& TargetSealLinkage,
		const TMap<uint64, FHKFlowListenerSpec>& TargetListeners,
		FHKLoadoutRuntime::FIsSeatAlive IsAlive,
		const FHKEffectiveSkill* LockedOverride = nullptr,
		int32 TargetSeat = INDEX_NONE);
	FHKSourceQuotaPolicy ResolveSourceQuotaPolicy(
		const FHKSourceInstance& Inst,
		const FHKEffectiveSkill* LockedOverride = nullptr,
		int32 TargetSeat = INDEX_NONE) const;
	static bool HasAvailableQuotaForPolicy(const FHKSourceInstance& Inst, const FHKSourceQuotaPolicy& Policy, int32 PendingReservedCount = 0);
	bool HasAvailableQuotaWithSeals(const FHKSourceInstance& Inst, const FHKEffectiveSkill* LockedOverride = nullptr, int32 TargetSeat = INDEX_NONE) const;
	/** 按唯一额度仲裁层核验来源在位、世代、封锁与有效额度并立即实扣一次；失败返回 false 且零写入。 */
	bool TryConsumeSourceQuotaUnified(
		uint64 SourceInstanceId,
		uint32 SourceGeneration,
		FString& OutError,
		const FHKEffectiveSkill* LockedOverride = nullptr,
		int32 TargetSeat = INDEX_NONE,
		bool bAllowHistoricalSnapshot = false);
	EHKProbQuotaLockResult TryLockProbQuotaBeforeRoll(
		const FHKProbSourceSpec& Spec,
		const FHKEffectiveSkill* LockedOverride = nullptr,
		int32 TargetSeat = INDEX_NONE);
	bool FinalizeProbQuotaAfterRoll(
		const FHKProbSourceSpec& Spec,
		bool bSuccess,
		FString& OutError,
		const FHKEffectiveSkill* LockedOverride = nullptr,
		int32 TargetSeat = INDEX_NONE);
	/** 统一支付后动作修正视图：为出杀、锦囊、主动技能与转化授权提供一致的距离、目标数与限次修正。 */
	FHKSeatActionModifiers ResolveSeatActionModifiers(
		int32 ActorSeat,
		const FString& ActionSkillKey,
		uint64 SourceInstanceId,
		int32 TargetSeat,
		const TSet<int32>& ExcludedCardIds) const;
	void CollectActiveProbSourcesForHooks(
		const TArray<EHKProbHookKind>& Hooks,
		int32 AttackerSeat,
		int32 DefenderSeat,
		TArray<FHKProbSourceSpec>& OutSources) const;
	bool EvaluateCombatProbBatchWithQuota(
		const TArray<FHKProbSourceSpec>& BatchSources,
		const FHKProbOpportunityContext& ProbCtx,
		const TCHAR* FaultTag,
		TArray<FHKProbJudgmentRecord>& OutNewRecs);
	bool EvaluateCombatStrikeDefenseProb(FStrikeContext& Ctx, FHKStrikeTargetItem& Item, uint64 StrikeEventId);
	bool EvaluateCombatStrikeEmpowerProb(FStrikeContext& Ctx, FHKStrikeTargetItem& Item, uint64 StrikeEventId, int32& OutEmpowerBonus);
	bool EvaluateCombatPostDamageProb(int32 FrameIdx, int32 PoolIdx, uint32 PoolGen, uint64 DamageEventId, bool& bOutPushedChild);
	bool EvaluateCombatGroupTrickProb(FTrickContext& Ctx, uint64 TrickEventId);
	bool ExecuteNextAppendedSubEffectInBattle(
		const FHKSealEffectiveSnapshot& Snap,
		int32& InOutCursor,
		int32 ActorSeat,
		int32 TargetSeat,
		uint64 ParentEventId,
		bool& bOutPushedChild,
		FString& OutStopReason);
	bool HasAnyNullifyAuthSource(int32 Seat) const;

	// 配装技能装配、确认锁定与效果队列（实现于 HKLoadoutFlow.cpp 与 HKActiveSkillFlow.cpp）
	bool InitializeStartLoadouts(
		const FHKBattleFlowStartConfig& Config,
		FHKSourceRegistry& LocalRegistry,
		uint64& InOutLocalCommitSeq,
		TMap<uint64, FHKFlowListenerSpec>& InOutListeners,
		FHKLoadoutRuntime& OutRuntime,
		FString& OutError) const;
	static bool SyncLoadoutListeners(const FHKLoadoutRuntime& Runtime, const FHKSourceRegistry& SourceRegistry, TMap<uint64, FHKFlowListenerSpec>& InOutListeners, FString& OutError);
	/** 解析配装技能对指定目标的有效定义，并核验在位、目标规则、条件、效果、额度；失败时给出原因且无副作用。 */
	bool EvaluateLoadoutSkill(const FHKSourceInstance& Inst, int32 TargetSeat, FHKEffectiveSkill& OutEffective, FString& OutReason) const;
	bool EvaluateLoadoutTrigger(const FHKSourceInstance& Inst, const FHKAtomicFactRecord& Fact, FHKEffectiveSkill& OutEffective, FString& OutReason) const;
	bool ValidateLoadoutCostCards(int32 Seat, const FHeroKillSkillDefinition& Def, const TArray<int32>& CardIds, FString& OutError) const;
	/** 非配装转化来源直接放行；配装转化要求底牌数等于有效费用，且不带追加效果。 */
	bool ValidateLoadoutConvert(const FHKSourceInstance& Inst, int32 BackingCount, FString& OutError) const;
	bool BeginLoadoutTrigger(const FHKCandidateEntry& Cand, const FHKAtomicFactRecord& Fact, uint64 WindowEventId);
	bool ExecuteLockedLoadoutSkill(uint64 WindowEventId);
	bool RunLoadoutEffects(uint64 WindowEventId);
	bool TryActivateLoadoutSkill(int32 ActorSeat, const FHKSourceInstance& Inst, const TArray<int32>& CostCardIds, int32 TargetSeat, FString& OutError);
	bool IsSecretHandRequestKind(EHKFlowRequestKind Kind) const;

	// 成员状态
	bool bStarted = false;
	uint64 BattleId = 0ULL;
	uint64 BattleSeed = 0ULL;
	int32 SeatCount = 2;
	int32 FirstActiveSeat = 0;
	int32 TurnOwnerSeat = 0;
	EHeroKillTurnPhase CurrentPhase = EHeroKillTurnPhase::Play;
	int32 BaseDrawPerTurn = 2;
	int32 MaxRounds = 100;
	int32 RoundNumber = 1;
	int32 CompletedRounds = 0;
	int32 TurnNumber = 1;
	int32 StrikesUsedThisTurn = 0;
	bool bCurrentTurnInterruptedByDeath = false;
	bool bInTurnLifecycleRoot = false;
	bool bAnyProgressThisRound = false;
	bool bPendingDrawReplaced = false;
	int32 PendingDrawModifierDelta = 0;
	EFlowTurnResumeStep TurnResumeStep = EFlowTurnResumeStep::None;
	EHeroKillTurnPhase PendingPhaseTarget = EHeroKillTurnPhase::Start;
	int32 PendingRoundStartSeat = INDEX_NONE;
	TArray<FHKFlowTurnStatus> ActiveTurnStatuses;
	// 每席同一阶段只跳一次，按排程顺序保留不同原因。
	TMap<int32, TMap<EHeroKillTurnPhase, TArray<FString>>> ScheduledSkipPhases;
	TSet<int32> ScheduledSkipFullTurns;
	TSet<int32> PendingSeatsThisRound;
	EHKBattleOutcome Outcome = EHKBattleOutcome::InProgress;

	uint64 NextEventId = 1ULL;
	uint64 NextFactId = 1ULL;
	uint64 NextBatchId = 1ULL;
	uint64 NextCommitSeq = 1ULL;
	uint64 NextRequestSeq = 1ULL;
	uint64 NextPrivateRequestSeq = 1000001ULL;
	uint64 NextDamageId = 1ULL;
	uint64 NextTargetItemId = 1ULL;
	uint64 NextOpaqueToken = 9001ULL;
	uint64 NextPrivateOpaqueToken = 10000001ULL;
	uint64 CurrentRootEventId = 0ULL;
	uint64 LastAttackEventId = 0ULL;
	EHKJudgmentOutcome LastJudgmentOutcome = EHKJudgmentOutcome::Unmatched;
	int32 LastPindianWinnerSeat = INDEX_NONE;
	bool bLastNullifyNegated = false;

	FHeroKillCardZoneManager Zones;
	FHeroKillBattleRng Rng;
	TArray<FHeroKillPlayerState> Players;
	FHKSourceRegistry Registry;
	TMap<FString, FHKCardEquipRuleInfo> EquipRulesByCardId;
	TMap<FString, FHKCardEffectParamOverride> CardEffectParamsByCardId;
	TMap<FString, FHKActiveSkillSpec> ActiveSkillsByKey;
	TMap<FString, uint64> ActiveSkillSourceIdsByKey;
	bool bPendingActiveSkillDraw = false;
	int32 PendingActiveSkillActor = INDEX_NONE;
	int32 PendingActiveSkillTarget = INDEX_NONE;
	int32 PendingActiveSkillDrawCount = 0;
	FString PendingActiveSkillId;
	EFlowPeachResumeStep PeachResumeStep = EFlowPeachResumeStep::None;
	int32 PendingPeachActorSeat = INDEX_NONE;
	int32 PendingPeachHealAmount = 0;
	uint64 PendingPeachUseEventId = 0ULL;
	FString PendingPeachReasonTag;
	EFlowJudgmentDrawResumeStep JudgmentDrawResumeStep = EFlowJudgmentDrawResumeStep::None;
	int32 PendingJudgmentDrawActorSeat = INDEX_NONE;
	int32 PendingJudgmentDrawCount = 0;
	uint64 PendingJudgmentDrawUseEventId = 0ULL;
	FString PendingJudgmentDrawReasonTag;
	TMap<int32, FHKSeatCombatProfile> SeatProfiles;
	TMap<uint64, FHKFlowListenerSpec> ListenersBySourceId;
	TMap<FString, TArray<FHKFlowListenerSpec>> EquipListenersByCardId;
	TMap<int32, TArray<uint64>> EquipBoundSourceIdsByEntityId;
	TArray<FHKEffectiveSuitRule> EffectiveSuitRules;
	FHKProbabilityRuntime ProbRuntime;
	FHKSealLinkageRuntime SealLinkage;
	FHKLoadoutRuntime LoadoutRuntime;
	EHeroKillPermyriadForce NextLoadoutRollForce = EHeroKillPermyriadForce::None;
	TMap<uint64, int32> PendingOnSuccessQuotaReservations; // 按成功计次来源在抽样前的逻辑预占数
	TArray<FHKProbSourceSpec> RegisteredProbSources;
	TArray<FString> LastAppendedEffectsExecuted;
	FString LastAppendedEffectsStopReason;
	FHKSealEffectiveSnapshot PendingActiveSkillSnap;
	int32 PendingActiveSkillAppendedCursor = 0;
	TArray<FHKSpecialDepEdge> SpecialDependencies;
	TMap<FString, int32> SpecialDepOrderBySkillId;
	TMap<int32, uint64> EquipEntityToSourceId;
	TMap<int32, FHKDelayedCardBinding> DelayedBindings;
	TMap<int32, int32> SpecialDeathTransferTargetBySeat;
	TMap<FHKOpportunityKey, EHKOpportunityStatus> GlobalOpportunityStates;
	TArray<int32> ActiveHarvestPool;

	TArray<FFlowFrame> FrameStack;
	THKFrameContextPool<FStrikeContext> StrikePool;
	THKFrameContextPool<FDamageContext> DamagePool;
	THKFrameContextPool<FDyingContext> DyingPool;
	THKFrameContextPool<FDeathContext> DeathPool;
	THKFrameContextPool<FJudgmentContext> JudgmentPool;
	THKFrameContextPool<FDelayedSettleContext> DelayedPool;
	THKFrameContextPool<FTrickContext> TrickPool;
	THKFrameContextPool<FNullifyContext> NullifyPool;
	THKFrameContextPool<FSeqDiscardContext> SeqDiscardPool;
	THKFrameContextPool<FWindowContext> WindowPool;
	THKFrameContextPool<FSpecialInterContext> SpecialInterPool;

	FHKDecisionRequest OpenRequest;
	EHKFlowRequestKind OpenFlowRequestKind = EHKFlowRequestKind::None;
	FHKBudgetState Budget;
	FHKFlowDiagnostic Diagnostic;
	TArray<FHKAtomicFactRecord> PublishedFacts;
	TArray<FString> ExecutionLog;
};
