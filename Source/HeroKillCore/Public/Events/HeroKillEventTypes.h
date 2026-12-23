// 版权与工程归属：HeroKill
// 职责：定义待确认意图、事件帧、外部决策请求、统一响应载荷、内部故障注入点与轮末结局。
// 依赖：UE Core 与 HeroKillRuntimeCards.h（区域枚举）。
// 生命周期边界：值类型，由对局持有。取消意图时这些对象可以清空，但不反向改牌。

#pragma once

#include "CoreMinimal.h"
#include "Cards/HeroKillRuntimeCards.h"

/**
 * 挂起决策请求的类型。
 * 职责：将防御、濒死求救、锦囊抵消、目标选牌与 Step 28A 判定/阶段/嵌套响应显式区分，防止跨类型误提交。
 * 依赖：无。
 * 生命周期边界：编译期枚举常量。
 */
enum class EHeroKillRequestKind : uint8
{
	/** 无挂起请求，或测试夹具中的通用挂起。 */
	None = 0,

	/** 基础进攻牌等待目标防御或放弃。 */
	StrikeDefend,

	/** 濒死求救等待指定座位交救援牌或放弃。 */
	DyingRescue,

	/** 锦囊目标等待抵消或放行生效。 */
	TrickNullify,

	/** 目标区域选牌请求（19B 启用）。 */
	SelectTargetCard,

	/** 被动可选技能（含概率可选技）的第一步「是否发动技能」确认请求（Step 20 启用）。 */
	SkillConfirm,

	/** 技能判定成功后的后续效果目标或分支选择请求（Step 20 启用）。 */
	SkillEffectTarget,

	/** Step 28A：翻牌判定前的取消询问（Cancel / Pass）。 */
	JudgmentBeforeCancel,

	/** Step 28A：翻牌判定后的改判询问（Modify / Pass）。 */
	JudgmentModify,

	/** Step 28A：六阶段挂起窗口（摸牌替代/修正、弃牌后换牌、结束摸牌/选人）。 */
	PhaseChoice,

	/** Step 28A：决斗轮询出杀响应（PlayStrike / Pass）。 */
	DuelRespond,

	/** Step 28A：借刀内嵌攻击响应（Attack / Pass）。 */
	BorrowAttackRespond,

	/** Step 28A：五谷亮牌池选牌响应（Pick）。 */
	PoolSelectCard,

	/** Step 28A：实伤前整笔转伤询问（Transfer / Pass）。 */
	TransferDamageRespond,

	/** Step 28A：伤害/救回后的取牌窗口（TakeCard / Pass）。 */
	TakeSettlementCard,

	/** Step 28B：同人同级可选技由持有者自选顺序（SubmitOrder）。 */
	SkillOrderChoice,

	/** Step 28B：暗拼点封存手牌（Seal / Pass）。 */
	PindianSeal,

	/** Step 28B：攻心先猜花色（Guess）。 */
	GongxinGuess,

	/** Step 28B：舍身摸牌直接分配（Assign）。 */
	SheshenAssign,

	/** Step 28B：濒死求药前的诀别窗口（Farewell / Pass）。 */
	DyingFarewell,

	/** 群体锦囊（烽火狼烟/万箭齐发）逐目标响应窗口（Respond / Pass）。 */
	AoeTrickRespond
};

/**
 * 牌的使用方式（Step 28B）。
 * 职责：区分原生实体、技能转化、奸雄仿用、响应打出与费用弃置，供 B414 等来源判定读取。
 * 依赖：无。
 * 生命周期边界：编译期枚举常量。
 */
enum class EHeroKillUsageMode : uint8
{
	/** 原生实体牌使用或打出。 */
	Native = 0,

	/** 技能转化视为牌。 */
	Convert,

	/** 仿用本回合主动牌（奸雄类）。 */
	Imitate,

	/** 响应窗口打出。 */
	Respond,

	/** 作为费用或弃置，不算使用。 */
	Cost
};

/**
 * 事件栈帧类型（Step 28A）。
 * 职责：由栈顶 FrameKind + EventId + ResumeCursor 唯一决定恢复路由，替代全局活动标志猜测。
 * 依赖：无。
 * 生命周期边界：编译期枚举常量。
 */
enum class EHeroKillEventFrameKind : uint8
{
	/** 兼容原有测试夹具的通用帧。 */
	Generic = 0,

	/** 六阶段推进与挂起窗口帧。 */
	TurnPhase,

	/** 延时锦囊结算帧（持有暂驻结算区的延时牌）。 */
	DelayedCard,

	/** 四步真实翻牌判定帧。 */
	Judgment,

	/** 基础攻击/嵌套攻击/借刀攻击帧。 */
	Strike,

