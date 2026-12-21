// 版权与工程归属：HeroKill
// 职责：定义单个座位的局内玩家状态。牌仍由对局的区域管理器持有，这里只保存该座位的视图入口与独立计数。
// 依赖：英雄定义、区域管理器。不依赖 HeroKillData。
// 生命周期边界：值类型，随对局创建与销毁。本步只保存回合计数，不推进六阶段。

#pragma once

#include "CoreMinimal.h"
#include "Decks/HeroKillCardZoneManager.h"
#include "Heroes/HeroKillHeroDefinition.h"

/**
 * 一条持续状态。
 * 职责：按状态 ID 记录层数，供座位之间独立存放。
 * 依赖：UE Core 字符串。
 * 生命周期边界：值类型，放在所属玩家的状态表里。
 */
struct HEROKILLCORE_API FHeroKillOngoingStatus
{
	/** 状态稳定 ID。 */
	FString StatusId;

	/** 层数。必须大于 0。 */
	int32 StackCount = 1;

	/** 为 true 时在该座位的结束阶段移除。跨回合状态保持 false。 */
	bool bExpiresAtTurnEnd = false;
};

/**
 * 对局公开阵营（Step 28：2～7 人双阵营）。
 */
enum class EHeroKillBattleFaction : uint8
{
	/** 我方阵营（真人默认所在阵营）。 */
	Ally = 0,

	/** 敌方阵营。 */
	Enemy = 1
};

/**
 * 局内玩家状态。
 * 职责：绑定英雄快照、阵营/真人身份、体力、存活标志、本座位牌区视图、持续状态，以及回合计数与整回合跳过标志。
 * 依赖：FHeroKillHeroDefinition、FHeroKillCardZoneManager。
 * 生命周期边界：对局为 2～7 个座位各持独立实例。修改其中一个不会写入另一个。
 */
struct HEROKILLCORE_API FHeroKillPlayerState
{
	/** 座位号（0..6）。 */
	int32 Seat = 0;

	/** 该座位所属公开阵营（我方/敌方）。 */
	EHeroKillBattleFaction Faction = EHeroKillBattleFaction::Ally;

	/** 是否为真人控制座位。 */
	bool bIsHuman = false;

	/** 是否安排跳过下一次完整回合（仍结算过点到期时钟，不执行阶段效果）。 */
	bool bSkipFullTurn = false;

	/** 进入对局时深拷贝的英雄定义。之后改局外配置不会改到这份快照。 */
	FHeroKillHeroDefinition Hero;

	/** 当前体力。 */
	int32 CurrentHp = 0;

	/** 体力上限。开局复制自定义的上限，避免和另一座位共用一个整数。 */
	int32 MaxHp = 0;

	/** 当前体力大于 0 时为存活。本步不据此结算胜负。 */
	bool bAlive = true;

	/** 本座位持续状态。与另一座位的表分开存储。 */
	TArray<FHeroKillOngoingStatus> OngoingStatuses;

	/** 该座位已完成的回合数。结束阶段加一，之后不再清零。 */
	int32 CompletedTurnCount = 0;

	/** 本回合内的限次计数。结束阶段归零，不计入整局。 */
	int32 PerTurnCounter = 0;

	/**
	 * 把当前体力设为 NewHp，并按是否大于 0 更新存活标志。
	 * 参数：
	 *   NewHp - 新体力，允许 0，不允许负数，也不允许超过本座位上限；
	 *   OutError - 失败时的中文原因。
	 * 返回值：写入成功返回 true。
	 */
	bool TrySetCurrentHp(int32 NewHp, FString& OutError);

	/**
	 * 写入结算中的体力。上限仍被截断，但允许暂时为负，用来表示濒死还差几点。
	 * 参数：
	 *   NewHp - 结算后的体力，大于上限时截到上限；
	 *   bRemainAliveAtZeroOrBelow - 为 true 时人还在求救，不把存活标志清掉。
	 * 返回值：无。普通的 TrySetCurrentHp 仍拒绝负数，避免外部把体力直接写成负债。
	 */
	void ApplyResolutionHp(int32 NewHp, bool bRemainAliveAtZeroOrBelow);

	/**
	 * 增加或叠加一条持续状态。
	 * 参数：
	 *   StatusId - 非空状态 ID；
	 *   StackCount - 新增层数，必须大于 0；
	 *   OutError - 失败时的中文原因；
	 *   bExpiresAtTurnEnd - 为 true 时只在本回合有效，结束阶段会删掉。缺省 false，表示跨回合保留。
	 * 返回值：写入成功返回 true。同一 ID 已存在时只叠加层数，不改原来的到期标志。
	 */
	bool TryAddOngoingStatus(const FString& StatusId, int32 StackCount, FString& OutError, bool bExpiresAtTurnEnd = false);

	/** 只读查看该座位手牌。牌的归属仍在共享区域管理器里。 */
	const TArray<int32>& GetHandView(const FHeroKillCardZoneManager& Zones) const;

	/** 只读查看该座位判定区。 */
	const TArray<int32>& GetJudgmentView(const FHeroKillCardZoneManager& Zones) const;

	/** 只读查看该座位全部装备牌。 */
	TArray<int32> GetEquipmentView(const FHeroKillCardZoneManager& Zones) const;
};
