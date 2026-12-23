// 版权与工程归属：HeroKill
// 职责：全量核销 HK-CORE-006 Step 28C-06（06.01～06.11 共 11 行）统一牌区变化事件、整批原子提交、空手排除、顺次双弃与三区盲明混合选择契约。
// 依赖：AutomationTest、HKTurnPhaseKernel.h、HKCardMoveWritePoint.h、HKPrecheckService.h。
// 生命周期边界：纯内存无头测试，不修改既有 174 项旧测试与 HeroKillBattle.h。

#include "CoreMinimal.h"
#include "Kernel/HKTurnPhaseKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillS28C06Tests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	FHeroKillDeckDefinition MakeDeck(int32 Count, bool bAllowRecycle = true)
	{
		FHeroKillDeckDefinition Deck;
		Deck.DeckId = TEXT("DECK_S28C06");
		Deck.Name = TEXT("S28C06 测试牌表");
		Deck.Version = TEXT("1.0");
		Deck.bShuffle = false;
		Deck.bAllowDiscardRecycle = bAllowRecycle;
		Deck.ExpectedTotalCount = Count;
		FHeroKillDeckEntry E;
		E.CardId = TEXT("CARD_TEST_BASE");
		E.Suit = EHeroKillCardSuit::Spade;
		FHeroKillCardRank::TryCreatePhysical(7, E.Rank);
		E.Count = Count;
		Deck.Entries.Add(E);
		return Deck;
	}

	FHKTurnKernelStartConfig MakeConfig(uint64 BattleId, int32 SeatCount, int32 OpeningCards, int32 DeckCount = 24)
	{
		FHKTurnKernelStartConfig Cfg;
		Cfg.BattleId = BattleId;
		Cfg.BattleSeed = BattleId;
		Cfg.FirstActiveSeat = 0;
		Cfg.OpeningCardsPerSeat = OpeningCards;
		Cfg.BaseDrawPerTurn = 2;
		Cfg.Deck = MakeDeck(DeckCount);
		for (int32 s = 0; s < SeatCount; ++s)
		{
			FHKSeatStartConfig Seat;
			Seat.Seat = s;
			Seat.Faction = (s == SeatCount - 1) ? EHeroKillBattleFaction::Enemy : EHeroKillBattleFaction::Ally;
			Seat.bIsHuman = (s == 0);
			Seat.MaxHp = 4;
			Seat.InitialHp = 4;
			Cfg.Seats.Add(Seat);
		}
		return Cfg;
	}
}

// 06.01：使用、响应、提供、费用四路 -> 只报对应语义，用毕入堆不报弃置
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C06_01Test, "HeroKill.S28C06.06_01.FourLogicalRoutesAndSettlementFinishNoDiscard", HeroKillS28C06Tests::Flags)
bool FHeroKillS28C06_01Test::RunTest(const FString& Parameters)
{
	FHKTurnPhaseKernel K;
	FString Err;
	TestTrue(TEXT("开局成功"), K.TryStart(HeroKillS28C06Tests::MakeConfig(601ULL, 2, 4), Err));

	const TArray<int32> Hand0 = K.GetZones().GetHandCards(0);
	TestTrue(TEXT("席 0 至少 4 张手牌"), Hand0.Num() >= 4);

	auto RunRoute = [&](int32 CardId, EHKCardMoveReason Reason, const FHeroKillCardLocation& ToLoc, bool bWithLogical, const TCHAR* Tag, uint64 ExplicitEventId = 0ULL)
	{
		FHKCardMoveWriteInput In;
		In.ActorSeat = 0;
		In.EventId = ExplicitEventId;
		In.RootEventId = ExplicitEventId;
		In.Reason = Reason;
		In.ReasonTag = Tag;
		FHeroKillCardMoveItem Item;
		Item.EntityCardId = CardId;
		Item.FromLocation = K.GetZones().FindEntityCard(CardId)->Location;
		Item.ToLocation = ToLoc;
		In.BatchRequest.Items.Add(Item);
		if (bWithLogical)
		{
			FHKLogicalCardMeta Meta;
			Meta.LogicalCardId = (ExplicitEventId != 0ULL) ? ExplicitEventId : static_cast<uint64>(CardId);
			Meta.EffectiveCardId = TEXT("CARD_TEST_BASE");
			Meta.OrderedBackingCardIds = { CardId };
			In.LogicalCard = Meta;
		}
		FHKCardMoveWriteResult Res;
		TestTrue(Tag, K.TryCommitMoveBatch(MoveTemp(In), Res, Err));
		return Res;
	};

	const auto UseRes = RunRoute(Hand0[0], EHKCardMoveReason::UseCard, FHeroKillCardLocation::MakeSettlement(100ULL), true, TEXT("Use"), 100ULL);
	const auto RespRes = RunRoute(Hand0[1], EHKCardMoveReason::RespondCard, FHeroKillCardLocation::MakeDiscardPile(), true, TEXT("Respond"));
	const auto ProvRes = RunRoute(Hand0[2], EHKCardMoveReason::ProvideCard, FHeroKillCardLocation::MakeDiscardPile(), true, TEXT("Provide"));
	const auto CostRes = RunRoute(Hand0[3], EHKCardMoveReason::CostPayment, FHeroKillCardLocation::MakeDiscardPile(), false, TEXT("Cost"));
	const auto FinishRes = RunRoute(Hand0[0], EHKCardMoveReason::SettlementFinish, FHeroKillCardLocation::MakeDiscardPile(), false, TEXT("Finish"));

	TestEqual(TEXT("C03 使用恰 1 次"), K.CountFactsByMoment(EHKAtomicMoment::C03), 1);
	for (const FHKAtomicFactRecord& Fact : K.GetPublishedFacts())
	{
		if (Fact.Moment == EHKAtomicMoment::C03)
		{
			TestEqual(TEXT("06.01 C03 事实与结算区事件号一致"), Fact.EventId, 100ULL);
		}
	}
	TestEqual(TEXT("C05 响应恰 1 次"), K.CountFactsByMoment(EHKAtomicMoment::C05), 1);
	TestEqual(TEXT("C06 提供恰 1 次"), K.CountFactsByMoment(EHKAtomicMoment::C06), 1);
	TestEqual(TEXT("C09 费用恰 1 次"), K.CountFactsByMoment(EHKAtomicMoment::C09), 1);
	TestEqual(TEXT("四路与用毕入堆绝不报 M08 弃置"), K.CountFactsByMoment(EHKAtomicMoment::M08), 0);
	TestTrue(TEXT("用毕结算牌已入弃牌堆"), FinishRes.bSuccess && K.GetZones().GetDiscardPile().Contains(Hand0[0]));
	return true;
}

