// 职责：用正式四表与受限子事件核对逐目标无懈、结算区和父窗口恢复。
// 依赖：HeroKillData、统一内核及 UE 自动化。只在编辑器测试中构造对局。
#include "HeroKillS29OfficialData.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
namespace HeroKillS29B
{
	using M = EHKAtomicMoment;
	using R = EHKFlowRequestKind;
	constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
	const TCHAR* Draw = TEXT("CARD_EX_NIHILO");
	const TCHAR* Nullify = TEXT("CARD_NULLIFY");
	const TCHAR* Strike = TEXT("CARD_STRIKE");

	// 固定发牌顺序，逐份取用正式牌面。每轮按座位号发一张，最后两张及 ExtraDraw 张留在牌堆。
	bool Configure(FHKBattleFlowStartConfig& Config, uint64 Seed, int32 Seats, int32 Owner,
		const TArray<int32>& NullifyPositions, int32 ExtraDraw = 0)
	{
		const auto Loaded = FHeroKillGameDataLoader::LoadAndValidateBatch(
			FHeroKillGameDataPathResolver::GetDefaultGameDataRootDir(), HeroKillS29OfficialData::OfficialRequest());
		if (!Loaded.bSuccess || !Loaded.Snapshot.IsValid()) return false;
		const auto& Snap = *Loaded.Snapshot;
		Config.BattleId = Config.BattleSeed = Seed;
		Config.RuleSetId = Snap.RuleSetId;
		Config.ContentVersion = Snap.ContentVersion;
		Config.FirstActiveSeat = Owner;
		Config.OpeningCardsPerSeat = 2;
		Config.Deck = Snap.DecksById.FindChecked(TEXT("DECK_OFFICIAL_106_V1"));
		Config.Deck.bShuffle = false;
		Config.Deck.Entries.Reset();
		Config.Deck.ExpectedTotalCount = 2 * Seats + 2 + ExtraDraw;
		TArray<FHeroKillDeckEntry> Available = Snap.DecksById.FindChecked(Config.Deck.DeckId).Entries;
		for (int32 Position = 0; Position < Config.Deck.ExpectedTotalCount; ++Position)
		{
			const TCHAR* Id = Position == Owner ? Draw : NullifyPositions.Contains(Position) ? Nullify : Strike;
			auto* Entry = Available.FindByPredicate([Id](const FHeroKillDeckEntry& Card)
			{
				return Card.CardId == Id && Card.Count > 0;
			});
			if (!Entry) return false;
			--Entry->Count;
			auto& Single = Config.Deck.Entries.Add_GetRef(*Entry);
			Single.Count = 1;
			Config.LoadoutCatalog.CardsById.Add(Id, Snap.CardsById.FindChecked(Id));
		}
		Config.LoadoutCatalog.CardsById.Add(Nullify, Snap.CardsById.FindChecked(Nullify));
		for (int32 Seat = 0; Seat < Seats; ++Seat)
		{
			auto& Player = Config.Seats.AddDefaulted_GetRef();
			Player.Seat = Seat;
			Player.bIsHuman = Seat == 0;
			Player.Faction = Seat == 0 ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
			Player.InitialHp = Player.MaxHp = 4;
		}
		return true;
	}

	FHKTrickActionInput UseDraw(const FHKBattleFlowKernel& K)
	{
		FHKTrickActionInput Input;
		Input.ActorSeat = K.GetTurnOwnerSeat();
		Input.Kind = EHKTrickKind::NormalDraw;
		Input.EffectiveCardId = Draw;
		Input.Amount = 2;
		Input.BackingCardIds = {K.GetZones().GetHandCards(Input.ActorSeat)[0]};
		return Input;
	}

	FHKFlowDecisionSubmission Reply(const FHKBattleFlowKernel& K, int32 CardId = 0)
	{
		const auto& Request = K.GetOpenRequest();
		FHKFlowDecisionSubmission Sub;
		Sub.BattleId = Request.BattleId;
		Sub.RequestSeq = Request.RequestSeq;
		Sub.ResponderSeat = Request.ResponderSeat;
		Sub.Kind = K.GetOpenFlowRequestKind();
		Sub.bAccept = CardId != 0;
		Sub.ChosenEntityCardId = CardId;
		return Sub;
	}

	FHKFlowListenerSpec Listener(int32 Seat, M Moment, EHKFlowListenerAction Action)
	{
		FHKFlowListenerSpec Spec;
		Spec.Registration.Category = EHKSourceCategory::Innate;
		Spec.Registration.OwnerSeat = Seat;
		Spec.Registration.SkillId = TEXT("SK_S29B");
		Spec.Registration.HandlerId = TEXT("EFF_S29B");
		Spec.Registration.ListenMoment = Moment;
		Spec.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
		Spec.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		Spec.Registration.LimitPerTurn = 1;
		Spec.bAskConfirm = true;
		Spec.Action = Action;
		Spec.IntParam = 1;
		return Spec;
	}

