// 版权与工程归属：HeroKill
// 职责：实现 FHKWindowScheduler 的 B68 确定性排序、专项依赖成环校验、同席同级自选序、实时重验与 B65/B71/B72 取消语义。
// 依赖：HKWindowScheduler.h 与 UE Core。
// 生命周期边界：纯值类型无全局状态，零 UObject、零浮点、零 I/O。

#include "Kernel/HKWindowScheduler.h"

namespace HKWindowSchedulerInternal
{
	int32 ComputeSeatDistance(int32 Seat, int32 StartSeat, int32 SeatCount)
	{
		if (SeatCount <= 0)
		{
			return Seat;
		}
		const int32 NormalizedStart = ((StartSeat % SeatCount) + SeatCount) % SeatCount;
		const int32 NormalizedSeat = ((Seat % SeatCount) + SeatCount) % SeatCount;
		return (NormalizedSeat - NormalizedStart + SeatCount) % SeatCount;
	}
}

bool FHKWindowScheduler::ValidateSpecialDependencies(
	const TArray<FHKSpecialDepEdge>& Edges,
	FString& OutError)
{
	OutError.Reset();
	TMap<FString, TArray<FString>> Graph;
	TMap<FString, int32> InDegree;

	for (const FHKSpecialDepEdge& Edge : Edges)
	{
		if (Edge.BeforeSkillId.IsEmpty() || Edge.AfterSkillId.IsEmpty())
		{
			OutError = TEXT("专项依赖边包含空技能 ID。");
			return false;
		}
		if (Edge.BeforeSkillId == Edge.AfterSkillId)
		{
			OutError = FString::Printf(TEXT("专项依赖存在自环：%s。"), *Edge.BeforeSkillId);
			return false;
		}
		Graph.FindOrAdd(Edge.BeforeSkillId).Add(Edge.AfterSkillId);
		InDegree.FindOrAdd(Edge.BeforeSkillId);
		InDegree.FindOrAdd(Edge.AfterSkillId) += 1;
	}

	TArray<FString> Queue;
	for (const TPair<FString, int32>& Pair : InDegree)
	{
		if (Pair.Value == 0)
		{
			Queue.Add(Pair.Key);
		}
	}

	int32 Visited = 0;
	for (int32 Head = 0; Head < Queue.Num(); ++Head)
	{
		const FString Current = Queue[Head];
		++Visited;
		if (const TArray<FString>* NextList = Graph.Find(Current))
		{
			for (const FString& Next : *NextList)
			{
				int32& Deg = InDegree[Next];
				--Deg;
				if (Deg == 0)
				{
					Queue.Add(Next);
				}
			}
		}
	}

	if (Visited != InDegree.Num())
	{
		TArray<FString> CycleNodes;
		for (const TPair<FString, int32>& Pair : InDegree)
		{
			if (Pair.Value > 0)
			{
				CycleNodes.Add(Pair.Key);
			}
		}
		CycleNodes.Sort();
		OutError = FString::Printf(TEXT("专项依赖存在循环冲突：%s。"), *FString::Join(CycleNodes, TEXT(", ")));
		return false;
	}
	return true;
}

bool FHKWindowScheduler::ComputeSpecialDependencyOrders(
	const TArray<FHKSpecialDepEdge>& Edges,
	TMap<FString, int32>& OutOrderBySkillId,
	FString& OutError)
{
	OutOrderBySkillId.Reset();
	OutError.Reset();
	if (Edges.IsEmpty())
	{
		return true;
	}
	if (!ValidateSpecialDependencies(Edges, OutError))
	{
		return false;
	}
	for (int32 Pass = 0; Pass < Edges.Num(); ++Pass)
	{
		bool bChanged = false;
		for (const FHKSpecialDepEdge& Edge : Edges)
		{
			const int32 AfterOrder = OutOrderBySkillId.FindRef(Edge.AfterSkillId);
			int32& BeforeOrder = OutOrderBySkillId.FindOrAdd(Edge.BeforeSkillId);
			if (BeforeOrder < AfterOrder + 1)
			{
				BeforeOrder = AfterOrder + 1;
				bChanged = true;
			}
		}
		if (!bChanged)
		{
			break;
		}
	}
	return true;
}

