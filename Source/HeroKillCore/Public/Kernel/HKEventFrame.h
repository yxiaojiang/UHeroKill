// 版权与工程归属：HeroKill
// 职责：定义新战斗内核强类型事件帧、七态单步结果、唯一请求与应答、观察者零泄密视图、规范轨迹与 256 根预算/故障诊断值类型。
// 依赖：仅依赖 UE Core 与既有底座头文件（HeroKillRuntimeCards.h）。零 UObject、零浮点、零 I/O。
// 生命周期边界：纯 C++ 值类型，归属单局 FHKCombatKernel 实例，随对局创建与销毁。

#pragma once

#include "CoreMinimal.h"
#include "Cards/HeroKillRuntimeCards.h"

/**
 * 新内核强类型事件帧种类。
 * 职责：唯一标识帧栈上每个活动帧的业务职责，彻底消除无类型 Generic 与旁栈猜测。
 */
enum class EHKFrameKind : uint8
{
	None = 0,
	AttackStrike,
	BatchDiscard,
	SequentialDiscard,
	AfterWindow,
	InheritAndHeal,
	Damage,
	Dying,
	SettlementCleanup,
	LoopBudgetTest,
	FaultNoProgressProbe
};

/**
 * 单步推进七态返回值（唯一外层推进循环契约）。
 * 职责：每个栈顶帧单步推进只能明确返回七态之一，杜绝隐式递归与嵌套猜测。
 */
enum class EHKStepOutcome : uint8
{
	/** 本帧游标或内部阶段已发生实质前进。 */
	Progressed = 0,

	/** 已压入子帧并保存父续点，下一拍只推进子帧。 */
	PushedChild,

	/** 已签发全局唯一开放请求，立即挂起返回外部。 */
	WaitingInput,

	/** 本帧正常完成，进入 ExitClean 后弹栈并向父帧交付一次子结果。 */
	Completed,

	/** 本帧按非终局规则中止，先完成合法非终局底牌收尾，再内部释放并通知父帧。 */
	Aborted,

	/** 触发终局（如真人阵亡或任一阵营全灭），冻结胜负并逆序全栈无副作用 AbortClean。 */
	Terminal,

	/** 发生不可恢复故障（如预算耗尽或原地停滞），安全封口并保留完整因果诊断。 */
	Faulted
};

/**
 * 对局终局与运行态枚举。
 */
enum class EHKBattleOutcome : uint8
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
 * 全局唯一开放请求种类。
 */
enum class EHKRequestKind : uint8
{
	None = 0,
	BeforeReplaceConfirm,
	SelectTargetCard,
	SkillConfirm,
	SkillOrderChoice,
	SkillPayment,
	DyingRescue
};

/**
 * 原子时刻枚举（M1 最小试点覆盖集）。
 */
enum class EHKTriggerMoment : uint8
{
	None = 0,
	BeforeAttackHitDamage,
	CardsMoved,
	HandEmpty,
	AfterDamage,
	AfterRecover,
	LoopFact
};

/**
 * 故障原因分类（严格区分预算超限与逻辑停滞，绝不伪装平局）。
 */
enum class EHKFaultCode : uint8
{
	None = 0,
	BudgetExceeded,
	NoProgressStall,
	InvalidFrameState,
	InternalWriteFailure
};

/**
 * 子帧返回父帧的一次性结果载荷。
 * 职责：携带子事件号与结果标志，父帧校验归属并消费一次后立即清零。
 */
struct HEROKILLCORE_API FHKChildResult
{
	bool bValid = false;
	uint64 ChildEventId = 0ULL;
	EHKFrameKind ChildKind = EHKFrameKind::None;
	bool bSucceeded = false;
	bool bAborted = false;
	int32 NumericValue = 0;

	void Reset()
	{
		bValid = false;
		ChildEventId = 0ULL;
		ChildKind = EHKFrameKind::None;
		bSucceeded = false;
		bAborted = false;
		NumericValue = 0;
	}
};

/**
 * 事件帧栈上的轻量值类型帧头。
 * 职责：保存根/父/自身事件号、类型、池句柄、游标与清理标志，不含大对象或指针。
 */