// 06.02：两底转一杀及重复底牌 -> 合法一次逻辑两实体，非法零写零问
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C06_02Test, "HeroKill.S28C06.06_02.TwoBackingConvertAndDuplicateRejected", HeroKillS28C06Tests::Flags)
bool FHeroKillS28C06_02Test::RunTest(const FString& Parameters)
{
	FHKTurnPhaseKernel K;
	FString Err;
	TestTrue(TEXT("开局成功"), K.TryStart(HeroKillS28C06Tests::MakeConfig(602ULL, 2, 3), Err));
	const TArray<int32> Hand0 = K.GetZones().GetHandCards(0);

	// 1. 重复底牌预检与写入必须零副作用拒绝
	FHKPaymentPrecheckInput BadPre;
	BadPre.ActorSeat = 0;
	BadPre.BackingCardIds = { Hand0[0], Hand0[0] };
	BadPre.SourceKey = TEXT("SPEAR_CONVERT");
	BadPre.TargetSeats = { 1 };
	const FHKPaymentPrecheckResult BadPreRes = K.RunPaymentPrecheck(BadPre);
	TestFalse(TEXT("重复底牌预检拒绝"), BadPreRes.bValid);

	const uint64 SeqBefore = K.GetZones().GetLastMoveSeq();
	const int32 FactsBefore = K.GetPublishedFacts().Num();
	FHKCardMoveWriteInput BadMove;
	BadMove.ActorSeat = 0;
	BadMove.Reason = EHKCardMoveReason::UseCard;
	FHeroKillCardMoveItem DupItem;
	DupItem.EntityCardId = Hand0[0];
	DupItem.FromLocation = FHeroKillCardLocation::MakeHand(0);
	DupItem.ToLocation = FHeroKillCardLocation::MakeSettlement(200ULL);
	BadMove.BatchRequest.Items = { DupItem, DupItem };
	FHKCardMoveWriteResult BadMoveRes;
	TestFalse(TEXT("重复底牌写点拒绝"), K.TryCommitMoveBatch(MoveTemp(BadMove), BadMoveRes, Err));
	TestEqual(TEXT("非法零写：移牌序号不变"), K.GetZones().GetLastMoveSeq(), SeqBefore);
	TestEqual(TEXT("非法零问：不产生任何新事实"), K.GetPublishedFacts().Num(), FactsBefore);
	TestFalse(TEXT("非法不产生开放请求"), K.HasOpenRequest());

	// 2. 合法两底转一杀：恰记 1 次 C03 与 1 次 C07，有序携带 2 实体底牌，事件号与结算区一致
	FHKCardMoveWriteInput OkMove;
	OkMove.ActorSeat = 0;
	OkMove.EventId = 201ULL;
	OkMove.RootEventId = 201ULL;
	OkMove.Reason = EHKCardMoveReason::UseCard;
	OkMove.ReasonTag = TEXT("TwoBackingStrike");
	for (int32 i = 0; i < 2; ++i)
	{
		FHeroKillCardMoveItem Item;
		Item.EntityCardId = Hand0[i];
		Item.FromLocation = FHeroKillCardLocation::MakeHand(0);
		Item.ToLocation = FHeroKillCardLocation::MakeSettlement(201ULL);
		OkMove.BatchRequest.Items.Add(Item);
	}
	FHKLogicalCardMeta Meta;
	Meta.LogicalCardId = 201ULL;
	Meta.EffectiveCardId = TEXT("CARD_STRIKE");
	Meta.bIsConversion = true;
	Meta.OrderedBackingCardIds = { Hand0[0], Hand0[1] };
	OkMove.LogicalCard = Meta;

	FHKCardMoveWriteResult OkRes;
	TestTrue(TEXT("合法两底转一杀成功"), K.TryCommitMoveBatch(MoveTemp(OkMove), OkRes, Err));
	TestEqual(TEXT("一次逻辑使用 C03"), K.CountFactsByMoment(EHKAtomicMoment::C03), 1);
	TestEqual(TEXT("一次转化成立 C07"), K.CountFactsByMoment(EHKAtomicMoment::C07), 1);
	TestEqual(TEXT("结算区恰存两张底牌"), K.GetZones().GetSettlementCardsByEvent(201ULL).Num(), 2);
	for (const FHKAtomicFactRecord& Fact : K.GetPublishedFacts())
	{
		if (Fact.Moment == EHKAtomicMoment::C03)
		{
			TestEqual(TEXT("06.02 C03 事实与结算区事件号一致"), Fact.EventId, 201ULL);
		}
	}
	return true;
}