	/** 伤害结算与整笔转伤帧。 */
	Damage,

	/** 濒死求药帧。 */
	Dying,

	/** 锦囊/决斗/借刀/五谷/多层无懈帧。 */
	Trick,

	/** 技能触发队列帧。 */
	SkillTrigger,

	/** 目标选牌帧。 */
	CardSelect,

	/** Step 28B：拼点、攻心、舍身等主动交互帧。 */
	Interaction
};

/**
 * 判定来源类型（Step 28A）。
 * 职责：区分延时牌留置、技能来源回合末封锁与防具仅本次机会禁重判三种取消语义。
 * 依赖：无。
 * 生命周期边界：编译期枚举常量。
 */
enum class EHeroKillJudgmentSourceKind : uint8
{
	/** 延时锦囊：翻前取消后原位留置、本阶段跳过且不传递。 */
	Delayed = 0,

	/** 英雄/装备技能：翻前取消后封锁该持有者该来源至本回合末。 */
	Skill,

	/** 防具判定：翻前取消仅消耗本次防御机会的判定，仍可打闪，下次独立机会可再判。 */
	Armor
};

/**
 * 确定性故障注入点（仅测试夹具使用）。
 * 职责：在无头自动化测试中复现已写状态后的不可恢复内部失败，验证异常封口语义。
 * 依赖：无。
 * 生命周期边界：编译期枚举，正式对局恒为 None。
 */
enum class EHeroKillFaultInjectionPoint : uint8
{
	/** 不注入任何故障。 */
	None = 0,

	/** 响应预检通过并关闭请求后、续体推进阶段注入不可恢复内部失败。 */
	AfterResponseCommit,

	/** 跨堆摸牌完成弃牌回收移牌后、第二段补摸前注入失败。 */
	DrawAfterRecycleBeforeSecondTake,

	/** 延时判定完成翻牌与弃置延时牌后、后续摸牌前注入失败。 */
	DelayedAfterDiscardBeforeDraw
};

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
 * 尚未正式提交的主动技能意图（Step 20）。
 * 职责：在出牌阶段记住待确认的主动技能实例、费用牌与目标；提交前取消不扣费、不计次、不推进随机流。
 * 依赖：UE Core。
 * 生命周期边界：对局内的临时值，取消或提交后清空。
 */
struct HEROKILLCORE_API FHeroKillActiveSkillIntent
{
	/** 是否有一笔待确认的主动技能意图。 */
	bool bActive = false;

	/** 发动技能的座位。 */
	int32 ActorSeat = -1;

	/** 选中的技能稳定实例 ID。 */
	uint64 StableInstanceId = 0ULL;

	/** 准备支付费用的手牌实体 ID 列表（提交前仍在手牌区，不移动）。 */
	TArray<int32> CostEntityCardIds;

	/** 选中的目标座位（无目标时为 -1）。 */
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

	/** 本帧语义类型，由栈顶统一恢复路由读取（Step 28A）。 */
	EHeroKillEventFrameKind FrameKind = EHeroKillEventFrameKind::Generic;

	/** 本帧恢复到的步骤游标。 */
	int32 ResumeCursor = 0;

	/** 当前正在等待的子事件号；0 表示未等待特定子事件（Step 28A）。 */
	uint64 WaitingChildEventId = 0ULL;

	/** 为 true 时子事件刚出栈并留下一次性待消费结果，消费后立即清零（Step 28A）。 */
	bool bChildResultPending = false;

	/** 子事件带回的轻量结果码（各帧按约定解释，无堆分配）。 */
	uint8 LastChildOutcome = 0;

	/** 压入子事件时从父帧抄下的游标。只在该子事件第一次出栈时写回父帧。 */
	int32 SavedParentCursor = 0;

	/** 为 true 时，本帧出栈还要把游标还给父帧。还过一次后就不再还。 */
	bool bRestoreParentOnPop = false;

	/** 为 true 时本帧正在等外部响应，不能继续往下跑。 */
	bool bSuspended = false;
};

/**
 * 目标选牌请求中的脱敏候选条目（19B）。
 * 职责：装备区与判定区为明牌，公开 PublicEntityCardId；对手手牌为暗牌，仅公开不透明 HandOpaqueToken，严禁泄露 CardId/Suit/Rank。
 * 依赖：EHeroKillCardZone。
 * 生命周期边界：隶属于 FHeroKillDecisionRequest，请求关闭后作废。
 */
struct HEROKILLCORE_API FHeroKillSelectCandidate
{
	/** 候选所在区域（仅限 Hand / Equipment / Judgment）。 */
	EHeroKillCardZone Zone = EHeroKillCardZone::Hand;

