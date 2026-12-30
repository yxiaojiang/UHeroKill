// 版权与工程归属：HeroKill
// 职责：集中承载延时锦囊的受限测试布置与补摸故障注入辅助入口。
// 依赖：HKBattleFlowKernel.h。
// 生命周期边界：全部实现严格隔离于 #if WITH_DEV_AUTOMATION_TESTS，发布包零编译进入。

#include "Kernel/HKBattleFlowKernel.h"

#if WITH_DEV_AUTOMATION_TESTS
void FHKBattleFlowKernel::TestOnly_SetFailBeforeDelayedDraw(bool bEnable)
{
	bTestFailBeforeDelayedDraw = bEnable;
}

bool FHKBattleFlowKernel::TestOnly_ValidateAndPlaceCustomDelayed(int32 ActorSeat, int32 TargetSeat, int32 EntityCardId, const FHKTestDelayedSpec& Spec, FString& OutError)
{
	if (!bStarted || Outcome != EHKBattleOutcome::InProgress || !IsSeatAlive(ActorSeat) || !IsSeatAlive(TargetSeat))
	{
		OutError = TEXT("对局未开始或发起/目标席非法");
		return false;
	}
	if (IsExternalMutationBlocked(OutError))
	{
		return false;
	}
	if (CurrentPhase != EHeroKillTurnPhase::Play || ActorSeat != TurnOwnerSeat)
	{
		OutError = TEXT("非当前回合归属席出牌阶段，禁止放置自定义延时");
		return false;
	}
	if (Spec.EffectiveCardId.IsEmpty())
	{
		OutError = TEXT("延时定义缺少生效牌名，零副作用拒绝");
		return false;
	}
	if (!Spec.bHasSuit && !Spec.bHasColor && !Spec.bHasRankRange)
	{
		OutError = TEXT("延时定义谓词为空（未配置花色/颜色/点数），零副作用拒绝");
		return false;
	}
	if (Spec.bHasSuit && !FHeroKillCardAttributeRules::IsConcreteSuit(Spec.MatchSuit))
	{
		OutError = TEXT("延时定义花色谓词非法（Suit=None），零副作用拒绝");
		return false;
	}
	if (Spec.bHasColor && Spec.MatchColor == EHeroKillCardColor::None)
	{
		OutError = TEXT("延时定义颜色谓词非法（Color=None），零副作用拒绝");
		return false;
	}
	if (Spec.bHasRankRange && (Spec.MinRank <= 0 || Spec.MaxRank <= 0 || Spec.MinRank > Spec.MaxRank || Spec.MaxRank > 13))
	{
		OutError = TEXT("延时定义点数区间非法（RankMin>RankMax 或越界），零副作用拒绝");
		return false;
	}
	if (Spec.DrawOnSuccess < 0)
	{
		OutError = TEXT("延时定义成功补摸张数非法（DrawOnSuccess<0），零副作用拒绝");
		return false;
	}
	for (int32 ExistingId : Zones.GetJudgmentCards(TargetSeat))
	{
		if (const FHKDelayedCardBinding* Bind = DelayedBindings.Find(ExistingId))
		{
			if (Bind->bActive && Bind->EffectiveCardId.Equals(Spec.EffectiveCardId, ESearchCase::CaseSensitive))
			{
				OutError = TEXT("目标判定区已存在同名生效延时锦囊，禁止重复放置");
				return false;
			}
		}
	}
	const FHeroKillEntityCard* Card = Zones.FindEntityCard(EntityCardId);
	if (!Card || Card->Location.OwnerSeat != ActorSeat || Card->Location.Zone != EHeroKillCardZone::Hand)
	{
		OutError = TEXT("自定义延时实体牌不在行动席手牌中，零副作用拒绝");
		return false;
	}
	if (!BeginFreshRootScope(FString::Printf(TEXT("PlaceCustomDelayed(Actor=%d,Target=%d,Card=%s)"), ActorSeat, TargetSeat, *Spec.EffectiveCardId), {}, true, OutError, false))
	{
		return false;
	}
	FHKCardMoveWriteInput MoveIn;
	MoveIn.BattleId = BattleId; MoveIn.RootEventId = CurrentRootEventId; MoveIn.ParentEventId = 0ULL; MoveIn.EventId = CurrentRootEventId;
	MoveIn.BusinessBatchId = NextBatchId++; MoveIn.CommitSeq = NextCommitSeq++;
	MoveIn.ActorSeat = ActorSeat; MoveIn.TurnOwnerSeat = TurnOwnerSeat;
	MoveIn.Reason = EHKCardMoveReason::UseCard; MoveIn.ReasonTag = TEXT("PlaceCustomDelayed");
	MoveIn.bActiveCardUse = true;
	FHeroKillCardMoveItem Item;
	Item.EntityCardId = EntityCardId; Item.FromLocation = Card->Location; Item.ToLocation = FHeroKillCardLocation::MakeJudgment(TargetSeat);
	MoveIn.BatchRequest.Items.Add(Item);

	FHKDelayedCardBinding Binding;
	Binding.EntityCardId = EntityCardId;
	Binding.OwnerSeat = TargetSeat;
	Binding.EffectiveCardId = Spec.EffectiveCardId;
	Binding.bIsThunder = false;
	Binding.bTestCustomPredicate = true;
	Binding.TestMatchSuit = Spec.bHasSuit ? Spec.MatchSuit : EHeroKillCardSuit::None;
	Binding.TestMatchColor = Spec.bHasColor ? Spec.MatchColor : EHeroKillCardColor::None;
	Binding.TestMinRank = Spec.bHasRankRange ? Spec.MinRank : 0;
	Binding.TestMaxRank = Spec.bHasRankRange ? Spec.MaxRank : 0;
	Binding.TestDrawOnSuccess = Spec.DrawOnSuccess;
	Binding.bTestSkipPlayOnFail = Spec.bSkipPlayOnFail;
	MoveIn.NewDelayedBinding = Binding;

	FHKCardMoveWriteResult Res;
	if (!CommitCardMove(MoveTemp(MoveIn), true, Res, OutError))
	{
		return false;
	}
	if (FrameStack.Num() > 0 && Advance() == EHKStepOutcome::Faulted)
	{
		OutError = Diagnostic.Reason;
		return false;
	}
	return true;
}

