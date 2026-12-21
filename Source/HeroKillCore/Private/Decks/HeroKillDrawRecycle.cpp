// 版权与工程归属：HeroKill
// 职责：实现跨摸牌堆末尾的补摸与一次弃牌回收。跨区移动只调用 MoveCards，重洗只调用洗牌流上的 ShuffleDrawPile。
// 依赖：HeroKillCardZoneManager.h、HeroKillBattleRng.h。本模块仍只依赖 UE Core。
// 生命周期边界：同步成员函数，无 UObject 分配。回收最多发生一次，避免弃牌堆已空时反复重洗。

#include "Decks/HeroKillCardZoneManager.h"
#include "Probability/HeroKillBattleRng.h"

namespace HeroKillDrawRecycleInternal
{
	/**
	 * 把当前摸牌堆顶的 Count 张经唯一移牌入口移入指定手牌末尾。
	 * Count 为 0 时不调用移牌入口。失败时不追加实得列表。
	 */
	bool DrawPrefixInto(
		FHeroKillCardZoneManager& Manager,
		const FHeroKillCardLocation& Destination,
		int32 Count,
		uint64 BatchEventId,
		TArray<int32>& InOutDrawnIds,
		FHeroKillCardMoveResult& OutMove,
		FString& OutError)
	{
		if (Count <= 0)
		{
			return true;
		}

		const TArray<int32>& DrawPile = Manager.GetDrawPile();
		if (Count > DrawPile.Num())
		{
			OutError = TEXT("补摸张数超过当前摸牌堆，拒绝本次移牌");
			return false;
		}

		FHeroKillCardMoveBatchRequest Request;
		Request.BatchEventId = BatchEventId;
		Request.ReasonTag = TEXT("Draw");
		Request.Items.Reserve(Count);
		for (int32 Index = 0; Index < Count; ++Index)
		{
			FHeroKillCardMoveItem Item;
			Item.EntityCardId = DrawPile[Index];
			Item.FromLocation = FHeroKillCardLocation::MakeDrawPile();
			Item.ToLocation = Destination;
			Item.InsertPosition = EHeroKillZoneInsertPosition::Back;
			Request.Items.Add(Item);
		}

		OutMove = Manager.MoveCards(Request);
		if (!OutMove.bSuccess)
		{
			OutError = OutMove.ErrorReason;
			return false;
		}

		for (int32 Index = 0; Index < Count; ++Index)
		{
			InOutDrawnIds.Add(Request.Items[Index].EntityCardId);
		}
		return true;
	}
}