	/** 明牌区域（Equipment / Judgment）的实体牌 ID；暗手牌恒为 0。 */
	int32 PublicEntityCardId = 0;

	/** 暗手牌（Hand）的不透明盲选令牌（1 起递增）；明牌区域恒为 0。 */
	int32 HandOpaqueToken = 0;
};

/**
 * 挂起后发给外部的决策请求。
 * 职责：携带对局号、递增序号、响应座位、请求类型、绑定事件号、允许动作列表与脱敏选牌候选。
 * 依赖：EHeroKillRequestKind、FHeroKillSelectCandidate 与 UE Core 字符串数组。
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

	/** 本次挂起请求对应的业务类型。 */
	EHeroKillRequestKind Kind = EHeroKillRequestKind::None;

	/** 绑定挂起事件帧的事件号。 */
	uint64 SourceEventId = 0ULL;

	/** 允许的动作名。 */
	TArray<FString> AllowedActions;

	/** 目标选牌请求（SelectTargetCard）的目标座位；其余请求为 -1。 */
	int32 TargetSeat = -1;

	/** 目标选牌请求（SelectTargetCard）的脱敏候选列表；暗手牌不泄露牌面信息。 */
	TArray<FHeroKillSelectCandidate> SelectCandidates;

	/** 技能确认或效果选择请求对应的稳定实例 ID（Step 20；非技能请求为 0）。 */
	uint64 SkillInstanceId = 0ULL;

	/** 技能确认或效果选择请求对应的技能定义 ID（Step 20；非技能请求为空）。 */
	FString SkillDefId;

	/** SkillEffectTarget 阶段允许选择的目标座位列表（Step 20）。 */
	TArray<int32> AllowedTargetSeats;

	/** SkillEffectTarget 阶段允许选择的分支名列表（Step 20）。 */
	TArray<FString> AllowedBranches;

	/** Step 28A：五谷等亮牌池选牌请求的公开候选实体 ID 列表。 */
	TArray<int32> PoolCardIds;

	/** Step 28A：判定前取消或改判窗口当前展示的实体牌 ID。 */
	int32 JudgmentEntityCardId = 0;

	/** Step 28A：判定来源类型（延时/技能/防具）。 */
	EHeroKillJudgmentSourceKind JudgmentSourceKind = EHeroKillJudgmentSourceKind::Delayed;

	/** Step 28A：判定来源标识（延时牌名/技能来源 ID/防具 ID）。 */
	FString JudgmentSourceId;

	/** S28A-R1-06：翻后改判窗口当前询问的独立来源标识（配合 ResponderSeat 构成唯一来源键）。 */
	FString JudgmentModifySourceId;

	/** Step 28B：单项放弃的后果说明，供界面区分 Decline 与 Cancel。 */
	FString DeclineConsequence;

	/** Step 28B：进入支付选牌后取消的后果说明。 */
	FString CancelConsequence;

	/** Step 28B：同级自选顺序窗口中待排序的技能实例号。 */
	TArray<uint64> PendingSkillInstanceIds;

	/** Step 28B：本次窗口推导出的视为牌名；客户端不得自报合法结果。 */
	FString DerivedTreatedAsCardId;
};

/**
 * 外部调用方提交给统一响应入口的响应载荷。
 * 职责：显式携带对局号、请求序号、响应座位、请求类型、动作、交牌实体与目标区槽位，杜绝内部偷读序号。
 * 依赖：EHeroKillRequestKind、EHeroKillCardZone。
 * 生命周期边界：调用期间的临时值。
 */
struct HEROKILLCORE_API FHeroKillResponse
{
	/** 目标对局号。必须与当前对局及挂起请求一致。 */
	uint64 BattleId = 0ULL;

	/** 目标请求序号。必须与当前挂起请求一致。 */
	uint64 RequestSeq = 0ULL;

	/** 提交响应的座位。必须与当前挂起请求的 ResponderSeat 一致。 */
	int32 ResponderSeat = -1;

	/** 声明响应的请求类型。必须与当前挂起请求的 Kind 一致。 */
	EHeroKillRequestKind Kind = EHeroKillRequestKind::None;

	/** 选择的动作名（如 Defend / Pass / Rescue / Nullify / Resolve）。 */
	FString ChosenAction;

	/** 交牌类动作使用的实体牌 ID（Pass / Resolve 时忽略）。 */
	int32 EntityCardId = 0;

	/** 目标选牌类动作使用的目标区域（19B 启用）。 */
	EHeroKillCardZone TargetZone = EHeroKillCardZone::DrawPile;

	/** 目标选牌类动作使用的目标槽位或实体 ID（19B 启用）。 */
	int32 TargetSlotOrEntityId = 0;

