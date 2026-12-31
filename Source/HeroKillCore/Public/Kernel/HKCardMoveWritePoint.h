// 版权与工程归属：HeroKill
// 职责：实现唯一牌区变化写点 HKCardMoveWritePoint（承接 28C-06 与 D04～D08 摸牌/回收写点），经 FHeroKillCardZoneManager::MoveCards 整批原子提交并一次性输出规范原子事实投影包。
// 依赖：UE Core、HeroKillCardZoneManager.h、HeroKillBattleRng.h、HKAtomicEventModel.h、HKSourceRegistry.h、HKPrecheckService.h。
// 生命周期边界：纯 C++ 无状态/托管写点服务，归属新内核调用，热路径零 UObject、零浮点、零 I/O。

#pragma once

#include "CoreMinimal.h"
#include "Decks/HeroKillCardZoneManager.h"
#include "Kernel/HKAtomicEventModel.h"
#include "Kernel/HKPrecheckService.h"
#include "Kernel/HKSourceRegistry.h"
#include "Probability/HeroKillBattleRng.h"

/**
 * 牌区移动业务语义原因（严格区分使用/响应/提供/费用/用毕入堆/弃置/获得/偷取/赠送/交换/装卸/延时/结算暂存）。
 */
enum class EHKCardMoveReason : uint8
{
	Unknown = 0,
	OpeningDeal,      // 开局发牌（G03，不触发正常摸牌 D05）
	NormalDraw,       // 正常摸牌阶段摸牌（D05 + M11/M12）
	ExtraDraw,        // 技能/锦囊额外摸牌（D05 + M11/M12，独立批）
	DirectAssignDraw, // 舍身等直接分配摸牌（直入受益者手牌，无发动者中转持有）
	HarvestReveal,    // 五谷丰登亮牌入结算区公开池（不算任何席获得）
	UseCard,          // 使用牌入结算区（C03，不报 M08）
	RespondCard,      // 响应打出（C05，不报 M08）
	ProvideCard,      // 提供牌（C06，不报 M08）
	CostPayment,      // 费用支付（C09，不报 M08）
	SettlementFinish, // 用毕由结算区入弃牌堆（绝不报 M08 弃置）
	DiscardEffect,    // 主动或被迫效果弃置（报 M08；空手触发强运）
	DiscardPhase,     // 弃牌阶段正常弃牌（报 M08 + T14；空手标记排除强运）
	StealTake,        // 偷取/夺取他人牌（M09 + M11/M12，非摸牌）
	GiveGift,         // 疏财等赠送（M10 + M11/M12；送空标记排除强运）
	JudgmentTake,     // 取判定牌（清理延时绑定 + M11/M12，非摸牌）
	EquipInstall,     // 装备入槽（M14，注册新来源）
	EquipUninstall,   // 装备离槽（M13，注销旧来源并留离场快照）
	EquipReplace,     // 装备同槽原子替换（M13 + M14 + M15，无空槽中间态）
	BatchSwap,        // 睿德等整批交换（M19，无短暂空手，排除强运）
	DeathZoneClear,   // 死亡清区（排除强运）
	RecycleShuffle    // 弃牌堆回收重洗进摸牌堆（D07，不算弃置或获得）
};

/**
 * 逻辑牌提交元数据（用于两底转一杀、零底牌来源与语义分流）。
 */
struct HEROKILLCORE_API FHKLogicalCardMeta
{
	uint64 LogicalCardId = 0ULL;
	FString EffectiveCardId;
	FString SourceKey;
	bool bIsConversion = false;
	bool bIsZeroBacking = false;
	TArray<int32> OrderedBackingCardIds;
	bool bIsImitation = false;
};

/** 延时实体在判定区内的生效身份，随唯一移牌写点迁移。 */
struct HEROKILLCORE_API FHKDelayedCardBinding
{
	int32 EntityCardId = FHeroKillEntityCard::InvalidEntityCardId;
	int32 OwnerSeat = INDEX_NONE;
	FString EffectiveCardId;
	bool bActive = true;
	bool bIsThunder = false;
#if WITH_DEV_AUTOMATION_TESTS
	bool bTestCustomPredicate = false;
	EHeroKillCardSuit TestMatchSuit = EHeroKillCardSuit::None;
	EHeroKillCardColor TestMatchColor = EHeroKillCardColor::None;
	int32 TestMinRank = 0;
	int32 TestMaxRank = 0;
	int32 TestDrawOnSuccess = 0;
	bool bTestSkipPlayOnFail = false;
#endif
};

/**
 * 单次整批原子移牌写点输入。
 */
