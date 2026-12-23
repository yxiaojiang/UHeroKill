// 版权与工程归属：HeroKill
// 职责：声明伤害修正流水线、基于局内 CardsById 共用救援名单的濒死求救，以及死亡优先终局。
// 依赖：对局事件栈、统一响应类型与唯一移牌入口。求救响应统一经 FHeroKillBattle::TrySubmitResponse 进入。
// 生命周期边界：最终伤害为 0 时不扣血、不派发伤害后事件；无人救回时先清区判死亡并立即写入一次终局。

#pragma once

#include "CoreMinimal.h"
#include "Cards/HeroKillRuntimeCards.h"
#include "Events/HeroKillEventTypes.h"

class FHeroKillBattle;

/**
 * 一次伤害的输入。
 * 职责：携带伤害来源、目标、基础伤害与来源/目标两侧修正。救援名单统一由局内 CardsById 派生。
 * 依赖：无。
 * 生命周期边界：调用期间的临时值。
 */
struct HEROKILLCORE_API FHeroKillDamageRequest
{
	/** 伤害来源座位。 */
	int32 SourceSeat = -1;

	/** 受伤座位。 */
	int32 TargetSeat = -1;

	/** 基础伤害。流水线的第一段。 */
	int32 BaseDamage = 0;

	/** 来源侧增减伤。正数增伤，负数减伤。 */
	int32 SourceModifier = 0;

	/** 目标侧增减伤。在来源修正之后再加。 */
	int32 TargetModifier = 0;
};

/**
 * 伤害、濒死与死亡终局。
 * 职责：按基础→来源→目标顺序计算最终伤害；濒死时统一使用局内共用救援名单；死亡时先清区判终局再收尾父事件。
 * 依赖：FHeroKillBattle。
 * 生命周期边界：静态入口，不拥有对局。
 */
class HEROKILLCORE_API FHeroKillDamagePlay
{
public:
	/**
	 * 计算最终伤害。
	 * 参数：BaseDamage、SourceModifier、TargetModifier 按此顺序相加。
	 * 返回值：不低于 0。为 0 时不得扣血，也不得派发伤害后事件。
	 */
	static int32 ComputeFinalDamage(int32 BaseDamage, int32 SourceModifier, int32 TargetModifier);

private:
	friend class FHeroKillBattle;
	friend class FHeroKillStrikePlay;
	friend class FHeroKillTrickPlay;
	friend class FHeroKillDelayedPlay;
	friend class FHeroKillSkillExecutor;
	friend class FHeroKillBattleTestAccessor;
	friend class FHeroKillDyingExclusive;
	friend class FHeroKillEventResumeRouter;
	friend class FHeroKillSkillInteraction;
	friend class FHeroKillOfficialTrickPlay;

	/**
	 * 内部伤害结算入口（仅限活动进攻/锦囊续体与测试夹具调用，严禁作为外部顶层命令绕过挂起闸门）。
	 * 参数：Battle - 当前对局；Request - 伤害输入；OutError - 失败原因。
	 * 返回值：结算已处理返回 true。若濒死将触发新事件，先检事件预算再扣血。
	 */
	static bool Apply(FHeroKillBattle& Battle, const FHeroKillDamageRequest& Request, FString& OutError);

	/**
	 * 给进行中的杀牌装上来源与目标侧增减伤修正（仅供内部测试夹具，救援名单统一从 CardsById 派生）。
	 * 参数：Battle - 当前对局；SourceModifier、TargetModifier - 伤害修正；OutError - 失败原因。
	 * 返回值：进攻仍在等待防御时返回 true。
	 */
	static bool TryArmStrikeModifiers(
		FHeroKillBattle& Battle,
		int32 SourceModifier,
		int32 TargetModifier,
		FString& OutError);

	/**
	 * 在已经有人死亡离场、且还没有终局时写入胜负（全局仅写入一次，仅供内部续体与测试夹具）。
	 * 参数：Battle - 当前对局；OutError - 失败原因。
	 * 返回值：本次新写入终局返回 true；重复调用返回 false 且不改结局与计数。
	 */
	static bool TrySettleDeathOutcome(FHeroKillBattle& Battle, FString& OutError);

	/** 由 FHeroKillBattle::TrySubmitResponse 在预检通过并关闭请求后调用的濒死求救续体。 */
	static bool ContinueAfterResponse(FHeroKillBattle& Battle, const FHeroKillResponse& Response, FString& OutError);

	/** Step 28A：带实伤前整笔转伤窗口的伤害入口（保留原 SourceSeat，仅转移整笔伤害至新目标）。 */
	static bool TryApplyWithTransfer(
		FHeroKillBattle& Battle,
		const FHeroKillDamageRequest& Request,
		bool bAllowWholeTransfer,
		bool bContinueAfterActorDeath,
		FString& OutError);

	/** Step 28A：处理整笔转伤响应（Transfer / Pass）并恢复活跃伤害帧。 */
	static bool ContinueAfterTransferResponse(FHeroKillBattle& Battle, const FHeroKillResponse& Response, FString& OutError);

	/** Step 28A：从栈顶 Damage 帧继续执行实伤与收尾。 */
	static bool ResumeActiveDamage(FHeroKillBattle& Battle, FString& OutError);

	/** S28A-R1-01 (K16)：嵌套打断返回濒死帧后，跳过已死救援席位并继续推进或收尾当前求药轮次。 */
	static bool ResumeDyingRescue(FHeroKillBattle& Battle, FString& OutError);

	/** S28A-R1-01 (K16)：推进求药轮次（重开新轮或确认死亡/B83 终局并收尾父帧），与 ContinueAfterResponse 共用。 */
	static bool AdvanceOrFinalizeDyingRound(FHeroKillBattle& Battle, struct FHeroKillPlayerState* DyingPlayer, FString& OutError);

	/** S28A-R1-03 (B289)：自减体力（非伤害体力流失）后结算独立技能伤害（支持 1 血自减濒死与终局中断）。 */
	static bool TrySelfLossThenSkillDamage(
		FHeroKillBattle& Battle,
		int32 ActorSeat,
		int32 LossAmount,
		int32 TargetSeat,
		int32 SkillDamageAmount,
		bool bContinueAfterActorDeath,
		FString& OutError);

	static bool MoveOne(
		FHeroKillBattle& Battle,
		int32 EntityCardId,
		const FHeroKillCardLocation& From,
		const FHeroKillCardLocation& To,
		uint64 EventId,
		const TCHAR* Reason,
		FString& OutError);

	static bool DispatchPostDamage(FHeroKillBattle& Battle, int32 SourceSeat, int32 TargetSeat, FString& OutError);
	static bool CompleteDeferredParent(FHeroKillBattle& Battle, bool bDamageRootOwned, uint64 DamageRootEventId, FString& OutError);
	static bool EnsureDamageParent(FHeroKillBattle& Battle, FString& OutError);
	static bool AskRescue(FHeroKillBattle& Battle, FString& OutError);
	static bool FinishParent(FHeroKillBattle& Battle, bool bDispatchPostDamage, FString& OutError);
	static bool ClearSeatZones(FHeroKillBattle& Battle, int32 Seat, FString& OutError);
};
