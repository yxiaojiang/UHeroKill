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

	/** 每位开局发放的张数。必须大于 0，且牌堆要够发完。 */
	int32 OpeningCardsPerSeat = 4;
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

private:
	uint64 BattleId = 0ULL;
	FString RuleSetId;
	FString ContentVersion;
	int32 RoundCount = 0;
	FHeroKillDeckDefinition DeckCopy;
	FHeroKillCardZoneManager Zones;
	FHeroKillBattleRng Rng;
	TArray<FHeroKillPlayerState> Players;
};