// 06.03：两席同批正变零及持续空手 -> 各一次，持续空手零次
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C06_03Test, "HeroKill.S28C06.06_03.DualSeatEmptyHandAndPersistentZero", HeroKillS28C06Tests::Flags)
bool FHeroKillS28C06_03Test::RunTest(const FString& Parameters)
{
	FHKTurnPhaseKernel K;
	FString Err;
	TestTrue(TEXT("开局成功"), K.TryStart(HeroKillS28C06Tests::MakeConfig(603ULL, 2, 1), Err));
	const int32 C0 = K.GetZones().GetHandCards(0)[0];
	const int32 C1 = K.GetZones().GetHandCards(1)[0];

	// 同批把席 0 与席 1 各自唯一手牌移入弃牌堆 -> 两席各报 1 次 M07
	FHKCardMoveWriteInput BatchIn;
	BatchIn.ActorSeat = 0;
	BatchIn.Reason = EHKCardMoveReason::DiscardEffect;
	BatchIn.ReasonTag = TEXT("BothEmpty");
	FHeroKillCardMoveItem I0; I0.EntityCardId = C0; I0.FromLocation = FHeroKillCardLocation::MakeHand(0); I0.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
	FHeroKillCardMoveItem I1; I1.EntityCardId = C1; I1.FromLocation = FHeroKillCardLocation::MakeHand(1); I1.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
	BatchIn.BatchRequest.Items = { I0, I1 };
	FHKCardMoveWriteResult Res;
	TestTrue(TEXT("两席同批正变零提交"), K.TryCommitMoveBatch(MoveTemp(BatchIn), Res, Err));
	TestEqual(TEXT("两席各 1 次共 2 次 M07"), K.CountFactsByMoment(EHKAtomicMoment::M07), 2);
	TestEqual(TEXT("EmptiedHandSeats 含两席"), Res.EmptiedHandSeats.Num(), 2);

	// 持续空手期间再移动公共区牌 -> M07 增量为 0
	const int32 M07Before = K.CountFactsByMoment(EHKAtomicMoment::M07);
	FHKCardMoveWriteInput KeepEmptyIn;
	KeepEmptyIn.ActorSeat = 0;
	KeepEmptyIn.Reason = EHKCardMoveReason::Unknown;
	FHeroKillCardMoveItem I2; I2.EntityCardId = K.GetZones().GetDrawPile()[0]; I2.FromLocation = FHeroKillCardLocation::MakeDrawPile(); I2.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
	KeepEmptyIn.BatchRequest.Items = { I2 };
	FHKCardMoveWriteResult Res2;
	TestTrue(TEXT("持续空手移动公共牌"), K.TryCommitMoveBatch(MoveTemp(KeepEmptyIn), Res2, Err));
	TestEqual(TEXT("持续空手零次新增 M07"), K.CountFactsByMoment(EHKAtomicMoment::M07), M07Before);
	return true;
}

// 06.04：正常弃空、死亡、等换、疏财送空 -> 记录真实变化，强运零次
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C06_04Test, "HeroKill.S28C06.06_04.ExcludedEmptyHandReasonsZeroLuckyDraw", HeroKillS28C06Tests::Flags)
bool FHeroKillS28C06_04Test::RunTest(const FString& Parameters)
{
	auto VerifyExcludedReason = [&](EHKCardMoveReason Reason, const TCHAR* Tag)
	{
		FHKTurnKernelStartConfig Cfg = HeroKillS28C06Tests::MakeConfig(6040ULL + static_cast<uint64>(Reason), 2, 1, 20);
		FHKTurnHookBehavior Lucky;
		Lucky.Registration.OwnerSeat = 0;
		Lucky.Registration.SkillId = TEXT("LUCKY_DRAW");
		Lucky.Registration.ListenMoment = EHKAtomicMoment::M07;
		Lucky.Registration.SubscriptionRelation = EHKSubscriptionRelation::Affected;
		Lucky.Registration.bMandatory = true;
		Lucky.ActionKind = EHKTurnHookActionKind::LuckyEmptyHandDrawTwo;
		Lucky.IntParam = 2;
		Lucky.bFilterOutExcludedEmptyHand = true;
		Cfg.HookBehaviors.Add(Lucky);

		FHKTurnPhaseKernel K;
		FString Err;
		TestTrue(Tag, K.TryStart(Cfg, Err));
		const int32 C0 = K.GetZones().GetHandCards(0)[0];
		const int32 C1 = K.GetZones().GetHandCards(1)[0];

		FHKCardMoveWriteInput In;
		In.ActorSeat = 0;
		In.Reason = Reason;
		In.ReasonTag = Tag;
		if (Reason == EHKCardMoveReason::BatchSwap)
		{
			FHeroKillCardMoveItem A; A.EntityCardId = C0; A.FromLocation = FHeroKillCardLocation::MakeHand(0); A.ToLocation = FHeroKillCardLocation::MakeHand(1);
			FHeroKillCardMoveItem B; B.EntityCardId = C1; B.FromLocation = FHeroKillCardLocation::MakeHand(1); B.ToLocation = FHeroKillCardLocation::MakeHand(0);
			In.BatchRequest.Items = { A, B };
		}
		else if (Reason == EHKCardMoveReason::GiveGift)
		{
			FHeroKillCardMoveItem G; G.EntityCardId = C0; G.FromLocation = FHeroKillCardLocation::MakeHand(0); G.ToLocation = FHeroKillCardLocation::MakeHand(1);
			In.BatchRequest.Items = { G };
		}
		else
		{
			FHeroKillCardMoveItem D; D.EntityCardId = C0; D.FromLocation = FHeroKillCardLocation::MakeHand(0); D.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
			In.BatchRequest.Items = { D };
		}

		FHKCardMoveWriteResult Res;
		TestTrue(FString::Printf(TEXT("%s 提交成功"), Tag), K.TryCommitMoveBatch(MoveTemp(In), Res, Err));
		TestEqual(FString::Printf(TEXT("%s 强运执行 0 次"), Tag), K.GetExecutionLog().Num(), 0);
		if (Reason == EHKCardMoveReason::BatchSwap)
		{
			TestEqual(TEXT("等换无短暂空手 M07=0"), K.CountFactsByMoment(EHKAtomicMoment::M07), 0);
			TestEqual(TEXT("等换记录 M19=1"), K.CountFactsByMoment(EHKAtomicMoment::M19), 1);
		}
		else
		{
			TestEqual(FString::Printf(TEXT("%s 记录真实变化 M07=1"), Tag), K.CountFactsByMoment(EHKAtomicMoment::M07), 1);
			TestEqual(FString::Printf(TEXT("%s LuckyEligible=0"), Tag), Res.LuckyEligibleEmptySeats.Num(), 0);
		}
	};

	VerifyExcludedReason(EHKCardMoveReason::DiscardPhase, TEXT("DiscardPhaseEmpty"));
	VerifyExcludedReason(EHKCardMoveReason::DeathZoneClear, TEXT("DeathClearEmpty"));
	VerifyExcludedReason(EHKCardMoveReason::BatchSwap, TEXT("EqualSwap"));
	VerifyExcludedReason(EHKCardMoveReason::GiveGift, TEXT("GiveGiftEmpty"));
	return true;
}

