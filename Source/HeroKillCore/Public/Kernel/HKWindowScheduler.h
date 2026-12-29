// 版权与工程归属：HeroKill
// 职责：实现统一原子窗口调度器 FHKWindowScheduler，覆盖 B68 排序、专项依赖成环拒绝、同席同级自选顺序、双点重验（含暂缺费用保留）及 B65/B71/B72 支付取消范围。
// 依赖：仅依赖 UE Core 与 HKSourceRegistry.h。零 UObject、零浮点、零 I/O。
// 生命周期边界：纯值类型窗口会话，每条触发机会帧独立持有，不与父子机会共享取消状态。

#pragma once

#include "CoreMinimal.h"
#include "Kernel/HKSourceRegistry.h"

/**
 * 机会状态机枚举（对齐 006 28C-04 机会状态契约）。
 */
enum class EHKOpportunityStatus : uint8
{
	Pending = 0,
	WaitingConfirm,
	Confirmed,
	Executing,
	Completed,
	Declined,
	Cancelled,
	Invalidated
};

/**
 * 明文专项依赖边（BeforeSkillId 必须先于 AfterSkillId）。
 */
struct HEROKILLCORE_API FHKSpecialDepEdge
{
	FString BeforeSkillId;
	FString AfterSkillId;
};

/**
 * 统一事件窗口调度器（纯值类型，单机会独立实例）。
 * 职责：
 * 1. 按 B68 排序：PhaseOrder → 明文专项依赖 → StartSeat 起逆时针席位 → 同席强制先于可选 → 强制按 Priority 降序 → 稳定业务键。
 * 2. 管理机会键状态机与防重（多兼容入口命中同一机会键绝不重复执行或重复询问）。
 * 3. 管理暂缺费用可重验、单项放弃、支付中取消（仅关本人本机会剩余可选，保留强制与他席）及同席同级可选自选顺序。
 */
class HEROKILLCORE_API FHKWindowScheduler
{
public:
	/**
	 * 校验一组明文专项依赖边是否存在环路；若存在环路返回 false 并指出冲突项。
	 */
	static bool ValidateSpecialDependencies(
		const TArray<FHKSpecialDepEdge>& Edges,
		FString& OutError);

	/**
	 * 校验并计算明文专项依赖边的分层排序值（BeforeSkillId 严格大于 AfterSkillId）。
	 * 供各内核共用，确保校验与排序计算同源一致。
	 */
	static bool ComputeSpecialDependencyOrders(
		const TArray<FHKSpecialDepEdge>& Edges,
		TMap<FString, int32>& OutOrderBySkillId,
		FString& OutError);

	/**
	 * 基于当前窗口实际可执行候选集合计算有效专项依赖分层：
	 * 仅当边的 BeforeSkillId 与 AfterSkillId 均在 ActiveSkillIds 内时才产生提级约束，
	 * 避免缺席依赖把无关后席错误提级到早席之前（同时仍对整张依赖图执行成环校验）。
	 */
	static bool ComputeEffectiveSpecialDependencyOrders(
		const TArray<FHKSpecialDepEdge>& Edges,
		const TSet<FString>& ActiveSkillIds,
		TMap<FString, int32>& OutOrderBySkillId,
		FString& OutError);

	/**
	 * 按 B68 契约对候选数组执行确定性排序（不依赖注册顺序与槽位号）。
	 */
	static void SortCandidatesB68(
		TArray<FHKCandidateEntry>& InOutCandidates,
		int32 StartSeat,
		int32 SeatCount);

	/** 初始化一个新的触发机会窗口。 */
	void OpenWindow(
		uint64 InFactId,
		int32 InStartSeat,
		int32 InSeatCount,
		TArray<FHKCandidateEntry> InCandidates);

	/** 重置窗口状态。 */
	void Reset();

	/** 获取当前排序后的候选列表。 */
	const TArray<FHKCandidateEntry>& GetOrderedCandidates() const { return OrderedCandidates; }

	/**
	 * 检查当前队首是否存在同席同级（非强制、相同 PhaseOrder/SpecialDepOrder/OwnerSeat/Priority）需由持有者自选顺序的候选组。
	 */
	bool NeedsOwnerOrderChoice(int32& OutSeat, TArray<FHKCandidateEntry>& OutTieGroup) const;

