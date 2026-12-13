// 版权与工程归属：HeroKill
// 职责：定义双座位对局。双方共用一副牌，各自持有独立的英雄快照和玩家状态。
// 依赖：英雄定义、玩家状态、区域管理器、对局随机流。不依赖 HeroKillData，也不推进回合阶段。
// 生命周期边界：值类型对局对象。TryStart 成功后，内部副本与调用方之后对请求的修改互不影响。

#pragma once

#include "CoreMinimal.h"
#include "Decks/HeroKillDeckDefinition.h"
#include "Heroes/HeroKillHeroDefinition.h"
#include "Players/HeroKillPlayerState.h"
#include "Probability/HeroKillBattleRng.h"
#include "Turns/HeroKillTurnPhase.h"

/**
 * 开局请求。
 * 职责：携带对局 ID、规则与内容版本，以及即将被深拷贝的牌表和双方英雄。
 * 依赖：牌表定义、英雄定义。
 * 生命周期边界：调用方持有的值。TryStart 只读取它，并在对局内部另存副本。
 */
struct HEROKILLCORE_API FHeroKillBattleStartRequest
{
	/** 对局唯一 ID。必须大于 0。 */
	uint64 BattleId = 0ULL;

	/** 规则集 ID。 */
	FString RuleSetId;

	/** 内容版本号。进入对局时复制，不随局外快照替换而改变。 */
	FString ContentVersion;

	/** 共享牌堆使用的牌表。对局会再复制一份后展开。 */
	FHeroKillDeckDefinition Deck;

	/** 座位 0 的英雄定义。 */
	FHeroKillHeroDefinition Seat0Hero;

	/** 座位 1 的英雄定义。 */
	FHeroKillHeroDefinition Seat1Hero;

	/** 本局随机种子。洗牌流留给后续回收，开局发牌本身不洗牌。 */
	uint64 BattleSeed = 0ULL;

	/** 每位开局发放的张数。必须大于 0，且牌堆要够发完。与规则里的 initialHandSize 是同一个数，由调用方抄入。 */
	int32 OpeningCardsPerSeat = 4;

	/** 每回合自动摸牌张数。必须大于 0，与规则 JSON 的 drawPerTurn 是同一个数。 */
	int32 DrawPerTurn = 2;

	/**
	 * 手牌上限覆盖。小于 0 表示没有单独配置，上限等于当前体力且不低于 0。
	 * 冻结规则文件没有手牌上限字段，所以缺省走体力，不另造一个默认张数。
	 */
	int32 HandLimitOverride = -1;
};

/**
 * 双座位对局。
 * 职责：保存对局 ID、版本、共享牌区、随机流和两名玩家的独立状态。
 * 依赖：FHeroKillCardZoneManager、FHeroKillPlayerState、FHeroKillBattleRng。
 * 生命周期边界：TryStart 失败时不改已有对局。成功后的英雄与牌表都是内部副本。
 */
class HEROKILLCORE_API FHeroKillBattle
{
public:
	/**
	 * 用请求创建对局：校验双方英雄，深拷贝牌表和英雄，展开共享牌堆，再按座次发牌。
	 * 参数：
	 *   Request - 开局请求；
	 *   OutError - 失败时的中文原因。失败时本对象保持调用前的状态。
	 * 返回值：展开、发牌和双方绑定都成功时返回 true。
	 */
	bool TryStart(const FHeroKillBattleStartRequest& Request, FString& OutError);

	/** 获取对局唯一 ID。未开局时为 0。 */
	uint64 GetBattleId() const { return BattleId; }

	/** 获取开局时复制的规则集 ID。 */
	const FString& GetRuleSetId() const { return RuleSetId; }

	/** 获取开局时复制的内容版本。 */
	const FString& GetContentVersion() const { return ContentVersion; }

	/** 获取整局计数。本步保持创建时的 0，不因发牌而增加。 */
	int32 GetRoundCount() const { return RoundCount; }

	/** 只读共享牌区。 */
	const FHeroKillCardZoneManager& GetZones() const { return Zones; }