// 06.05：整批弃二与顺次弃二 -> 前者无人可见半笔，后者首弃子树先完
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C06_05Test, "HeroKill.S28C06.06_05.BatchDiscardTwoVsSequentialDiscardTwo", HeroKillS28C06Tests::Flags)
bool FHeroKillS28C06_05Test::RunTest(const FString& Parameters)
{
	// 1. 整批弃二：仅 1 次 M02 与 1 次 M06（Prev=2 -> New=0），无人可见手牌=1 的半笔态
	{
		FHKTurnPhaseKernel K;
		FString Err;
		TestTrue(TEXT("整批局开局"), K.TryStart(HeroKillS28C06Tests::MakeConfig(6051ULL, 2, 2), Err));
		const TArray<int32> H0 = K.GetZones().GetHandCards(0);
		FHKCardMoveWriteInput In;
		In.ActorSeat = 0;
		In.Reason = EHKCardMoveReason::DiscardEffect;
		In.ReasonTag = TEXT("BatchDiscardTwo");
		for (int32 C : H0)
		{
			FHeroKillCardMoveItem Item;
			Item.EntityCardId = C;
			Item.FromLocation = FHeroKillCardLocation::MakeHand(0);
			Item.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
			In.BatchRequest.Items.Add(Item);
		}
		FHKCardMoveWriteResult Res;
		TestTrue(TEXT("整批弃二提交"), K.TryCommitMoveBatch(MoveTemp(In), Res, Err));
		TestEqual(TEXT("整批仅 1 次 M06"), K.CountFactsByMoment(EHKAtomicMoment::M06), 1);
		for (const FHKAtomicFactRecord& F : K.GetPublishedFacts())
		{
			if (F.Moment == EHKAtomicMoment::M06)
			{
				TestEqual(TEXT("无半笔态：Prev=2"), F.PrevCount, 2);
				TestEqual(TEXT("无半笔态：New=0"), F.NewCount, 0);
			}
		}
	}

	// 2. 顺次弃二：首弃触发挂起子树，子树必须先完才弹出第二弃
	{
		FHKTurnKernelStartConfig Cfg = HeroKillS28C06Tests::MakeConfig(6052ULL, 2, 2);
		FHKTurnHookBehavior OnDiscardSuspend;
		OnDiscardSuspend.Registration.OwnerSeat = 1;
		OnDiscardSuspend.Registration.SkillId = TEXT("SUBTREE_AFTER_FIRST_DISCARD");
		OnDiscardSuspend.Registration.ListenMoment = EHKAtomicMoment::M08;
		OnDiscardSuspend.Registration.LimitPerMatch = 1;
		OnDiscardSuspend.ActionKind = EHKTurnHookActionKind::SuspendConfirmOnly;
		OnDiscardSuspend.bAskConfirm = true;
		Cfg.HookBehaviors.Add(OnDiscardSuspend);

		FHKTurnPhaseKernel K;
		FString Err;
		TestTrue(TEXT("顺次局开局"), K.TryStart(Cfg, Err));
		TestTrue(TEXT("启动顺次弃二"), K.TryStartSequentialDiscard(0, 1, 2, Err));
		const FHKDecisionRequest R1 = K.GetOpenRequest();
		TestEqual(TEXT("首问为 SelectTargetCard"), R1.Kind, EHKRequestKind::SelectTargetCard);
		TestTrue(TEXT("提交首弃"), K.SubmitDecision({ R1.BattleId, R1.RequestSeq, R1.ResponderSeat, R1.Kind, true, R1.Options[0].OpaqueToken }, Err));

		// 此时必须先进入首弃子树 SkillConfirm，绝不能提前弹出第二弃
		const FHKDecisionRequest SubReq = K.GetOpenRequest();
		TestEqual(TEXT("首弃子树先挂起 SkillConfirm"), SubReq.Kind, EHKRequestKind::SkillConfirm);
		TestTrue(TEXT("确认首弃子树"), K.SubmitDecision({ SubReq.BattleId, SubReq.RequestSeq, SubReq.ResponderSeat, SubReq.Kind, true, 0ULL }, Err));

		// 子树结清后才弹出第二弃
		const FHKDecisionRequest R2 = K.GetOpenRequest();
		TestEqual(TEXT("子树完后弹出第二弃 SelectTargetCard"), R2.Kind, EHKRequestKind::SelectTargetCard);
		TestTrue(TEXT("提交第二弃"), K.SubmitDecision({ R2.BattleId, R2.RequestSeq, R2.ResponderSeat, R2.Kind, true, R2.Options[0].OpaqueToken }, Err));
		TestEqual(TEXT("顺次弃二成功数为 2"), K.GetSequentialDiscardSuccessCount(), 2);
	}
	return true;
}