FHeroKillDrawResult FHeroKillCardZoneManager::DrawCards(
	int32 Seat,
	int32 RequestedCount,
	FHeroKillBattleRng& Rng,
	uint64 BatchEventId)
{
	using namespace HeroKillDrawRecycleInternal;

	FHeroKillDrawResult Outcome;
	Outcome.RequestedCount = RequestedCount;
	if (SeatCount <= 0)
	{
		Outcome.ErrorReason = TEXT("区域管理器尚未初始化，拒绝摸牌");
		return Outcome;
	}
	if (Seat < 0 || Seat >= SeatCount)
	{
		Outcome.ErrorReason = FString::Printf(TEXT("摸牌座位 %d 超出座位数 %d，拒绝摸牌"), Seat, SeatCount);
		return Outcome;
	}
	if (RequestedCount <= 0)
	{
		Outcome.ErrorReason = TEXT("摸牌张数必须大于 0");
		return Outcome;
	}

	const int32 FirstTake = FMath::Min(RequestedCount, DrawPile.Num());
	if (!DrawPrefixInto(*this, FHeroKillCardLocation::MakeHand(Seat), FirstTake, BatchEventId, Outcome.DrawnEntityIds, Outcome.MoveResult, Outcome.ErrorReason))
	{
		// 第一段移牌是原子的。失败时手牌还没有这些牌，实得列表必须清空。
		Outcome.DrawnEntityIds.Reset();
		Outcome.bSuccess = false;
		return Outcome;
	}
	if (FirstTake > 0)
	{
		Outcome.bStateMutated = true;
	}

	const int32 StillNeeded = RequestedCount - Outcome.DrawnEntityIds.Num();
	if (StillNeeded == 0)
	{
		Outcome.bSuccess = true;
		Outcome.Availability = EHeroKillDrawAvailability::Exact;
		return Outcome;
	}

	// 规则禁止回收时到此为止。弃牌堆、手牌、结算、装备、判定、移出都不读取。
	if (!bAllowDiscardRecycle)
	{
		Outcome.bSuccess = true;
		Outcome.Availability = EHeroKillDrawAvailability::RecycleDisabled;
		return Outcome;
	}

	// 允许回收但弃牌堆为空：没有可重洗的牌。双堆皆空也走这里，0 张正常结束，不再尝试。
	if (DiscardPile.Num() == 0)
	{
		Outcome.bSuccess = true;
		Outcome.Availability = EHeroKillDrawAvailability::Exhausted;
		return Outcome;
	}

	if (DrawPile.Num() != 0)
	{
		Outcome.bSuccess = false;
		Outcome.ErrorReason = TEXT("回收前摸牌堆仍有余牌，拒绝打乱尚未抽尽的牌顶");
		return Outcome;
	}

	// 只搬运弃牌堆。批次里不出现手牌、结算区、装备区、判定区或移出区的实体牌。
	FHeroKillCardMoveBatchRequest RecycleRequest;
	RecycleRequest.BatchEventId = BatchEventId;
	RecycleRequest.ReasonTag = TEXT("Recycle");
	RecycleRequest.Items.Reserve(DiscardPile.Num());
	for (const int32 EntityCardId : DiscardPile)
	{
		FHeroKillCardMoveItem Item;
		Item.EntityCardId = EntityCardId;
		Item.FromLocation = FHeroKillCardLocation::MakeDiscardPile();
		Item.ToLocation = FHeroKillCardLocation::MakeDrawPile();
		Item.InsertPosition = EHeroKillZoneInsertPosition::Back;
		RecycleRequest.Items.Add(Item);
	}

	Outcome.MoveResult = MoveCards(RecycleRequest);
	if (!Outcome.MoveResult.bSuccess)
	{
		Outcome.bSuccess = false;
		Outcome.ErrorReason = Outcome.MoveResult.ErrorReason;
		return Outcome;
	}
	// 弃牌堆已移入摸牌堆，即使后续洗牌或第二段补摸失败，牌区状态也已发生不可回滚的写入。
	Outcome.bStateMutated = true;

	FString ShuffleError;
	// 弃牌堆已按原顺序转入空摸牌堆。再洗一次才是「重洗后转入」的牌序，并且只洗这一次。
	if (!ShuffleDrawPile(Rng, ShuffleError))
	{
		Outcome.bSuccess = false;
		Outcome.ErrorReason = ShuffleError;
		return Outcome;
	}

	if (bTestFailAfterRecycle)
	{
		// 仅用于 19A 故障注入测试：模拟回收移牌并洗牌完成后、第二段补摸前失败。
		bTestFailAfterRecycle = false;
		Outcome.bSuccess = false;
		Outcome.ErrorReason = TEXT("测试注入：弃牌回收已完成但补摸阶段发生不可恢复失败");
		return Outcome;
	}

	const int32 SecondTake = FMath::Min(StillNeeded, DrawPile.Num());
	if (!DrawPrefixInto(*this, FHeroKillCardLocation::MakeHand(Seat), SecondTake, BatchEventId, Outcome.DrawnEntityIds, Outcome.MoveResult, Outcome.ErrorReason))
	{
		Outcome.bSuccess = false;
		return Outcome;
	}

	Outcome.bSuccess = true;
	// 只回收一次。补摸后仍不够就 Exhausted，不再把刚形成的空弃牌堆又洗一遍。
	Outcome.Availability = (Outcome.DrawnEntityIds.Num() == RequestedCount)
		? EHeroKillDrawAvailability::Exact
		: EHeroKillDrawAvailability::Exhausted;
	return Outcome;
}

