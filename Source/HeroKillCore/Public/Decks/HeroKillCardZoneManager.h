// 版权与工程归属：HeroKill
// 职责：定义七大区域容器管理器与唯一原子移牌入口（Single Move Entry），强制保证任意时刻每张实体牌有且仅处于一个区域。
// 依赖：HeroKillRuntimeCards.h、HeroKillDeckDefinition.h（仅依赖 UE Core）。
// 生命周期边界：纯 C++ 值/对象容器，绑定单局对局生命周期；外部严禁直接增删任何区域数组，只能通过 MoveCards 执行原子移牌。

#pragma once

#include "CoreMinimal.h"
#include "Cards/HeroKillRuntimeCards.h"
#include "Decks/HeroKillDeckDefinition.h"

/**
 * 实体牌移入目标区域容器时的插入位置。
 * 职责：限定目标顺序容器仅允许末尾追加（Back）或顶部插入（Front）两种语义。
 * 依赖：无。
 * 生命周期边界：编译期枚举常量。
 */
enum class EHeroKillZoneInsertPosition : uint8
{
	/** 追加至目标区域容器末尾（默认）。 */
	Back = 0,

	/** 插入至目标区域容器顶部（索引 0，如放回摸牌堆顶）。 */
	Front
};

/**
 * 单张实体牌的移牌请求项。
 * 职责：声明待移动实体牌 ID、预期源位置、目标位置与插入方式。
 * 依赖：FHeroKillEntityCard、FHeroKillCardLocation、EHeroKillZoneInsertPosition。
 * 生命周期边界：轻量值类型，作为临时请求载荷随 FHeroKillCardMoveBatchRequest 创建与销毁。
 */
struct HEROKILLCORE_API FHeroKillCardMoveItem
{
	/** 待移动的实体牌唯一实例 ID。 */
	int32 EntityCardId = FHeroKillEntityCard::InvalidEntityCardId;

	/** 调用方声明的源位置（必须与该牌当前真实位置逐字段完全匹配）。 */
	FHeroKillCardLocation FromLocation;

	/** 目标位置（必须满足区域合法性与装备单槽唯一性约束）。 */
	FHeroKillCardLocation ToLocation;

	/** 插入目标区域容器的位置（默认 Back）。 */
	EHeroKillZoneInsertPosition InsertPosition = EHeroKillZoneInsertPosition::Back;
};

/**
 * 整批原子移牌请求。
 * 职责：将一组移牌动作打包提交至唯一移牌入口，全量校验通过才原子生效，任一失败整批零变更。
 * 依赖：FHeroKillCardMoveItem 与 UE Core 容器（TArray、FString）。
 * 生命周期边界：值类型请求快照，仅在调用 MoveCards 期间读取，提交完成后由调用方释放。
 */
struct HEROKILLCORE_API FHeroKillCardMoveBatchRequest
{
	/** 本批次关联的对局事件 ID（用于日志与追溯，可选）。 */
	uint64 BatchEventId = 0ULL;

	/** 移牌原因标签（如 Deal/Draw/Play/Discard/Equip）。 */
	FString ReasonTag;

	/** 批次内的全部移牌条目（不得为空，且 EntityCardId 不得重复）。 */
	TArray<FHeroKillCardMoveItem> Items;
};

/**
 * 单张实体牌移牌成功后的结构化追踪记录。
 * 职责：完整记录单次移牌序号、实体牌 ID、定义 ID、前后位置与前后区内顺序，供事件日志与复现核对。
 * 依赖：FHeroKillEntityCard、FHeroKillCardLocation 与 UE Core 字符串类型。
 * 生命周期边界：只读事件审计值对象，随 FHeroKillCardMoveResult 返回给调用方或写入对局日志。
 */
struct HEROKILLCORE_API FHeroKillCardMoveRecord
{
	/** 单局内严格递增的移牌记录序号（从 1 起）。 */
	uint64 MoveSeq = 0ULL;

	/** 所属批次事件 ID。 */
	uint64 BatchEventId = 0ULL;

	/** 移牌原因标签。 */
	FString ReasonTag;

	/** 移动的实体牌唯一实例 ID。 */
	int32 EntityCardId = FHeroKillEntityCard::InvalidEntityCardId;