// 06.06：换装、离槽、取判定牌 -> 旧来源失效，新来源生效，延时绑定正确清理
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C06_06Test, "HeroKill.S28C06.06_06.EquipReplaceUninstallAndJudgmentTake", HeroKillS28C06Tests::Flags)
bool FHeroKillS28C06_06Test::RunTest(const FString& Parameters)
{
	FHKTurnPhaseKernel K;
	FString Err;
	TestTrue(TEXT("开局成功"), K.TryStart(HeroKillS28C06Tests::MakeConfig(606ULL, 2, 3), Err));
	const TArray<int32> H0 = K.GetZones().GetHandCards(0);

	// 1. 装备武器 1 入槽
	FHKSourceRegistrationSpec Spec1; Spec1.OwnerSeat = 0; Spec1.SkillId = TEXT("EQUIP_W1"); Spec1.ListenMoment = EHKAtomicMoment::M08;
	FHKCardMoveWriteInput Equip1;
	Equip1.ActorSeat = 0; Equip1.Reason = EHKCardMoveReason::EquipInstall;
	FHeroKillCardMoveItem E1; E1.EntityCardId = H0[0]; E1.FromLocation = FHeroKillCardLocation::MakeHand(0); E1.ToLocation = FHeroKillCardLocation::MakeEquipment(0, EHeroKillEquipmentSlot::Weapon);
	Equip1.BatchRequest.Items.Add(E1);
	Equip1.EquipSourceSpecsByEntityId.Add(H0[0], Spec1);
	FHKCardMoveWriteResult Res;
	TestTrue(TEXT("装备 W1 入槽"), K.TryCommitMoveBatch(MoveTemp(Equip1), Res, Err));

	// 2. 同槽原子替换 W1 -> W2：旧来源失效、新来源生效、发 M13+M14+M15
	FHKSourceRegistrationSpec Spec2; Spec2.OwnerSeat = 0; Spec2.SkillId = TEXT("EQUIP_W2"); Spec2.ListenMoment = EHKAtomicMoment::M08;
	FHKCardMoveWriteInput ReplaceIn;
	ReplaceIn.ActorSeat = 0; ReplaceIn.Reason = EHKCardMoveReason::EquipReplace;
	FHeroKillCardMoveItem OutOld; OutOld.EntityCardId = H0[0]; OutOld.FromLocation = FHeroKillCardLocation::MakeEquipment(0, EHeroKillEquipmentSlot::Weapon); OutOld.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
	FHeroKillCardMoveItem InNew; InNew.EntityCardId = H0[1]; InNew.FromLocation = FHeroKillCardLocation::MakeHand(0); InNew.ToLocation = FHeroKillCardLocation::MakeEquipment(0, EHeroKillEquipmentSlot::Weapon);
	ReplaceIn.BatchRequest.Items = { OutOld, InNew };
	ReplaceIn.EquipSourceSpecsByEntityId.Add(H0[1], Spec2);
	TestTrue(TEXT("原子换装成功"), K.TryCommitMoveBatch(MoveTemp(ReplaceIn), Res, Err));
	TestEqual(TEXT("换装 M15 恰 1 次"), K.CountFactsByMoment(EHKAtomicMoment::M15), 1);
	TestEqual(TEXT("M13 离槽 1 次"), K.CountFactsByMoment(EHKAtomicMoment::M13), 1);
	TestEqual(TEXT("M14 入槽 2 次"), K.CountFactsByMoment(EHKAtomicMoment::M14), 2);
	if (TestEqual(TEXT("注册表记录新旧 2 条装备来源"), K.GetRegistry().GetAllInstances().Num(), 2))
	{
		TestEqual(TEXT("注册表旧来源 W1 已失效"), K.GetRegistry().GetAllInstances()[0].bActive, false);
		TestEqual(TEXT("注册表新来源 W2 已生效"), K.GetRegistry().GetAllInstances()[1].bActive, true);
	}

	// 2.5 非法新装备来源换装必须原子拒绝且零副作用（旧装备仍在槽、旧来源仍活跃）
	FHKSourceRegistrationSpec BadSpec; BadSpec.OwnerSeat = 0; BadSpec.SkillId = TEXT(""); BadSpec.ListenMoment = EHKAtomicMoment::M08;
	FHKCardMoveWriteInput BadReplace;
	BadReplace.ActorSeat = 0; BadReplace.Reason = EHKCardMoveReason::EquipReplace;
	FHeroKillCardMoveItem BadOut; BadOut.EntityCardId = H0[1]; BadOut.FromLocation = FHeroKillCardLocation::MakeEquipment(0, EHeroKillEquipmentSlot::Weapon); BadOut.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
	FHeroKillCardMoveItem BadIn; BadIn.EntityCardId = H0[2]; BadIn.FromLocation = FHeroKillCardLocation::MakeHand(0); BadIn.ToLocation = FHeroKillCardLocation::MakeEquipment(0, EHeroKillEquipmentSlot::Weapon);
	BadReplace.BatchRequest.Items = { BadOut, BadIn };
	BadReplace.EquipSourceSpecsByEntityId.Add(H0[2], BadSpec);
	const uint64 SeqBeforeBad = K.GetZones().GetLastMoveSeq();
	TestFalse(TEXT("非法新装备来源换装原子拒绝"), K.TryCommitMoveBatch(MoveTemp(BadReplace), Res, Err));
	TestEqual(TEXT("换装失败零移牌"), K.GetZones().GetLastMoveSeq(), SeqBeforeBad);
	TestEqual(TEXT("旧装备 W2 仍在武器槽"), K.GetZones().GetEquipmentCardInSlot(0, EHeroKillEquipmentSlot::Weapon), H0[1]);
	TestTrue(TEXT("旧装备 W2 来源仍活跃"), K.GetRegistry().GetAllInstances()[1].bActive);

	// 2.6 独立离槽（EquipUninstall）：旧装备移入弃牌堆，M13 再增 1 且来源失效
	FHKCardMoveWriteInput UninstallIn;
	UninstallIn.ActorSeat = 0; UninstallIn.Reason = EHKCardMoveReason::EquipUninstall;
	FHeroKillCardMoveItem UnItem; UnItem.EntityCardId = H0[1]; UnItem.FromLocation = FHeroKillCardLocation::MakeEquipment(0, EHeroKillEquipmentSlot::Weapon); UnItem.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
	UninstallIn.BatchRequest.Items.Add(UnItem);
	TestTrue(TEXT("独立装备离槽成功"), K.TryCommitMoveBatch(MoveTemp(UninstallIn), Res, Err));
	TestEqual(TEXT("独立离槽后武器槽为空"), K.GetZones().GetEquipmentCardInSlot(0, EHeroKillEquipmentSlot::Weapon), FHeroKillEntityCard::InvalidEntityCardId);
	TestEqual(TEXT("M13 累计 2 次"), K.CountFactsByMoment(EHKAtomicMoment::M13), 2);
	TestFalse(TEXT("离槽后 W2 来源已失效"), K.GetRegistry().GetAllInstances()[1].bActive);

	// 3. 放入判定区并挂载延时绑定，再取判定牌 -> 延时绑定彻底清理
	FHeroKillCardMoveBatchRequest PutJudge;
	FHeroKillCardMoveItem PJ; PJ.EntityCardId = H0[2]; PJ.FromLocation = FHeroKillCardLocation::MakeHand(0); PJ.ToLocation = FHeroKillCardLocation::MakeJudgment(1);
	PutJudge.Items.Add(PJ);
	TestTrue(TEXT("置入判定区"), K.TestOnly_MoveCardsDirect(PutJudge, Err));
	TestTrue(TEXT("登记延时绑定"), K.TryAddDelayedBinding(H0[2], 1, TEXT("CARD_DELAY_LIGHTNING"), Err));
	TestTrue(TEXT("绑定存在"), K.GetDelayedBindings().Contains(H0[2]));

	FHKCardMoveWriteInput TakeJudge;
	TakeJudge.ActorSeat = 0; TakeJudge.Reason = EHKCardMoveReason::JudgmentTake;
	FHeroKillCardMoveItem TJ; TJ.EntityCardId = H0[2]; TJ.FromLocation = FHeroKillCardLocation::MakeJudgment(1); TJ.ToLocation = FHeroKillCardLocation::MakeHand(0);
	TakeJudge.BatchRequest.Items.Add(TJ);
	TestTrue(TEXT("取走判定牌"), K.TryCommitMoveBatch(MoveTemp(TakeJudge), Res, Err));
	TestFalse(TEXT("取判定牌后延时绑定已清理"), K.GetDelayedBindings().Contains(H0[2]));
	TestEqual(TEXT("延时离区 M17 恰 1 次"), K.CountFactsByMoment(EHKAtomicMoment::M17), 1);
	return true;
}

