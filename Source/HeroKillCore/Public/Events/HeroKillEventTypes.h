// 版权与工程归属：HeroKill
// 职责：定义待确认意图、事件帧、外部决策请求和轮末结局。不负责逐牌伤害。
// 依赖：UE Core。
// 生命周期边界：值类型，由对局持有。取消意图时这些对象可以清空，但不反向改牌。

#pragma once

#include "CoreMinimal.h"

/**
 * 尚未正式提交的出牌意图。
 * 职责：记住选中的牌和目标，提交前可以整笔取消。
 * 依赖：无。
 * 生命周期边界：对局内的一块临时值。取消后不再存在。
 */
struct HEROKILLCORE_API FHeroKillPlayIntent
{
	/** 是否有一笔待确认意图。 */
	bool bActive = false;

	/** 选牌的座位。 */
	int32 ActorSeat = -1;

	/** 选中的实体牌。取消时它必须还在原区域。 */
	int32 CardEntityId = 0;

	/** 选中的目标座位。没有目标时为 -1。 */
	int32 TargetSeat = -1;
};

/**
 * 已经正式提交的事件帧。
 * 职责：记录事件号、父事件号，以及子事件返回时要恢复的游标。
 * 依赖：无。
 * 生命周期边界：只存在于对局事件栈里。出栈后不再被第二次恢复。
 */
struct HEROKILLCORE_API FHeroKillEventFrame
{
	/** 单调递增的事件号。正式提交后才分配。 */
	uint64 EventId = 0ULL;

	/** 父事件号。根事件为 0。 */
	uint64 ParentEventId = 0ULL;

	/** 本帧恢复到的步骤游标。 */
	int32 ResumeCursor = 0;

	/** 压入子事件时从父帧抄下的游标。只在该子事件第一次出栈时写回父帧。 */
	int32 SavedParentCursor = 0;

	/** 为 true 时，本帧出栈还要把游标还给父帧。还过一次后就不再还。 */
	bool bRestoreParentOnPop = false;

	/** 为 true 时本帧正在等外部响应，不能继续往下跑。 */
	bool bSuspended = false;
};

/**
 * 挂起后发给外部的决策请求。
 * 职责：携带对局号、递增序号、响应座位和允许的动作。
 * 依赖：UE Core 字符串数组。
 * 生命周期边界：同一时刻最多一笔未完成请求。提交后关闭，重复提交无效。
 */
struct HEROKILLCORE_API FHeroKillDecisionRequest
{
	/** 是否仍在等待响应。 */
	bool bOpen = false;

	/** 发出请求时的对局号。 */
	uint64 BattleId = 0ULL;

	/** 本局单调递增的请求序号。过期序号不能再用。 */
	uint64 RequestSeq = 0ULL;

	/** 唯一允许提交响应的座位。 */
	int32 ResponderSeat = -1;

	/** 允许的动作名。 */
	TArray<FString> AllowedActions;
};

/**
 * 轮末或预算异常的结局。
 * 职责：把死亡、两种规则平局和预算异常分开。预算异常不是平局。
 * 依赖：无。
 * 生命周期边界：编译期枚举。None 表示这一轮还没终局。
 */
enum class EHeroKillMatchOutcome : uint8
{
	/** 尚未终局。 */
	None = 0,

	/** 座位 0 存活且座位 1 已死亡。 */
	Seat0Win,

	/** 座位 1 存活且座位 0 已死亡。 */
	Seat1Win,

	/** 双方同死，优先于后面的规则平局。 */
	TieDeath,

	/** 双堆皆空且这一轮没有实质进展。 */
	DrawExhausted,

	/** 已完成轮数达到上限，且前面的终局条件都不成立。 */
	DrawRoundLimit,

	/** 单次操作超过事件预算。这是异常暂停，不是平局。 */
	BudgetExceeded
};