	void CheckUnchanged(FAutomationTestBase& Test, const FHKBattleFlowKernel& K, const FHKBattleFlowKernel& Before)
	{
		const auto& Zones = K.GetZones();
		const auto& Old = Before.GetZones();
		Test.TestTrue(TEXT("拒绝不改区"), Zones.GetLastMoveSeq() == Old.GetLastMoveSeq()
			&& Zones.GetDrawPile() == Old.GetDrawPile() && Zones.GetDiscardPile() == Old.GetDiscardPile()
			&& Zones.GetSettlementPile() == Old.GetSettlementPile());
		for (int32 Seat = 0; Seat < Zones.GetSeatCount(); ++Seat)
		{
			Test.TestTrue(TEXT("手牌和体力不变"), Zones.GetHandCards(Seat) == Old.GetHandCards(Seat)
				&& K.FindPlayer(Seat)->CurrentHp == Before.FindPlayer(Seat)->CurrentHp);
		}
		Test.TestTrue(TEXT("请求、游标、预算及事实不变"), K.GetOpenRequest().RequestSeq == Before.GetOpenRequest().RequestSeq
			&& K.TestOnly_GetFrameStackSnapshot() == Before.TestOnly_GetFrameStackSnapshot()
			&& K.GetBudget().UsedCount == Before.GetBudget().UsedCount && K.GetBudget().ReservedCount == Before.GetBudget().ReservedCount
			&& K.GetPublishedFacts().Num() == Before.GetPublishedFacts().Num());
		for (const auto& Inst : Before.GetRegistry().GetAllInstances())
		{
			const auto* Current = K.GetRegistry().FindInstance(Inst.SourceInstanceId);
			Test.TestTrue(TEXT("来源次数不变"), Current && Current->UsedThisTurn == Inst.UsedThisTurn
				&& Current->UsedThisMatch == Inst.UsedThisMatch);
		}
		for (auto Stream : {EHeroKillRngStream::Shuffle, EHeroKillRngStream::Skill, EHeroKillRngStream::AI})
		{
			Test.TestEqual(TEXT("拒绝不耗随机流"), K.GetRng().GetStreamConsumedDraws(Stream),
				Before.GetRng().GetStreamConsumedDraws(Stream));
		}
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FS29BChain, "HeroKill.S29B.Nullify.Chain", HeroKillS29B::Flags)
bool FS29BChain::RunTest(const FString& Parameters)
{
	using namespace HeroKillS29B;
	for (int32 Layers = 0; Layers <= 3; ++Layers)
	{
		FHKBattleFlowStartConfig Config;
		if (!Configure(Config, 29010 + Layers, 3, 0, {2, 4, 5})) return false;
		FHKBattleFlowKernel K;
		FString Error;
		if (!K.TryStart(Config, Error)) { AddError(Error); return false; }
		uint64 Root = 0;
		if (!K.TryBeginTrick(UseDraw(K), Root, Error)) { AddError(Error); return false; }
		TestEqual(TEXT("正式无中进入结算区"), K.GetZones().GetSettlementCardsByEvent(Root), TArray<int32>{1});
		TestFalse(TEXT("手牌不可见于他席"), K.BuildObserverView(1).VisibleRequest.Options.Num() > 0);
		const int32 Responders[] = {2, 1, 2};
		const int32 Cards[] = {3, 5, 6};
		const uint64 Chain = K.GetOpenRequestOwnerEventId();
		uint64 Previous = 0;
		for (int32 Layer = 0; Layer <= Layers; ++Layer)
		{
			for (int32 Seat = 0; Seat < 3; ++Seat)
			{
				// 第三次支付后席 2 已空手，公开资格不再允许询问。
				if (Layer == 3 && Seat == 2) break;
				AddInfo(FString::Printf(TEXT("层数 %d/%d 席 %d 请求 %llu 预算 %d %s"), Layer, Layers,
					K.GetOpenRequest().ResponderSeat, K.GetOpenRequest().RequestSeq, K.GetBudget().UsedCount,
					*K.TestOnly_GetFrameStackSnapshot()));
				if (!TestTrue(TEXT("逐层从回合席起问"), K.GetOpenFlowRequestKind() == R::NullifyRespond
					&& K.GetOpenRequest().ResponderSeat == Seat)) return false;
				TestTrue(TEXT("父事件和游标"), K.GetTopFrameParentEventId() == Root
					&& K.GetOpenRequestOwnerEventId() == Chain && K.GetOpenRequest().RequestSeq > Previous);
				Previous = K.GetOpenRequest().RequestSeq;
				const bool bPlay = Layer < Layers && Seat == Responders[Layer];
				if (!K.SubmitDecision(Reply(K, bPlay ? Cards[Layer] : 0), Error)) { AddError(Error); return false; }
				if (bPlay) break;
			}
		}
		const bool bNegated = Layers % 2 != 0;
		TestEqual(TEXT("奇偶"), K.WasLastNullifyNegated(), bNegated);
		TestEqual(TEXT("无懈逐张支付"), K.CountFactsByMoment(M::N03), Layers);
		TestEqual(TEXT("关闭一次"), K.CountFactsByMoment(M::N04), 1);
		TestEqual(TEXT("询问次数"), K.CountFactsByMoment(M::N02), 3 + (Layers >= 1 ? 3 : 0)
			+ (Layers >= 2 ? 2 : 0) + (Layers >= 3 ? 2 : 0));
		TestEqual(TEXT("仅偶数层摸牌"), K.CountFactsByMoment(M::D04), bNegated ? 0 : 1);
		TestEqual(TEXT("摸牌结果"), K.GetZones().GetHandCards(0).Num(), bNegated ? 1 : 3);
		TestEqual(TEXT("底牌各回收一次"), K.GetZones().GetDiscardPile().Num(), Layers + 1);
		if (K.GetZones().GetDiscardPile().Num() != Layers + 1) return false;
		for (int32 I = 0; I < Layers; ++I)
		{
			TestEqual(TEXT("按层回收实体"), K.GetZones().GetDiscardPile()[I], Cards[I]);
		}
		TestEqual(TEXT("原牌最后回收"), K.GetZones().GetDiscardPile().Last(), 1);
		TestEqual(TEXT("逐目标审查一次"), K.CountFactsByMoment(M::N01), 1);
		TestEqual(TEXT("抵消时标记当前目标"), K.CountFactsByMoment(M::C12), bNegated ? 1 : 0);
		TestTrue(TEXT("无残留"), !K.HasOpenRequest() && K.GetFrameStackDepth() == 0
			&& K.GetZones().GetSettlementPile().IsEmpty() && K.GetZones().VerifyConservation(Error));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FS29BSeats, "HeroKill.S29B.Nullify.Seats", HeroKillS29B::Flags)
bool FS29BSeats::RunTest(const FString& Parameters)
{
	using namespace HeroKillS29B;
	FHKBattleFlowStartConfig Config;
	if (!Configure(Config, 29020, 7, 6, {3})) return false;
	FHKBattleFlowKernel K;
	FString Error;
	if (!K.TryStart(Config, Error) || !K.TryLoseHp(1, 4, TEXT("S29B"), Error)) { AddError(Error); return false; }
	for (int32 I = 0; I < 16 && K.HasOpenRequest(); ++I)
	{
		if (!K.SubmitDecision(Reply(K), Error)) { AddError(Error); return false; }
	}
	if (!TestTrue(TEXT("非终局阵亡"), !K.FindPlayer(1)->bAlive && K.GetOutcome() == EHKBattleOutcome::InProgress)) return false;
	uint64 Root = 0;
	if (!K.TryBeginTrick(UseDraw(K), Root, Error)) { AddError(Error); return false; }
	const int32 Expected[] = {6, 0, 2, 3, 6, 0, 2, 3, 4, 5};
	for (int32 I = 0; I < UE_ARRAY_COUNT(Expected); ++I)
	{
		if (!TestTrue(TEXT("跨零跳过死者"), K.GetOpenFlowRequestKind() == R::NullifyRespond
			&& K.GetOpenRequest().ResponderSeat == Expected[I])) return false;
		const auto Response = Reply(K, I == 3 ? 4 : 0);
		if (!K.SubmitDecision(Response, Error)) { AddError(Error); return false; }
	}
	TestTrue(TEXT("远席第三方抵消"), K.WasLastNullifyNegated() && !K.HasOpenRequest()
		&& K.GetZones().GetHandCards(6).Num() == 1 && K.GetZones().VerifyConservation(Error));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FS29BPreflight, "HeroKill.S29B.Nullify.Preflight", HeroKillS29B::Flags)
bool FS29BPreflight::RunTest(const FString& Parameters)
{
	using namespace HeroKillS29B;
	for (int32 Case = 0; Case < 8; ++Case)
	{
		FHKBattleFlowStartConfig Config;
		if (!Configure(Config, 29030 + Case, 3, 0, {2})) return false;
		auto& Catalog = Config.LoadoutCatalog.CardsById;
		auto& Responses = Catalog.FindChecked(Draw).ResponseCardIds;
		if (Case == 0) Responses.Reset();
		if (Case == 1) Responses = {Strike};
		if (Case == 2) Catalog.Remove(Nullify);
		if (Case == 3) Catalog.FindChecked(Nullify).bEnabled = false;
		if (Case == 4) Catalog.FindChecked(Nullify).Timing = TEXT("PlayPhase");
		if (Case == 5) Catalog.FindChecked(Nullify).Effects[0].HandlerId = TEXT("EFF_DRAW_CARDS");
		if (Case == 6) Responses.Add(Nullify);
		if (Case == 7) Catalog.FindChecked(Draw).Effects.Reset();
		FHKBattleFlowKernel K;
		FString Error;
		if (!K.TryStart(Config, Error)) { AddError(Error); return false; }
		uint64 Root = 0;
		const auto Before = K;
		TestFalse(TEXT("缺少必要响应配置拒绝"), K.TryBeginTrick(UseDraw(K), Root, Error));
		TestTrue(TEXT("写前诊断"), Root == 0 && Error.Contains(Case == 7 ? TEXT("摸二") : TEXT("无懈响应配置")));
		CheckUnchanged(*this, K, Before);
	}
	FHKBattleFlowStartConfig Config;
	if (!Configure(Config, 29036, 3, 0, {2})) return false;
	FHKBattleFlowKernel K;
	FString Error;
	if (!K.TryStart(Config, Error)) { AddError(Error); return false; }
	const auto Before = K;
	uint64 Root = 0;
	auto Input = UseDraw(K);
	Input.TargetSeats = {1};
	TestFalse(TEXT("无中不能给他人"), K.TryBeginTrick(Input, Root, Error));
	Input.TargetSeats.Reset();
	Input.AllowedNullifyCardIds = {Strike};
	TestFalse(TEXT("禁止自报响应白名单"), K.TryBeginTrick(Input, Root, Error));
	Input.AllowedNullifyCardIds.Reset();
	Input.Amount = 1;
	TestFalse(TEXT("禁止自报摸牌数"), K.TryBeginTrick(Input, Root, Error));
	CheckUnchanged(*this, K, Before);
	if (!K.TryBeginTrick(UseDraw(K), Root, Error)) { AddError(Error); return false; }
	auto Old = Reply(K);
	if (!K.SubmitDecision(Old, Error)) { AddError(Error); return false; }
	const auto Waiting = K;
	TestFalse(TEXT("旧号重提"), K.SubmitDecision(Old, Error));
	auto Bad = Reply(K, 3);
	Bad.ResponderSeat = 0;
	TestFalse(TEXT("错席"), K.SubmitDecision(Bad, Error));
	TestFalse(TEXT("非本人实体"), K.SubmitDecision(Reply(K, 3), Error));
	TestFalse(TEXT("手中普通牌"), K.SubmitDecision(Reply(K, 2), Error));
	CheckUnchanged(*this, K, Waiting);
	if (!K.SubmitDecision(Reply(K), Error) || !K.SubmitDecision(Reply(K, 3), Error)) { AddError(Error); return false; }
	const auto Next = K;
	TestFalse(TEXT("跨层旧号"), K.SubmitDecision(Old, Error));
	CheckUnchanged(*this, K, Next);
	for (int32 I = 0; I < 3; ++I)
	{
		if (!K.SubmitDecision(Reply(K), Error)) { AddError(Error); return false; }
	}
	TestTrue(TEXT("原号成功且结算一次"), K.WasLastNullifyNegated() && !K.HasOpenRequest()
		&& K.GetZones().VerifyConservation(Error));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FS29BResume, "HeroKill.S29B.Nullify.Resume", HeroKillS29B::Flags)
bool FS29BResume::RunTest(const FString& Parameters)
{
	using namespace HeroKillS29B;
	for (int32 Case = 0; Case < 3; ++Case)
	{
		FHKBattleFlowStartConfig Config;
		if (!Configure(Config, 29040 + Case, 3, 0, {1, 2})) return false;
		const bool bPay = Case != 0;
		const bool bNegated = Case == 1;
		Config.Listeners.Add(Listener(bPay ? 1 : 2, bPay ? M::C03 : M::D04, EHKFlowListenerAction::DrawCards));
		if (bPay) Config.Listeners[0].Registration.SubscriptionRelation = EHKSubscriptionRelation::Actor;
		FHKBattleFlowKernel K;
		FString Error;
		uint64 Root = 0;
		if (!K.TryStart(Config, Error) || !K.TryBeginTrick(UseDraw(K), Root, Error)) { AddError(Error); return false; }
		const auto First = Reply(K);
		const uint64 Chain = K.GetOpenRequestOwnerEventId();
		if (!K.SubmitDecision(First, Error)) { AddError(Error); return false; }
		const int32 Before = K.GetBudget().UsedCount;
		if (bPay)
		{
			if (!K.SubmitDecision(Reply(K, 2), Error)) { AddError(Error); return false; }
		}
		else
		{
			for (int32 I = 0; I < 2; ++I)
			{
				if (!K.SubmitDecision(Reply(K), Error)) { AddError(Error); return false; }
			}
		}
		if (!TestTrue(TEXT("真实子树等待"), K.GetOpenFlowRequestKind() == R::WindowSkillConfirm)) return false;
		const auto Child = Reply(K);
		const auto Snapshot = K.TestOnly_GetFrameStackSnapshot();
		AddInfo(FString::Printf(TEXT("分支 %d 根 %llu 链 %llu 子 %llu 请求 %llu 预算 %d %s"), Case, Root, Chain,
			K.GetOpenRequestOwnerEventId(), Child.RequestSeq, K.GetBudget().UsedCount, *Snapshot));
		const auto* Payment = K.GetPublishedFacts().FindByPredicate([](const FHKAtomicFactRecord& Fact)
		{
			return Fact.Moment == M::C03 && Fact.EffectiveCardId == Nullify;
		});
		if (bPay && !TestTrue(TEXT("无懈支付归属反制链"), Payment && Payment->ParentEventId == Chain
			&& Payment->RootEventId == Root && Payment->BackingCardIds == TArray<int32>{2})) return false;
		TestTrue(TEXT("父事件与游标"), K.GetTopFrameParentEventId() == (bPay ? Payment->EventId : Root)
			&& Snapshot.Contains(TEXT("cid=CARD_EX_NIHILO,ti=0/1")) && K.GetBudget().UsedCount > Before);
		TestEqual(TEXT("原牌仍在结算区"), K.GetZones().GetSettlementCardsByEvent(Root), TArray<int32>{1});
		TestEqual(TEXT("子窗前支付一次"), K.GetZones().GetSettlementPile().Num(), bPay ? 2 : 1);
		TestEqual(TEXT("挂起时还未摸牌"), K.GetZones().GetDrawPile().Num(), 2);
		TestFalse(TEXT("父窗口旧号拒绝"), K.SubmitDecision(First, Error));
		TestEqual(TEXT("旧号保留子窗"), K.TestOnly_GetFrameStackSnapshot(), Snapshot);
		if (!K.SubmitDecision(Child, Error)) { AddError(Error); return false; }
		if (bPay)
		{
			TestTrue(TEXT("重新从回合席询问"), K.GetOpenRequest().ResponderSeat == 0
				&& K.GetOpenRequestOwnerEventId() == Chain && K.GetOpenRequest().RequestSeq != First.RequestSeq);
			TestTrue(TEXT("第一张无懈只回收一次"), K.GetZones().GetDiscardPile() == TArray<int32>{2});
			TestFalse(TEXT("旧子窗拒绝"), K.SubmitDecision(Child, Error));
			if (!bNegated)
			{
				if (!K.SubmitDecision(Reply(K), Error) || !K.SubmitDecision(Reply(K), Error)
					|| !K.SubmitDecision(Reply(K, 3), Error)) { AddError(Error); return false; }
			}
			for (int32 I = 0; I < 3; ++I)
			{
				if (!K.SubmitDecision(Reply(K), Error)) { AddError(Error); return false; }
			}
		}
		TestEqual(TEXT("按最终奇偶执行一次"), K.CountFactsByMoment(M::D05), bNegated ? 0 : 1);
		TestEqual(TEXT("实际摸牌"), K.GetZones().GetHandCards(0).Num(), bNegated ? 1 : 3);
		TestTrue(TEXT("原牌出牌与反制各产生一次用牌事实"), K.CountFactsByMoment(M::C03) == Case + 1
			&& K.CountFactsByMoment(M::N03) == Case && K.CountFactsByMoment(M::N04) == 1);
		TestEqual(TEXT("原牌与反制牌回收数"), K.GetZones().GetDiscardPile().Num(), Case + 1);
		TestTrue(TEXT("同根预算累计与守恒"), K.GetBudget().UsedCount > Before && K.GetBudget().ReservedCount == 0
			&& !K.HasOpenRequest() && K.GetZones().GetSettlementPile().IsEmpty() && K.GetZones().VerifyConservation(Error));
	}
	return true;
}

// 在无懈回收 M02、逐张 N03 与关闭 N04 处真实挂起。记录父子事件、请求号、层数与游标，先拒旧号再原号续行。
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FS29BPublishResume, "HeroKill.S29B.Nullify.PublishResume", HeroKillS29B::Flags)
bool FS29BPublishResume::RunTest(const FString& Parameters)
{
	using namespace HeroKillS29B;
	struct FCase { M Moment; int32 Layers; };
	const FCase Cases[] = {{M::N03, 1}, {M::N03, 2}, {M::N04, 0}, {M::N04, 1}, {M::M02, 1}, {M::M02, 2}};
	const int32 Payers[] = {1, 2};
	const int32 Cards[] = {2, 3};
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Cases); ++Index)
	{
		const M Moment = Cases[Index].Moment;
		const int32 Layers = Cases[Index].Layers;
		const bool bNegated = Layers % 2 != 0;
		FHKBattleFlowStartConfig Config;
		if (!Configure(Config, 29100 + Index, 3, 0, {1, 2}, 1)) return false;
		Config.Listeners.Add(Listener(2, Moment, EHKFlowListenerAction::DrawCards));
		FHKBattleFlowKernel K;
		FString Error;
		uint64 Root = 0;
		if (!K.TryStart(Config, Error) || !K.TryBeginTrick(UseDraw(K), Root, Error)) { AddError(Error); return false; }
		uint64 Chain = 0;
		int32 Paid = 0;
		int32 NullifyAsksAfterClose = 0;
		bool bSuspended = false;
		FHKFlowDecisionSubmission LastNullify;
		for (int32 Step = 0; Step < 40 && K.HasOpenRequest(); ++Step)
		{
			if (K.GetOpenFlowRequestKind() == R::NullifyRespond)
			{
				if (Chain == 0) Chain = K.GetOpenRequestOwnerEventId();
				if (bSuspended && Moment == M::N04) ++NullifyAsksAfterClose;
				const bool bPay = Paid < Layers && K.GetOpenRequest().ResponderSeat == Payers[Paid];
				LastNullify = Reply(K, bPay ? Cards[Paid] : 0);
				if (!K.SubmitDecision(LastNullify, Error)) { AddError(Error); return false; }
				Paid += bPay ? 1 : 0;
				continue;
			}
			if (!TestTrue(TEXT("仅有无懈与监听确认请求"), K.GetOpenFlowRequestKind() == R::WindowSkillConfirm)) return false;
			// M02 每批都会发布。只在首张无懈回收后、N03 尚未发布时接受，其余批次放弃且不计次数。
			const bool bTarget = !bSuspended && Chain != 0 && (Moment == M::M02
				? K.GetZones().GetDiscardPile() == TArray<int32>{2} && K.CountFactsByMoment(M::N03) == 0
				: K.GetPublishedFacts().Last().Moment == Moment);
			if (!bTarget)
			{
				if (!K.SubmitDecision(Reply(K), Error)) { AddError(Error); return false; }
				continue;
			}
			bSuspended = true;
			const auto* Fact = &K.GetPublishedFacts().Last();
			const auto Child = Reply(K);
			const auto Snapshot = K.TestOnly_GetFrameStackSnapshot();
			const int32 PaidFacts = K.CountFactsByMoment(M::C03) - 1;
			const int32 Asked = K.CountFactsByMoment(M::N02);
			const int32 Hand2 = K.GetZones().GetHandCards(2).Num();
			AddInfo(FString::Printf(TEXT("分支 %d %s/%d 局 %llu 根 %llu 链 %llu 事实 %llu 父 %llu 子窗 %llu 父 %llu 请求 %llu 席 %d 付款 %d 询问 %d 预算 %d/%d 结算 %d 弃 %d %s"),
				Index, Moment == M::N03 ? TEXT("N03") : Moment == M::N04 ? TEXT("N04") : TEXT("M02"), Layers,
				Child.BattleId, Root, Chain, Fact->EventId, Fact->ParentEventId, K.GetOpenRequestOwnerEventId(),
				K.GetTopFrameParentEventId(), Child.RequestSeq, Child.ResponderSeat, PaidFacts, Asked,
				K.GetBudget().UsedCount, K.GetBudget().ReservedCount, K.GetZones().GetSettlementPile().Num(),
				K.GetZones().GetDiscardPile().Num(), *Snapshot));
			const int32 Published = Moment == M::N04 ? Layers : 1;
			const FString Layer = FString::Printf(TEXT("lyr=%d/%d,cur=%d"), Moment == M::N04 ? Layers : 1,
				Moment == M::M02 ? 0 : Published, Moment == M::N04 ? 3 : 0);
			const auto* Payment = K.GetPublishedFacts().FindByPredicate([](const FHKAtomicFactRecord& Item)
			{
				return Item.Moment == M::C03 && Item.EffectiveCardId == Nullify;
			});
			TestTrue(TEXT("挂起归属与游标"), Child.ResponderSeat == 2 && Child.BattleId == Config.BattleId
				&& Fact->RootEventId == Root && K.GetTopFrameParentEventId() == Fact->EventId
				&& Snapshot.Contains(TEXT("cid=CARD_EX_NIHILO,ti=0/1")) && Snapshot.Contains(Layer)
				&& Snapshot.Contains(Moment == M::N04 ? TEXT("cl=1,rec=0/-1") : TEXT("cl=0,rec=0/-1")));
			TestTrue(TEXT("N03、N04 事实挂在反制链"), Moment == M::M02 || Fact->EventId == Chain);
			TestTrue(TEXT("回收 M02 由首张无懈的结算事件派生"), Moment != M::M02
				|| (Payment && Fact->ParentEventId == Payment->EventId && Fact->EntityCardIds == TArray<int32>{2}));
			TestEqual(TEXT("挂起前付款次数"), PaidFacts, Moment == M::N04 ? Layers : 1);
			TestEqual(TEXT("挂起前 N03 次数"), K.CountFactsByMoment(M::N03), Moment == M::M02 ? 0 : Published);
			TestEqual(TEXT("原牌仍在结算区"), K.GetZones().GetSettlementPile(), TArray<int32>{1});
			TestEqual(TEXT("已付无懈只回收一次"), K.GetZones().GetDiscardPile().Num(), Moment == M::N04 ? Layers : 1);
			const auto Before = K;
			TestFalse(TEXT("旧无懈请求号拒绝"), K.SubmitDecision(LastNullify, Error));
			auto Wrong = Child;
			Wrong.ResponderSeat = 1;
			TestFalse(TEXT("错席拒绝"), K.SubmitDecision(Wrong, Error));
			CheckUnchanged(*this, K, Before);
			auto Accept = Child;
			Accept.bAccept = true;
			if (!K.SubmitDecision(Accept, Error)) { AddError(Error); return false; }
			TestEqual(TEXT("监听按原号执行一次"), K.GetZones().GetHandCards(2).Num(), Hand2 + 1);
			TestFalse(TEXT("旧子窗号拒绝"), K.SubmitDecision(Accept, Error));
			TestEqual(TEXT("恢复后不重复支付"), K.CountFactsByMoment(M::C03) - 1, PaidFacts);
			// N04 恢复后同一次推进会结束无中并回收原牌 1，此处只数无懈底牌。
			TestEqual(TEXT("恢复后不重复回收"), K.GetZones().GetDiscardPile().Num()
				- (K.GetZones().GetDiscardPile().Contains(1) ? 1 : 0), Moment == M::N04 ? Layers : 1);
			if (Moment == M::N04)
			{
				TestEqual(TEXT("N04 恢复不重开询问"), K.CountFactsByMoment(M::N02), Asked);
				continue;
			}
			TestEqual(TEXT("N03 只发布一次"), K.CountFactsByMoment(M::N03), 1);
			TestTrue(TEXT("新层从回合席重问"), K.GetOpenFlowRequestKind() == R::NullifyRespond
				&& K.GetOpenRequest().ResponderSeat == 0 && K.GetOpenRequestOwnerEventId() == Chain
				&& K.GetOpenRequest().RequestSeq > Child.RequestSeq);
		}
		TestTrue(TEXT("真实挂起"), bSuspended);
		TestEqual(TEXT("关闭后无询问"), NullifyAsksAfterClose, 0);
		TestEqual(TEXT("按最终奇偶"), K.WasLastNullifyNegated(), bNegated);
		TestEqual(TEXT("奇数抵消"), K.CountFactsByMoment(M::C12), bNegated ? 1 : 0);
		// 监听按原号摸一张也产生一次 D05。
		TestEqual(TEXT("偶数摸二一次"), K.CountFactsByMoment(M::D05), (bNegated ? 0 : 1) + 1);
		TestEqual(TEXT("实际摸牌"), K.GetZones().GetHandCards(0).Num(), bNegated ? 1 : 3);
		TestTrue(TEXT("逐张 N03、关闭一次"), K.CountFactsByMoment(M::N03) == Layers && K.CountFactsByMoment(M::N04) == 1);
		TestEqual(TEXT("无懈与原牌各回收一次"), K.GetZones().GetDiscardPile().Num(), Layers + 1);
		TestTrue(TEXT("无残留且守恒"), !K.HasOpenRequest() && K.GetFrameStackDepth() == 0 && K.GetBudget().ReservedCount == 0
			&& K.GetZones().GetSettlementPile().IsEmpty() && K.GetZones().VerifyConservation(Error));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FS29BOptions, "HeroKill.S29B.Nullify.Options", HeroKillS29B::Flags)