// 06.07：摸、偷、赠、判定取牌 -> 各自实际获得一次，后三者非摸
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C06_07Test, "HeroKill.S28C06.06_07.DrawStealGiftJudgmentTakeAcquireVsDraw", HeroKillS28C06Tests::Flags)
bool FHeroKillS28C06_07Test::RunTest(const FString& Parameters)
{
	FHKTurnPhaseKernel K;
	FString Err;
	TestTrue(TEXT("开局成功"), K.TryStart(HeroKillS28C06Tests::MakeConfig(607ULL, 2, 3), Err));
	const TArray<int32> H1 = K.GetZones().GetHandCards(1);

	// 1. 摸 1 张 -> D05+1, M11+1
	FHKDrawWriteInput DrawIn; DrawIn.ActorSeat = 0; DrawIn.BeneficiarySeat = 0; DrawIn.RequestedCount = 1; DrawIn.Reason = EHKCardMoveReason::ExtraDraw;
	FHKCardMoveWriteResult Res;
	TestTrue(TEXT("摸 1 张"), K.TryCommitDraw(DrawIn, Res, Err));
	const int32 D05AfterDraw = K.CountFactsByMoment(EHKAtomicMoment::D05);

	// 2. 偷 1 张 -> M09+1, M11+1, D05 不增
	FHKCardMoveWriteInput StealIn; StealIn.ActorSeat = 0; StealIn.Reason = EHKCardMoveReason::StealTake;
	FHeroKillCardMoveItem SI; SI.EntityCardId = H1[0]; SI.FromLocation = FHeroKillCardLocation::MakeHand(1); SI.ToLocation = FHeroKillCardLocation::MakeHand(0);
	StealIn.BatchRequest.Items.Add(SI);
	TestTrue(TEXT("偷 1 张"), K.TryCommitMoveBatch(MoveTemp(StealIn), Res, Err));

	// 3. 赠 1 张 -> M10+1, M11+1, D05 不增
	FHKCardMoveWriteInput GiftIn; GiftIn.ActorSeat = 1; GiftIn.Reason = EHKCardMoveReason::GiveGift;
	FHeroKillCardMoveItem GI; GI.EntityCardId = H1[1]; GI.FromLocation = FHeroKillCardLocation::MakeHand(1); GI.ToLocation = FHeroKillCardLocation::MakeHand(0);
	GiftIn.BatchRequest.Items.Add(GI);
	TestTrue(TEXT("赠 1 张"), K.TryCommitMoveBatch(MoveTemp(GiftIn), Res, Err));

	// 4. 判定取牌 1 张 -> M11+1, D05 不增
	FHeroKillCardMoveBatchRequest PutJ;
	FHeroKillCardMoveItem PJ; PJ.EntityCardId = H1[2]; PJ.FromLocation = FHeroKillCardLocation::MakeHand(1); PJ.ToLocation = FHeroKillCardLocation::MakeJudgment(1);
	PutJ.Items.Add(PJ);
	TestTrue(TEXT("置判定牌"), K.TestOnly_MoveCardsDirect(PutJ, Err));
	FHKCardMoveWriteInput JTake; JTake.ActorSeat = 0; JTake.Reason = EHKCardMoveReason::JudgmentTake;
	FHeroKillCardMoveItem JT; JT.EntityCardId = H1[2]; JT.FromLocation = FHeroKillCardLocation::MakeJudgment(1); JT.ToLocation = FHeroKillCardLocation::MakeHand(0);
	JTake.BatchRequest.Items.Add(JT);
	TestTrue(TEXT("取判定牌"), K.TryCommitMoveBatch(MoveTemp(JTake), Res, Err));

	TestEqual(TEXT("四路各自实际获得一次共 4 次 M11"), K.CountFactsByMoment(EHKAtomicMoment::M11), 4);
	TestEqual(TEXT("后三者非摸：D05 仅摸牌那 1 次"), K.CountFactsByMoment(EHKAtomicMoment::D05), D05AfterDraw);
	return true;
}

