// 版权与工程归属：HeroKill
// 职责：声明基础进攻牌的正式开打入口与内部防御续体。距离校验实时调用 FHeroKillEquipmentPlay::GetDistance。
// 依赖：对局、目标规则、事件响应类型。防御响应统一经 FHeroKillBattle::TrySubmitResponse 进入。
// 生命周期边界：无自己的牌库。一次进攻的中间状态记在对局 Strike 续体中，收尾后清除。

#pragma once

#include "CoreMinimal.h"
#include "Cards/HeroKillRuntimeCards.h"
#include "Events/HeroKillEventTypes.h"
#include "Rules/HeroKillCombatRules.h"

class FHeroKillBattle;

/**
 * 基础杀牌结算。
 * 职责：经统一行动闸门与实时距离校验后，将进攻牌锁入结算区并挂起防御请求；响应由对局统一入口驱动续体收尾。
 * 依赖：FHeroKillBattle、FHeroKillCombatRules、FHeroKillEquipmentPlay。
 * 生命周期边界：静态入口，不拥有对局。
 */
class HEROKILLCORE_API FHeroKillStrikePlay
{
private:
	friend class FHeroKillBattle;
	friend class FHeroKillDamagePlay;
	friend class FHeroKillTrickPlay;
	friend class FHeroKillCardPlayDispatcher;
	friend class FHeroKillSkillExecutor;
	friend class FHeroKillSkillEffects;
	friend class FHeroKillSkillRegistry;
	friend class FHeroKillBattleTestAccessor;

	/**
	 * 内部进攻结算入口（仅限 FHeroKillCardPlayDispatcher::TryPlayCard 与受控测试夹具调用，严禁绕过定义派发）。
	 * 强制过行动闸门，实时调用 FHeroKillEquipmentPlay::GetDistance 校验攻击范围，并先检事件预算再移牌。
	 * 参数：
	 *   Battle - 当前对局；
	 *   AttackCardId - 进攻方手牌中的实体牌；
	 *   DefenderSeat - 唯一目标；
	 *   BaseDamage - 放弃防御时扣除的基础伤害，必须大于 0；
	 *   ResponseCardIds - 允许用来防御的牌种 ID 白名单（空表示无牌可防御，但仍可 Pass）；
	 *   LimitPerTurn - 每回合次数上限，0 表示不限次；
	 *   OutError - 失败原因。预检失败时不移牌、不入栈。
	 * 返回值：进攻牌已进结算区且防御请求已挂起返回 true。
	 */
	static bool TryBegin(
		FHeroKillBattle& Battle,
		int32 AttackCardId,
		int32 DefenderSeat,
		int32 BaseDamage,
		const TArray<FString>& ResponseCardIds,
		int32 LimitPerTurn,
		FString& OutError);

	/**
	 * S28A-R1-03 (B274/B76/B289)：有序多目标进攻入口（支持同席重叠两刀绝不去重，底牌只移入结算区一次并统一收尾）。
	 */
	static bool TryBeginMultiTarget(
		FHeroKillBattle& Battle,
		int32 AttackCardId,
		const TArray<int32>& TargetSeats,
		int32 BaseDamage,
		const TArray<FString>& ResponseCardIds,
		int32 LimitPerTurn,
		bool bContinueAfterActorDeath,
		FString& OutError);

	/** 由 FHeroKillBattle::TrySubmitResponse 在预检通过并关闭请求后调用的防御续体。 */
	static bool ContinueAfterResponse(FHeroKillBattle& Battle, const FHeroKillResponse& Response, FString& OutError);

	/** 伤害或濒死已经结束时，收尾仍挂在本次进攻上的结算牌。 */
	static bool TryCompleteAfterDamage(FHeroKillBattle& Battle, FString& OutError);

	/** Step 28A：启动嵌套进攻（反击/借刀内嵌攻击/重叠两刀第二刀），保存外层进攻帧并在结束时精确恢复。 */
	static bool TryBeginNestedStrike(
		FHeroKillBattle& Battle,
		int32 AttackerSeat,
		int32 DefenderSeat,
		int32 BaseDamage,
		const TArray<FString>& ResponseCardIds,
		uint64 ParentContextEventId,
		bool bContinueAfterActorDeath,
		FString& OutError);

	/** Step 28A：转移或接管当前攻击目标，并按新目标重新求值防御/强命/无视防具标记（B222/B273）。 */
	static bool TryTransferTarget(FHeroKillBattle& Battle, int32 NewTargetSeat, FString& OutError);

	/** Step 28A：按当前 DefenderSeat 纯函数重新计算目标标记（严禁继承旧目标结果）。 */
	static void RecalculateTargetMarks(const FHeroKillBattle& Battle, struct FHeroKillStrikeContinuation& InOutStrike);

	/** 校验命中效果是否仍绑定本次杀。CardId 为空时只检查命中，传入牌种时同时校验虚拟追加攻击。 */
	static bool CanApplyHitEffect(const FHeroKillBattle& Battle, int32 OwnerSeat, int32 TargetSeat, const FString* FollowupCardId);

	/** 返回本次杀忽略的防具实体 ID。非受击座位或无无视效果时返回 0。 */
	static int32 GetIgnoredArmor(const FHeroKillBattle& Battle, int32 DefenderSeat);

	/** 校验伤害尚未提交，且攻守双方与本次技能上下文匹配。 */
	static bool CanModifyPendingDamage(const FHeroKillBattle& Battle, int32 OwnerSeat, int32 TargetSeat);

	/** 将合法追加攻击登记到当前杀的续体，原攻击与技能队列结束后才打开新的防御请求。 */
	static void ScheduleFollowup(FHeroKillBattle& Battle, const FString& CardId);

	/** 单张牌走唯一移牌入口。 */
	static bool MoveOne(
		FHeroKillBattle& Battle,
		int32 EntityCardId,
		const FHeroKillCardLocation& From,
		const FHeroKillCardLocation& To,
		uint64 EventId,
		const TCHAR* Reason,
		FString& OutError);

	/** 只弃仍属于本次进攻事件的结算牌，然后弹出进攻事件帧并清空续体。 */
	static bool FinishAttackCards(FHeroKillBattle& Battle, FString& OutError);
};