struct HEROKILLCORE_API FHKEventFrame
{
	uint64 RootEventId = 0ULL;
	uint64 ParentEventId = 0ULL;
	uint64 EventId = 0ULL;
	uint64 ExpectedChildEventId = 0ULL;
	EHKFrameKind Kind = EHKFrameKind::None;
	int32 ContextPoolIndex = INDEX_NONE;
	uint32 ContextGeneration = 0U;
	uint16 Step = 0U;
	bool bExitCleaned = false;
	bool bAbortCleaned = false;
	FHKChildResult PendingChildResult;
};

/**
 * 请求候选项（使用不透明令牌隔离盲选底层实体 ID）。
 */
struct HEROKILLCORE_API FHKRequestOption
{
	/** 不透明令牌（每次重开请求全量重签，跨序号或旧令牌均拒绝）。 */
	uint64 OpaqueToken = 0ULL;

	/** 供规则层或展示层识别的公开标签（暗牌不含实体 ID）。 */
	FString PublicLabel;

	/** 该候选牌所在区域（仅选牌请求有效）。 */
	EHeroKillCardZone Zone = EHeroKillCardZone::Hand;

	/** 是否为公开可见牌（手牌为 false，装备/判定区为 true）。 */
	bool bPublicCard = false;

	/** 仅在 bPublicCard 为 true 时公开的实体牌 ID；暗牌对外投影恒为 InvalidEntityCardId。 */
	int32 PublicEntityCardId = FHeroKillEntityCard::InvalidEntityCardId;

	/** 供选序请求使用的技能定义标识（不含实体暗牌信息）。 */
	FString OptionKey;
};

/**
 * 全局唯一开放交互请求。
 * 职责：携带完整身份五元组与全套不透明令牌，保证任意时刻全局至多存在一笔可答请求。
 */
struct HEROKILLCORE_API FHKDecisionRequest
{
	bool bOpen = false;
	uint64 BattleId = 0ULL;
	uint64 RequestSeq = 0ULL;
	int32 ResponderSeat = INDEX_NONE;
	uint64 SourceEventId = 0ULL;
	EHKFrameKind SourceFrameKind = EHKFrameKind::None;
	EHKRequestKind Kind = EHKRequestKind::None;
	bool bCanDecline = true;
	FString PromptKey;
	TArray<FHKRequestOption> Options;

	void Reset()
	{
		bOpen = false;
		BattleId = 0ULL;
		RequestSeq = 0ULL;
		ResponderSeat = INDEX_NONE;
		SourceEventId = 0ULL;
		SourceFrameKind = EHKFrameKind::None;
		Kind = EHKRequestKind::None;
		bCanDecline = true;
		PromptKey.Reset();
		Options.Reset();
	}
};

/**
 * 外部提交至 SubmitDecision 的统一应答载荷。
 */
struct HEROKILLCORE_API FHKDecisionSubmission
{
	uint64 BattleId = 0ULL;
	uint64 RequestSeq = 0ULL;
	int32 ResponderSeat = INDEX_NONE;
	EHKRequestKind Kind = EHKRequestKind::None;

	/** true 表示确认/选择指定令牌；false 表示放弃或取消。 */
	bool bAccept = false;

	/** 支付阶段取消标记（仅 SkillPayment 有效，触发 B65/B71/B72 关闭本席本机会剩余可选）。 */
	bool bCancelPayment = false;

	/** 所选候选项的不透明令牌（选牌/选序时必填）。 */
	uint64 ChosenToken = 0ULL;
};

/**
 * 观察者零泄密裁剪视图（真人 UI 与 AI 共用）。
 * 职责：仅向指定观察席暴露其有权看见的牌区与请求，非应答席不可见他人暗牌与盲选底层实体 ID。
 */
struct HEROKILLCORE_API FHKObserverView
{
	int32 ViewerSeat = INDEX_NONE;
	EHKBattleOutcome Outcome = EHKBattleOutcome::InProgress;
	bool bHasOpenRequest = false;
	int32 OpenRequestResponderSeat = INDEX_NONE;
	EHKRequestKind OpenRequestKind = EHKRequestKind::None;
	uint64 OpenRequestSeq = 0ULL;