// 06.08：两人争同一弃牌 -> 先取得者唯一持有，后项失效
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C06_08Test, "HeroKill.S28C06.06_08.TwoClaimantsSameDiscardedCard", HeroKillS28C06Tests::Flags)
bool FHeroKillS28C06_08Test::RunTest(const FString& Parameters)
{
	FHKTurnKernelStartConfig Cfg = HeroKillS28C06Tests::MakeConfig(608ULL, 3, 2);
	FHKTurnHookBehavior ClaimA;
	ClaimA.Registration.OwnerSeat = 1; ClaimA.Registration.SkillId = TEXT("CLAIM_SEAT1");
	ClaimA.Registration.ListenMoment = EHKAtomicMoment::M08; ClaimA.Registration.bMandatory = true;
	ClaimA.ActionKind = EHKTurnHookActionKind::ClaimDiscardedCard;

	FHKTurnHookBehavior ClaimB;
	ClaimB.Registration.OwnerSeat = 2; ClaimB.Registration.SkillId = TEXT("CLAIM_SEAT2");
	ClaimB.Registration.ListenMoment = EHKAtomicMoment::M08; ClaimB.Registration.bMandatory = true;
	ClaimB.ActionKind = EHKTurnHookActionKind::ClaimDiscardedCard;
	Cfg.HookBehaviors = { ClaimA, ClaimB };

	FHKTurnPhaseKernel K;
	FString Err;
	TestTrue(TEXT("开局成功"), K.TryStart(Cfg, Err));
	const int32 DiscCard = K.GetZones().GetHandCards(0)[0];
	FHKCardMoveWriteInput In; In.ActorSeat = 0; In.Reason = EHKCardMoveReason::DiscardEffect;
	FHeroKillCardMoveItem Item; Item.EntityCardId = DiscCard; Item.FromLocation = FHeroKillCardLocation::MakeHand(0); Item.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
	In.BatchRequest.Items.Add(Item);
	FHKCardMoveWriteResult Res;
	TestTrue(TEXT("弃置目标牌"), K.TryCommitMoveBatch(MoveTemp(In), Res, Err));

	// 回合席为 0，逆时针席 1 先于席 2 -> 席 1 唯一持有，席 2 失效跳过
	TestTrue(TEXT("先取得者席 1 唯一持有"), K.GetZones().GetHandCards(1).Contains(DiscCard));
	TestFalse(TEXT("后项席 2 未获得"), K.GetZones().GetHandCards(2).Contains(DiscCard));
	TestTrue(TEXT("后项记为失效跳过"), K.GetExecutionLog().Contains(TEXT("ClaimSkipped:CLAIM_SEAT2:Seat2")));
	return true;
}

// 06.09：仅一手弃后无牌或补二 -> 前者无空问，后者新盲问必弃一，余一
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C06_09Test, "HeroKill.S28C06.06_09.SingleHandDiscardEmptyVsRefillTwo", HeroKillS28C06Tests::Flags)
bool FHeroKillS28C06_09Test::RunTest(const FString& Parameters)
{
	// 分支 A：仅一手弃后无补牌 -> 自动结束无空问
	{
		FHKTurnPhaseKernel K;
		FString Err;
		TestTrue(TEXT("无补牌局开局"), K.TryStart(HeroKillS28C06Tests::MakeConfig(6091ULL, 2, 1), Err));
		TestTrue(TEXT("启动顺次弃二"), K.TryStartSequentialDiscard(0, 1, 2, Err));
		const FHKDecisionRequest R1 = K.GetOpenRequest();
		TestTrue(TEXT("弃唯一手牌"), K.SubmitDecision({ R1.BattleId, R1.RequestSeq, R1.ResponderSeat, R1.Kind, true, R1.Options[0].OpaqueToken }, Err));
		TestFalse(TEXT("三区全空直接结束，无空问"), K.HasOpenRequest());
		TestEqual(TEXT("成功弃置数为 1"), K.GetSequentialDiscardSuccessCount(), 1);
	}

	// 分支 B：仅一手弃后强运补 2 -> 签发新盲问必弃 1，余 1
	{
		FHKTurnKernelStartConfig Cfg = HeroKillS28C06Tests::MakeConfig(6092ULL, 2, 1);
		FHKTurnHookBehavior Lucky;
		Lucky.Registration.OwnerSeat = 1; Lucky.Registration.SkillId = TEXT("LUCKY_REFILL");
		Lucky.Registration.ListenMoment = EHKAtomicMoment::M07; Lucky.Registration.SubscriptionRelation = EHKSubscriptionRelation::Affected;
		Lucky.Registration.bMandatory = true; Lucky.ActionKind = EHKTurnHookActionKind::LuckyEmptyHandDrawTwo;
		Lucky.IntParam = 2; Lucky.bFilterOutExcludedEmptyHand = true;
		Cfg.HookBehaviors.Add(Lucky);

		FHKTurnPhaseKernel K;
		FString Err;
		TestTrue(TEXT("补二局开局"), K.TryStart(Cfg, Err));
		TestTrue(TEXT("启动顺次弃二"), K.TryStartSequentialDiscard(0, 1, 2, Err));
		const FHKDecisionRequest R1 = K.GetOpenRequest();
		TestTrue(TEXT("首弃触发强运补 2"), K.SubmitDecision({ R1.BattleId, R1.RequestSeq, R1.ResponderSeat, R1.Kind, true, R1.Options[0].OpaqueToken }, Err));
		const FHKDecisionRequest R2 = K.GetOpenRequest();
		if (TestTrue(TEXT("弹出全新序号盲问"), R2.bOpen && R2.RequestSeq != R1.RequestSeq && R2.Options.Num() == 2))
		{
			TestTrue(TEXT("第二弃弃 1 张"), K.SubmitDecision({ R2.BattleId, R2.RequestSeq, R2.ResponderSeat, R2.Kind, true, R2.Options[0].OpaqueToken }, Err));
		}
		TestEqual(TEXT("目标余 1 张手牌"), K.GetZones().GetHandCards(1).Num(), 1);
		TestEqual(TEXT("成功弃置数为 2"), K.GetSequentialDiscardSuccessCount(), 2);
		TestFalse(TEXT("无第三问"), K.HasOpenRequest());
	}
	return true;
}