struct HEROKILLCORE_API FHKCardMoveWriteInput
{
	uint64 BattleId = 0ULL;
	uint64 RootEventId = 0ULL;
	uint64 ParentEventId = 0ULL;
	uint64 EventId = 0ULL;
	uint64 BusinessBatchId = 0ULL;
	uint64 CommitSeq = 0ULL;
	int32 ActorSeat = INDEX_NONE;
	int32 TurnOwnerSeat = INDEX_NONE;
	EHKCardMoveReason Reason = EHKCardMoveReason::Unknown;
	FString ReasonTag;
	FHeroKillCardMoveBatchRequest BatchRequest;
	TOptional<FHKDelayedCardBinding> NewDelayedBinding; // 本批新置入的延时实体，随批次校验生效名和归属。
	TOptional<FHKLogicalCardMeta> LogicalCard;
	TMap<int32, FHKSourceRegistrationSpec> EquipSourceSpecsByEntityId;
	bool bActiveCardUse = false; // 仅主动出牌提交会覆盖本回合仿用记录，响应和结算内移牌不覆盖。
};

/**
 * 摸牌去向分类（普通进手 / 直接分配给指定受益者 / 五谷亮牌进结算区公开池 / 舍身私密暂存区）。
 */
enum class EHKDrawDestinationKind : uint8
{
	OwnerHand = 0,
	DirectAssignHand,
	SettlementPublicPool,
	SettlementPrivateAssign
};

/**
 * 单次统一摸牌写点输入（跨重洗共享同一 BusinessBatchId）。
 */
struct HEROKILLCORE_API FHKDrawWriteInput
{
	uint64 BattleId = 0ULL;
	uint64 RootEventId = 0ULL;
	uint64 ParentEventId = 0ULL;
	uint64 EventId = 0ULL;
	uint64 BusinessBatchId = 0ULL;
	uint64 CommitSeq = 0ULL;
	int32 ActorSeat = INDEX_NONE;
	int32 BeneficiarySeat = INDEX_NONE;
	int32 TurnOwnerSeat = INDEX_NONE;
	int32 RequestedCount = 0;
	EHKCardMoveReason Reason = EHKCardMoveReason::NormalDraw;
	EHKDrawDestinationKind DestinationKind = EHKDrawDestinationKind::OwnerHand;
	uint64 SettlementEventId = 0ULL;
	FString ReasonTag;
};

/**
 * 移牌或摸牌写点执行结果（含规范原子事实投影列表与受影响的来源/绑定变更）。
 */
struct HEROKILLCORE_API FHKCardMoveWriteResult
{
	bool bSuccess = false;
	FString ErrorReason;
	TArray<FHKAtomicFactRecord> Projections;
	TArray<int32> DrawnEntityIds;
	EHeroKillDrawAvailability DrawAvailability = EHeroKillDrawAvailability::Exact;
	bool bRecycled = false;
	bool bDrawPileExhausted = false;
	/** 实际牌区写入已发生，含写后失败。零底牌和零实得不计。 */
	bool bStateMutated = false;
	TArray<int32> EmptiedHandSeats;
	TArray<int32> LuckyEligibleEmptySeats;
};

/**
 * 唯一牌区变化写点（M02～M19、C03/05/06/07/09、D05～D08、G03、T14）。
 */
class HEROKILLCORE_API FHKCardMoveWritePoint
{
public:
	/** 判断给定移牌原因是否排除强运（正常弃牌阶段弃空、死亡清区、等换、疏财送空）。 */
	static bool IsReasonExcludedFromLuckyDraw(EHKCardMoveReason Reason);

	/** 判断给定移牌原因是否属于“非摸牌获得”（偷取/赠送/取判定牌均不得发 D05）。 */
	static bool IsNonDrawAcquireReason(EHKCardMoveReason Reason);

	/**
	 * 唯一移牌写点 CommitMoveBatch：
	 * 先执行 M01 预检，再经 Zones.MoveCards 整批原子提交；提交成功后一次性同步装备来源与延时绑定并生成完整原子事实投影包。
	 */
	static FHKCardMoveWriteResult CommitMoveBatch(
		FHeroKillCardZoneManager& Zones,
		FHKSourceRegistry& Registry,
		TMap<int32, uint64>& EquipEntityToSourceId,
		TMap<int32, FHKDelayedCardBinding>& DelayedBindings,
		uint64& InOutNextFactId,
		const FHKCardMoveWriteInput& Input);

	/**
	 * 唯一摸牌写点 CommitDraw：
	 * 整次摸牌共享一个 BusinessBatchId，跨重洗合并为一笔业务批，先收齐全部实得再统一发 D05/M11/M12；缺牌记 D08 不挂账。
	 */
	static FHKCardMoveWriteResult CommitDraw(
		FHeroKillCardZoneManager& Zones,
		FHeroKillBattleRng& Rng,
		uint64& InOutNextFactId,
		const FHKDrawWriteInput& Input);

	/**
	 * 唯一开局发牌写点 CommitOpeningDeal：
	 * 整批发完起手后一次性产出 G03 初始发牌完成事实（不触发 D05 正常摸牌）。
	 */
	static FHKCardMoveWriteResult CommitOpeningDeal(
		FHeroKillCardZoneManager& Zones,
		int32 CardsPerSeat,
		uint64 BattleId,
		uint64 EventId,
		uint64 BusinessBatchId,
		uint64 CommitSeq,
		int32 FirstActiveSeat,
		uint64& InOutNextFactId);
};