FHeroKillDrawResult FHeroKillCardZoneManager::DrawCardsToSettlement(
	int32 Seat,
	int32 RequestedCount,
	FHeroKillBattleRng& Rng,
	uint64 BatchEventId,
	uint64 SettlementEventId)
{
	using namespace HeroKillDrawRecycleInternal;

	FHeroKillDrawResult Outcome;
	Outcome.RequestedCount = RequestedCount;
	if (SeatCount <= 0 || Seat < 0 || Seat >= SeatCount || RequestedCount <= 0 || SettlementEventId == 0ULL)
	{
		Outcome.ErrorReason = TEXT("结算区摸牌参数非法");
		return Outcome;
	}

	const FHeroKillCardLocation Destination = FHeroKillCardLocation::MakeSettlement(SettlementEventId);
	const int32 FirstTake = FMath::Min(RequestedCount, DrawPile.Num());
	if (!DrawPrefixInto(*this, Destination, FirstTake, BatchEventId, Outcome.DrawnEntityIds, Outcome.MoveResult, Outcome.ErrorReason))
	{
		Outcome.DrawnEntityIds.Reset();
		Outcome.bSuccess = false;
		return Outcome;
	}
	if (FirstTake > 0)
	{
		Outcome.bStateMutated = true;
	}

	const int32 StillNeeded = RequestedCount - Outcome.DrawnEntityIds.Num();
	if (StillNeeded == 0)
	{
		Outcome.bSuccess = true;
		Outcome.Availability = EHeroKillDrawAvailability::Exact;
		return Outcome;
	}
	if (!bAllowDiscardRecycle)
	{
		Outcome.bSuccess = true;
		Outcome.Availability = EHeroKillDrawAvailability::RecycleDisabled;
		return Outcome;
	}
	if (DiscardPile.Num() == 0)
	{
		Outcome.bSuccess = true;
		Outcome.Availability = EHeroKillDrawAvailability::Exhausted;
		return Outcome;
	}
	if (DrawPile.Num() != 0)
	{
		Outcome.bSuccess = false;
		Outcome.ErrorReason = TEXT("回收前摸牌堆仍有余牌，拒绝打乱尚未抽尽的牌顶");
		return Outcome;
	}

	FHeroKillCardMoveBatchRequest RecycleRequest;
	RecycleRequest.BatchEventId = BatchEventId;
	RecycleRequest.ReasonTag = TEXT("Recycle");
	for (const int32 EntityCardId : DiscardPile)
	{
		FHeroKillCardMoveItem Item;
		Item.EntityCardId = EntityCardId;
		Item.FromLocation = FHeroKillCardLocation::MakeDiscardPile();
		Item.ToLocation = FHeroKillCardLocation::MakeDrawPile();
		RecycleRequest.Items.Add(Item);
	}
	Outcome.MoveResult = MoveCards(RecycleRequest);
	if (!Outcome.MoveResult.bSuccess)
	{
		Outcome.bSuccess = false;
		Outcome.ErrorReason = Outcome.MoveResult.ErrorReason;
		return Outcome;
	}
	Outcome.bStateMutated = true;
	FString ShuffleError;
	if (!ShuffleDrawPile(Rng, ShuffleError))
	{
		Outcome.bSuccess = false;
		Outcome.ErrorReason = ShuffleError;
		return Outcome;
	}
	const int32 SecondTake = FMath::Min(StillNeeded, DrawPile.Num());
	if (!DrawPrefixInto(*this, Destination, SecondTake, BatchEventId, Outcome.DrawnEntityIds, Outcome.MoveResult, Outcome.ErrorReason))
	{
		Outcome.bSuccess = false;
		return Outcome;
	}
	Outcome.bSuccess = true;
	Outcome.Availability = (Outcome.DrawnEntityIds.Num() == RequestedCount)
		? EHeroKillDrawAvailability::Exact
		: EHeroKillDrawAvailability::Exhausted;
	return Outcome;
}
