// 版权与工程归属：HeroKill
// 职责：定义局内实体牌模型、七大区域与装备子槽枚举、位置描述符，以及虚拟牌 0..N 底牌属性派生模型。
// 依赖：HeroKillCardAttributes.h（仅依赖 UE Core，零 UObject/UWorld/JSON 依赖）。
// 生命周期边界：纯 C++ 值类型，实体牌由区域管理器统一托管，虚拟牌为轻量值对象且绝不计入局内实体牌总数。

#pragma once

#include "CoreMinimal.h"
#include "Cards/HeroKillCardAttributes.h"

/**
 * 局内七大牌区枚举。
 * 职责：唯一划定实体牌在任意时刻所处的物理归属区域（任一时刻每张实体牌有且仅属于其中一个区域）。
 */
enum class EHeroKillCardZone : uint8
{
	/** 摸牌堆（公共区域，顺序敏感：索引 0 为牌堆顶）。 */
	DrawPile = 0,

	/** 手牌区（按座位号隔离）。 */
	Hand,

	/** 结算区（公共结算池，每张牌必须绑定所属结算 EventId > 0）。 */
	Settlement,

	/** 装备区（按座位号与装备子槽位双层隔离，单槽位最多 1 张）。 */
	Equipment,

	/** 判定区（按座位号隔离）。 */
	Judgment,

	/** 弃牌堆（公共区域）。 */
	DiscardPile,

	/** 移出游戏区（公共区域，与弃牌回收严格隔离）。 */
	Removed
};

/**
 * 装备区子槽位枚举。
 * 职责：在装备区内按武器、防具、进攻坐骑、防御坐骑四子槽位隔离管理。
 */
enum class EHeroKillEquipmentSlot : uint8
{
	/** 非装备区专用占位值。 */
	None = 0,

	/** 武器槽。 */
	Weapon,

	/** 防具槽。 */
	Armor,

	/** 进攻坐骑槽（-1 马）。 */
	OffensiveHorse,

	/** 防御坐骑槽（+1 马）。 */
	DefensiveHorse
};

/**
 * 实体牌在七大区域中的完整位置描述符。
 * 职责：统一表达实体牌所在区域、持有者座位、装备子槽位与结算归属事件 ID。
 * 依赖：EHeroKillCardZone、EHeroKillEquipmentSlot。
 * 生命周期边界：轻量值类型，支持按值比较与传递给唯一移牌入口。
 */
struct HEROKILLCORE_API FHeroKillCardLocation
{
	/** 无持有者座位占位值（公共区 DrawPile/Settlement/DiscardPile/Removed 必须使用此值）。 */
	static constexpr int32 InvalidSeat = -1;

	/** 无结算归属事件 ID 占位值（非 Settlement 区域必须使用此值）。 */
	static constexpr uint64 InvalidEventId = 0ULL;

	/** 所在区域。 */
	EHeroKillCardZone Zone = EHeroKillCardZone::DrawPile;

	/** 持有者座位号（Hand/Equipment/Judgment 必须为 [0, SeatCount)，公共区必须为 InvalidSeat）。 */
	int32 OwnerSeat = InvalidSeat;

	/** 装备子槽位（仅 Equipment 区域必须为具体子槽，其余区域必须为 None）。 */
	EHeroKillEquipmentSlot EquipmentSlot = EHeroKillEquipmentSlot::None;

	/** 结算归属事件 ID（仅 Settlement 区域必须 > 0，其余区域必须为 0）。 */
	uint64 SettlementEventId = InvalidEventId;

	/** 构造摸牌堆位置。 */
	static FHeroKillCardLocation MakeDrawPile();

	/** 构造指定座位手牌区位置。 */
	static FHeroKillCardLocation MakeHand(int32 InSeat);

	/** 构造绑定指定事件 ID 的结算区位置。 */
	static FHeroKillCardLocation MakeSettlement(uint64 InEventId);

	/** 构造指定座位与子槽位的装备区位置。 */
	static FHeroKillCardLocation MakeEquipment(int32 InSeat, EHeroKillEquipmentSlot InSlot);

	/** 构造指定座位判定区位置。 */
	static FHeroKillCardLocation MakeJudgment(int32 InSeat);

	/** 构造弃牌堆位置。 */
	static FHeroKillCardLocation MakeDiscardPile();

	/** 构造移出游戏区位置。 */
	static FHeroKillCardLocation MakeRemoved();

	/**
	 * 校验位置四元组是否符合当前区域的座位/子槽/事件归属约束。
	 * @param SeatCount 当前对局座位数（必须 >= 1）。
	 * @param OutError 校验失败时输出中文错误原因。
	 * @return 合法返回 true，否则返回 false。
	 */
	bool Validate(int32 SeatCount, FString& OutError) const;

	/** 逐字段精确相等比较。 */
	bool operator==(const FHeroKillCardLocation& Other) const;

	/** 逐字段不等比较。 */
	bool operator!=(const FHeroKillCardLocation& Other) const { return !(*this == Other); }
};