// 06.10：第二弃挂起又得牌 -> 子树完成才退，成功数二，绝无第三问
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C06_10Test, "HeroKill.S28C06.06_10.SecondDiscardSuspendsAndDrawsNoThirdPrompt", HeroKillS28C06Tests::Flags)
bool FHeroKillS28C06_10Test::RunTest(const FString& Parameters)
{
	FHKTurnKernelStartConfig Cfg = HeroKillS28C06Tests::MakeConfig(610ULL, 2, 2);
	FHKTurnHookBehavior GainOnEmpty;
	GainOnEmpty.Registration.OwnerSeat = 1; GainOnEmpty.Registration.SkillId = TEXT("SUSPEND_AND_DRAW");
	GainOnEmpty.Registration.ListenMoment = EHKAtomicMoment::M07; GainOnEmpty.Registration.SubscriptionRelation = EHKSubscriptionRelation::Affected;
	GainOnEmpty.ActionKind = EHKTurnHookActionKind::ExtraDrawCards; GainOnEmpty.IntParam = 2;
	GainOnEmpty.bAskConfirm = true; GainOnEmpty.bFilterOutExcludedEmptyHand = true;
	Cfg.HookBehaviors.Add(GainOnEmpty);

	FHKTurnPhaseKernel K;
	FString Err;
	TestTrue(TEXT("开局成功"), K.TryStart(Cfg, Err));
	TestTrue(TEXT("启动顺次弃二"), K.TryStartSequentialDiscard(0, 1, 2, Err));
	const FHKDecisionRequest R1 = K.GetOpenRequest();
	TestTrue(TEXT("首弃"), K.SubmitDecision({ R1.BattleId, R1.RequestSeq, R1.ResponderSeat, R1.Kind, true, R1.Options[0].OpaqueToken }, Err));
	const FHKDecisionRequest R2 = K.GetOpenRequest();
	TestTrue(TEXT("第二弃清手牌并挂起子树"), K.SubmitDecision({ R2.BattleId, R2.RequestSeq, R2.ResponderSeat, R2.Kind, true, R2.Options[0].OpaqueToken }, Err));

	// 子树未完成前顺次多弃不提前退帧
	const FHKDecisionRequest Sub = K.GetOpenRequest();
	TestEqual(TEXT("第二弃子树挂起 SkillConfirm"), Sub.Kind, EHKRequestKind::SkillConfirm);
	TestEqual(TEXT("子树未完前未结清退帧"), K.GetSequentialDiscardSuccessCount(), 0);

	TestTrue(TEXT("确认子树摸 2 张"), K.SubmitDecision({ Sub.BattleId, Sub.RequestSeq, Sub.ResponderSeat, Sub.Kind, true, 0ULL }, Err));
	TestEqual(TEXT("子树结清后成功数=2"), K.GetSequentialDiscardSuccessCount(), 2);
	TestEqual(TEXT("目标得新牌 2 张"), K.GetZones().GetHandCards(1).Num(), 2);
	TestFalse(TEXT("绝无第三问"), K.HasOpenRequest());
	return true;
}

// 06.11：盲牌和公开区混合选择 -> 仅展示可见信息，旧令牌无效，三区守恒
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C06_11Test, "HeroKill.S28C06.06_11.BlindAndPublicMixedSelectionConservation", HeroKillS28C06Tests::Flags)
bool FHeroKillS28C06_11Test::RunTest(const FString& Parameters)
{
	FHKTurnPhaseKernel K;
	FString Err;
	TestTrue(TEXT("开局成功"), K.TryStart(HeroKillS28C06Tests::MakeConfig(611ULL, 2, 3), Err));
	const TArray<int32> H1 = K.GetZones().GetHandCards(1);

	// 放一张到席 1 装备区、一张到判定区，保留一张在手牌区
	FHeroKillCardMoveBatchRequest Setup;
	FHeroKillCardMoveItem Eq; Eq.EntityCardId = H1[1]; Eq.FromLocation = FHeroKillCardLocation::MakeHand(1); Eq.ToLocation = FHeroKillCardLocation::MakeEquipment(1, EHeroKillEquipmentSlot::Weapon);
	FHeroKillCardMoveItem Jd; Jd.EntityCardId = H1[2]; Jd.FromLocation = FHeroKillCardLocation::MakeHand(1); Jd.ToLocation = FHeroKillCardLocation::MakeJudgment(1);
	Setup.Items = { Eq, Jd };
	TestTrue(TEXT("布置三区混合态"), K.TestOnly_MoveCardsDirect(Setup, Err));

	TestTrue(TEXT("启动三区顺次弃二"), K.TryStartSequentialDiscard(0, 1, 2, Err));
	const FHKDecisionRequest R1 = K.GetOpenRequest();
	const TArray<FHKMaskedSelectCandidate> View0 = K.BuildMaskedSelectCandidates(0);
	TestEqual(TEXT("三区共 3 项候选"), View0.Num(), 3);
	int32 BlindCnt = 0, PublicCnt = 0;
	for (const FHKMaskedSelectCandidate& C : View0)
	{
		if (C.Zone == EHeroKillCardZone::Hand)
		{
			++BlindCnt;
			TestTrue(TEXT("手牌对非持有者严格脱敏"), C.bIsBlind && C.PublicEntityCardId == FHeroKillEntityCard::InvalidEntityCardId);
		}
		else
		{
			++PublicCnt;
			TestFalse(TEXT("装备/判定区为公开区"), C.bIsBlind);
			TestTrue(TEXT("公开区展示可见实体 ID"), C.PublicEntityCardId != FHeroKillEntityCard::InvalidEntityCardId);
		}
	}
	TestEqual(TEXT("1 盲牌"), BlindCnt, 1);
	TestEqual(TEXT("2 公开牌"), PublicCnt, 2);

	const uint64 OldToken = R1.Options[0].OpaqueToken;
	TestTrue(TEXT("首弃成功"), K.SubmitDecision({ R1.BattleId, R1.RequestSeq, R1.ResponderSeat, R1.Kind, true, OldToken }, Err));
	const FHKDecisionRequest R2 = K.GetOpenRequest();
	TestFalse(TEXT("旧令牌在新问必须失效"), K.SubmitDecision({ R2.BattleId, R2.RequestSeq, R2.ResponderSeat, R2.Kind, true, OldToken }, Err));
	TestTrue(TEXT("新令牌完成第二弃"), K.SubmitDecision({ R2.BattleId, R2.RequestSeq, R2.ResponderSeat, R2.Kind, true, R2.Options[0].OpaqueToken }, Err));
	TestTrue(TEXT("全程三区实体守恒"), K.GetZones().VerifyConservation(Err));
	return true;
}

#endif