bool FHKWindowScheduler::ComputeEffectiveSpecialDependencyOrders(
	const TArray<FHKSpecialDepEdge>& Edges,
	const TSet<FString>& ActiveSkillIds,
	TMap<FString, int32>& OutOrderBySkillId,
	FString& OutError)
{
	OutOrderBySkillId.Reset();
	OutError.Reset();
	if (Edges.IsEmpty())
	{
		return true;
	}
	if (!ValidateSpecialDependencies(Edges, OutError))
	{
		return false;
	}
	TArray<FHKSpecialDepEdge> EffectiveEdges;
	for (const FHKSpecialDepEdge& Edge : Edges)
	{
		if (ActiveSkillIds.Contains(Edge.BeforeSkillId) && ActiveSkillIds.Contains(Edge.AfterSkillId))
		{
			EffectiveEdges.Add(Edge);
		}
	}
	return ComputeSpecialDependencyOrders(EffectiveEdges, OutOrderBySkillId, OutError);
}

void FHKWindowScheduler::SortCandidatesB68(
	TArray<FHKCandidateEntry>& InOutCandidates,
	int32 StartSeat,
	int32 SeatCount)
{
	InOutCandidates.Sort([StartSeat, SeatCount](const FHKCandidateEntry& A, const FHKCandidateEntry& B)
	{
		// 1. 显式阶段序（如 S19 阶段 0 先于阶段 1）
		if (A.PhaseOrder != B.PhaseOrder)
		{
			return A.PhaseOrder < B.PhaseOrder;
		}
		// 2. 明文专项依赖优先（仅规则明文允许跨席）
		if (A.SpecialDepOrder != B.SpecialDepOrder)
		{
			return A.SpecialDepOrder > B.SpecialDepOrder;
		}
		// 3. 回合归属席（或窗口指定起点）起逆时针逐席（B68：普通 Priority 不得跨席）
		const int32 DistA = HKWindowSchedulerInternal::ComputeSeatDistance(A.OwnerSeat, StartSeat, SeatCount);
		const int32 DistB = HKWindowSchedulerInternal::ComputeSeatDistance(B.OwnerSeat, StartSeat, SeatCount);
		if (DistA != DistB)
		{
			return DistA < DistB;
		}
		// 4. 同席内强制先于可选
		if (A.bMandatory != B.bMandatory)
		{
			return A.bMandatory && !B.bMandatory;
		}
		// 5. 同席同类内按 Priority 降序
		if (A.Priority != B.Priority)
		{
			return A.Priority > B.Priority;
		}
		// 6. 稳定业务键兜底（严禁依赖注册序或槽位号）
		if (A.SkillId != B.SkillId)
		{
			return A.SkillId < B.SkillId;
		}
		if (A.HandlerIndex != B.HandlerIndex)
		{
			return A.HandlerIndex < B.HandlerIndex;
		}
		if (A.SourceInstanceId != B.SourceInstanceId) return A.SourceInstanceId < B.SourceInstanceId;
		return A.UnitIndex < B.UnitIndex;
	});
}

void FHKWindowScheduler::OpenWindow(
	uint64 InFactId,
	int32 InStartSeat,
	int32 InSeatCount,
	TArray<FHKCandidateEntry> InCandidates)
{
	Reset();
	FactId = InFactId;
	StartSeat = InStartSeat;
	SeatCount = FMath::Max(1, InSeatCount);
	OrderedCandidates = MoveTemp(InCandidates);
	SortCandidatesB68(OrderedCandidates, StartSeat, SeatCount);
	for (const FHKCandidateEntry& Entry : OrderedCandidates)
	{
		OpportunityStates.FindOrAdd(Entry.OpportunityKey) = EHKOpportunityStatus::Pending;
	}
}

void FHKWindowScheduler::Reset()
{
	FactId = 0ULL;
	StartSeat = 0;
	SeatCount = 2;
	OrderedCandidates.Reset();
	OpportunityStates.Reset();
	CancelledOptionalSeats.Reset();
	ResolvedOrderGroups.Reset();
}

FString FHKWindowScheduler::MakeOrderGroupKey(const FHKCandidateEntry& Entry)
{
	return FString::Printf(TEXT("%d:%d:%d:%d"), Entry.PhaseOrder, Entry.SpecialDepOrder, Entry.OwnerSeat, Entry.Priority);
}

bool FHKWindowScheduler::NeedsOwnerOrderChoice(int32& OutSeat, TArray<FHKCandidateEntry>& OutTieGroup) const
{
	return NeedsOwnerOrderChoice([](const FHKCandidateEntry&) { return true; }, OutSeat, OutTieGroup);
}

