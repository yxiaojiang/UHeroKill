// 版权与工程归属：HeroKill
// 职责：定义 M1 最小骨架试点的隔离规则配置、来源模型、受限测试注入许可边界（006-05.26）与外部开局/行动请求。
// 依赖：仅依赖 UE Core、HKEventFrame.h、HeroKillDeckDefinition.h、HeroKillPlayerState.h。
// 生命周期边界：值类型配置快照，TryStart 时深拷贝入局，开局后不随外部配置变化。

#pragma once

#include "CoreMinimal.h"
#include "Decks/HeroKillDeckDefinition.h"
#include "Kernel/HKEventFrame.h"
#include "Players/HeroKillPlayerState.h"

/**
 * M1 隔离来源支持的受控效果类型。
 * 职责：以声明式数据驱动通用帧与监听窗口，严禁在试点中硬编码特定业务剧本。
 */
enum class EHKPilotEffectKind : uint8
{
	None = 0,

	/** 命中前置替代：确认即锁防伤并压入连续三区弃牌子帧（B437 样本）。 */
	LockPreventDamageAndSequentialDiscard,

	/** 摸指定张数（如空手补 2）。 */
	DrawCards,

	/** 承接刚被弃置的牌并按需触发概率回复（支持先问后掷）。 */
	InheritDiscardedAndOptionalHeal,

	/** 直接回血或记录触发（用于席优先、强制先于可选、支付取消验证）。 */
	RecordOrHealSelf,

	/** 仅测试隔离：发布一条独立新 LoopFact 以验证 256 根预算恰足与缺一。 */
	EmitLoopFact
};

/**
 * 隔离规则来源定义（用于 M1 试点最小规则集，不充抵正式 Step 29～32 资产）。
 */
struct HEROKILLCORE_API FHKPilotSourceDef
{
	/** 唯一逻辑规则标识。 */
	FString SourceKey;

	/** 处理号（普通开局严禁包含测试保留前缀 TEST_ / EFF_TEST_）。 */
	FString HandlerId;

	/** 所属座位（0..SeatCount-1）。 */
	int32 OwnerSeat = 0;

	/** 订阅的原子时刻。 */
	EHKTriggerMoment Moment = EHKTriggerMoment::None;

	/** 触发效果类型。 */
	EHKPilotEffectKind EffectKind = EHKPilotEffectKind::None;

	/** 是否仅当事实主体（Actor/Target）为本座位时触发；false 表示全场监听（如第三方承接）。 */
	bool bOnlyWhenOwnerIsSubject = true;

	/** 是否为强制技（同席强制先于可选）。 */
	bool bMandatory = false;

	/** 明文专项依赖序（数值越大越优先，0 表示无专项依赖、走普通席位优先）。 */
	int32 SpecialDepOrder = 0;

	/** 同席内优先级（用于验证全局高优不能越过回合归属席，及同席同级自选）。 */
	int32 Priority = 0;

	/** 是否在确认后进入支付步骤（用于验证 B65/B71/B72 支付取消范围）。 */
	bool bRequiresPayment = false;

	/** 是否在确认后走万分比自然概率判定（先问后掷）。 */
	bool bUseProbability = false;

	/** 万分比阈值（0..10000，仅 bUseProbability 为 true 时生效）。 */
	int32 ProbThresholdBp = 10000;

	/** 效果数值参数（如摸牌张数、连续弃牌上限、回复点数）。 */
	int32 ParamValue = 1;

	/** 逻辑槽位号（仅作元信息记录，严禁参与排序或决定 RNG 消耗）。 */
	int32 LogicalSlotIndex = 0;
};

/**
 * 单个座位的开局配置。
 */
struct HEROKILLCORE_API FHKSeatStartConfig
{
	int32 Seat = 0;
	EHeroKillBattleFaction Faction = EHeroKillBattleFaction::Ally;
	bool bIsHuman = false;
	int32 MaxHp = 4;
	int32 InitialHp = 4;
};

/**
 * 新内核公开开局配置。
 */
struct HEROKILLCORE_API FHKStartConfig
{
	uint64 BattleId = 1ULL;
	uint64 BattleSeed = 1ULL;
	int32 TurnOwnerSeat = 0;
	int32 MaxRootBudget = FHKBudgetState::DefaultMaxRootBudget;
	FHeroKillDeckDefinition Deck;
	TArray<FHKSeatStartConfig> Seats;
	TArray<FHKPilotSourceDef> Sources;

	/** 可选：开局前预置固定摸牌堆顺序（实体牌 ID 列表，为空则保持默认展开顺序）。 */
	TArray<int32> FixedDrawOrder;

	/** 可选：按座位预置初始手牌/装备/判定牌实体 ID（经唯一移牌入口提交）。 */
	TMap<int32, TArray<int32>> InitialHandBySeat;
	TMap<int32, TArray<int32>> InitialEquipBySeat;
	TMap<int32, TArray<int32>> InitialJudgmentBySeat;
};

/**
 * 外部行动提交种类（驱动根事件进入唯一推进循环）。
 */
enum class EHKActionKind : uint8
{
	None = 0,
	AttackHit,
	BatchDiscard,
	DirectDamage,
	TriggerLoopRoot,
	NormalCleanupRoot,
	NonTerminalAbortRoot,
	FaultNoProgressRoot
};

/**
 * 外部提交至 SubmitAction 的根操作请求。
 */
struct HEROKILLCORE_API FHKActionRequest
{
	uint64 BattleId = 0ULL;
	EHKActionKind Kind = EHKActionKind::None;
	int32 ActorSeat = INDEX_NONE;
	int32 TargetSeat = INDEX_NONE;
	int32 Amount = 1;
	TArray<int32> EntityCardIds;
};

#if WITH_DEV_AUTOMATION_TESTS
/**
 * 受限自动化测试许可令牌（严格隔离在 WITH_DEV_AUTOMATION_TESTS 内，继承 006-05.26）。
 * 职责：仅允许自动化测试通过受限构造入口注入最小隔离规则与测试保留处理号，普通开局一律拒绝。
 */
struct HEROKILLCORE_API FHKTestPrivilegeToken
{
	static FHKTestPrivilegeToken GrantForAutomation()
	{
		return FHKTestPrivilegeToken(true);
	}

	bool IsGranted() const { return bGranted; }

private:
	explicit FHKTestPrivilegeToken(bool bInGranted) : bGranted(bInGranted) {}
	bool bGranted = false;
};
#endif