	/** 静态卡牌定义 ID。 */
	FString CardId;

	/** 移动前的位置。 */
	FHeroKillCardLocation FromLocation;

	/** 移动前在源区域容器内的顺序索引。 */
	int32 FromOrderIndex = 0;

	/** 移动后的位置。 */
	FHeroKillCardLocation ToLocation;

	/** 移动后在目标区域容器内的顺序索引。 */
	int32 ToOrderIndex = 0;
};

/**
 * 整批移牌执行结果。
 * 职责：反馈原子移牌是否成功、失败原因（失败时 Records 为空且局面零变更）或成功产出的结构化移牌记录。
 * 依赖：FHeroKillCardMoveRecord 与 UE Core 容器（TArray、FString）。
 * 生命周期边界：值类型返回值，由 MoveCards 构造并按值交由调用方消费。
 */
struct HEROKILLCORE_API FHeroKillCardMoveResult
{
	/** 整批是否校验通过并原子提交成功。 */
	bool bSuccess = false;

	/** 失败时的中文诊断原因（成功时为空）。 */
	FString ErrorReason;

	/** 成功提交时按顺序产出的结构化移牌记录列表。 */
	TArray<FHeroKillCardMoveRecord> Records;
};

/**
 * 七大区域容器与唯一移牌入口管理器。
 * 职责：托管全部局内实体牌实例与七大区域容器，提供按份数展开实例化、只读区域视图、原子唯一移牌入口与全量守恒自检。
 * 依赖：FHeroKillDeckDefinition、FHeroKillEntityCard、FHeroKillCardLocation。
 * 生命周期边界：纯 C++ 容器类，内部所有区域数组严格私有，禁止任何外部直接修改。
 */
class HEROKILLCORE_API FHeroKillCardZoneManager
{
public:
	/**
	 * 按静态牌表定义展开并实例化全部实体牌至摸牌堆（原子替换当前管理器状态，牌表非法时保持原状态不变）。
	 * 参数：
	 *   DeckDef - 已通过或待校验的牌表静态定义；
	 *   InSeatCount - 本局座位数（默认 2，必须 >= 1）；
	 *   OutError - 初始化失败时输出中文诊断原因。
	 * 返回值：展开并校验成功返回 true，否则返回 false。
	 */
	bool InitializeFromDeck(const FHeroKillDeckDefinition& DeckDef, int32 InSeatCount, FString& OutError);

	/**
	 * 唯一移牌入口（Single Move Entry）：
	 * 先对整批移牌请求执行全量原子校验（无重复 ID、源位置严格匹配、目标位置与装备子槽合法），
	 * 全部通过后一次性原子更新全部区域归属与区内顺序索引并产出结构化移牌记录；任一失败整批零变更。
	 * @param Request 整批移牌请求。
	 * @return 执行结果（成功标志、错误原因及结构化移牌记录）。
	 */
	FHeroKillCardMoveResult MoveCards(const FHeroKillCardMoveBatchRequest& Request);

	/**
	 * 校验七大区域全量实体牌守恒不变量：
	 * 每张实体牌在七大区域中有且仅出现一次、无遗漏无重号，且其实体元信息（位置与区内顺序索引）与实际容器 100% 吻合。
	 * @param OutError 若发现守恒破坏，输出中文错误描述。
	 * @return 守恒完全成立返回 true，否则返回 false。
	 */
	bool VerifyConservation(FString& OutError) const;

	/** 获取本局座位数。 */
	int32 GetSeatCount() const { return SeatCount; }

	/** 获取局内实体牌总数（虚拟牌绝不计入此数）。 */
	int32 GetTotalEntityCardCount() const { return EntityCardsById.Num(); }

	/** 获取全部实体牌只读索引表（供虚拟牌构造与只读查询）。 */
	const TMap<int32, FHeroKillEntityCard>& GetAllEntityCards() const { return EntityCardsById; }

	/** 按实体牌实例 ID 只读查找实体牌（不存在返回 nullptr）。 */
	const FHeroKillEntityCard* FindEntityCard(int32 EntityCardId) const { return EntityCardsById.Find(EntityCardId); }

