// 版权与工程归属：HeroKill
// 职责：实现 M3 只读模拟支付预检与距离/攻击范围/次数查询服务 HKPrecheckService（对应目录 M01、A01、C01），支持 0..N 底牌、模拟排除拟移走装备与零副作用拒绝。
// 依赖：仅依赖 UE Core、HeroKillCardZoneManager.h、HeroKillPlayerState.h 与 HKAtomicEventModel.h。零 UObject、零浮点、零 I/O。
// 生命周期边界：纯只读无状态值类型与静态查询接口，绝不修改任何牌区、玩家状态、计数或随机流。

#pragma once

#include "CoreMinimal.h"
#include "Decks/HeroKillCardZoneManager.h"
#include "Kernel/HKAtomicEventModel.h"
#include "Players/HeroKillPlayerState.h"

/**
 * 装备牌静态能力摘要（用于 M01/A01/C01 模拟排除拟移走装备后的只读能力重算）。
 */
struct HEROKILLCORE_API FHKCardEquipRuleInfo
{
	FString CardId;
	EHeroKillEquipmentSlot Slot = EHeroKillEquipmentSlot::Weapon;
	int32 AttackRange = 1;
	int32 OffensiveDistanceDelta = 0;
	int32 DefensiveDistanceDelta = 0;
	bool bGrantsUnlimitedStrike = false;
	bool bLastHandStrikeThreeTargets = false;
	bool bForbidDiscardSelf = false;
	bool bIsEquipment = false;
};

/**
 * 出牌/响应/转化/费用统一支付预检输入（覆盖 0..N 底牌、另列费用牌与模拟排除）。
 */
struct HEROKILLCORE_API FHKPaymentPrecheckInput
{
	int32 ActorSeat = INDEX_NONE;
	bool bIsPlayPhase = true;
	bool bIsStrikeIntent = false;
	bool bRequireAttackRange = false;
	bool bRequireDistance = false;
	int32 MaxAllowedDistance = 1;
	int32 StrikesUsedThisTurn = 0;
	int32 BaseStrikeLimit = 1;
	int32 MinTargets = 0;
	int32 MaxTargets = 1;
	TArray<int32> TargetSeats;

	/** 有序 0..N 实体底牌（零底牌时必须提供非空 SourceKey，绝不等同放弃）。 */
	TArray<int32> BackingCardIds;

	/** 另列费用实体牌（如博浪锤弃牌、技能支付牌，与底牌严格互斥禁重）。 */
	TArray<int32> CostCardIds;

	/** 转化/虚拟/装备触发来源标识（零底牌时必填）。 */
	FString SourceKey;

	/** 期望的逻辑生效牌名（用于日志与转化记录）。 */
	FString EffectiveCardId;

	/** 是否允许从装备区取牌作为底牌或费用。 */
	bool bAllowEquipmentZone = true;

	/** 若本次意图由某件装备自身触发（如博浪锤），记录该装备实体 ID 以校验禁弃自身。 */
	int32 TriggeringEquipEntityId = FHeroKillEntityCard::InvalidEntityCardId;

	/** 附加攻击范围修正（来自主辅印/光环等数值象限修正，默认 0）。 */
	int32 ExtraAttackRange = 0;
	int32 OffensiveAura = 0;
	TMap<int32, int32> DefensiveAuras;

	/** 附加有效距离放宽量（来自主辅印/光环等数值象限修正，默认 0）。 */
	int32 ExtraDistanceAllowance = 0;

	/** 内核填入的当前行动席合法零底牌来源键；零底牌且来源不在此列则拒绝。 */
	TArray<FString> AllowedZeroBackingSourceKeys;
};

/**
 * 支付前只读预检结果快照（成功时返回锁定后的能力与模拟距离，失败时零副作用返回中文原因）。
 */
struct HEROKILLCORE_API FHKPaymentPrecheckResult
{
	bool bValid = false;
	FString RejectReason;
	int32 EffectiveAttackRange = 1;
	bool bHasUnlimitedStrikeAfterPay = false;
	int32 RemainingStrikeQuota = 0;
	TArray<int32> ComputedTargetDistances;
	bool bIsZeroBacking = false;
};

/**
 * 只读模拟支付预检与距离/范围/次数查询服务（M01 / A01 / C01）。
 */
class HEROKILLCORE_API FHKPrecheckService
{
public:
	/**
	 * 计算 2～7 席存活环形最短基础距离（同席为 0，任意席死亡或越界返回 INDEX_NONE）。
	 */
	static int32 ComputeBaseAliveRingDistance(
		const TArray<FHeroKillPlayerState>& Players,
		int32 FromSeat,
		int32 ToSeat);

	/**
	 * 计算模拟排除 ExcludedCardIds 后的有效距离（叠加进攻马/防御马，不同存活席下限为 1）。
	 */
	static int32 ComputeEffectiveDistance(
		const TArray<FHeroKillPlayerState>& Players,
		const FHeroKillCardZoneManager& Zones,
		const TMap<FString, FHKCardEquipRuleInfo>& EquipRulesByCardId,
		int32 FromSeat,
		int32 ToSeat,
		const TSet<int32>& ExcludedCardIds, int32 AuraDelta = 0);

	/**
	 * 查询模拟排除 ExcludedCardIds 后指定席位的有效攻击范围与虎符无限杀许可（A01）。
	 */
	static void QueryAttackRangeAndStrikeQuota(
		const FHeroKillCardZoneManager& Zones,
		const TMap<FString, FHKCardEquipRuleInfo>& EquipRulesByCardId,
		int32 Seat,
		const TSet<int32>& ExcludedCardIds,
		int32 BaseStrikeLimit,
		int32 StrikesUsedThisTurn,
		int32& OutAttackRange,
		bool& bOutUnlimitedStrike,
		int32& OutRemainingQuota);

	/**
	 * M01 拟移牌只读预检：校验整批非空、实体存在、互异、源位置匹配、目标位置与装备子槽合法。
	 */
	static bool ValidateMoveBatch(
		const FHeroKillCardZoneManager& Zones,
		const FHeroKillCardMoveBatchRequest& Request,
		FString& OutError);

	/**
	 * C01 使用资格与 0..N 模拟支付只读预检（严格零写入、零扣费、零随机流消耗）。
	 */
	static FHKPaymentPrecheckResult CheckUseEligibility(
		const TArray<FHeroKillPlayerState>& Players,
		const FHeroKillCardZoneManager& Zones,
		const TMap<FString, FHKCardEquipRuleInfo>& EquipRulesByCardId,
		const FHKPaymentPrecheckInput& Input);
};
