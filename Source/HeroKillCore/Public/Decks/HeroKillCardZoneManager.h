// 版权与工程归属：HeroKill
// 职责：定义七大区域容器管理器、唯一原子移牌入口，以及洗牌流洗牌、指定牌序、开局发牌、摸牌与弃牌。
// 依赖：HeroKillRuntimeCards.h、HeroKillDeckDefinition.h；洗牌仅前向声明 FHeroKillBattleRng。模块仍只依赖 UE Core。
// 生命周期边界：纯 C++ 值/对象容器，绑定单局对局生命周期。跨区移动只能经 MoveCards；洗牌与指定牌序只重排摸牌堆，不改变区域归属。

#pragma once

#include "CoreMinimal.h"
#include "Cards/HeroKillRuntimeCards.h"
#include "Decks/HeroKillDeckDefinition.h"

class FHeroKillBattleRng;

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

	/** 可选的精确插入下标（INDEX_NONE 表示按 InsertPosition 插入；非负值仅用于非装备顺序容器原位保序）。 */
	int32 TargetInsertIndex = INDEX_NONE;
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

	/** Step 28B：本批次成功后手牌由正变零的持有者座位；失败批次保持为空。 */
	TArray<int32> EmptiedHandSeats;
};

/**
 * 一次摸牌相对请求张数的结果分类。
 * 职责：区分足额摸到、规则禁止回收时的缺牌，以及允许回收后仍然不足。
 * 依赖：无。
 * 生命周期边界：编译期枚举。实得列表始终保留，本枚举不表示另一次摸牌。
 */
enum class EHeroKillDrawAvailability : uint8
{
	/** 实得张数等于请求张数。中途回收过弃牌堆时，只要最终凑满仍是此值。 */
	Exact = 0,

	/**
	 * 牌表禁止弃牌回收，且摸牌堆不足以满足请求。
	 * 实得列表是当时牌顶按序摸到的牌，弃牌堆保持不动。
	 */
	RecycleDisabled,

	/**
	 * 牌表允许回收，但把弃牌堆重洗进摸牌堆后仍然不足，或弃牌堆本就为空。
	 * 含摸牌堆与弃牌堆都空时的 0 张。本次请求到此结束，不再重洗。
	 */
	Exhausted
};

/**
 * 开局发牌结果。
 * 职责：反馈按座次轮转发牌是否整批成功。
 * 依赖：FHeroKillCardMoveResult。
 * 生命周期边界：值类型返回值，由 DealOpeningHands 构造后交调用方消费。
 */
struct HEROKILLCORE_API FHeroKillOpeningDealResult
{
	/** 整批发牌已通过唯一移牌入口提交。失败时局面零变更。 */
	bool bSuccess = false;

	/** 失败时的中文原因。 */
	FString ErrorReason;

	/** 唯一移牌入口的原始结果。未提交时保持默认失败且记录为空。 */
	FHeroKillCardMoveResult MoveResult;
};

/**
 * 摸牌结果。
 * 职责：反馈本次摸牌是否按缺牌契约处理，以及牌顶先入的实得列表。
 * 依赖：EHeroKillDrawAvailability、FHeroKillCardMoveResult。
 * 生命周期边界：值类型返回值，由 DrawCards 构造后交调用方消费。
 */
struct HEROKILLCORE_API FHeroKillDrawResult
{
	/**
	 * 请求合法且已结束本次摸牌。足额、RecycleDisabled 与 Exhausted 都为 true。
	 * 座位非法、张数小于 1 或移牌入口拒绝时为 false。
	 */
	bool bSuccess = false;

	/** 足额、禁回收缺牌或回收后仍不足。仅 bSuccess 为 true 时有意义。 */
	EHeroKillDrawAvailability Availability = EHeroKillDrawAvailability::Exact;

	/** 调用方请求的张数。 */
	int32 RequestedCount = 0;

	/** 两段实抽各自从非空转空时的剩余需求，未发生时为 INDEX_NONE。 */
	int32 FirstExhaustionRemaining = INDEX_NONE;
	int32 SecondExhaustionRemaining = INDEX_NONE;

	/** 本次实际回收并洗入摸牌堆的张数。 */
	int32 RecycledCount = 0;

	/** 按牌顶第一张先入的顺序，实际移入手牌的实体牌 ID。不足时也保留已摸到的部分。 */
	TArray<int32> DrawnEntityIds;

