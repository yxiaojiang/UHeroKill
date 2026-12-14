// 版权与工程归属：HeroKill
// 职责：隔离仅供无头测试夹具使用的对局辅助入口（摆牌、设血、旧骨架出牌、故障注入等），避免污染正式对外命令路径。
// 依赖：HeroKillBattle.h。
// 生命周期边界：静态友元访问器，不拥有对局。生产玩法路径严禁调用本类。

#pragma once

#include "CoreMinimal.h"
#include "Battle/HeroKillBattle.h"
#include "Effects/HeroKillDamagePlay.h"
#include "Effects/HeroKillDelayedPlay.h"
#include "Effects/HeroKillJudgment.h"
#include "Effects/HeroKillTrickPlay.h"
#include "Effects/HeroKillZoneEffects.h"

/**
 * 仅测试夹具使用的对局访问器。
 * 职责：承载 S10/S11 骨架测试所需的旧出牌/意图压栈/事件栈操纵接口，以及 S19A 故障注入与状态构造夹具。
 * 依赖：FHeroKillBattle（友元）。
 * 生命周期边界：无状态静态工具类，仅用于 HeroKillTests。
 */
class HEROKILLCORE_API FHeroKillBattleTestAccessor
{
public:
	/** 旧 S10 骨架出牌：仅把手牌移入结算区，不执行效果结算。 */
	static bool TryPlayFromHand(FHeroKillBattle& Battle, int32 Seat, int32 EntityCardId, FString& OutError);

	/** 旧 S11 骨架提交：仅分配事件号入栈并移牌入结算区，不自动收尾（19B 将统一收口到派发器）。 */
	static bool TryCommitPlayIntent(FHeroKillBattle& Battle, int32 Seat, FString& OutError);

	/** S11 夹具根帧收尾：把指定根事件结算牌移入弃牌堆、弹出根帧并结束根操作。 */
	static bool TryFinishRootEventForTest(FHeroKillBattle& Battle, uint64 EventId, FString& OutError);

	/** 挂起栈顶事件帧并发出决策请求（供 S11 骨架测试使用）。 */
	static bool TrySuspendForDecision(
		FHeroKillBattle& Battle,
		int32 ResponderSeat,
		const TArray<FString>& AllowedActions,
		FString& OutError);

	/** 关闭当前骨架请求（供 S11 骨架测试使用，不走业务续体）。 */
	static bool TrySubmitSkeletonDecision(
		FHeroKillBattle& Battle,
		uint64 InBattleId,
		uint64 RequestSeq,
		int32 ResponderSeat,
		const FString& ChosenAction,
		FString& OutError);

	/** 在栈顶压入子事件帧（走统一预算计数）。 */
	static bool TryPushChildEvent(FHeroKillBattle& Battle, FString& OutError);

	/** 弹出栈顶子事件帧并恰好恢复父游标一次。 */
	static bool TryPopChildEvent(FHeroKillBattle& Battle, FString& OutError);

	/** 修改指定事件帧的恢复游标。 */
	static bool TrySetResumeCursor(FHeroKillBattle& Battle, uint64 EventId, int32 Cursor, FString& OutError);

	/** 修改座位体力，实际变化计入本轮进展。 */
	static bool TrySetSeatHp(FHeroKillBattle& Battle, int32 Seat, int32 NewHp, FString& OutError);

	/** 给座位添加持续状态并计入本轮进展。 */
	static bool TryAddSeatStatus(
		FHeroKillBattle& Battle,
		int32 Seat,
		const FString& StatusId,
		int32 StackCount,
		bool bExpiresAtTurnEnd,
		FString& OutError);

	/** 清空本轮进展观察窗。 */
	static void BeginRoundProgressWindow(FHeroKillBattle& Battle);

	/** 连续派发 EventCount 个事件，测试跨挂起/浅栈预算拦截。 */
	static bool TryDispatchEvents(FHeroKillBattle& Battle, int32 EventCount, FString& OutError);

	/** 结束当前测试夹具驱动的根操作并重置操作事件计数（仅在栈空且无挂起请求时生效）。 */
	static void EndRootOperationForTest(FHeroKillBattle& Battle);

	/** 摆牌夹具：直接经唯一移牌入口移动实体牌，不计入轮内进展；从判定区移出时同步清理延时绑定。 */
	static bool TryArrangeCards(
		FHeroKillBattle& Battle,
		const TArray<int32>& EntityCardIds,
		const FHeroKillCardLocation& From,
		const FHeroKillCardLocation& To,
		FString& OutError);

	/** 按轮末规则立即计算结局（不推进阶段，供双死夹具核对优先级）。 */
	static EHeroKillMatchOutcome EvaluateRoundEnd(const FHeroKillBattle& Battle);

	/** 设置一次性确定性故障注入点（触发后自动清零）。 */
	static void SetFaultInjection(FHeroKillBattle& Battle, EHeroKillFaultInjectionPoint Point);

	/** 仅测试夹具：取得可修改的玩家状态，用于 S09/S10 底层单元测试。 */
	static FHeroKillPlayerState* FindPlayerMutable(FHeroKillBattle& Battle, int32 Seat);