/**
 * 局内实体牌运行时实例。
 * 职责：记录单张实体牌的唯一实例 ID、静态定义 ID、花色、点数、当前位置及区内顺序索引。
 * 依赖：FHeroKillCardRank、FHeroKillCardLocation。
 * 生命周期边界：由 FHeroKillCardZoneManager 统一创建与维护，外部仅可读不可直接篡改位置。
 */
struct HEROKILLCORE_API FHeroKillEntityCard
{
	/** 无效实体牌 ID 保留值（合法实例 ID 从 1 起严格递增）。 */
	static constexpr int32 InvalidEntityCardId = 0;

	/** 局内唯一严格递增实体牌实例 ID（同名同花色同点数两张牌拥有不同 ID）。 */
	int32 EntityCardId = InvalidEntityCardId;

	/** 静态卡牌定义稳定 ID（如 CARD_DEMO_STRIKE）。 */
	FString CardId;

	/** 实体牌具体花色（Spade/Heart/Club/Diamond）。 */
	EHeroKillCardSuit Suit = EHeroKillCardSuit::None;

	/** 实体牌合法点数（1..13）。 */
	FHeroKillCardRank Rank;

	/** 当前所在区域、持有者座位、装备子槽与结算归属事件 ID。 */
	FHeroKillCardLocation Location;

	/** 在当前所属区域容器内的顺序索引（0 起连续，由唯一移牌入口实时维护）。 */
	int32 ZoneOrderIndex = 0;

	/** 获取由实体花色确定性派生的颜色（Red/Black）。 */
	EHeroKillCardColor GetColor() const
	{
		return FHeroKillCardAttributeRules::DeriveColorFromSuit(Suit);
	}
};

/**
 * 虚拟牌模型（支持 0..N 张互不重复实体底牌的属性派生）。
 * 职责：表达由技能或转化规则生成的虚拟牌，按 0/1/2+ 底牌派生花色、颜色与点数，绝不计入局内实体牌总数。
 * 依赖：FHeroKillEntityCard、FHeroKillCardAttributeRules。
 * 生命周期边界：值类型，绑定所属结算事件；其底层实体牌（若有）仍由 FHeroKillCardZoneManager 托管。
 */
struct HEROKILLCORE_API FHeroKillVirtualCard
{
public:
	/**
	 * 校验并构造虚拟牌实例，按 0 / 1 / 2+ 底牌规则确定性派生花色、颜色与点数。
	 * 参数：
	 *   InTreatedAsCardId - 视为的卡牌静态定义稳定 ID（非空）；
	 *   InSourceSkillId - 产生该虚拟牌的来源技能 ID（非空）；
	 *   InBoundEventId - 绑定的结算事件 ID（必须 > 0）；
	 *   InBackingEntityCardIds - 0..N 个互不重复的实体底牌 ID；
	 *   EntityCardRegistry - 当前局内实体牌只读索引表，用于核验底牌存在性并读取花色/点数；
	 *   OutVirtualCard - 成功时输出构造完成的虚拟牌对象；
	 *   OutError - 失败时输出中文诊断原因。
	 * 返回值：全部校验通过返回 true，否则返回 false。
	 */
	static bool TryCreate(
		const FString& InTreatedAsCardId,
		const FString& InSourceSkillId,
		uint64 InBoundEventId,
		const TArray<int32>& InBackingEntityCardIds,
		const TMap<int32, FHeroKillEntityCard>& EntityCardRegistry,
		FHeroKillVirtualCard& OutVirtualCard,
		FString& OutError);

	/** 获取视为的卡牌定义稳定 ID。 */
	const FString& GetTreatedAsCardId() const { return TreatedAsCardId; }

	/** 获取来源技能 ID。 */
	const FString& GetSourceSkillId() const { return SourceSkillId; }

	/** 获取绑定的结算事件 ID。 */
	uint64 GetBoundEventId() const { return BoundEventId; }

	/** 获取互不重复的实体底牌 ID 列表（0..N）。 */
	const TArray<int32>& GetBackingEntityCardIds() const { return BackingEntityCardIds; }

	/** 获取派生花色（0 底牌为 None；1 底牌继承；2+ 底牌全同花色才继承，否则 None）。 */
	EHeroKillCardSuit GetDerivedSuit() const { return DerivedSuit; }

	/** 获取派生颜色（0 底牌为 None；1 底牌继承；2+ 底牌全同颜色才继承，否则 None）。 */
	EHeroKillCardColor GetDerivedColor() const { return DerivedColor; }

	/** 获取派生点数（0 底牌为无点数；1 底牌继承；2+ 底牌一律无点数）。 */
	const FHeroKillCardRank& GetDerivedRank() const { return DerivedRank; }

	/** 判断该虚拟牌是否需要发生实体底牌移牌（0 底牌为 false，1+ 底牌为 true）。 */
	bool RequiresPhysicalMove() const { return BackingEntityCardIds.Num() > 0; }

private:
	FString TreatedAsCardId;
	FString SourceSkillId;
	uint64 BoundEventId = 0ULL;
	TArray<int32> BackingEntityCardIds;
	EHeroKillCardSuit DerivedSuit = EHeroKillCardSuit::None;
	EHeroKillCardColor DerivedColor = EHeroKillCardColor::None;
	FHeroKillCardRank DerivedRank = FHeroKillCardRank::NoRank();
};