	/** 仅当 ViewerSeat == OpenRequestResponderSeat 时填充完整请求；否则为空。 */
	FHKDecisionRequest VisibleRequest;

	/** 各座位手牌数量（公开信息）。 */
	TArray<int32> HandCountsBySeat;

	/** 仅填充观察者本人可见的手牌实体 ID；他人暗手牌不在此暴露。 */
	TArray<int32> ViewerHandEntityIds;

	/** 按座位公开的装备区与判定区实体 ID。 */
	TArray<TArray<int32>> PublicEquipIdsBySeat;
	TArray<TArray<int32>> PublicJudgmentIdsBySeat;

	/** 暗拼点共同揭示后的两张实体牌 ID（揭示前为空；揭示后对全席公开）。 */
	TArray<int32> RevealedPindianCardIds;

	/** 攻心揭示后的暂存实体牌 ID（揭示前为 InvalidEntityCardId；揭示后对全席公开）。 */
	int32 RevealedGongxinCardId = FHeroKillEntityCard::InvalidEntityCardId;

	/** 五谷丰登当前公开亮牌池实体 ID（亮牌期间对全席逐席公开）。 */
	TArray<int32> PublicHarvestPoolCardIds;

	/** 面向观察者的脱敏战报（不含他席暗牌实体 ID）。 */
	TArray<FString> VisibleLogs;
};

/**
 * 规范化稳定字段轨迹项（剔除内存地址与非业务容器顺序，用于确定性回放与换槽语义对比）。
 */
struct HEROKILLCORE_API FHKTraceEntry
{
	uint64 Seq = 0ULL;
	uint64 RootEventId = 0ULL;
	uint64 ParentEventId = 0ULL;
	uint64 EventId = 0ULL;
	FString Tag;
	int32 ActorSeat = INDEX_NONE;
	int32 TargetSeat = INDEX_NONE;
	int32 Value = 0;
	FString Detail;

	/** 导出稳定字段字符串，不含任何指针或槽位内存地址。 */
	FString ToCanonicalString() const;
};

/**
 * 单次根操作的跨挂起 256 预算状态（对齐 006 28C-05-E 写入前预留契约）。
 */
struct HEROKILLCORE_API FHKBudgetState
{
	static constexpr int32 DefaultMaxRootBudget = 256;

	int32 MaxBudget = DefaultMaxRootBudget;
	uint64 ActiveRootEventId = 0ULL;
	int32 UsedCount = 0;
	int32 ReservedCount = 0;

	int32 GetRemaining() const
	{
		return FMath::Max(0, MaxBudget - UsedCount - ReservedCount);
	}

	/** 预留 RequiredSlots 个根事件额度，额度不足返回 false 并给出原因，状态不变。 */
	bool TryReserve(int32 RequiredSlots, FString& OutReason)
	{
		OutReason.Reset();
		if (RequiredSlots <= 0) return true;
		if (GetRemaining() < RequiredSlots)
		{
			OutReason = FString::Printf(TEXT("根事件预算不足：需要 %d，剩余 %d（已用 %d，上限 %d）。"),
				RequiredSlots, GetRemaining(), UsedCount, MaxBudget);
			return false;
		}
		ReservedCount += RequiredSlots;
		return true;
	}
};

/**
 * 故障封口诊断快照（用于 BudgetExceeded 与 NoProgressStall 精确定位）。
 */
struct HEROKILLCORE_API FHKFaultInfo
{
	EHKFaultCode Code = EHKFaultCode::None;
	uint64 BattleSeed = 0ULL;
	uint64 RootEventId = 0ULL;
	uint64 ParentEventId = 0ULL;
	uint64 EventId = 0ULL;
	EHKFrameKind FrameKind = EHKFrameKind::None;
	uint16 FrameStep = 0U;
	int32 BudgetUsed = 0;
	int32 BudgetMax = FHKBudgetState::DefaultMaxRootBudget;
	FString LastSourceKey;
	FString Reason;
};