	/** 只读查看摸牌堆实体牌 ID 顺序列表（索引 0 为牌堆顶）。 */
	const TArray<int32>& GetDrawPile() const { return DrawPile; }

	/** 只读查看弃牌堆实体牌 ID 顺序列表。 */
	const TArray<int32>& GetDiscardPile() const { return DiscardPile; }

	/** 只读查看移出游戏区实体牌 ID 顺序列表。 */
	const TArray<int32>& GetRemovedPile() const { return RemovedPile; }

	/** 只读查看结算区全部实体牌 ID 顺序列表。 */
	const TArray<int32>& GetSettlementPile() const { return SettlementPile; }

	/**
	 * 只读查询结算区中归属指定 EventId 的实体牌 ID 列表。
	 * @param EventId 目标结算事件 ID。
	 * @return 按当前结算区顺序排列的实体牌 ID 列表。
	 */
	TArray<int32> GetSettlementCardsByEvent(uint64 EventId) const;

	/** 只读查看指定座位的手牌区实体牌 ID 顺序列表（越界座位返回空列表引用）。 */
	const TArray<int32>& GetHandCards(int32 Seat) const;

	/** 只读查看指定座位的判定区实体牌 ID 顺序列表（越界座位返回空列表引用）。 */
	const TArray<int32>& GetJudgmentCards(int32 Seat) const;

	/**
	 * 只读查询指定座位指定装备子槽位当前的实体牌 ID（槽位为空或参数越界返回 InvalidEntityCardId）。
	 */
	int32 GetEquipmentCardInSlot(int32 Seat, EHeroKillEquipmentSlot Slot) const;

	/**
	 * 只读查询指定座位装备区全部实体牌 ID 列表（按子槽顺序 Weapon/Armor/OffensiveHorse/DefensiveHorse）。
	 */
	TArray<int32> GetAllEquipmentCards(int32 Seat) const;

	/** 获取累计已成功提交的移牌记录总数。 */
	uint64 GetLastMoveSeq() const { return NextMoveSeq - 1ULL; }

private:
	/**
	 * 单个座位的私有牌区容器集合（手牌、判定、四槽装备）。
	 * 职责：按座位物理隔离手牌区、判定区与装备子槽映射，防止跨座位串改。
	 * 依赖：EHeroKillEquipmentSlot 与 UE Core 容器（TArray、TMap）。
	 * 生命周期边界：FHeroKillCardZoneManager 私有嵌套值结构，随管理器初始化与销毁，外部不可见。
	 */
	struct FSeatPrivateZones
	{
		TArray<int32> HandCards;
		TArray<int32> JudgmentCards;
		TMap<EHeroKillEquipmentSlot, int32> EquipmentSlots;
	};

	/** 获取指定位置对应的可变底层数组指针（装备区不走数组，由槽位字典单独处理）。 */
	TArray<int32>* GetMutableListForLocation(const FHeroKillCardLocation& Location);

	/** 刷新单个列表内全部实体牌的 ZoneOrderIndex。 */
	void RefreshOrderIndices(const TArray<int32>& CardList);

	/** 从源位置移除指定实体牌（前置校验已保证必存在）。 */
	void RemoveFromLocationInternal(int32 EntityCardId, const FHeroKillCardLocation& Location);

	/** 将指定实体牌插入目标位置（前置校验已保证合法且槽位无冲突）。 */
	void InsertIntoLocationInternal(int32 EntityCardId, const FHeroKillCardLocation& Location, EHeroKillZoneInsertPosition InsertPos);

	int32 SeatCount = 0;
	int32 NextEntityCardId = 1;
	uint64 NextMoveSeq = 1ULL;

	/** 全部实体牌实例主键表（EntityCardId -> FHeroKillEntityCard）。 */
	TMap<int32, FHeroKillEntityCard> EntityCardsById;

	/** 四大公共牌区容器。 */
	TArray<int32> DrawPile;
	TArray<int32> SettlementPile;
	TArray<int32> DiscardPile;
	TArray<int32> RemovedPile;

	/** 按座位隔离的私有牌区数组（长度 == SeatCount）。 */
	TArray<FSeatPrivateZones> SeatZones;
};
