// 职责：用正式四表与统一战斗内核核对 Step 29C 基本牌与普通锦囊（杀/闪/药/釜底/探囊/无中/无懈）全部 13 行矩阵。
// 依赖：HeroKillData、统一内核及 UE 自动化。只在编辑器测试中构造对局。
#include "HeroKillS29OfficialData.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
namespace HeroKillS29C
{
	using M = EHKAtomicMoment;
	using R = EHKFlowRequestKind;
	constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
	const TCHAR* Strike = TEXT("CARD_STRIKE");
	const TCHAR* Dodge = TEXT("CARD_DODGE");
	const TCHAR* Peach = TEXT("CARD_PEACH");
	const TCHAR* Dismantle = TEXT("CARD_DISMANTLE");
	const TCHAR* Snatch = TEXT("CARD_SNATCH");
	const TCHAR* ExNihilo = TEXT("CARD_EX_NIHILO");
	const TCHAR* Nullify = TEXT("CARD_NULLIFY");
	const TCHAR* Imprison = TEXT("CARD_IMPRISON");
	const TCHAR* HorseOff = TEXT("CARD_EQUIP_HORSE_CHITU");
	const TCHAR* HorseDef = TEXT("CARD_EQUIP_HORSE_DILU");

	// 按指定顺序逐份从正式牌堆取出实体牌面，剩余牌留在牌堆顶。
	bool ConfigureDeck(FHKBattleFlowStartConfig& Config, uint64 Seed, int32 Seats, int32 Owner,
		int32 OpeningPerSeat, const TArray<FString>& DeckOrder, bool bIncludeOfficialCards = true)
	{
		const auto Loaded = FHeroKillGameDataLoader::LoadAndValidateBatch(
			FHeroKillGameDataPathResolver::GetDefaultGameDataRootDir(), HeroKillS29OfficialData::OfficialRequest());
		if (!Loaded.bSuccess || !Loaded.Snapshot.IsValid()) return false;
		const auto& Snap = *Loaded.Snapshot;
		Config.BattleId = Config.BattleSeed = Seed;
		Config.RuleSetId = Snap.RuleSetId;
		Config.ContentVersion = Snap.ContentVersion;
		Config.FirstActiveSeat = Owner;
		Config.OpeningCardsPerSeat = OpeningPerSeat;
		Config.Deck = Snap.DecksById.FindChecked(TEXT("DECK_OFFICIAL_106_V1"));
		Config.Deck.bShuffle = false;
		Config.Deck.Entries.Reset();
		Config.Deck.ExpectedTotalCount = DeckOrder.Num();
		TArray<FHeroKillDeckEntry> Available = Snap.DecksById.FindChecked(Config.Deck.DeckId).Entries;
		for (const FString& Id : DeckOrder)
		{
			auto* Entry = Available.FindByPredicate([&Id](const FHeroKillDeckEntry& Card)
			{
				return Card.CardId == Id && Card.Count > 0;
			});
			if (!Entry) return false;
			--Entry->Count;
			auto& Single = Config.Deck.Entries.Add_GetRef(*Entry);
			Single.Count = 1;
			Config.LoadoutCatalog.CardsById.Add(Id, Snap.CardsById.FindChecked(Id));
		}
		if (bIncludeOfficialCards)
		{
			for (const TCHAR* Id : {Strike, Dodge, Peach, Dismantle, Snatch, ExNihilo, Nullify, Imprison, HorseOff, HorseDef})
			{
				Config.LoadoutCatalog.CardsById.Add(Id, Snap.CardsById.FindChecked(Id));
			}
		}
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

	int32 FindHandCard(const FHKBattleFlowKernel& K, int32 Seat, const TCHAR* CardId)
	{
		for (int32 Id : K.GetZones().GetHandCards(Seat))
		{
			const auto* Card = K.GetZones().FindEntityCard(Id);
			if (Card && Card->CardId == CardId) return Id;
		}
		return FHeroKillEntityCard::InvalidEntityCardId;
	}

	FHKFlowDecisionSubmission Reply(const FHKBattleFlowKernel& K, int32 CardId = 0, uint64 Token = 0)
	{
		const auto& Req = K.GetOpenRequest();
		FHKFlowDecisionSubmission Sub;
		Sub.BattleId = Req.BattleId;
		Sub.RequestSeq = Req.RequestSeq;
		Sub.ResponderSeat = Req.ResponderSeat;
		Sub.Kind = K.GetOpenFlowRequestKind();
		Sub.bAccept = CardId != 0 || Token != 0;
		Sub.ChosenEntityCardId = CardId;
		Sub.ChosenToken = Token;
		return Sub;
	}

	FHKStrikeActionInput MakeStrike(int32 Actor, int32 Target, int32 CardId)
	{
		FHKStrikeActionInput In;
		In.AttackerSeat = Actor;
		In.TargetSeats = {Target};
		In.EffectiveCardId = Strike;
		In.BackingCardIds = {CardId};
		return In;
	}

	FHKTrickActionInput MakeTrick(int32 Actor, EHKTrickKind Kind, const TCHAR* CardId, int32 CardEntity,
		const TArray<int32>& Targets, int32 Amount)
	{
		FHKTrickActionInput In;
		In.ActorSeat = Actor;
		In.Kind = Kind;
		In.EffectiveCardId = CardId;
		In.BackingCardIds = {CardEntity};
		In.TargetSeats = Targets;
		In.Amount = Amount;
		return In;
	}

	FHKFlowListenerSpec MakeListener(int32 Seat, M Moment, EHKFlowListenerAction Action, bool bDiscardCost = false)
	{
		FHKFlowListenerSpec Spec;
		Spec.Registration.Category = EHKSourceCategory::Innate;
		Spec.Registration.OwnerSeat = Seat;
		Spec.Registration.SkillId = TEXT("SK_S29C");
		Spec.Registration.HandlerId = TEXT("EFF_S29C");
		Spec.Registration.ListenMoment = Moment;
		Spec.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
		Spec.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		Spec.Registration.LimitPerTurn = 1;
		Spec.bAskConfirm = true;
		Spec.bRequireDiscardCost = bDiscardCost;
		Spec.Action = Action;
		Spec.IntParam = 1;
		return Spec;
	}

	void CheckUnchanged(FAutomationTestBase& Test, const FHKBattleFlowKernel& K, const FHKBattleFlowKernel& Before)
	{
		const auto& Z = K.GetZones();
		const auto& O = Before.GetZones();
		Test.TestTrue(TEXT("拒绝不改区与序号"), Z.GetLastMoveSeq() == O.GetLastMoveSeq()
			&& Z.GetDrawPile() == O.GetDrawPile() && Z.GetDiscardPile() == O.GetDiscardPile()
			&& Z.GetSettlementPile() == O.GetSettlementPile());
		for (int32 S = 0; S < Z.GetSeatCount(); ++S)
		{
			Test.TestTrue(TEXT("拒绝不改手牌装备判定和体力"), Z.GetHandCards(S) == O.GetHandCards(S)
				&& Z.GetAllEquipmentCards(S) == O.GetAllEquipmentCards(S)
				&& Z.GetJudgmentCards(S) == O.GetJudgmentCards(S)
				&& K.FindPlayer(S)->CurrentHp == Before.FindPlayer(S)->CurrentHp);
		}
		Test.TestTrue(TEXT("拒绝不改请求帧预算与事实"), K.GetOpenRequest().RequestSeq == Before.GetOpenRequest().RequestSeq
			&& K.TestOnly_GetFrameStackSnapshot() == Before.TestOnly_GetFrameStackSnapshot()
			&& K.GetBudget().UsedCount == Before.GetBudget().UsedCount
			&& K.GetBudget().ReservedCount == Before.GetBudget().ReservedCount
			&& K.GetPublishedFacts().Num() == Before.GetPublishedFacts().Num()
			&& K.GetStrikesUsedThisTurn() == Before.GetStrikesUsedThisTurn());
		for (const auto& Inst : Before.GetRegistry().GetAllInstances())
		{
			const auto* Cur = K.GetRegistry().FindInstance(Inst.SourceInstanceId);
			Test.TestTrue(TEXT("拒绝不改来源次数"), Cur && Cur->UsedThisTurn == Inst.UsedThisTurn
				&& Cur->UsedThisMatch == Inst.UsedThisMatch);
		}
		for (auto Stream : {EHeroKillRngStream::Shuffle, EHeroKillRngStream::Skill, EHeroKillRngStream::AI})
		{
			Test.TestEqual(TEXT("拒绝不耗随机流"), K.GetRng().GetStreamConsumedDraws(Stream),
				Before.GetRng().GetStreamConsumedDraws(Stream));
		}
	}

	// 在选牌请求中找到指定区域的第一个选项令牌。
	uint64 FindZoneToken(const FHKBattleFlowKernel& K, EHeroKillCardZone Zone, FHKRequestOption* OutOpt = nullptr)
	{
		for (const auto& Opt : K.GetOpenRequest().Options)
		{
			if (Opt.Zone == Zone)
			{
				if (OutOpt) *OutOpt = Opt;
				return Opt.OpaqueToken;
			}
		}
		return 0ULL;
	}
	// 推进回合直到指定座位进入出牌阶段，出牌阶段调用 TryEndPlay。
	bool AdvanceToPlaySeat(FHKBattleFlowKernel& K, int32 TargetSeat, FString& Error)
	{
		for (int32 Guard = 0; Guard < 30 && !(K.GetTurnOwnerSeat() == TargetSeat && K.GetPhase() == EHeroKillTurnPhase::Play); ++Guard)
		{
			if (K.HasOpenRequest())
			{
				if (!K.SubmitDecision(Reply(K), Error)) return false;
			}
			else if (K.GetPhase() == EHeroKillTurnPhase::Play)
			{
				if (!K.TryEndPlay(K.GetTurnOwnerSeat(), Error)) return false;
			}
			else
			{
				if (!K.TryAdvancePhase(Error)) return false;
			}
		}
		return K.GetTurnOwnerSeat() == TargetSeat && K.GetPhase() == EHeroKillTurnPhase::Play;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FS29CStrikeAndDodge, "HeroKill.S29C.Basic.StrikeAndDodge", HeroKillS29C::Flags)
bool FS29CStrikeAndDodge::RunTest(const FString& Parameters)
{
	using namespace HeroKillS29C;
	// 29C-01/02：4 席中合法距离首杀命中、超距拒绝、同回合无许可再杀拒绝。
	{
		FHKBattleFlowStartConfig Config;
		// 席 0：杀/杀，席 1：闪，席 2：杀，席 3：杀，每人 2 张。
		const TArray<FString> Deck = {Strike, Dodge, Strike, Strike, Strike, Strike, Strike, Strike, Strike};
		if (!ConfigureDeck(Config, 29301, 4, 0, 2, Deck)) return false;
		FHKBattleFlowKernel K;
		FString Error;
		if (!K.TryStart(Config, Error)) { AddError(Error); return false; }
		const int32 S0 = K.GetZones().GetHandCards(0)[0];
		const int32 S1 = K.GetZones().GetHandCards(0)[1];
		uint64 Root = 0;
		const auto Before = K;
		TestFalse(TEXT("29C-02 超距杀拒绝"), K.TryBeginStrike(MakeStrike(0, 2, S0), Root, Error));
		TestEqual(TEXT("超距拒绝未分配根事件"), Root, 0ULL);
		CheckUnchanged(*this, K, Before);
		if (!K.TryBeginStrike(MakeStrike(0, 1, S0), Root, Error)) { AddError(Error); return false; }
		TestTrue(TEXT("29C-01 合法首杀挂起闪"), K.GetOpenFlowRequestKind() == R::StrikeDodge
			&& K.GetOpenRequest().ResponderSeat == 1);
		if (!K.SubmitDecision(Reply(K), Error)) { AddError(Error); return false; }
		TestEqual(TEXT("放弃闪命中扣血 1"), K.FindPlayer(1)->CurrentHp, 3);
		TestTrue(TEXT("杀底牌结清且阶段次数加一"), K.GetZones().GetSettlementPile().IsEmpty()
			&& K.GetZones().GetDiscardPile().Contains(S0) && K.GetStrikesUsedThisTurn() == 1
			&& K.GetZones().VerifyConservation(Error));
		const auto AfterFirst = K;
		TestFalse(TEXT("29C-02 同回合再杀拒绝"), K.TryBeginStrike(MakeStrike(0, 1, S1), Root, Error));
		CheckUnchanged(*this, K, AfterFirst);
	}
	// 29C-03：响应闪抵消一次且不退杀次数；主动打闪写前拒绝。
	{
		FHKBattleFlowStartConfig Config;
		const TArray<FString> Deck = {Dodge, Dodge, Strike, Strike, Strike, Strike, Strike};
		if (!ConfigureDeck(Config, 29302, 3, 0, 2, Deck)) return false;
		FHKBattleFlowKernel K;
		FString Error;
		if (!K.TryStart(Config, Error)) { AddError(Error); return false; }
		const int32 Dodge0 = FindHandCard(K, 0, Dodge);
		const int32 Strike0 = FindHandCard(K, 0, Strike);
		const int32 Dodge1 = FindHandCard(K, 1, Dodge);
		const auto Before = K;
		uint64 Root = 0;
		TestFalse(TEXT("29C-03 主动打闪(杀入口)拒绝"), K.TryBeginStrike(MakeStrike(0, 1, Dodge0), Root, Error));
		FHKStrikeActionInput FakeDodge = MakeStrike(0, 1, Dodge0);
		FakeDodge.EffectiveCardId = Dodge;
		TestFalse(TEXT("29C-03 主动打闪(声明闪)拒绝"), K.TryBeginStrike(FakeDodge, Root, Error));
		TestFalse(TEXT("29C-03 主动打闪(药入口)拒绝"), K.TryPlayPeachCard(0, Dodge0, {0}, Error));
		TestFalse(TEXT("29C-03 主动打闪(锦囊入口)拒绝"), K.TryBeginTrick(MakeTrick(0, EHKTrickKind::NormalDraw, Dodge, Dodge0, {0}, 1), Root, Error));
		TestFalse(TEXT("29C-03 主动打闪(装备入口)拒绝"), K.TryPlayEquipment(0, Dodge0, Error));
		CheckUnchanged(*this, K, Before);
		if (!K.TryBeginStrike(MakeStrike(0, 1, Strike0), Root, Error)) { AddError(Error); return false; }
		if (!TestTrue(TEXT("响应闪窗口开放"), K.GetOpenFlowRequestKind() == R::StrikeDodge)) return false;
		if (!K.SubmitDecision(Reply(K, Dodge1), Error)) { AddError(Error); return false; }
		TestTrue(TEXT("29C-03 闪抵消且不退杀次数"), K.FindPlayer(1)->CurrentHp == 4 && K.GetStrikesUsedThisTurn() == 1
			&& K.GetZones().GetDiscardPile().Contains(Strike0) && K.GetZones().GetDiscardPile().Contains(Dodge1)
			&& !K.HasOpenRequest() && K.GetZones().VerifyConservation(Error));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FS29CPeachAndRescue, "HeroKill.S29C.Basic.PeachAndRescue", HeroKillS29C::Flags)
bool FS29CPeachAndRescue::RunTest(const FString& Parameters)
{
	using namespace HeroKillS29C;
	// 29C-04：满血用药拒绝，受伤用药回 1 不过上限，禁给他人主动用药。
	{
		FHKBattleFlowStartConfig Config;
		const TArray<FString> Deck = {Peach, Strike, Strike, Peach, Strike, Strike, Strike};
		if (!ConfigureDeck(Config, 29303, 3, 0, 2, Deck)) return false;
		FHKBattleFlowKernel K;
		FString Error;
		if (!K.TryStart(Config, Error)) { AddError(Error); return false; }
		const int32 Peach0 = FindHandCard(K, 0, Peach);
		const int32 Peach1 = FindHandCard(K, 0, Peach) == Peach0 ? K.GetZones().GetHandCards(0)[1] : FindHandCard(K, 0, Peach);
		const auto Full = K;
		TestFalse(TEXT("29C-04 满血主动用药拒绝"), K.TryPlayPeachCard(0, Peach0, {0}, Error));
		TestFalse(TEXT("29C-04 主动用药禁指他人"), K.TryPlayPeachCard(0, Peach0, {1}, Error));
		CheckUnchanged(*this, K, Full);
		if (!K.TryLoseHp(0, 1, TEXT("S29C"), Error)) { AddError(Error); return false; }
		if (!K.TryPlayPeachCard(0, Peach0, {0}, Error)) { AddError(Error); return false; }
		TestTrue(TEXT("29C-04 受伤回 1 且不过上限"), K.FindPlayer(0)->CurrentHp == 4
			&& K.GetZones().GetDiscardPile().Contains(Peach0) && K.GetZones().GetSettlementPile().IsEmpty()
			&& K.GetZones().VerifyConservation(Error));
		const auto BackFull = K;
		TestFalse(TEXT("29C-04 满血后再用药拒绝"), K.TryPlayPeachCard(0, Peach1, {0}, Error));
		CheckUnchanged(*this, K, BackFull);
	}
	// 29C-05：负体力队友进入求药，可连续交药，未回到正数不提前脱险。
	{
		FHKBattleFlowStartConfig Config;
		const TArray<FString> Deck = {Peach, Strike, Strike, Peach, Strike, Strike, Strike};
		if (!ConfigureDeck(Config, 29304, 3, 0, 2, Deck)) return false;
		Config.Seats[1].Faction = EHeroKillBattleFaction::Ally;
		Config.Seats[1].InitialHp = 1;
		FHKBattleFlowKernel K;
		FString Error;
		if (!K.TryStart(Config, Error) || !K.TryLoseHp(1, 2, TEXT("S29C"), Error)) { AddError(Error); return false; }
		TestEqual(TEXT("队友体力进入负值"), K.FindPlayer(1)->CurrentHp, -1);
		if (!TestTrue(TEXT("首轮求药询问同阵营席 0"), K.GetOpenFlowRequestKind() == R::DyingRescue
			&& K.GetOpenRequest().ResponderSeat == 0)) return false;
		const auto Hand0 = K.GetZones().GetHandCards(0);
		if (!K.SubmitDecision(Reply(K, Hand0[0]), Error)) { AddError(Error); return false; }
		TestEqual(TEXT("交首药后体力为 0"), K.FindPlayer(1)->CurrentHp, 0);
		TestTrue(TEXT("29C-05 未回正数不提前脱险且仍存活"), K.FindPlayer(1)->bAlive && K.HasOpenRequest());
		// 跳过席 1 后重开第二轮求药询问席 0。
		for (int32 Guard = 0; Guard < 6 && K.HasOpenRequest() && K.GetOpenRequest().ResponderSeat != 0; ++Guard)
		{
			if (!K.SubmitDecision(Reply(K), Error)) { AddError(Error); return false; }
		}
		if (!TestTrue(TEXT("第二轮求药再问席 0"), K.GetOpenFlowRequestKind() == R::DyingRescue
			&& K.GetOpenRequest().ResponderSeat == 0)) return false;
		if (!K.SubmitDecision(Reply(K, Hand0[1]), Error)) { AddError(Error); return false; }
		TestTrue(TEXT("29C-05 回到正数后脱险结清"), K.FindPlayer(1)->CurrentHp == 1 && K.FindPlayer(1)->bAlive
			&& !K.HasOpenRequest() && K.GetZones().VerifyConservation(Error));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FS29CDismantleAndEmpty, "HeroKill.S29C.Dismantle.ThreeZonesAndEmpty", HeroKillS29C::Flags)
bool FS29CDismantleAndEmpty::RunTest(const FString& Parameters)
{
	using namespace HeroKillS29C;
	// 29C-06：釜底逐区各弃一张（手牌/装备/判定），目标三区空禁发。
	{
		FString Error;
		FHKBattleFlowStartConfig C2;
		const TArray<FString> D2 = {Dismantle, HorseDef, Strike, Dismantle, Strike, Strike, Dismantle, Strike, Strike, Strike, Strike, Strike, Strike, Imprison};
		if (!ConfigureDeck(C2, 29306, 3, 1, 3, D2)) return false;
		// 抬高体力上限，避免轮转经过席 2 摸牌时触发超限弃牌干扰三区选弃验证。
		for (auto& P : C2.Seats) { P.InitialHp = P.MaxHp = 6; }
		FHKBattleFlowKernel K2;
		if (!K2.TryStart(C2, Error)) { AddError(Error); return false; }
		const int32 Eq1 = FindHandCard(K2, 1, HorseDef);
		if (!K2.TryPlayEquipment(1, Eq1, Error)) { AddError(Error); return false; }
		if (!TestTrue(TEXT("轮到席 0 出牌阶段"), AdvanceToPlaySeat(K2, 0, Error))) { AddError(Error); return false; }
		if (!TestTrue(TEXT("牌堆仍有待布置延时牌"), !K2.GetZones().GetDrawPile().IsEmpty())) return false;
		const int32 J1 = K2.GetZones().GetDrawPile().Last();
		if (!K2.TestOnly_PlaceDelayedTrickSetup(1, J1, Imprison, false, Error)) { AddError(Error); return false; }
		const EHeroKillCardZone Order[] = {EHeroKillCardZone::Hand, EHeroKillCardZone::Equipment, EHeroKillCardZone::Judgment};
		const int32 M17Before = K2.CountFactsByMoment(M::M17);
		for (int32 Step = 0; Step < 3; ++Step)
		{
			const int32 Card = FindHandCard(K2, 0, Dismantle);
			if (!TestTrue(TEXT("席 0 持有釜底实体"), Card > 0)) return false;
			const TArray<int32> HandBefore = K2.GetZones().GetHandCards(1);
			const TArray<int32> EquipBefore = K2.GetZones().GetAllEquipmentCards(1);
			const TArray<int32> JudgeBefore = K2.GetZones().GetJudgmentCards(1);
			const TArray<int32> DiscardBefore = K2.GetZones().GetDiscardPile();
			uint64 Root = 0;
			if (!K2.TryBeginTrick(MakeTrick(0, EHKTrickKind::NormalDiscardOrSteal, Dismantle, Card, {1}, 1), Root, Error))
			{
				AddError(Error);
				return false;
			}
			for (int32 Guard = 0; Guard < 6 && K2.GetOpenFlowRequestKind() == R::NullifyRespond; ++Guard)
			{
				if (!K2.SubmitDecision(Reply(K2), Error)) { AddError(Error); return false; }
			}
			if (!TestTrue(TEXT("进入三区选弃"), K2.GetOpenFlowRequestKind() == R::SequentialDiscardSelect)) return false;
			FHKRequestOption Opt;
			const uint64 Tok = FindZoneToken(K2, Order[Step], &Opt);
			if (!TestTrue(TEXT("存在目标区域候选"), Tok != 0ULL)) return false;
			if (Order[Step] == EHeroKillCardZone::Hand)
			{
				TestTrue(TEXT("手牌候选脱敏"), !Opt.bPublicCard && Opt.PublicEntityCardId == 0 && Opt.PublicLabel == TEXT("HandCard"));
			}
			else
			{
				TestTrue(TEXT("装备判定候选公开"), Opt.bPublicCard && Opt.PublicEntityCardId > 0);
			}
			if (!K2.SubmitDecision(Reply(K2, 0, Tok), Error)) { AddError(Error); return false; }
			const TArray<int32>& DiscardAfter = K2.GetZones().GetDiscardPile();
			TArray<int32> NewDiscards;
			for (int32 Id : DiscardAfter) { if (!DiscardBefore.Contains(Id)) NewDiscards.Add(Id); }
			// 每次釜底新增弃牌恰为目标被弃实体与釜底自身底牌。
			TestEqual(TEXT("29C-06 每次新增弃牌恰两张"), NewDiscards.Num(), 2);
			TestTrue(TEXT("29C-06 釜底自身底牌入弃牌堆"), NewDiscards.Contains(Card));
			NewDiscards.Remove(Card);
			const int32 TargetDiscarded = NewDiscards.Num() == 1 ? NewDiscards[0] : 0;
			if (Order[Step] == EHeroKillCardZone::Hand)
			{
				TestTrue(TEXT("29C-06 弃手牌入弃牌堆"), TargetDiscarded > 0 && HandBefore.Contains(TargetDiscarded)
					&& !K2.GetZones().GetHandCards(1).Contains(TargetDiscarded)
					&& K2.GetZones().GetHandCards(1).Num() == HandBefore.Num() - 1);
			}
			else if (Order[Step] == EHeroKillCardZone::Equipment)
			{
				TestTrue(TEXT("29C-06 弃装备入弃牌堆"), TargetDiscarded == Eq1 && EquipBefore.Contains(Eq1)
					&& K2.GetZones().GetAllEquipmentCards(1).IsEmpty());
			}
			else
			{
				TestTrue(TEXT("29C-06 弃判定入弃牌堆"), TargetDiscarded == J1 && JudgeBefore.Contains(J1)
					&& K2.GetZones().GetJudgmentCards(1).IsEmpty());
			}
		}
		TestTrue(TEXT("29C-06 弃完三区无夺牌事实且解绑"), K2.GetZones().GetAllEquipmentCards(1).IsEmpty()
			&& K2.GetZones().GetJudgmentCards(1).IsEmpty()
			&& K2.CountFactsByMoment(M::M09) == 0 && K2.CountFactsByMoment(M::M17) == M17Before + 1
			&& K2.GetZones().VerifyConservation(Error));
		// 29C-08：用釜底把目标唯一手牌在 C04 费用窗弃掉，构造无懈后三区被清空。
		FHKBattleFlowStartConfig C5;
		const TArray<FString> D5 = {Dismantle, Strike, Strike, Strike};
		if (!ConfigureDeck(C5, 29309, 3, 0, 1, D5)) return false;
		C5.Listeners.Add(MakeListener(1, M::C04, EHKFlowListenerAction::SuspendConfirmOnly, true));
		C5.Listeners[0].Registration.SubscriptionRelation = EHKSubscriptionRelation::Responder;
		FHKBattleFlowKernel K5;
		if (!K5.TryStart(C5, Error)) { AddError(Error); return false; }
		const int32 TargetOnly = K5.GetZones().GetHandCards(1)[0];
		const int32 DisOnly = FindHandCard(K5, 0, Dismantle);
		uint64 Root5 = 0;
		if (!K5.TryBeginTrick(MakeTrick(0, EHKTrickKind::NormalDiscardOrSteal, Dismantle, DisOnly, {1}, 1), Root5, Error))
		{
			AddError(Error);
			return false;
		}
		for (int32 Guard = 0; Guard < 10 && K5.HasOpenRequest(); ++Guard)
		{
			if (K5.GetOpenFlowRequestKind() == R::WindowSkillConfirm && K5.GetOpenRequest().ResponderSeat == 1)
			{
				auto Pay = Reply(K5, TargetOnly);
				Pay.bAccept = true;
				if (!K5.SubmitDecision(Pay, Error)) { AddError(Error); return false; }
			}
			else
			{
				if (!K5.SubmitDecision(Reply(K5), Error)) { AddError(Error); return false; }
			}
		}
		TestTrue(TEXT("29C-08 无懈后目标三区清空安全收尾无悬空令牌"), !K5.HasOpenRequest()
			&& K5.GetFrameStackDepth() == 0 && K5.GetZones().GetHandCards(1).IsEmpty()
			&& K5.GetZones().GetSettlementPile().IsEmpty() && K5.GetZones().VerifyConservation(Error)
			&& K5.GetZones().GetDiscardPile().Contains(TargetOnly)
			&& K5.GetZones().GetDiscardPile().Contains(DisOnly)
			&& K5.GetZones().GetDiscardPile().Num() == 2);
		// 三区全空后，用第二张釜底再指席 1 写前拒绝。
		FHKBattleFlowStartConfig C6;
		const TArray<FString> D6 = {Dismantle, Strike, Strike, Dismantle, Strike, Strike, Strike};
		if (!ConfigureDeck(C6, 29310, 3, 0, 2, D6)) return false;
		C6.Listeners.Add(MakeListener(1, M::C04, EHKFlowListenerAction::SuspendConfirmOnly, true));
		C6.Listeners[0].Registration.SubscriptionRelation = EHKSubscriptionRelation::Responder;
		FHKBattleFlowKernel K6;
		if (!K6.TryStart(C6, Error)) { AddError(Error); return false; }
		const int32 Hand1A = K6.GetZones().GetHandCards(1)[0];
		const int32 DisA = FindHandCard(K6, 0, Dismantle);
		uint64 Root6 = 0;
		if (!K6.TryBeginTrick(MakeTrick(0, EHKTrickKind::NormalDiscardOrSteal, Dismantle, DisA, {1}, 1), Root6, Error))
		{
			AddError(Error);
			return false;
		}
		bool bPaidA = false;
		for (int32 Guard = 0; Guard < 10 && K6.HasOpenRequest(); ++Guard)
		{
			if (!bPaidA && K6.GetOpenFlowRequestKind() == R::WindowSkillConfirm && K6.GetOpenRequest().ResponderSeat == 1)
			{
				bPaidA = true;
				auto Pay = Reply(K6, Hand1A);
				Pay.bAccept = true;
				if (!K6.SubmitDecision(Pay, Error)) { AddError(Error); return false; }
			}
			else if (K6.GetOpenFlowRequestKind() == R::SequentialDiscardSelect)
			{
				const uint64 Tok = FindZoneToken(K6, EHeroKillCardZone::Hand);
				if (!K6.SubmitDecision(Reply(K6, 0, Tok), Error)) { AddError(Error); return false; }
			}
			else
			{
				if (!K6.SubmitDecision(Reply(K6), Error)) { AddError(Error); return false; }
			}
		}
		TestTrue(TEXT("席 1 三区已全空"), K6.GetZones().GetHandCards(1).IsEmpty()
			&& K6.GetZones().GetAllEquipmentCards(1).IsEmpty() && K6.GetZones().GetJudgmentCards(1).IsEmpty());
		const int32 DisB = FindHandCard(K6, 0, Dismantle);
		const auto BeforeEmpty = K6;
		TestFalse(TEXT("29C-06 三区全空禁发釜底"), K6.TryBeginTrick(MakeTrick(0, EHKTrickKind::NormalDiscardOrSteal, Dismantle, DisB, {1}, 1), Root6, Error));
		CheckUnchanged(*this, K6, BeforeEmpty);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FS29CSnatchThreeZones, "HeroKill.S29C.Snatch.ThreeZonesAndDistance", HeroKillS29C::Flags)
bool FS29CSnatchThreeZones::RunTest(const FString& Parameters)
{
	using namespace HeroKillS29C;
	// 29C-07：4 席中距 2 超距拒绝，距 1 取队友延时牌并解绑（可再放同名）。
	{
		FHKBattleFlowStartConfig Config;
		const TArray<FString> Deck = {Snatch, Strike, Strike, Strike, Strike, Strike, Strike, Strike, Imprison};
		if (!ConfigureDeck(Config, 29311, 4, 0, 2, Deck)) return false;
		Config.Seats[1].Faction = EHeroKillBattleFaction::Ally;
		FHKBattleFlowKernel K;
		FString Error;
		if (!K.TryStart(Config, Error)) { AddError(Error); return false; }
		const int32 Snatch0 = FindHandCard(K, 0, Snatch);
		const auto Before = K;
		uint64 Root = 0;
		TestFalse(TEXT("29C-07 超距探囊拒绝"), K.TryBeginTrick(MakeTrick(0, EHKTrickKind::NormalDiscardOrSteal, Snatch, Snatch0, {2}, 1), Root, Error));
		CheckUnchanged(*this, K, Before);
		const int32 ImprisonId = K.GetZones().GetDrawPile().Last();
		if (!K.TestOnly_PlaceDelayedTrickSetup(1, ImprisonId, Imprison, false, Error)) { AddError(Error); return false; }
		const int32 M08Before = K.CountFactsByMoment(M::M08);
		const int32 M09Before = K.CountFactsByMoment(M::M09);
		const int32 M17Before = K.CountFactsByMoment(M::M17);
		if (!K.TryBeginTrick(MakeTrick(0, EHKTrickKind::NormalDiscardOrSteal, Snatch, Snatch0, {1}, 1), Root, Error))
		{
			AddError(Error);
			return false;
		}
		for (int32 Guard = 0; Guard < 6 && K.GetOpenFlowRequestKind() == R::NullifyRespond; ++Guard)
		{
			if (!K.SubmitDecision(Reply(K), Error)) { AddError(Error); return false; }
		}
		const uint64 Tok = FindZoneToken(K, EHeroKillCardZone::Judgment);
		if (!TestTrue(TEXT("存在判定牌候选"), Tok != 0ULL) || !K.SubmitDecision(Reply(K, 0, Tok), Error)) return false;
		TestTrue(TEXT("29C-07 延时牌入手并解绑且非弃置"), K.GetZones().GetHandCards(0).Contains(ImprisonId)
			&& K.GetZones().GetJudgmentCards(1).IsEmpty() && K.CountFactsByMoment(M::M09) == M09Before + 1
			&& K.CountFactsByMoment(M::M17) == M17Before + 1 && K.CountFactsByMoment(M::M08) == M08Before
			&& K.GetZones().VerifyConservation(Error));
		// 取回手牌后可再次对原席放置同名画地，证明 DelayedBindings 已撤销。
		TestTrue(TEXT("解绑后可再放同名延时牌"), K.TryPlaceDelayedTrick(0, 1, ImprisonId, Imprison, false, Error));
	}
	// 29C-13：分三局各取手牌、装备、判定牌一张入使用者手牌，暗牌盲取，非弃置。
	for (int32 Mode = 0; Mode < 3; ++Mode)
	{
		FHKBattleFlowStartConfig Config;
		const TArray<FString> Deck = {Snatch, HorseDef, Strike, HorseOff, Strike, Strike, Strike, Strike, Strike, Strike, Imprison};
		if (!ConfigureDeck(Config, 29320 + Mode, 3, 1, 2, Deck)) return false;
		FHKBattleFlowKernel K;
		FString Error;
		if (!K.TryStart(Config, Error)) { AddError(Error); return false; }
		const int32 Eq1 = FindHandCard(K, 1, HorseDef);
		if (Mode == 1)
		{
			if (!K.TryPlayEquipment(1, Eq1, Error)) { AddError(Error); return false; }
		}
		if (!TestTrue(TEXT("回到席 0 出牌阶段"), AdvanceToPlaySeat(K, 0, Error))) { AddError(Error); return false; }
		if (Mode == 1)
		{
			// 席 1 有防御马距离为 2，先验证超距拒绝，再装赤兔抵消到 1 完成夺取。
			const int32 SnatchFar = FindHandCard(K, 0, Snatch);
			uint64 FarRoot = 0;
			TestFalse(TEXT("对方装防御马时探囊距离 2 拒绝"), K.TryBeginTrick(MakeTrick(0, EHKTrickKind::NormalDiscardOrSteal, Snatch, SnatchFar, {1}, 1), FarRoot, Error));
			const int32 OffHorse = FindHandCard(K, 0, HorseOff);
			if (!K.TryPlayEquipment(0, OffHorse, Error)) { AddError(Error); return false; }
		}
		if (!TestTrue(TEXT("牌堆仍有延时牌"), !K.GetZones().GetDrawPile().IsEmpty())) return false;
		const int32 J1 = K.GetZones().GetDrawPile().Last();
		if (Mode == 2 && !K.TestOnly_PlaceDelayedTrickSetup(1, J1, Imprison, false, Error)) { AddError(Error); return false; }
		const int32 Snatch0 = FindHandCard(K, 0, Snatch);
		const int32 Hand0Before = K.GetZones().GetHandCards(0).Num();
		const int32 M08Before = K.CountFactsByMoment(M::M08);
		const int32 M09Before = K.CountFactsByMoment(M::M09);
		uint64 Root = 0;
		if (!K.TryBeginTrick(MakeTrick(0, EHKTrickKind::NormalDiscardOrSteal, Snatch, Snatch0, {1}, 1), Root, Error))
		{
			AddError(Error);
			return false;
		}
		for (int32 Guard = 0; Guard < 6 && K.GetOpenFlowRequestKind() == R::NullifyRespond; ++Guard)
		{
			if (!K.SubmitDecision(Reply(K), Error)) { AddError(Error); return false; }
		}
		const EHeroKillCardZone TargetZone = Mode == 0 ? EHeroKillCardZone::Hand
			: Mode == 1 ? EHeroKillCardZone::Equipment : EHeroKillCardZone::Judgment;
		FHKRequestOption Opt;
		const uint64 Tok = FindZoneToken(K, TargetZone, &Opt);
		if (!TestTrue(TEXT("29C-13 目标区域选项存在"), Tok != 0ULL)) return false;
		if (Mode == 0) TestTrue(TEXT("暗牌盲取不暴露 ID"), !Opt.bPublicCard && Opt.PublicEntityCardId == 0);
		if (!K.SubmitDecision(Reply(K, 0, Tok), Error)) { AddError(Error); return false; }
		TestTrue(TEXT("29C-13 入手一张非弃置且产生 M09"), K.GetZones().GetHandCards(0).Num() == Hand0Before
			&& K.CountFactsByMoment(M::M09) == M09Before + 1 && K.CountFactsByMoment(M::M08) == M08Before
			&& K.GetZones().VerifyConservation(Error));
		if (Mode == 1)
		{
			TestTrue(TEXT("装备被夺入使用者手牌且能力撤销"), K.GetZones().GetAllEquipmentCards(1).IsEmpty()
				&& K.GetZones().GetHandCards(0).Contains(Eq1));
		}
		if (Mode == 2)
		{
			TestTrue(TEXT("判定牌被夺入使用者手牌且解绑"), K.GetZones().GetJudgmentCards(1).IsEmpty()
				&& K.GetZones().GetHandCards(0).Contains(J1)
				&& K.TryPlaceDelayedTrick(0, 1, J1, Imprison, false, Error));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FS29CExNihiloAndNullify, "HeroKill.S29C.ExNihilo.NullifyAndShortDeck", HeroKillS29C::Flags)
bool FS29CExNihiloAndNullify::RunTest(const FString& Parameters)
{
	using namespace HeroKillS29C;
	// 29C-09：无中被一层/两层反制分别摸 0/2；短堆摸不够记录 D08 缺口。
	for (int32 Layers = 1; Layers <= 2; ++Layers)
	{
		FHKBattleFlowStartConfig Config;
		const TArray<FString> Deck = {ExNihilo, Nullify, Nullify, Strike, Strike, Strike, Strike, Strike};
		if (!ConfigureDeck(Config, 29330 + Layers, 3, 0, 2, Deck)) return false;
		FHKBattleFlowKernel K;
		FString Error;
		uint64 Root = 0;
		if (!K.TryStart(Config, Error) || !K.TryBeginTrick(MakeTrick(0, EHKTrickKind::NormalDraw, ExNihilo, FindHandCard(K, 0, ExNihilo), {}, 2), Root, Error))
		{
			AddError(Error);
			return false;
		}
		int32 Paid = 0;
		for (int32 Guard = 0; Guard < 20 && K.HasOpenRequest(); ++Guard)
		{
			const int32 Seat = K.GetOpenRequest().ResponderSeat;
			const int32 Nul = FindHandCard(K, Seat, Nullify);
			const bool bUse = Paid < Layers && Nul != FHeroKillEntityCard::InvalidEntityCardId;
			if (!K.SubmitDecision(Reply(K, bUse ? Nul : 0), Error)) { AddError(Error); return false; }
			if (bUse) ++Paid;
		}
		const int32 ExpectedHand = Layers == 1 ? 1 : 3;
		TestTrue(TEXT("29C-09 一层摸0/两层摸2"), K.GetZones().GetHandCards(0).Num() == ExpectedHand
			&& K.WasLastNullifyNegated() == (Layers == 1) && K.GetZones().VerifyConservation(Error));
	}
	// 短堆（1 张）和双空（0 张）记录 D08 缺口。
	for (int32 Remain = 0; Remain <= 1; ++Remain)
	{
		FHKBattleFlowStartConfig Config;
		TArray<FString> Deck = {ExNihilo, Strike, Strike};
		if (Remain == 1) Deck.Add(Strike);
		if (!ConfigureDeck(Config, 29335 + Remain, 3, 0, 1, Deck)) return false;
		FHKBattleFlowKernel K;
		FString Error;
		uint64 Root = 0;
		if (!K.TryStart(Config, Error) || !K.TryBeginTrick(MakeTrick(0, EHKTrickKind::NormalDraw, ExNihilo, FindHandCard(K, 0, ExNihilo), {}, 2), Root, Error))
		{
			AddError(Error);
			return false;
		}
		for (int32 Guard = 0; Guard < 6 && K.HasOpenRequest(); ++Guard)
		{
			if (!K.SubmitDecision(Reply(K), Error)) { AddError(Error); return false; }
		}
		TestEqual(TEXT("短堆实摸数量"), K.GetZones().GetHandCards(0).Num(), Remain);
		const auto* Gap = K.GetPublishedFacts().FindByPredicate([](const FHKAtomicFactRecord& F)
		{
			return F.Moment == M::D08;
		});
		TestTrue(TEXT("29C-09 摸不够记录 D08 缺口"), Gap && Gap->Amount == (2 - Remain)
			&& K.GetZones().VerifyConservation(Error));
	}
	// B127 正例：无中被两层反制后原摸牌堆余 1 张，摸二时先摸原堆再回收已付无懈（结算中无中不入洗），无 D08 缺口。
	{
		FHKBattleFlowStartConfig Config;
		const TArray<FString> Deck = {ExNihilo, Nullify, Nullify, Strike, Strike, Strike, Strike};
		if (!ConfigureDeck(Config, 29338, 3, 0, 2, Deck)) return false;
		FHKBattleFlowKernel K;
		FString Error;
		uint64 Root = 0;
		if (!K.TryStart(Config, Error)) { AddError(Error); return false; }
		const int32 ExId = FindHandCard(K, 0, ExNihilo);
		const int32 Nul1 = FindHandCard(K, 1, Nullify);
		const int32 Nul2 = FindHandCard(K, 2, Nullify);
		if (!TestTrue(TEXT("B127 实体齐备且原堆余一"), ExId > 0 && Nul1 > 0 && Nul2 > 0
			&& K.GetZones().GetDrawPile().Num() == 1)) return false;
		const int32 LastDrawPileCard = K.GetZones().GetDrawPile()[0];
		if (!K.TryBeginTrick(MakeTrick(0, EHKTrickKind::NormalDraw, ExNihilo, ExId, {}, 2), Root, Error))
		{
			AddError(Error);
			return false;
		}
		int32 Paid = 0;
		for (int32 Guard = 0; Guard < 20 && K.HasOpenRequest(); ++Guard)
		{
			const int32 Seat = K.GetOpenRequest().ResponderSeat;
			const int32 Nul = FindHandCard(K, Seat, Nullify);
			const bool bUse = Paid < 2 && Nul != FHeroKillEntityCard::InvalidEntityCardId;
			if (!K.SubmitDecision(Reply(K, bUse ? Nul : 0), Error)) { AddError(Error); return false; }
			if (bUse) ++Paid;
		}
		const auto& Hand0 = K.GetZones().GetHandCards(0);
		TestEqual(TEXT("B127 回收后完整摸二"), Hand0.Num(), 3);
		TestTrue(TEXT("B127 先摸原堆最后一张再摸回收无懈"), Hand0.Contains(LastDrawPileCard)
			&& (Hand0.Contains(Nul1) || Hand0.Contains(Nul2)) && !Hand0.Contains(ExId));
		TestTrue(TEXT("B127 触发 D06 与 D07 且无 D08 缺口"), K.CountFactsByMoment(M::D06) == 1
			&& K.CountFactsByMoment(M::D07) == 1 && K.CountFactsByMoment(M::D08) == 0);
		const auto* RecycleFact = K.GetPublishedFacts().FindByPredicate([](const FHKAtomicFactRecord& F)
		{
			return F.Moment == M::D07;
		});
		TestTrue(TEXT("B127 仅回收两张已付无懈，不含结算中无中"), RecycleFact && RecycleFact->Amount == 2
			&& K.GetZones().GetDiscardPile() == TArray<int32>{ExId}
			&& K.GetZones().GetSettlementPile().IsEmpty() && K.GetZones().VerifyConservation(Error));
	}
	// 29C-10：窗外用自身实际持有的无懈拒绝，窗内伪造响应者拒绝。
	{
		FHKBattleFlowStartConfig Config;
		const TArray<FString> Deck = {Nullify, Nullify, Strike, ExNihilo, Strike, Strike, Strike, Strike};
		if (!ConfigureDeck(Config, 29340, 3, 0, 2, Deck)) return false;
		FHKBattleFlowKernel K;
		FString Error;
		if (!K.TryStart(Config, Error)) { AddError(Error); return false; }
		const int32 Nullify0 = FindHandCard(K, 0, Nullify);
		const int32 Ex0 = FindHandCard(K, 0, ExNihilo);
		const int32 Nullify1 = FindHandCard(K, 1, Nullify);
		const auto* NullifyCard0 = K.GetZones().FindEntityCard(Nullify0);
		if (!TestTrue(TEXT("29C-10 席 0 实际持有无懈且无开放请求"), Nullify0 > 0 && Ex0 > 0 && Nullify1 > 0
			&& NullifyCard0 && NullifyCard0->CardId == Nullify
			&& NullifyCard0->Location.OwnerSeat == 0 && NullifyCard0->Location.Zone == EHeroKillCardZone::Hand
			&& !K.HasOpenRequest())) return false;
		const auto OutWin = K;
		uint64 Root = 0;
		TestFalse(TEXT("29C-10 窗外无懈拒绝"), K.TryBeginTrick(MakeTrick(0, EHKTrickKind::NormalDraw, Nullify, Nullify0, {0}, 1), Root, Error));
		TestTrue(TEXT("29C-10 拒绝原因为牌种不匹配而非底牌缺失"), Error.Contains(TEXT("实体锦囊牌定义与申报锦囊类别不匹配")));
		CheckUnchanged(*this, K, OutWin);
		if (!K.TryBeginTrick(MakeTrick(0, EHKTrickKind::NormalDraw, ExNihilo, Ex0, {}, 2), Root, Error))
		{
			AddError(Error);
			return false;
		}
		const auto InWin = K;
		auto Forged = Reply(K, Nullify1);
		Forged.ResponderSeat = 1;
		TestFalse(TEXT("29C-10 窗内伪造响应者拒绝"), K.SubmitDecision(Forged, Error));
		CheckUnchanged(*this, K, InWin);
		if (!K.SubmitDecision(Reply(K), Error)) { AddError(Error); return false; }
		if (!K.SubmitDecision(Reply(K, Nullify1), Error)) { AddError(Error); return false; }
		for (int32 Guard = 0; Guard < 6 && K.HasOpenRequest(); ++Guard)
		{
			if (!K.SubmitDecision(Reply(K), Error)) { AddError(Error); return false; }
		}
		TestTrue(TEXT("合法无懈抵消成功"), K.WasLastNullifyNegated() && K.GetZones().VerifyConservation(Error));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FS29CObserverReplay, "HeroKill.S29C.Observer.BlindTokenAndReplay", HeroKillS29C::Flags)
bool FS29CObserverReplay::RunTest(const FString& Parameters)
{
	using namespace HeroKillS29C;
	// 29C-11：查看他人候选看不到暗牌身份；重放旧令牌不移牌。
	FHKBattleFlowStartConfig Config;
	const TArray<FString> Deck = {Dismantle, Strike, Strike, Snatch, Strike, Strike, Strike};
	if (!ConfigureDeck(Config, 29345, 3, 0, 2, Deck)) return false;
	FHKBattleFlowKernel K;
	FString Error;
	uint64 Root = 0;
	if (!K.TryStart(Config, Error) || !K.TryBeginTrick(MakeTrick(0, EHKTrickKind::NormalDiscardOrSteal, Dismantle, FindHandCard(K, 0, Dismantle), {1}, 1), Root, Error))
	{
		AddError(Error);
		return false;
	}
	for (int32 Guard = 0; Guard < 6 && K.GetOpenFlowRequestKind() == R::NullifyRespond; ++Guard)
	{
		if (!K.SubmitDecision(Reply(K), Error)) { AddError(Error); return false; }
	}
	if (!TestTrue(TEXT("进入第一次三区选牌"), K.GetOpenFlowRequestKind() == R::SequentialDiscardSelect)) return false;
	const auto View1 = K.BuildObserverView(1);
	const auto View2 = K.BuildObserverView(2);
	TestTrue(TEXT("29C-11 旁观者看不到对方候选令牌"), View1.VisibleRequest.Options.IsEmpty()
		&& View2.VisibleRequest.Options.IsEmpty() && !View2.ViewerHandEntityIds.Contains(K.GetZones().GetHandCards(1)[0]));
	FHKRequestOption Opt;
	const uint64 OldTok = FindZoneToken(K, EHeroKillCardZone::Hand, &Opt);
	TestTrue(TEXT("操作者手牌候选脱敏"), !Opt.bPublicCard && Opt.PublicEntityCardId == 0 && Opt.OpaqueToken == OldTok);
	const auto BeforeBad = K;
	TestFalse(TEXT("裸实体 ID 提交拒绝"), K.SubmitDecision(Reply(K, K.GetZones().GetHandCards(1)[0], 0), Error));
	TestFalse(TEXT("令牌与实体 ID 冲突拒绝"), K.SubmitDecision(Reply(K, 999, OldTok), Error));
	CheckUnchanged(*this, K, BeforeBad);
	if (!K.SubmitDecision(Reply(K, 0, OldTok), Error)) { AddError(Error); return false; }
	// 第二张探囊取席 1 第二张暗牌，重放第一次的 OldTok 必须被拒。
	if (!K.TryBeginTrick(MakeTrick(0, EHKTrickKind::NormalDiscardOrSteal, Snatch, FindHandCard(K, 0, Snatch), {1}, 1), Root, Error))
	{
		AddError(Error);
		return false;
	}
	for (int32 Guard = 0; Guard < 6 && K.GetOpenFlowRequestKind() == R::NullifyRespond; ++Guard)
	{
		if (!K.SubmitDecision(Reply(K), Error)) { AddError(Error); return false; }
	}
	const auto BeforeReplay = K;
	TestFalse(TEXT("29C-11 重放旧令牌拒绝"), K.SubmitDecision(Reply(K, 0, OldTok), Error));
	CheckUnchanged(*this, K, BeforeReplay);
	const uint64 NewTok = FindZoneToken(K, EHeroKillCardZone::Hand);
	TestTrue(TEXT("新令牌不同于旧令牌"), NewTok != 0ULL && NewTok != OldTok);
	if (!K.SubmitDecision(Reply(K, 0, NewTok), Error)) { AddError(Error); return false; }
	TestTrue(TEXT("新令牌合法结清且守恒"), !K.HasOpenRequest() && K.GetZones().GetHandCards(1).IsEmpty()
		&& K.GetZones().VerifyConservation(Error));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FS29CPreflightAndLock, "HeroKill.S29C.Official.PreflightAndDistanceLock", HeroKillS29C::Flags)
bool FS29CPreflightAndLock::RunTest(const FString& Parameters)
{
	using namespace HeroKillS29C;
	// 29C-12：正式釜底、探囊响应配置校验 + 探囊锁定后失马仍完成取牌（29B-08/09）。
	for (const TCHAR* CardId : {Dismantle, Snatch})
	{
		for (int32 Case = 0; Case < 4; ++Case)
		{
			FHKBattleFlowStartConfig Config;
			const TArray<FString> Deck = {CardId, Strike, Strike, Strike, Strike, Strike, Strike};
			if (!ConfigureDeck(Config, 29350 + Case + (CardId == Snatch ? 10 : 0), 3, 0, 2, Deck)) return false;
			auto& Catalog = Config.LoadoutCatalog.CardsById;
			if (Case == 0) Catalog.FindChecked(CardId).ResponseCardIds.Reset();
			if (Case == 1) Catalog.FindChecked(CardId).ResponseCardIds = {Strike};
			if (Case == 2) Catalog.FindChecked(Nullify).bEnabled = false;
			if (Case == 3) Catalog.FindChecked(CardId).Effects[0].Params.FindChecked(TEXT("Count")) = FHeroKillEffectParamValue::MakeInt(2);
			FHKBattleFlowKernel K;
			FString Error;
			if (!K.TryStart(Config, Error)) { AddError(Error); return false; }
			const auto Before = K;
			uint64 Root = 0;
			TestFalse(TEXT("正式锦囊坏配置写前拒绝"), K.TryBeginTrick(MakeTrick(0, EHKTrickKind::NormalDiscardOrSteal, CardId, FindHandCard(K, 0, CardId), {1}, 1), Root, Error));
			CheckUnchanged(*this, K, Before);
		}
	}
	// 正式探囊 + 正式赤兔马锁距后在 N02 支付坐骑仍可对原目标取牌。
	{
		FHKBattleFlowStartConfig Config;
		const TArray<FString> Deck = {Snatch, Strike, Strike, Strike, HorseOff, Strike, Strike, Strike, Strike, Strike};
		if (!ConfigureDeck(Config, 29370, 4, 0, 2, Deck)) return false;
		auto Spec = MakeListener(0, M::N02, EHKFlowListenerAction::DrawCards, true);
		Config.Listeners.Add(Spec);
		FHKBattleFlowKernel K;
		FString Error;
		if (!K.TryStart(Config, Error)) { AddError(Error); return false; }
		const int32 Snatch0 = FindHandCard(K, 0, Snatch);
		const int32 Horse0 = FindHandCard(K, 0, HorseOff);
		uint64 Root = 0;
		const auto Before = K;
		TestFalse(TEXT("初始距离二拒绝正式探囊"), K.TryBeginTrick(MakeTrick(0, EHKTrickKind::NormalDiscardOrSteal, Snatch, Snatch0, {2}, 1), Root, Error));
		CheckUnchanged(*this, K, Before);
		if (!K.TryPlayEquipment(0, Horse0, Error)) { AddError(Error); return false; }
		if (!K.TryBeginTrick(MakeTrick(0, EHKTrickKind::NormalDiscardOrSteal, Snatch, Snatch0, {2}, 1), Root, Error))
		{
			AddError(Error);
			return false;
		}
		if (!TestTrue(TEXT("目标锁定后 N02 询问费用"), K.GetOpenFlowRequestKind() == R::WindowSkillConfirm)) return false;
		if (!K.SubmitDecision(Reply(K, Horse0), Error)) { AddError(Error); return false; }
		TestTrue(TEXT("支付赤兔后装备区空"), K.GetZones().GetAllEquipmentCards(0).IsEmpty()
			&& K.GetZones().GetDiscardPile().Contains(Horse0));
		for (int32 Guard = 0; Guard < 6 && K.GetOpenFlowRequestKind() == R::NullifyRespond; ++Guard)
		{
			if (!K.SubmitDecision(Reply(K), Error)) { AddError(Error); return false; }
		}
		const uint64 Tok = FindZoneToken(K, EHeroKillCardZone::Hand);
		if (!TestTrue(TEXT("失马后仍可选原目标手牌"), Tok != 0ULL)) return false;
		if (!K.SubmitDecision(Reply(K, 0, Tok), Error)) { AddError(Error); return false; }
		TestTrue(TEXT("29C-12 正式探囊锁后失马仍完成 M09"), K.CountFactsByMoment(M::M09) == 1
			&& K.GetZones().GetHandCards(2).Num() == 1 && !K.HasOpenRequest()
			&& K.GetZones().VerifyConservation(Error));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FS29CReverify29B, "HeroKill.S29C.Reverify29B.NullifyAndResume", HeroKillS29C::Flags)
bool FS29CReverify29B::RunTest(const FString& Parameters)
{
	using namespace HeroKillS29C;
	// 29C-12：正式釜底、探囊分别复跑 29B-01/03/04/05/06/07/10/11 核心路径。
	for (const TCHAR* CardId : {Dismantle, Snatch})
	{
		// 零至两层反制、C03 付款挂起恢复与奇偶结果对照。
		for (int32 Layers = 0; Layers <= 2; ++Layers)
		{
			FHKBattleFlowStartConfig Config;
			const TArray<FString> Deck = {CardId, Nullify, Nullify, Strike, Strike, Strike, Strike};
			if (!ConfigureDeck(Config, 29380 + Layers + (CardId == Snatch ? 10 : 0), 3, 0, 2, Deck)) return false;
			if (Layers > 0)
			{
				auto Spec = MakeListener(1, M::C03, EHKFlowListenerAction::DrawCards);
				Spec.Registration.SubscriptionRelation = EHKSubscriptionRelation::Actor;
				Config.Listeners.Add(Spec);
			}
			FHKBattleFlowKernel K;
			FString Error;
			uint64 Root = 0;
			if (!K.TryStart(Config, Error) || !K.TryBeginTrick(MakeTrick(0, EHKTrickKind::NormalDiscardOrSteal, CardId, FindHandCard(K, 0, CardId), {1}, 1), Root, Error))
			{
				AddError(Error);
				return false;
			}
			int32 Paid = 0;
			bool bSawPaySuspend = false;
			for (int32 Guard = 0; Guard < 30 && K.HasOpenRequest(); ++Guard)
			{
				if (K.GetOpenFlowRequestKind() == R::WindowSkillConfirm)
				{
					bSawPaySuspend = true;
					AddInfo(FString::Printf(TEXT("%s/%d 付款子窗 根 %llu 请求 %llu 席 %d 预算 %d/%d %s"),
						CardId, Layers, Root, K.GetOpenRequest().RequestSeq, K.GetOpenRequest().ResponderSeat,
						K.GetBudget().UsedCount, K.GetBudget().ReservedCount, *K.TestOnly_GetFrameStackSnapshot()));
					auto Accept = Reply(K);
					Accept.bAccept = true;
					if (!K.SubmitDecision(Accept, Error)) { AddError(Error); return false; }
					continue;
				}
				if (K.GetOpenFlowRequestKind() == R::SequentialDiscardSelect)
				{
					const uint64 Tok = FindZoneToken(K, EHeroKillCardZone::Hand);
					if (!K.SubmitDecision(Reply(K, 0, Tok), Error)) { AddError(Error); return false; }
					continue;
				}
				const int32 Seat = K.GetOpenRequest().ResponderSeat;
				const int32 Nul = FindHandCard(K, Seat, Nullify);
				const bool bUse = Paid < Layers && Nul != FHeroKillEntityCard::InvalidEntityCardId;
				if (!K.SubmitDecision(Reply(K, bUse ? Nul : 0), Error)) { AddError(Error); return false; }
				if (bUse) ++Paid;
			}
			const bool bNegated = Layers % 2 != 0;
			TestTrue(TEXT("29C-12 反制挂起恢复结果正确"), (!Layers || bSawPaySuspend)
				&& K.WasLastNullifyNegated() == bNegated && K.CountFactsByMoment(M::N03) == Layers
				&& K.CountFactsByMoment(M::N04) == 1 && !K.HasOpenRequest() && K.GetBudget().ReservedCount == 0
				&& K.GetZones().GetSettlementPile().IsEmpty() && K.GetZones().VerifyConservation(Error));
			TestEqual(TEXT("29C-12 仅偶数层产生探囊 M09"), K.CountFactsByMoment(M::M09), (CardId == Snatch && !bNegated) ? 1 : 0);
		}
		// 真人 N02 阵亡终局立即停止并保留结算区原底牌（29B-11）。
		{
			FHKBattleFlowStartConfig Config;
			const TArray<FString> Deck = {CardId, Strike, Strike, Strike, Strike, Strike, Strike};
			if (!ConfigureDeck(Config, 29395 + (CardId == Snatch ? 1 : 0), 3, 0, 2, Deck)) return false;
			Config.Seats[0].InitialHp = 1;
			auto Spec = MakeListener(2, M::N02, EHKFlowListenerAction::DealSkillDamage);
			Spec.Registration.EffectTargetRule = EHKEffectTargetRule::FactActor;
			Config.Listeners.Add(Spec);
			FHKBattleFlowKernel K;
			FString Error;
			uint64 Root = 0;
			if (!K.TryStart(Config, Error) || !K.TryBeginTrick(MakeTrick(0, EHKTrickKind::NormalDiscardOrSteal, CardId, FindHandCard(K, 0, CardId), {1}, 1), Root, Error))
			{
				AddError(Error);
				return false;
			}
			for (int32 Guard = 0; Guard < 10 && K.HasOpenRequest(); ++Guard)
			{
				auto Rq = Reply(K);
				Rq.bAccept = K.GetOpenFlowRequestKind() == R::WindowSkillConfirm;
				if (!K.SubmitDecision(Rq, Error)) { AddError(Error); return false; }
			}
			TestTrue(TEXT("29C-12 真人阵亡终局停问留底牌"), K.GetOutcome() == EHKBattleOutcome::EnemyWin
				&& K.CountFactsByMoment(M::G08) == 1 && K.GetZones().GetSettlementCardsByEvent(Root).Num() == 1
				&& !K.HasOpenRequest() && K.GetZones().VerifyConservation(Error));
		}
	}
	return true;
}

#endif