bool FHKWindowScheduler::NeedsOwnerOrderChoice(
	TFunctionRef<bool(const FHKCandidateEntry&)> IsExecutableFn,
	int32& OutSeat,
	TArray<FHKCandidateEntry>& OutTieGroup) const
{
	OutSeat = INDEX_NONE;
	OutTieGroup.Reset();

	int32 FirstPendingIdx = INDEX_NONE;
	for (int32 Idx = 0; Idx < OrderedCandidates.Num(); ++Idx)
	{
		const FHKCandidateEntry& Cand = OrderedCandidates[Idx];
		const EHKOpportunityStatus* Status = OpportunityStates.Find(Cand.OpportunityKey);
		if (Status == nullptr || *Status != EHKOpportunityStatus::Pending)
		{
			continue;
		}
		if (!Cand.bMandatory && CancelledOptionalSeats.Contains(Cand.OwnerSeat))
		{
			continue;
		}
		if (!IsExecutableFn(Cand))
		{
			continue;
		}
		FirstPendingIdx = Idx;
		break;
	}
	if (FirstPendingIdx == INDEX_NONE)
	{
		return false;
	}

	const FHKCandidateEntry& Head = OrderedCandidates[FirstPendingIdx];
	if (Head.bMandatory)
	{
		return false;
	}
	const FString GroupKey = MakeOrderGroupKey(Head);
	if (ResolvedOrderGroups.Contains(GroupKey))
	{
		return false;
	}

	TSet<uint64> SeenSources;
	for (int32 Idx = FirstPendingIdx; Idx < OrderedCandidates.Num(); ++Idx)
	{
		const FHKCandidateEntry& Cand = OrderedCandidates[Idx];
		const EHKOpportunityStatus* Status = OpportunityStates.Find(Cand.OpportunityKey);
		if (Status == nullptr || *Status != EHKOpportunityStatus::Pending)
		{
			continue;
		}
		if (!Cand.bMandatory && MakeOrderGroupKey(Cand) == GroupKey && !SeenSources.Contains(Cand.SourceInstanceId) && IsExecutableFn(Cand))
		{
			SeenSources.Add(Cand.SourceInstanceId);
			OutTieGroup.Add(Cand);
		}
	}

	if (OutTieGroup.Num() >= 2)
	{
		OutSeat = Head.OwnerSeat;
		return true;
	}
	OutTieGroup.Reset();
	return false;
}

bool FHKWindowScheduler::TryApplyOwnerOrderChoice(
	int32 Seat,
	const TArray<uint64>& OrderedInstanceIds,
	FString& OutError)
{
	return TryApplyOwnerOrderChoice(Seat, OrderedInstanceIds, [](const FHKCandidateEntry&) { return true; }, OutError);
}

bool FHKWindowScheduler::TryApplyOwnerOrderChoice(
	int32 Seat,
	const TArray<uint64>& OrderedInstanceIds,
	TFunctionRef<bool(const FHKCandidateEntry&)> IsExecutableFn,
	FString& OutError)
{
	OutError.Reset();
	int32 ExpectedSeat = INDEX_NONE;
	TArray<FHKCandidateEntry> TieGroup;
	if (!NeedsOwnerOrderChoice(IsExecutableFn, ExpectedSeat, TieGroup) || ExpectedSeat != Seat)
	{
		OutError = TEXT("当前不存在该座位待决的同级可选顺位组。");
		return false;
	}
	if (OrderedInstanceIds.Num() != TieGroup.Num())
	{
		OutError = TEXT("提交的顺位数量与同级可选组不一致。");
		return false;
	}

	const FString GroupKey = MakeOrderGroupKey(TieGroup[0]);
	TMap<uint64, TArray<FHKCandidateEntry>> GroupById;
	for (const FHKCandidateEntry& Entry : OrderedCandidates)
	{
		const EHKOpportunityStatus* Status = OpportunityStates.Find(Entry.OpportunityKey);
		if (Status != nullptr && *Status == EHKOpportunityStatus::Pending && !Entry.bMandatory
			&& MakeOrderGroupKey(Entry) == GroupKey && IsExecutableFn(Entry))
		{
			GroupById.FindOrAdd(Entry.SourceInstanceId).Add(Entry);
		}
	}
	TArray<FHKCandidateEntry> Reordered;
	Reordered.Reserve(TieGroup.Num());
	TSet<uint64> SeenIds;
	for (uint64 Id : OrderedInstanceIds)
	{
		if (SeenIds.Contains(Id) || !GroupById.Contains(Id))
		{
			OutError = TEXT("提交的顺位包含非法或重复来源实例。");
			return false;
		}
		SeenIds.Add(Id);
		Reordered.Append(GroupById[Id]);
	}

	int32 WriteCursor = 0;
	for (int32 Idx = 0; Idx < OrderedCandidates.Num(); ++Idx)
	{
		const FHKCandidateEntry& Cand = OrderedCandidates[Idx];
		const EHKOpportunityStatus* Status = OpportunityStates.Find(Cand.OpportunityKey);
		if (Status != nullptr && *Status == EHKOpportunityStatus::Pending && !Cand.bMandatory
			&& MakeOrderGroupKey(Cand) == GroupKey && SeenIds.Contains(Cand.SourceInstanceId) && IsExecutableFn(Cand))
		{
			OrderedCandidates[Idx] = Reordered[WriteCursor++];
		}
	}
	ResolvedOrderGroups.Add(GroupKey);
	return true;
}