bool FHKBattleFlowKernel::TestOnly_PlaceDelayedTrickSetup(int32 OwnerSeat, int32 EntityCardId, const FString& EffectiveCardId, bool bIsThunder, FString& OutError)
{
	if (!bStarted || Outcome != EHKBattleOutcome::InProgress || !IsSeatAlive(OwnerSeat))
	{
		OutError = TEXT("对局未开始或目标席非法");
		return false;
	}
	if (EffectiveCardId.IsEmpty())
	{
		OutError = TEXT("测试布场延时锦囊必须提供生效牌名");
		return false;
	}
	const FHeroKillEntityCard* Card = Zones.FindEntityCard(EntityCardId);
	if (!Card)
	{
		OutError = TEXT("延时实体牌不存在");
		return false;
	}
	FHKCardMoveWriteInput MoveIn;
	MoveIn.BattleId = BattleId;
	MoveIn.RootEventId = CurrentRootEventId > 0ULL ? CurrentRootEventId : NextEventId;
	MoveIn.ParentEventId = 0ULL;
	MoveIn.EventId = NextEventId++;
	MoveIn.BusinessBatchId = NextBatchId++;
	MoveIn.CommitSeq = NextCommitSeq++;
	MoveIn.ActorSeat = OwnerSeat;
	MoveIn.TurnOwnerSeat = TurnOwnerSeat;
	MoveIn.Reason = EHKCardMoveReason::UseCard;
	MoveIn.ReasonTag = TEXT("TestOnlyPlaceDelayed");
	FHeroKillCardMoveItem Item;
	Item.EntityCardId = EntityCardId;
	Item.FromLocation = Card->Location;
	Item.ToLocation = FHeroKillCardLocation::MakeJudgment(OwnerSeat);
	MoveIn.BatchRequest.Items.Add(Item);

	FHKDelayedCardBinding Binding;
	Binding.EntityCardId = EntityCardId;
	Binding.OwnerSeat = OwnerSeat;
	Binding.EffectiveCardId = EffectiveCardId;
	Binding.bIsThunder = bIsThunder;
	MoveIn.NewDelayedBinding = Binding;

	FHKCardMoveWriteResult Res;
	return CommitCardMove(MoveTemp(MoveIn), false, Res, OutError);
}
#endif