	/** 确认发动可选技能时用于支付费用的手牌实体 ID 列表（Step 20 启用）。 */
	TArray<int32> CostEntityCardIds;

	/** SkillEffectTarget 阶段选中的目标座位（Step 20 启用；无目标时为 -1）。 */
	int32 ChosenTargetSeat = -1;

	/** SkillEffectTarget 阶段选中的分支名（Step 20 启用；无分支时为空）。 */
	FString ChosenBranch;

	/** Step 28B：有序 0..N 底牌。与 EntityCardId 同时声明视为双重声明并拒绝。 */
	TArray<int32> BaseEntityCardIds;

	/** Step 28B：来源技能或装备实例号；零底牌响应必须提供合法来源。 */
	uint64 SourceInstanceId = 0ULL;

	/** Step 28B：使用方式。缺省 Native，旧单牌适配保持该值。 */
	EHeroKillUsageMode UsageMode = EHeroKillUsageMode::Native;

	/** Step 28B：多目标座位列表（狼牙棒等）；空则回退 ChosenTargetSeat。 */
	TArray<int32> ChosenTargetSeats;

	/** Step 28B：同级自选顺序提交的技能实例号。 */
	TArray<uint64> OrderedSkillInstanceIds;

	/** Step 28B：攻心猜测的花色。 */
	EHeroKillCardSuit GuessedSuit = EHeroKillCardSuit::None;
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

	/** 满轮平局的轮数上限，且前面的终局条件都不成立。 */
	DrawRoundLimit,

	/** 单次操作超过事件预算。这是异常暂停，不是平局。 */
	BudgetExceeded,

	/** 多人双阵营模式：敌方全灭且我方/真人存活。 */
	AllyWin,

	/** 多人双阵营模式：真人阵亡（立即终局）或我方全灭且敌方存活。 */
	EnemyWin
};

/**
 * 预算超限时的诊断快照。
 * 职责：保留触发 BudgetExceeded 时的对局号、初始种子、随机流偏移、阶段座位、根命令、完整事件链与输入序列，供确定性复现。
 * 依赖：EHeroKillTurnPhase。
 * 生命周期边界：由 FHeroKillBattle 持有；开局清空，仅在 CheckEventBudget 触发超限时写入。
 */
struct HEROKILLCORE_API FHeroKillBudgetDiagnostic
{
	/** 是否已记录有效的预算超限诊断快照。 */
	bool bValid = false;

	/** 触发超限的对局 ID。 */
	uint64 BattleId = 0ULL;

	/** 本局开局随机种子（配合 InputSequence 可从头复现）。 */
	uint64 BattleSeed = 0ULL;

	/** 超限拦截瞬间洗牌流已消耗的原始抽数。 */
	uint64 ShuffleRngDraws = 0ULL;

	/** 超限拦截瞬间技能流已消耗的原始抽数。 */
	uint64 SkillRngDraws = 0ULL;

	/** 超限拦截瞬间电脑流已消耗的原始抽数。 */
	uint64 AiRngDraws = 0ULL;

	/** 触发超限时的当前行动座位。 */
	int32 ActiveSeat = -1;

	/** 触发超限时的当前阶段枚举值（对应 EHeroKillTurnPhase）。 */
	uint8 Phase = 0;

	/** 拦截瞬间当前根操作已累计的事件数。 */
	int32 OperationEventCount = 0;

	/** 导致超限的新增事件需求数。 */
	int32 NeededEvents = 0;

	/** 本局配置的单次操作事件预算上限。 */
	int32 EventStackBudget = 0;

	/** 触发超限的根操作命令描述。 */
	FString RootCommand;

	/** 当前根操作按分配顺序记录的完整事件号链（含浅栈循环已弹出的子事件）。 */
	TArray<uint64> OperationEventChain;

	/** 当前根操作期间的根命令及已提交响应输入序列。 */
	TArray<FString> OperationInputs;

	/** 本局从开局起累计记录的已提交命令与响应输入序列。 */
	TArray<FString> InputSequence;

	/** 当前根操作期间按顺序记录的技能触发事件链描述（Step 21：用于定位异常递归/互锁循环）。 */
	TArray<FString> TriggerEventTrace;

	/** 超限拦截瞬间的局面快照：兼容保留双座位字段，并记录 2～7 人全部座位体力与手牌数。 */
	int32 Seat0Hp = 0;
	int32 Seat1Hp = 0;
	int32 Seat0HandCount = 0;
	int32 Seat1HandCount = 0;
	TArray<int32> SeatHps;
	TArray<int32> SeatHandCounts;
	int32 DrawPileCount = 0;
	int32 DiscardPileCount = 0;
};