	/**
	 * 按座位查找玩家。
	 * 参数：Seat - 只接受 0 或 1。
	 * 返回值：找到返回指针，否则返回空。
	 */
	const FHeroKillPlayerState* FindPlayer(int32 Seat) const;

	/**
	 * 按座位取得可修改的玩家状态，用于改体力和持续状态。
	 * 参数：Seat - 只接受 0 或 1。
	 * 返回值：找到返回指针，否则返回空。不会返回另一座位的对象。
	 */
	FHeroKillPlayerState* FindPlayerMutable(int32 Seat);

	/** 当前行动座位。未开局时为 -1。 */
	int32 GetActiveSeat() const { return ActiveSeat; }

	/** 当前阶段。 */
	EHeroKillTurnPhase GetPhase() const { return Phase; }

	/**
	 * 沿六阶段顺序前进一步。摸牌阶段的进入会自动摸 drawPerTurn 张，且本阶段只摸这一次。
	 * 出牌阶段不能靠本函数离开，必须由当前行动方调用 TryEndPlay。
	 * 弃牌阶段未超限时直接进入结束；仍超限时拒绝且不改牌。
	 * 参数：OutError - 失败时的中文原因。
	 * 返回值：阶段已前进返回 true。
	 */
	bool TryAdvancePhase(FString& OutError);

	/**
	 * 当前行动方从手牌打出一张牌，进入结算区。
	 * 参数：
	 *   Seat - 声明的行动座位；
	 *   EntityCardId - 必须仍在该座位手牌中的实体牌；
	 *   OutError - 失败时的中文原因。失败时阶段、手牌和计数都不变。
	 * 返回值：移牌成功返回 true。
	 */
	bool TryPlayFromHand(int32 Seat, int32 EntityCardId, FString& OutError);

	/**
	 * 当前行动方主动结束出牌，进入弃牌阶段。
	 * 参数：
	 *   Seat - 声明的行动座位；
	 *   OutError - 座位或阶段不对时的中文原因。拒绝时不改任何状态。
	 * 返回值：已进入弃牌阶段返回 true。
	 */
	bool TryEndPlay(int32 Seat, FString& OutError);

	/**
	 * 在弃牌阶段弃掉指定手牌。张数必须正好等于超出上限的数量。
	 * 参数：
	 *   Seat - 当前行动座位；
	 *   EntityCardIds - 要弃置的实体牌；
	 *   OutError - 失败时的中文原因。失败时弃牌堆和阶段都不变。
	 * 返回值：弃牌成功并进入结束阶段返回 true。
	 */
	bool TryDiscardForTurn(int32 Seat, const TArray<int32>& EntityCardIds, FString& OutError);

private:
	/** 手牌上限。未配置覆盖值时等于当前体力，并且不会低于 0。 */
	int32 ResolveHandLimit(const FHeroKillPlayerState& Player) const;

	/** 当前手牌超出上限的张数。未超出时为 0。 */
	int32 CountExcessHandCards(int32 Seat) const;

	/** 结束阶段：清本回合状态、回合计数归零、整局计数保留，然后交给另一座位的起始阶段。 */
	void FinishTurn();

	/** 座位和阶段都符合才返回 true。失败时写出原因，不改状态。 */
	bool EnsureActivePlay(int32 Seat, EHeroKillTurnPhase ExpectedPhase, const TCHAR* ActionName, FString& OutError) const;
	uint64 BattleId = 0ULL;
	FString RuleSetId;
	FString ContentVersion;
	int32 RoundCount = 0;
	int32 DrawPerTurn = 2;
	int32 HandLimitOverride = -1;
	int32 ActiveSeat = -1;
	EHeroKillTurnPhase Phase = EHeroKillTurnPhase::None;
	bool bDrawConsumedThisTurn = false;
	uint64 NextActionSeq = 1ULL;
	FHeroKillDeckDefinition DeckCopy;
	FHeroKillCardZoneManager Zones;
	FHeroKillBattleRng Rng;
	TArray<FHeroKillPlayerState> Players;
};