	/** 仅测试夹具：直接调用内部伤害结算（绕过正式出牌，用于 S13 伤害流水线低层单测）。 */
	static bool ApplyDamageForTest(FHeroKillBattle& Battle, const FHeroKillDamageRequest& Request, FString& OutError);

	/** 仅测试夹具：给进行中的杀牌装上来源与目标侧增减伤修正。 */
	static bool TryArmStrikeModifiers(FHeroKillBattle& Battle, int32 SourceModifier, int32 TargetModifier, FString& OutError);

	/** 仅测试夹具：核对死亡终局不可重复结算。 */
	static bool TrySettleDeathOutcome(FHeroKillBattle& Battle, FString& OutError);

	/** 仅测试夹具：直接调用内部底层体力回复（用于 S13 回复截断与 S19A 死人拒绝单测）。 */
	static bool TryRecoverHpForTest(FHeroKillBattle& Battle, int32 Seat, int32 Amount, FString& OutError);

	/** 仅测试夹具：直接调用内部翻牌入口（用于 S15/S19A 判定回收与无牌单测）。 */
	static bool TryFlipJudgmentForTest(
		FHeroKillBattle& Battle,
		const FHeroKillJudgmentPredicate& Predicate,
		FHeroKillJudgmentResult& OutResult,
		FString& OutError);

	/** 仅测试夹具：同判定阶段幂等再次结算（用于 S15 延时牌单测）。 */
	static bool TryResolveJudgmentPhaseForTest(FHeroKillBattle& Battle, FString& OutError);

	/** 仅测试夹具：直接调用内部摸牌入口（用于 S14/S15 低层单测）。 */
	static FHeroKillDrawResult TryDrawForSeatForTest(FHeroKillBattle& Battle, int32 Seat, int32 Count, uint64 BatchEventId);

	/** 仅测试夹具：直接调用内部单牌弃置入口（用于 S14/S15/S19A 低层单测）。 */
	static bool TryDiscardOneForTest(
		FHeroKillBattle& Battle,
		int32 Seat,
		EHeroKillCardZone Zone,
		int32 EntityCardId,
		uint64 BatchEventId,
		FString& OutError);

	/** 仅测试夹具：直接调用内部转移入口（用于 S14/S15/S19A 结算底牌被拿走与装备转移单测）。 */
	static bool TryTransferForTest(FHeroKillBattle& Battle, int32 EntityCardId, const FHeroKillCardLocation& To, FString& OutError);

	/** 仅测试夹具：低层进攻结算入口（用于 S12/S13/S15/S19A 底层单测；正式出牌统一走 FHeroKillCardPlayDispatcher::TryPlayCard）。 */
	static bool TryBeginStrikeForTest(
		FHeroKillBattle& Battle,
		int32 AttackCardId,
		int32 DefenderSeat,
		int32 BaseDamage,
		const TArray<FString>& ResponseCardIds,
		int32 LimitPerTurn,
		FString& OutError);

	/** 仅测试夹具：低层多目标锦囊入口（用于 S14/S19A 底层单测；正式出牌统一走 FHeroKillCardPlayDispatcher::TryPlayCard）。 */
	static bool TryBeginTrickForTest(
		FHeroKillBattle& Battle,
		int32 TrickCardId,
		const TArray<FHeroKillTrickTarget>& Targets,
		const TArray<FString>& NullifyCardIds,
		FString& OutError);

	/** 仅测试夹具：低层装备替换入口（用于 S15/S19A 底层单测；正式出牌统一走 FHeroKillCardPlayDispatcher::TryPlayCard）。 */
	static bool TryReplaceEquipmentForTest(
		FHeroKillBattle& Battle,
		int32 Seat,
		int32 EntityCardId,
		EHeroKillEquipmentSlot Slot,
		FString& OutError);

	/** 仅测试夹具：低层延时牌放置入口（用于 S15/S19A 底层单测；正式出牌统一走 FHeroKillCardPlayDispatcher::TryPlayCard）。 */
	static bool TryPlaceDelayedForTest(
		FHeroKillBattle& Battle,
		const FHeroKillDelayedBinding& Binding,
		int32 TargetSeat,
		FString& OutError);

	/** 仅测试夹具：低层主动用药入口（用于 S19A 底层单测；正式出牌统一走 FHeroKillCardPlayDispatcher::TryPlayCard）。 */
	static bool TryUseRecoverCardForTest(
		FHeroKillBattle& Battle,
		int32 Seat,
		int32 EntityCardId,
		int32 Amount,
		FString& OutError);
	/** 仅测试夹具：获取可写技能注册表（用于 Step 20 登记额外来源实例或制造禁用/离区边界）。 */
	static FHeroKillSkillRegistry& GetSkillRegistryMutableForTest(FHeroKillBattle& Battle);

#if WITH_DEV_AUTOMATION_TESTS
	/** 仅测试夹具：为下一次技能万分比判定设置一次性强制结果（仅自动化测试构建启用，正式发布构建剔除）。 */
	static void SetNextSkillRollOverrideForTest(
		FHeroKillBattle& Battle,
		EHeroKillPermyriadForce Force,
		int32 ForcedSample = 0);
#endif
};