	/** 请求非法或移牌入口拒绝时的中文原因。缺牌码本身不写错误。 */
	FString ErrorReason;

	/**
	 * 本次调用是否已经写入过牌区或洗牌状态。
	 * 凡已执行第一段摸牌或已执行弃牌回收移牌/洗牌，即使 DrawnEntityIds 为空，亦为 true。
	 * 若 bSuccess 为 false 且本标记为 true，调用方必须进入内部异常封口，禁止重试二次摸牌。
	 */
	bool bStateMutated = false;

	/**
	 * 最近一次唯一移牌入口的原始结果。
	 * 实得 0 张时不调用移牌入口，此处保持默认失败且记录为空，不表示本次摸牌请求被拒绝。
	 */
	FHeroKillCardMoveResult MoveResult;
};

/**
 * 弃牌结果。
 * 职责：反馈指定实体牌是否整批进入弃牌堆。
 * 依赖：FHeroKillCardMoveResult。
 * 生命周期边界：值类型返回值，由 DiscardCards 构造后交调用方消费。
 */
struct HEROKILLCORE_API FHeroKillDiscardResult
{
	/** 整批弃牌已通过唯一移牌入口提交。失败时弃牌堆与其他区域零变更。 */
	bool bSuccess = false;

	/** 失败时的中文原因。重复弃置会写明该牌已不在手牌。 */
	FString ErrorReason;

	/** 唯一移牌入口的原始结果。未提交时保持默认失败且记录为空。 */
	FHeroKillCardMoveResult MoveResult;
};