bool FS29BOptions::RunTest(const FString& Parameters)
{
	using namespace HeroKillS29B;
	for (int32 Case = 0; Case < 3; ++Case)
	{
		const bool bCost = Case != 0;
		FHKBattleFlowStartConfig Config;
		const TArray<int32> Positions = Case == 0 ? TArray<int32>{6} : Case == 1 ? TArray<int32>{1} : TArray<int32>{1, 4};
		if (!Configure(Config, 29050 + Case, 3, 0, Positions)) return false;
		auto Spec = Listener(1, M::C04, EHKFlowListenerAction::DrawCards);
		Spec.Registration.SubscriptionRelation = EHKSubscriptionRelation::Responder;
		Spec.bRequireDiscardCost = bCost;
		Config.Listeners.Add(Spec);
		if (Case == 2)
		{
			auto& Auth = Config.AuthSources.AddDefaulted_GetRef();
			Auth.OwnerSeat = 1;
			Auth.Category = EHKSourceCategory::Innate;
			Auth.Channel = EHKSourceChannel::Active;
			Auth.SkillId = TEXT("SK_CONVERT");
			Auth.HandlerId = TEXT("AUTH_CONVERT");
			Auth.bAllowVirtualConvert = true;
			Auth.AllowedAuthPurposes = {EHKSourceAuthPurpose::NullifyResponse};
			Auth.AllowedAuthRoles = {EHKCardRole::Nullify};
			Auth.AllowedEffectiveCardIds = {Nullify};
			Auth.LimitPerTurn = 1;
		}
		FHKBattleFlowKernel K;
		FString Error;
		uint64 Root = 0;
		if (!K.TryStart(Config, Error) || !K.TryBeginTrick(UseDraw(K), Root, Error)
			|| !K.SubmitDecision(Reply(K), Error)) { AddError(Error); return false; }
		if (!TestTrue(TEXT("C04 先于选项"), K.GetOpenFlowRequestKind() == R::WindowSkillConfirm)) return false;
		auto Confirm = Reply(K, bCost ? 2 : 0);
		Confirm.bAccept = true;
		if (!K.SubmitDecision(Confirm, Error)) { AddError(Error); return false; }
		const auto View = K.BuildObserverView(1).VisibleRequest;
		if (!TestTrue(TEXT("新请求归本人"), K.GetOpenFlowRequestKind() == R::NullifyRespond
			&& View.ResponderSeat == 1 && View.RequestSeq != Confirm.RequestSeq)) return false;
		const int32 Expected = Case == 0 ? 7 : Case == 1 ? 0 : 5;
		TestEqual(TEXT("只列实时原生牌"), View.Options.Num(), Expected ? 1 : 0);
		if (Expected && !View.Options.IsEmpty())
		{
			TestEqual(TEXT("选项身份"), View.Options[0].PublicEntityCardId, Expected);
			TestEqual(TEXT("私密令牌"), View.Options[0].OpaqueToken, (View.RequestSeq << 16) | 1ULL);
		}
		TestTrue(TEXT("旁观者无私密选项"), K.BuildObserverView(0).VisibleRequest.Options.IsEmpty()
			&& K.BuildObserverView(2).VisibleRequest.Options.IsEmpty());
		const auto Before = K;
		TestFalse(TEXT("原已离手或普通牌拒绝"), K.SubmitDecision(Reply(K, 2), Error));
		TestFalse(TEXT("旧 C04 号拒绝"), K.SubmitDecision(Confirm, Error));
		if (Case == 2)
		{
			const auto* Auth = K.GetRegistry().GetAllInstances().FindByPredicate([](const FHKSourceInstance& Inst)
			{
				return Inst.Spec.SkillId == TEXT("SK_CONVERT");
			});
			if (!TestNotNull(TEXT("受限转化来源"), Auth)) return false;
			auto Converted = Reply(K, Expected);
			Converted.bUseVirtualConvert = true;
			Converted.ChosenActionKey = Auth->Spec.SkillId;
			Converted.ChosenSourceInstanceId = Auth->SourceInstanceId;
			Converted.ChosenSourceGeneration = Auth->SourceGeneration + 1;
			TestFalse(TEXT("错误世代拒绝"), K.SubmitDecision(Converted, Error));
			Converted.ChosenSourceGeneration = Auth->SourceGeneration;
			TestFalse(TEXT("原生窗口拒绝转化声明"), K.SubmitDecision(Converted, Error));
		}
		CheckUnchanged(*this, K, Before);
		if (!K.SubmitDecision(Reply(K, Expected), Error)) { AddError(Error); return false; }
		for (int32 I = 0; I < 4 && K.HasOpenRequest(); ++I)
		{
			if (!K.SubmitDecision(Reply(K), Error)) { AddError(Error); return false; }
		}
		TestTrue(TEXT("原号改答并结清"), !K.HasOpenRequest() && K.WasLastNullifyNegated() == (Expected != 0)
			&& K.GetZones().VerifyConservation(Error));
		for (const auto& Inst : K.GetRegistry().GetAllInstances())
		{
			TestEqual(TEXT("监听只扣一次，转化不扣"), Inst.UsedThisTurn, Inst.Spec.SkillId == TEXT("SK_CONVERT") ? 0 : 1);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FS29BDeath, "HeroKill.S29B.Nullify.Death", HeroKillS29B::Flags)
bool FS29BDeath::RunTest(const FString& Parameters)
{
	using namespace HeroKillS29B;
	for (M Moment : {M::N02, M::C04})
	for (int32 Owner : {0, 1})
	{
		FHKBattleFlowStartConfig Config;
		if (!Configure(Config, 29060 + Owner + (Moment == M::C04 ? 2 : 0), 3, Owner, {2})) return false;
		Config.Seats[Owner].InitialHp = 1;
		auto Spec = Listener(2, Moment, EHKFlowListenerAction::DealSkillDamage);
		Spec.Registration.EffectTargetRule = EHKEffectTargetRule::FactAffected;
		Config.Listeners.Add(Spec);
		FHKBattleFlowKernel K;
		FString Error;
		uint64 Root = 0;
		if (!K.TryStart(Config, Error) || !K.TryBeginTrick(UseDraw(K), Root, Error)) { AddError(Error); return false; }
		if (!TestTrue(TEXT("无懈前子事件挂起"), K.GetOpenFlowRequestKind() == R::WindowSkillConfirm)) return false;
		auto Accept = Reply(K);
		Accept.bAccept = true;
		if (!K.SubmitDecision(Accept, Error)) { AddError(Error); return false; }
		for (int32 I = 0; I < 10 && K.HasOpenRequest(); ++I)
		{
			if (!TestTrue(TEXT("失效后无后续无懈"), K.GetOpenFlowRequestKind() != R::NullifyRespond)) return false;
			if (!K.SubmitDecision(Reply(K), Error)) { AddError(Error); return false; }
		}
		TestTrue(TEXT("目标阵亡且不摸牌"), !K.FindPlayer(Owner)->bAlive && K.CountFactsByMoment(M::D04) == 0
			&& K.CountFactsByMoment(M::N02) == 1 && !K.HasOpenRequest());
		if (Owner == 0)
		{
			TestTrue(TEXT("终局保留原结算底牌并停止"), K.GetZones().GetSettlementCardsByEvent(Root).Contains(1)
				&& K.GetFrameStackDepth() == 0 && K.CountFactsByMoment(M::G08) == 1);
		}
		else
		{
			TestTrue(TEXT("非终局中止回收原牌"), K.GetZones().GetDiscardPile().Contains(2)
				&& K.GetZones().GetSettlementPile().IsEmpty());
		}
		TestTrue(TEXT("原牌不退且守恒"), !K.GetZones().GetHandCards(Owner).Contains(Owner + 1)
			&& K.GetZones().VerifyConservation(Error));
		TestEqual(TEXT("真人终局和非终局分开"), K.GetOutcome(),
			Owner == 0 ? EHKBattleOutcome::EnemyWin : EHKBattleOutcome::InProgress);
		AddInfo(FString::Join(K.GetExecutionLog(), TEXT("|")));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FS29BBudget, "HeroKill.S29B.Nullify.Budget", HeroKillS29B::Flags)
bool FS29BBudget::RunTest(const FString& Parameters)
{
	using namespace HeroKillS29B;
	FHKBattleFlowStartConfig Config;
	if (!Configure(Config, 29070, 3, 0, {1})) return false;
	Config.MaxRootBudget = 3;
	auto Spec = Listener(1, M::C03, EHKFlowListenerAction::DrawCards);
	Spec.Registration.SubscriptionRelation = EHKSubscriptionRelation::Actor;
	Config.Listeners.Add(Spec);
	FHKBattleFlowKernel K;
	FString Error;
	uint64 Root = 0;
	if (!K.TryStart(Config, Error) || !K.TryBeginTrick(UseDraw(K), Root, Error)
		|| !K.SubmitDecision(Reply(K), Error)) { AddError(Error); return false; }
	TestEqual(TEXT("同根已占两格"), K.GetBudget().UsedCount, 2);
	TestFalse(TEXT("支付与子窗合计超预算"), K.SubmitDecision(Reply(K, 2), Error));
	const auto& Diagnostic = K.GetDiagnostic();
	TestTrue(TEXT("预算超限可追溯"), Diagnostic.bValid && Diagnostic.Code == EHKFaultCode::BudgetExceeded
		&& Diagnostic.RootEventId == Root && Diagnostic.MaxBudget == 3 && Diagnostic.UsedBudget == 2);
	TestTrue(TEXT("超限不付无懈且封口"), K.GetOutcome() == EHKBattleOutcome::Faulted && !K.HasOpenRequest()
		&& K.GetZones().GetHandCards(1).Contains(2) && K.CountFactsByMoment(M::N03) == 0
		&& K.GetZones().VerifyConservation(Error));
	return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FS29BLock, "HeroKill.S29B.Nullify.DistanceLock", HeroKillS29B::Flags)
bool FS29BLock::RunTest(const FString& Parameters)
{
	using namespace HeroKillS29B;
	// 沿用演示探囊核对 B104。正式探囊和坐骑的完整玩法分别在后续步骤复验。
	FHKBattleFlowStartConfig Config;
	if (!Configure(Config, 29080, 4, 0, {})) return false;
	const TCHAR* Steal = TEXT("CARD_DEMO_STEAL_ONE");
	const TCHAR* Mount = TEXT("CARD_DEMO_EQUIP_MOUNT_MINUS");
	Config.Deck.Entries[0].CardId = Steal;
	Config.Deck.Entries[4].CardId = Mount;
	auto& Rule = Config.EquipRulesByCardId.Add(Mount);
	Rule.CardId = Mount;
	Rule.bIsEquipment = true;
	Rule.Slot = EHeroKillEquipmentSlot::OffensiveHorse;
	Rule.OffensiveDistanceDelta = -1;
	auto Spec = Listener(0, M::N02, EHKFlowListenerAction::DrawCards);
	Spec.bRequireDiscardCost = true;
	Config.Listeners.Add(Spec);
	FHKBattleFlowKernel K;
	FString Error;
	if (!K.TryStart(Config, Error)) { AddError(Error); return false; }
	FHKTrickActionInput Input;
	Input.ActorSeat = 0;
	Input.Kind = EHKTrickKind::NormalDiscardOrSteal;
	Input.EffectiveCardId = Steal;
	Input.BackingCardIds = {1};
	Input.TargetSeats = {2};
	uint64 Root = 0;
	const auto Before = K;
	TestFalse(TEXT("初始距离二拒绝"), K.TryBeginTrick(Input, Root, Error));
	CheckUnchanged(*this, K, Before);
	if (!K.TryPlayEquipment(0, 5, Error) || !K.TryBeginTrick(Input, Root, Error)) { AddError(Error); return false; }
	if (!TestTrue(TEXT("目标锁定后才询问费用"), K.GetOpenFlowRequestKind() == R::WindowSkillConfirm
		&& K.GetZones().GetSettlementCardsByEvent(Root).Contains(1))) return false;
	if (!K.SubmitDecision(Reply(K, 5), Error)) { AddError(Error); return false; }
	TestTrue(TEXT("坐骑支付后距离恢复为二"), K.GetZones().GetAllEquipmentCards(0).IsEmpty()
		&& K.GetZones().GetDiscardPile().Contains(5));
	for (int32 I = 0; I < 4 && K.GetOpenFlowRequestKind() == R::NullifyRespond; ++I)
	{
		if (!K.SubmitDecision(Reply(K), Error)) { AddError(Error); return false; }
	}
	if (!TestTrue(TEXT("仍可选择原目标手牌"), K.HasOpenRequest() && !K.GetOpenRequest().Options.IsEmpty())) return false;
	auto Pick = Reply(K);
	Pick.bAccept = true;
	Pick.ChosenToken = K.GetOpenRequest().Options[0].OpaqueToken;
	if (!K.SubmitDecision(Pick, Error)) { AddError(Error); return false; }
	TestTrue(TEXT("原目标结清一次"), K.CountFactsByMoment(M::M09) == 1 && K.GetZones().GetHandCards(2).Num() == 1
		&& !K.HasOpenRequest() && K.GetZones().VerifyConservation(Error));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FS29BPrivacy, "HeroKill.S29B.Nullify.Privacy", HeroKillS29B::Flags)
bool FS29BPrivacy::RunTest(const FString& Parameters)
{
	using namespace HeroKillS29B;
	FHKBattleFlowKernel Games[2];
	FString Error;
	for (int32 I = 0; I < 2; ++I)
	{
		FHKBattleFlowStartConfig Config;
		if (!Configure(Config, 29090, 3, 0, {1, 2})) return false;
		// 第二局只交换席 0、席 1 的暗牌，观察者席 2 的实体号与牌面保持不变。
		if (I == 1) Config.Deck.Entries.Swap(1, 3);
		uint64 Root = 0;
		if (!Games[I].TryStart(Config, Error) || !Games[I].TryBeginTrick(UseDraw(Games[I]), Root, Error))
		{
			AddError(Error);
			return false;
		}
	}
	const auto Faces = [](const FHKBattleFlowKernel& K, int32 Seat)
	{
		TArray<FString> Out;
		for (int32 Id : K.GetZones().GetHandCards(Seat))
		{
			const auto* Card = K.GetZones().FindEntityCard(Id);
			int32 Rank = 0;
			if (Card) Card->Rank.TryGetValue(Rank);
			Out.Add(Card ? FString::Printf(TEXT("%d:%s:%d:%d"), Id, *Card->CardId, static_cast<int32>(Card->Suit), Rank) : TEXT("?"));
		}
		return Out;
	};
	AddInfo(FString::Printf(TEXT("观察者席 2 两局手牌 %s / %s，席 0 %s / %s"),
		*FString::Join(Faces(Games[0], 2), TEXT(",")), *FString::Join(Faces(Games[1], 2), TEXT(",")),
		*FString::Join(Faces(Games[0], 0), TEXT(",")), *FString::Join(Faces(Games[1], 0), TEXT(","))));
	if (!TestTrue(TEXT("观察者本人实体号、牌名、花色、点数一致"), Faces(Games[0], 2).Num() == 2
		&& Faces(Games[0], 2) == Faces(Games[1], 2))) return false;
	TestTrue(TEXT("仅他席暗牌不同"), Faces(Games[0], 0) != Faces(Games[1], 0) && Faces(Games[0], 1) != Faces(Games[1], 1));
	for (int32 Seat = 0; Seat < 3; ++Seat)
	{
		const auto A = Games[0].BuildObserverView(2);
		const auto B = Games[1].BuildObserverView(2);
		TestTrue(TEXT("只改变暗牌时旁观者信息一致"), A.HandCountsBySeat == B.HandCountsBySeat
			&& A.ViewerHandEntityIds == B.ViewerHandEntityIds && A.VisibleLogs == B.VisibleLogs
			&& A.VisibleRequest.RequestSeq == B.VisibleRequest.RequestSeq
			&& A.VisibleRequest.ResponderSeat == B.VisibleRequest.ResponderSeat
			&& A.VisibleRequest.PromptKey == B.VisibleRequest.PromptKey);
		if (Seat == 1)
		{
			TestTrue(TEXT("仅持牌席可见具体选项"), Games[0].BuildObserverView(1).VisibleRequest.Options.Num() == 1
				&& Games[1].BuildObserverView(1).VisibleRequest.Options.IsEmpty());
		}
		if (Seat == 2)
		{
			if (!TestTrue(TEXT("后席均有候选"), A.VisibleRequest.Options.Num() == 1 && B.VisibleRequest.Options.Num() == 1)) return false;
			TestEqual(TEXT("后席令牌一致"), A.VisibleRequest.Options[0].OpaqueToken, B.VisibleRequest.Options[0].OpaqueToken);
		}
		for (auto& K : Games)
		{
			if (!TestTrue(TEXT("询问节奏一致"), K.GetOpenRequest().ResponderSeat == Seat)
				|| !K.SubmitDecision(Reply(K), Error)) return false;
		}
	}
	for (auto& K : Games)
	{
		TestTrue(TEXT("放弃后摸二并结清"), !K.HasOpenRequest() && K.GetZones().GetHandCards(0).Num() == 3
			&& K.GetZones().VerifyConservation(Error));
	}
	return true;
}

#endif