bool FHKWindowScheduler::TrySelectNextExecutable(
	TFunctionRef<bool(const FHKCandidateEntry&, bool& bOutTransientShortage, FString& OutReason)> RecheckFn,
	FHKCandidateEntry& OutNext,
	bool& bOutWindowClosed)
{
	bOutWindowClosed = false;
	for (const FHKCandidateEntry& Cand : OrderedCandidates)
	{
		EHKOpportunityStatus& Status = OpportunityStates.FindOrAdd(Cand.OpportunityKey);
		if (Status != EHKOpportunityStatus::Pending)
		{
			continue;
		}
		if (!Cand.bMandatory && CancelledOptionalSeats.Contains(Cand.OwnerSeat))
		{
			Status = EHKOpportunityStatus::Cancelled;
			continue;
		}

		bool bTransientShortage = false;
		FString Reason;
		if (RecheckFn(Cand, bTransientShortage, Reason))
		{
			OutNext = Cand;
			return true;
		}
		if (!bTransientShortage)
		{
			Status = EHKOpportunityStatus::Invalidated;
		}
		// 暂缺费用项保留为 Pending，待更靠前或后续可执行项完成后再重验；若本轮全无可推进项则外层关闭窗口，防忙循环。
	}
	bOutWindowClosed = true;
	return false;
}

bool FHKWindowScheduler::IsOpportunityAlreadyHandled(
	const FHKOpportunityKey& Key,
	EHKOpportunityStatus& OutStatus) const
{
	if (const EHKOpportunityStatus* Found = OpportunityStates.Find(Key))
	{
		OutStatus = *Found;
		return *Found != EHKOpportunityStatus::Pending;
	}
	OutStatus = EHKOpportunityStatus::Pending;
	return false;
}

void FHKWindowScheduler::SetOpportunityStatus(const FHKOpportunityKey& Key, EHKOpportunityStatus Status)
{
	OpportunityStates.FindOrAdd(Key) = Status;
}

void FHKWindowScheduler::MarkSingleItemDeclined(const FHKOpportunityKey& Key)
{
	OpportunityStates.FindOrAdd(Key) = EHKOpportunityStatus::Declined;
}

bool FHKWindowScheduler::TryCancelAfterEnteringPayment(
	const FHKOpportunityKey& Key,
	bool bIsMandatory,
	int32 OwnerSeat,
	FString& OutError)
{
	OutError.Reset();
	if (bIsMandatory)
	{
		OutError = TEXT("强制项进入支付后禁止取消。");
		return false;
	}
	OpportunityStates.FindOrAdd(Key) = EHKOpportunityStatus::Cancelled;
	CancelledOptionalSeats.Add(OwnerSeat);
	for (const FHKCandidateEntry& Cand : OrderedCandidates)
	{
		if (Cand.OwnerSeat == OwnerSeat && !Cand.bMandatory)
		{
			EHKOpportunityStatus& Status = OpportunityStates.FindOrAdd(Cand.OpportunityKey);
			if (Status == EHKOpportunityStatus::Pending)
			{
				Status = EHKOpportunityStatus::Cancelled;
			}
		}
	}
	return true;
}