/**
 * 七大区域容器与唯一移牌入口管理器。
 * 职责：托管全部局内实体牌实例与七大区域容器，提供按份数展开、只读视图、原子移牌、洗牌、指定牌序、开局发牌、摸牌、弃牌与守恒自检。
 * 依赖：FHeroKillDeckDefinition、FHeroKillEntityCard、FHeroKillCardLocation、FHeroKillBattleRng（仅洗牌方法使用其洗牌流）。
 * 生命周期边界：纯 C++ 容器类，内部区域数组严格私有。跨区移动只经 MoveCards。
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

	/** 获取牌表写入的弃牌回收开关。为 false 时摸牌不足不会重洗弃牌堆。 */
	bool AllowsDiscardRecycle() const { return bAllowDiscardRecycle; }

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

	/**
	 * 用洗牌流对当前摸牌堆做 Fisher-Yates 纯整数交换。
	 * 从末尾下标向前，每步在闭区间 [0, i] 上做无偏整数抽样并交换。只推进 Rng 的洗牌流。
	 * 洗牌前后摸牌堆实体牌集合恒定，牌仍留在摸牌堆，只更新区内顺序。
	 * 不足两张时没有可交换对，成功返回且不消费随机流。
	 * 参数：
	 *   Rng - 本局三路随机管理器；技能流与电脑决策流不会被读取或推进；
	 *   OutError - 失败时的中文原因。失败时摸牌堆顺序与三路随机流都保持调用前状态。
	 * 返回值：洗牌提交成功返回 true。
	 */
	bool ShuffleDrawPile(FHeroKillBattleRng& Rng, FString& OutError);

	/**
	 * 测试或固定夹具模式：跳过洗牌，把当前摸牌堆重排为指定实体牌顺序。
	 * 指定序列必须与当前摸牌堆是同一集合。出现重复、缺失或区外牌时整次拒绝，原顺序不变。
	 * 本方法不接收随机管理器，因此不会推进任何随机流。
	 * 参数：
	 *   OrderedEntityIds - 牌堆顶（索引 0）到牌堆底的实体牌 ID；
	 *   OutError - 拒绝时的中文原因。
	 * 返回值：注入成功返回 true。
	 */
	bool TryInjectFixedDrawOrder(const TArray<int32>& OrderedEntityIds, FString& OutError);

	/**
	 * 按座次轮转做开局发牌。每一轮从座位 0 发到末座，每人此轮获得当时牌序中的下一张，共 CardsPerSeat 轮。
	 * 牌经唯一移牌入口一次提交，插入手牌末尾，因此每位的第一张是最早拿到的牌顶。
	 * 摸牌堆不足以发完时整批拒绝、局面零变更。这里不做部分发牌，也不回收弃牌堆。
	 * 参数：
	 *   CardsPerSeat - 每个座位获得的张数，必须大于 0；
	 *   BatchEventId - 写入移牌记录的批次事件 ID。
	 * 返回值：发牌结果。失败时 bSuccess 为 false 且记录为空。
	 */
	FHeroKillOpeningDealResult DealOpeningHands(int32 CardsPerSeat, uint64 BatchEventId);

	/**
	 * 从牌堆顶为指定座位摸 RequestedCount 张。索引 0 的第一张先入手牌末尾。
	 * 摸牌堆只剩 M 张且 M 小于请求时，先按现有牌顶抽尽这 M 张。
	 * 若牌表允许回收且弃牌堆非空，只把弃牌堆经洗牌流重洗后转入摸牌堆，再补摸剩余张数，并且只回收这一次。
	 * 手牌、结算区、装备区、判定区、移出区不进入回收批次。
	 * 允许回收但补摸后仍不足，或弃牌堆为空，返回 Exhausted 并保留实得列表，0 张也结束。
	 * 牌表禁止回收且张数不足时，返回 RecycleDisabled，弃牌堆不动。
	 * 参数：
	 *   Seat - 收牌座位，必须落在 [0, SeatCount)；
	 *   RequestedCount - 请求张数，必须大于 0；
	 *   Rng - 本局随机管理器。只有发生弃牌回收重洗时才推进洗牌流；
	 *   BatchEventId - 写入移牌记录的批次事件 ID。
	 * 返回值：摸牌结果。参数非法时 bSuccess 为 false，且在任何移牌之前返回。
	 */
	FHeroKillDrawResult DrawCards(int32 Seat, int32 RequestedCount, FHeroKillBattleRng& Rng, uint64 BatchEventId);

	/**
	 * 按与 DrawCards 相同的回收洗牌规则摸牌，但直接进入指定事件结算区，不经过任何座位手牌。
	 * 参数：Seat - 发起摸牌的座位，仅用于合法性检查；RequestedCount、Rng、BatchEventId 同 DrawCards；
	 *   SettlementEventId - 目标结算区所属事件号。
	 * 返回值：摸牌结果。失败时牌区零变更或按回收契约保留已发生的回收写入。
	 */
	FHeroKillDrawResult DrawCardsToSettlement(
		int32 Seat,
		int32 RequestedCount,
		FHeroKillBattleRng& Rng,
		uint64 BatchEventId,
		uint64 SettlementEventId);

	/**
	 * 把指定座位手牌、装备区或判定区中的实体牌经唯一移牌入口弃入弃牌堆末尾。
	 * 任一张不存在、重复出现、属于其他座位，或已不在上述区域时，整批拒绝。
	 * 已经位于弃牌堆的再次弃置按重复弃置拒绝，弃牌堆不产生重号。
	 * 参数：
	 *   Seat - 弃牌所属座位；
	 *   EntityCardIds - 按弃置顺序排列的实体牌 ID，不得为空；
	 *   BatchEventId - 写入移牌记录的批次事件 ID。
	 * 返回值：弃牌结果。失败时弃牌堆与其他区域零变更。
	 */
	FHeroKillDiscardResult DiscardCards(int32 Seat, const TArray<int32>& EntityCardIds, uint64 BatchEventId);

	/**
	 * 仅测试夹具使用：配置在下一次跨堆弃牌回收后、第二段补摸前注入确定性失败。
	 * 参数：bEnable - true 表示开启一次性注入，触发后自动清零。
	 * 返回值：无。
	 */
	void TestOnly_SetFailAfterRecycle(bool bEnable) { bTestFailAfterRecycle = bEnable; }

private:
	FHeroKillDrawResult DrawTo(const FHeroKillCardLocation& Destination, int32 RequestedCount,
		FHeroKillBattleRng& Rng, uint64 BatchEventId);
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

	/** 将指定实体牌插入目标位置（前置校验已保证合法且槽位无冲突；TargetInsertIndex 非负时按钳制下标插入）。 */
	void InsertIntoLocationInternal(
		int32 EntityCardId,
		const FHeroKillCardLocation& Location,
		EHeroKillZoneInsertPosition InsertPos,
		int32 TargetInsertIndex = INDEX_NONE);

	int32 SeatCount = 0;
	int32 NextEntityCardId = 1;
	uint64 NextMoveSeq = 1ULL;

	/** 初始化时从牌表复制。禁止回收时 DrawCards 不得读取弃牌堆。 */
	bool bAllowDiscardRecycle = false;

	/** 仅测试夹具使用：回收后补摸前的一次性故障注入开关。 */
	bool bTestFailAfterRecycle = false;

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