	/**
	 * 携带实时可执行判定谓词的同席同级自选顺位检查：仅将当前实时可执行的候选纳入选序菜单，
	 * 过滤暂缺费用项（同时保留其 Pending 状态以待后续补足重验）。
	 */
	bool NeedsOwnerOrderChoice(
		TFunctionRef<bool(const FHKCandidateEntry&)> IsExecutableFn,
		int32& OutSeat,
		TArray<FHKCandidateEntry>& OutTieGroup) const;

	/**
	 * 提交持有者对同席同级可选组的自选执行顺序（校验集合完全匹配且无重复）。
	 */
	bool TryApplyOwnerOrderChoice(
		int32 Seat,
		const TArray<uint64>& OrderedInstanceIds,
		FString& OutError);

	/**
	 * 携带实时可执行判定谓词的同席同级自选顺位提交：仅重排当前实时可执行的候选子集，
	 * 暂缺费用项原位保持 Pending 不受影响。
	 */
	bool TryApplyOwnerOrderChoice(
		int32 Seat,
		const TArray<uint64>& OrderedInstanceIds,
		TFunctionRef<bool(const FHKCandidateEntry&)> IsExecutableFn,
		FString& OutError);

	/**
	 * 选出下一条可执行候选并执行实时重验。
	 * 参数：
	 * - RecheckFn(Entry, bOutTransientShortage, OutReason)：返回 true 表示通过重验；返回 false 且 bOutTransientShortage=true 表示暂缺费用（保留待后续重验）；返回 false 且 bOutTransientShortage=false 表示永久失效并标 Invalidated。
	 * - OutNext：输出下一条可执行候选。
	 * - bOutWindowClosed：当所有项均已终态或仅剩无法推进的暂缺费用项时置 true（防忙循环）。
	 * 返回值：找到可执行项返回 true；无可执行项（已关闭）返回 false。
	 */
	bool TrySelectNextExecutable(
		TFunctionRef<bool(const FHKCandidateEntry&, bool& bOutTransientShortage, FString& OutReason)> RecheckFn,
		FHKCandidateEntry& OutNext,
		bool& bOutWindowClosed);

	/** 兼容入口防重查询：检查指定机会键是否已登记非 Pending 状态。 */
	bool IsOpportunityAlreadyHandled(const FHKOpportunityKey& Key, EHKOpportunityStatus& OutStatus) const;

	/** 标记某项进入等待确认或已确认或执行中或完成或失效。 */
	void SetOpportunityStatus(const FHKOpportunityKey& Key, EHKOpportunityStatus Status);

	/** 单项放弃：仅关闭该机会键，不影响本人本机会其他候选。 */
	void MarkSingleItemDeclined(const FHKOpportunityKey& Key);

	/**
	 * 进入支付选牌后取消（B65/B71/B72）：
	 * - 若为强制项，拒绝取消返回 false；
	 * - 若为可选项，关闭该席位在本机会内所有剩余未决可选，不影响强制项、其他席位与子/新机会。
	 */
	bool TryCancelAfterEnteringPayment(
		const FHKOpportunityKey& Key,
		bool bIsMandatory,
		int32 OwnerSeat,
		FString& OutError);

	bool IsSeatOptionalCancelled(int32 Seat) const { return CancelledOptionalSeats.Contains(Seat); }
	bool IsOrderGroupResolved(const FString& GroupKey) const { return ResolvedOrderGroups.Contains(GroupKey); }
	uint64 GetFactId() const { return FactId; }
	const TMap<FHKOpportunityKey, EHKOpportunityStatus>& GetOpportunityStates() const { return OpportunityStates; }
	const TSet<int32>& GetCancelledOptionalSeats() const { return CancelledOptionalSeats; }
	const TSet<FString>& GetResolvedOrderGroups() const { return ResolvedOrderGroups; }

private:
	static FString MakeOrderGroupKey(const FHKCandidateEntry& Entry);

	uint64 FactId = 0ULL;
	int32 StartSeat = 0;
	int32 SeatCount = 2;
	TArray<FHKCandidateEntry> OrderedCandidates;
	TMap<FHKOpportunityKey, EHKOpportunityStatus> OpportunityStates;
	TSet<int32> CancelledOptionalSeats;
	TSet<FString> ResolvedOrderGroups;
};
