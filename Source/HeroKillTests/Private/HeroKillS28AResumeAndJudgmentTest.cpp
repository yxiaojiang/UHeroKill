// 版权与工程归属：HeroKill
// 职责：覆盖 Step 28A 恢复与判定核心 3 项（嵌套杀/标记/转移/多目标锦囊、四步判定取消/改判/防具与延时、六阶段挂起与恢复）等价切流至 FHKBattleFlowKernel。
// 依赖：AutomationTest、Kernel/HKBattleFlowKernel.h、HeroKillLoadoutParityFixture.h。
// 生命周期边界：纯内存无头回归，3 项原名与有效断言全量保留。

#include "CoreMinimal.h"
#include "HeroKillLoadoutParityFixture.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillS28ACoreTests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	static FHKBattleFlowStartConfig MakeConfig(uint64 Id, int32 Seats = 3, bool bPlay = true)
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = Id; Cfg.BattleSeed = Id; Cfg.FirstActiveSeat = 0;
		Cfg.OpeningCardsPerSeat = 2; Cfg.bStartInPlayPhase = bPlay;
		Cfg.Deck.DeckId = TEXT("DECK_S28A_CORE"); Cfg.Deck.Name = TEXT("S28A 核心牌表"); Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.bShuffle = false; Cfg.Deck.bAllowDiscardRecycle = true;
		for (int32 i = 0; i < 24; ++i)
		{
			FHeroKillDeckEntry E;
			E.CardId = (i % 3 == 0) ? TEXT("CARD_STRIKE") : (i % 3 == 1 ? TEXT("CARD_SAVAGE") : TEXT("CARD_OTHER"));
			E.Suit = (i % 2 == 0) ? EHeroKillCardSuit::Heart : EHeroKillCardSuit::Spade;
			FHeroKillCardRank::TryCreatePhysical(7, E.Rank); E.Count = 1;
			Cfg.Deck.Entries.Add(E); ++Cfg.Deck.ExpectedTotalCount;
		}
		for (int32 s = 0; s < Seats; ++s)
		{
			FHKSeatStartConfig Seat; Seat.Seat = s; Seat.Faction = (s == 0) ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
			Seat.bIsHuman = (s == 0); Seat.MaxHp = 4; Seat.InitialHp = 4; Cfg.Seats.Add(Seat);
		}
		return Cfg;
	}

	static bool AdvanceToNextTurn(FHKBattleFlowKernel& K, FString& OutErr)
	{
		const int32 StartSeat = K.GetTurnOwnerSeat();
		for (int32 Guard = 0; Guard < 16 && K.GetTurnOwnerSeat() == StartSeat && K.GetOutcome() == EHKBattleOutcome::InProgress; ++Guard)
		{
			if (K.HasOpenRequest())
			{
				if (!HKLoadoutParity::DeclineAll(K, OutErr)) return false;
				continue;
			}
			if (K.GetPhase() == EHeroKillTurnPhase::Play)
			{
				if (!K.TryEndPlay(StartSeat, OutErr)) return false;
			}
			else if (K.GetPhase() == EHeroKillTurnPhase::Discard)
			{
				const int32 Seat = K.GetTurnOwnerSeat();
				const int32 HandNum = K.GetZones().GetHandCards(Seat).Num();
				const int32 Limit = FMath::Max(0, K.FindPlayer(Seat)->CurrentHp);
				if (HandNum > Limit)
				{
					TArray<int32> Drop;
					for (int32 i = 0; i < HandNum - Limit; ++i) Drop.Add(K.GetZones().GetHandCards(Seat)[i]);
					if (!K.TryDiscardForTurn(Seat, Drop, OutErr)) return false;
				}
				else if (!K.TryAdvancePhase(OutErr)) return false;
			}
			else
			{
				if (!K.TryAdvancePhase(OutErr)) return false;
			}
		}
		return K.GetTurnOwnerSeat() != StartSeat;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28ACombatResumeTest, "HeroKill.S28A.Combat.NestedStrikeMarksTransferAndMultiTrick", HeroKillS28ACoreTests::Flags)
bool FHeroKillS28ACombatResumeTest::RunTest(const FString& Parameters)
{
	FString Err;
	// 1. 原群攻多目标结清。
	{
		FHKBattleFlowStartConfig Cfg = HeroKillS28ACoreTests::MakeConfig(2821ULL, 3, true);
		Cfg.Deck.Entries[0].CardId = TEXT("CARD_SAVAGE");
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
		FHKTrickActionInput Sav; Sav.ActorSeat = 0; Sav.Kind = EHKTrickKind::GroupSavage; Sav.EffectiveCardId = TEXT("CARD_SAVAGE");
		Sav.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; Sav.TargetSeats = { 1, 2 }; Sav.Amount = 1;
		uint64 Ev = 0ULL;
		TestTrue(TEXT("发起多目标烽火狼烟"), K.TryBeginTrick(Sav, Ev, Err));
		TestTrue(TEXT("逐目标结清无懈与出杀"), HKLoadoutParity::DeclineAll(K, Err));
		TestEqual(TEXT("席1扣1血"), K.FindPlayer(1)->CurrentHp, 3);
		TestEqual(TEXT("席2扣1血"), K.FindPlayer(2)->CurrentHp, 3);
		TestTrue(TEXT("实体守恒"), K.GetZones().VerifyConservation(Err));
	}

	// 2. 同局沉鱼从席 1 付牌转席 2、原号失效、禁止回传、豹头与防具重算。
	{
		FHKBattleFlowStartConfig Cfg = HeroKillS28ACoreTests::MakeConfig(28211ULL, 3, true);
		Cfg.OpeningCardsPerSeat = 2;
		Cfg.Deck.Entries[0].CardId = TEXT("CARD_STRIKE");
		Cfg.Deck.Entries[7].Suit = EHeroKillCardSuit::Heart; // Entries[6] 补给席 2 后，Entries[7] 为牌顶翻红成功
		// 席 0 具备豹头快照（手牌 <= 2 时强命）；给席 2 在判定前先多持 1 张牌以脱离豹头，验证换目标重算防具与强命。
		Cfg.SeatProfiles.FindOrAdd(0).bHasBaoTouSnapshot = true;
		Cfg.SeatProfiles.FindOrAdd(0).BaoTouHandThreshold = 2;
		Cfg.SeatProfiles.FindOrAdd(1).bHasChenYuTransfer = true;
		Cfg.SeatProfiles.FindOrAdd(1).bChenYuRequiresCard = true;
		Cfg.SeatProfiles.FindOrAdd(2).bHasChenYuTransfer = true;
		Cfg.SeatProfiles.FindOrAdd(2).bChenYuRequiresCard = true;
		Cfg.SeatProfiles.FindOrAdd(2).bHasArmorDodgeJudge = true;
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("沉鱼局开局"), K.TryStart(Cfg, Err))) return false;
		// 给席 2 多一张手牌使其手牌=3 > 豹头阈值 2，而席 1 手牌=2 <= 2（原本被豹头锁强命、无防具）。
		const int32 ExtraFor2 = K.GetZones().GetDrawPile()[0];
		TestTrue(TEXT("席 2 补至 3 手牌"), K.TestOnly_MoveCardDirect(ExtraFor2, FHeroKillCardLocation::MakeHand(2), Err));
		FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; In.TargetSeats = { 1 };
		uint64 Ev = 0ULL;
		if (!TestTrue(TEXT("席 0 杀席 1 触发沉鱼"), K.TryBeginStrike(In, Ev, Err))) return false;
		TestEqual(TEXT("打开席 1 沉鱼转移窗"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::StrikeTargetTransfer);
		TestEqual(TEXT("应答席为 1"), K.GetOpenRequest().ResponderSeat, 1);
		const uint64 OldSeq = K.GetOpenRequest().RequestSeq;

		auto NoPay = HKLoadoutParity::Reply(K, true);
		NoPay.ChosenTargetSeat = 2;
		TestFalse(TEXT("沉鱼未付牌拒绝并保留原号"), K.SubmitDecision(NoPay, Err));
		TestEqual(TEXT("未付牌原号不变"), K.GetOpenRequest().RequestSeq, OldSeq);

		auto Transfer = NoPay;
		Transfer.ChosenEntityCardId = K.GetZones().GetHandCards(1)[0];
		if (!TestTrue(TEXT("席 1 付牌转至席 2"), K.SubmitDecision(Transfer, Err))) return false;
		TestTrue(TEXT("支付牌入弃堆"), K.GetZones().GetDiscardPile().Contains(Transfer.ChosenEntityCardId));
		TestEqual(TEXT("新目标席 2 进入转移窗"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::StrikeTargetTransfer);
		TestEqual(TEXT("新目标为席 2"), K.GetOpenRequest().ResponderSeat, 2);
		const uint64 SeqAt2 = K.GetOpenRequest().RequestSeq;
		TestTrue(TEXT("转移后重签新号"), SeqAt2 > OldSeq);

		auto Stale = HKLoadoutParity::Reply(K, false);
		Stale.RequestSeq = OldSeq;
		Stale.ResponderSeat = 1;
		TestFalse(TEXT("原号已失效拒绝"), K.SubmitDecision(Stale, Err));
		TestEqual(TEXT("原号拒绝不改当前号"), K.GetOpenRequest().RequestSeq, SeqAt2);

		auto LoopBack = HKLoadoutParity::Reply(K, true);
		LoopBack.ChosenTargetSeat = 1;
		LoopBack.ChosenEntityCardId = K.GetZones().GetHandCards(2)[0];
		TestFalse(TEXT("禁止回传至已访问席 1"), K.SubmitDecision(LoopBack, Err));
		TestEqual(TEXT("拒回传保留原号"), K.GetOpenRequest().RequestSeq, SeqAt2);

		TestTrue(TEXT("席 2 放弃继续转移"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		// 转移到席 2 后重算豹头（3 > 2 不强命）并启用防具判定。
		TestEqual(TEXT("重算后非强命进入出闪窗"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::StrikeDodge);
		TestEqual(TEXT("出闪应答席为 2"), K.GetOpenRequest().ResponderSeat, 2);
		auto Armor = HKLoadoutParity::Reply(K, true);
		Armor.bUseArmorZeroBacking = true;
		TestTrue(TEXT("新目标 2 重算后可发动防具判红免伤"), K.SubmitDecision(Armor, Err));
		TestEqual(TEXT("防具判红成功免伤"), K.FindPlayer(2)->CurrentHp, 4);
		TestEqual(TEXT("原目标 1 未受伤"), K.FindPlayer(1)->CurrentHp, 4);
		TestFalse(TEXT("转移结清无挂起"), K.HasOpenRequest());
		TestTrue(TEXT("沉鱼局守恒"), K.GetZones().VerifyConservation(Err));
	}

	// 3. 实伤前整笔转伤（保持原 SourceSeat=0 不变）。
	{
		FHKBattleFlowStartConfig Cfg = HeroKillS28ACoreTests::MakeConfig(28212ULL, 3, true);
		Cfg.Deck.Entries[0].CardId = TEXT("CARD_STRIKE");
		Cfg.CardEffectParamsByCardId.FindOrAdd(TEXT("CARD_STRIKE")).Damage = 2;
		Cfg.SeatProfiles.FindOrAdd(1).bHasDamageTransfer = true;
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("转伤局开局"), K.TryStart(Cfg, Err))) return false;
		FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; In.TargetSeats = { 1 };
		uint64 Ev = 0ULL;
		if (!TestTrue(TEXT("出 2 伤杀"), K.TryBeginStrike(In, Ev, Err))) return false;
		TestTrue(TEXT("席 1 放弃出闪进入转伤"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		TestEqual(TEXT("挂起于转伤窗"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::DamageTransferChoice);
		auto Trans = HKLoadoutParity::Reply(K, true);
		Trans.ChosenTargetSeat = 2;
		TestTrue(TEXT("整笔转伤给席 2"), K.SubmitDecision(Trans, Err));
		TestEqual(TEXT("原目标 1 未扣血"), K.FindPlayer(1)->CurrentHp, 4);
		TestEqual(TEXT("新目标 2 承受整笔 2 点"), K.FindPlayer(2)->CurrentHp, 2);
		TestTrue(TEXT("H07 保持原伤害来源 0"), K.GetPublishedFacts().ContainsByPredicate([](const FHKAtomicFactRecord& F)
		{
			return F.Moment == EHKAtomicMoment::H07 && F.Participants.OriginalSourceSeat == 0
				&& F.Participants.FinalDamagedSeat == 2 && F.Amount == 2;
		}));
		TestEqual(TEXT("转伤后栈清空"), K.GetFrameStackDepth(), 0);
		TestTrue(TEXT("转伤局守恒"), K.GetZones().VerifyConservation(Err));
	}

	// 4. 多层无懈（1 层抵消 -> 2 层反无懈恢复生效）。
	{
		FHKBattleFlowStartConfig Cfg = HeroKillS28ACoreTests::MakeConfig(28213ULL, 3, true);
		Cfg.Deck.Entries[0].CardId = TEXT("CARD_DEMO_DRAW_TWO");
		Cfg.Deck.Entries[1].CardId = TEXT("CARD_NULLIFY");
		Cfg.Deck.Entries[2].CardId = TEXT("CARD_NULLIFY");
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("多层无懈开局"), K.TryStart(Cfg, Err))) return false;
		const int32 DrawId = K.GetZones().GetHandCards(0)[0];
		const int32 N1 = K.GetZones().GetHandCards(1)[0];
		const int32 N2 = K.GetZones().GetHandCards(2)[0];
		const int32 Hand0Before = K.GetZones().GetHandCards(0).Num();
		FHKTrickActionInput Draw; Draw.ActorSeat = 0; Draw.Kind = EHKTrickKind::NormalDraw; Draw.EffectiveCardId = TEXT("CARD_DEMO_DRAW_TWO");
		Draw.BackingCardIds = { DrawId }; Draw.TargetSeats = { 0 }; Draw.Amount = 2;
		uint64 Ev = 0ULL;
		if (!TestTrue(TEXT("发起无中生有"), K.TryBeginTrick(Draw, Ev, Err))) return false;
		int32 Layers = 0;
		for (int32 Step = 0; Step < 16 && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond; ++Step)
		{
			auto R = HKLoadoutParity::Reply(K, false);
			if (Layers == 0 && K.GetOpenRequest().ResponderSeat == 1) { R.bAccept = true; R.ChosenEntityCardId = N1; ++Layers; }
			else if (Layers == 1 && K.GetOpenRequest().ResponderSeat == 2) { R.bAccept = true; R.ChosenEntityCardId = N2; ++Layers; }
			if (!TestTrue(TEXT("无懈环应答"), K.SubmitDecision(R, Err))) return false;
		}
		TestEqual(TEXT("打出两层无懈"), Layers, 2);
		TestEqual(TEXT("偶数层恢复摸 2 张，净手牌 +1"), K.GetZones().GetHandCards(0).Num(), Hand0Before - 1 + 2);
		TestTrue(TEXT("多层无懈守恒"), K.GetZones().VerifyConservation(Err));
	}

	// 5. 借刀续点（内嵌出杀与交武器双支）+ 五谷剩牌弃置。
	{
		FHKBattleFlowStartConfig Cfg = HeroKillS28ACoreTests::MakeConfig(28214ULL, 3, true);
		Cfg.FirstActiveSeat = 1;
		Cfg.Deck.Entries[0].CardId = TEXT("CARD_COLLATERAL");
		Cfg.Deck.Entries[1].CardId = TEXT("CARD_WEAPON");
		Cfg.Deck.Entries[2].CardId = TEXT("CARD_HARVEST");
		Cfg.Deck.Entries[3].CardId = TEXT("CARD_COLLATERAL");
		Cfg.Deck.Entries[4].CardId = TEXT("CARD_STRIKE");
		Cfg.Deck.Entries[5].CardId = TEXT("CARD_NULLIFY");
		FHKCardEquipRuleInfo Wep; Wep.bIsEquipment = true; Wep.Slot = EHeroKillEquipmentSlot::Weapon; Wep.AttackRange = 3;
		Cfg.EquipRulesByCardId.Add(TEXT("CARD_WEAPON"), Wep);
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("借刀与五谷开局"), K.TryStart(Cfg, Err))) return false;
		const int32 WeaponId = K.GetZones().GetHandCards(1)[0];
		TestTrue(TEXT("席 1 正式装备武器"), K.TryPlayEquipment(1, WeaponId, Err));
		TestTrue(TEXT("轮转至席 2 再回席 0 出牌"), HeroKillS28ACoreTests::AdvanceToNextTurn(K, Err)
			&& HeroKillS28ACoreTests::AdvanceToNextTurn(K, Err)
			&& K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err) && K.TryAdvancePhase(Err));
		TestEqual(TEXT("回到席 0 出牌"), K.GetTurnOwnerSeat(), 0);
		// 分支 A：借刀内嵌出杀。
		const int32 Coll1 = K.GetZones().GetHandCards(0)[0];
		const int32 Coll2 = K.GetZones().GetHandCards(0)[1];
		const int32 Strike1 = K.GetZones().GetHandCards(1)[0];
		FHKTrickActionInput Coll; Coll.ActorSeat = 0; Coll.Kind = EHKTrickKind::Collateral; Coll.EffectiveCardId = TEXT("CARD_COLLATERAL");
		Coll.BackingCardIds = { Coll1 }; Coll.TargetSeats = { 1 }; Coll.CollateralVictimSeat = 2; Coll.Amount = 1;
		uint64 Ev = 0ULL;
		if (!TestTrue(TEXT("发起借刀 A"), K.TryBeginTrick(Coll, Ev, Err))) return false;
		while (K.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond)
		{
			TestTrue(TEXT("跳过无懈"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		}
		TestEqual(TEXT("进入借刀选择"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::CollateralStrikeOrYield);
		auto Attack = HKLoadoutParity::Reply(K, true);
		Attack.ChosenEntityCardId = Strike1;
		if (!TestTrue(TEXT("席 1 选择出杀内嵌攻击席 2"), K.SubmitDecision(Attack, Err))) return false;
		TestEqual(TEXT("内嵌攻击问席 2 出闪"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::StrikeDodge);
		TestEqual(TEXT("内嵌攻击目标为 2"), K.GetOpenRequest().ResponderSeat, 2);
		TestTrue(TEXT("席 2 放弃受 1 伤"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		TestEqual(TEXT("席 2 扣 1 血"), K.FindPlayer(2)->CurrentHp, 3);
		TestEqual(TEXT("席 1 保留武器"), K.GetZones().GetEquipmentCardInSlot(1, EHeroKillEquipmentSlot::Weapon), WeaponId);
		TestEqual(TEXT("借刀后栈清空"), K.GetFrameStackDepth(), 0);

		// 分支 B：借刀放弃交出武器给席 0。
		Coll.BackingCardIds = { Coll2 };
		if (!TestTrue(TEXT("发起借刀 B"), K.TryBeginTrick(Coll, Ev, Err))) return false;
		while (K.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond)
		{
			TestTrue(TEXT("跳过无懈 B"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		}
		TestTrue(TEXT("席 1 放弃交武器"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		TestTrue(TEXT("武器移入席 0 手牌"), K.GetZones().GetHandCards(0).Contains(WeaponId));
		TestEqual(TEXT("席 1 武器槽清空"), K.GetZones().GetEquipmentCardInSlot(1, EHeroKillEquipmentSlot::Weapon), FHeroKillEntityCard::InvalidEntityCardId);

		// 分支 C：五谷亮 3 牌，席 1 被无懈跳过，仅席 0 与席 2 各取 1 张，剩余 1 张池牌与底牌均弃置。
		const int32 HarvestId = K.GetZones().GetHandCards(2)[0];
		TestTrue(TEXT("移五谷至席 0 测剩牌"), K.TestOnly_MoveCardDirect(HarvestId, FHeroKillCardLocation::MakeHand(0), Err));
		const int32 Nullify2 = K.GetZones().GetHandCards(2)[0];
		const int32 DiscardBefore = K.GetZones().GetDiscardPile().Num();
		FHKTrickActionInput Harv; Harv.ActorSeat = 0; Harv.Kind = EHKTrickKind::Harvest; Harv.EffectiveCardId = TEXT("CARD_HARVEST");
		Harv.BackingCardIds = { HarvestId }; Harv.TargetSeats = { 0, 1, 2 }; Harv.Amount = 1;
		if (!TestTrue(TEXT("发起五谷丰登"), K.TryBeginTrick(Harv, Ev, Err))) return false;
		TestEqual(TEXT("公开亮牌池 3 张"), K.GetActiveHarvestPool().Num(), 3);
		bool bNullifiedSeat1 = false;
		int32 Picks = 0;
		for (int32 Step = 0; Step < 32 && K.HasOpenRequest(); ++Step)
		{
			if (K.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond)
			{
				auto R = HKLoadoutParity::Reply(K, false);
				if (Picks == 1 && !bNullifiedSeat1 && K.GetOpenRequest().ResponderSeat == 2)
				{
					R.bAccept = true;
					R.ChosenEntityCardId = Nullify2;
					bNullifiedSeat1 = true;
				}
				if (!TestTrue(TEXT("五谷无懈应答"), K.SubmitDecision(R, Err))) return false;
			}
			else if (K.GetOpenFlowRequestKind() == EHKFlowRequestKind::HarvestPickCard)
			{
				auto Pick = HKLoadoutParity::Reply(K, true);
				Pick.ChosenEntityCardId = K.GetActiveHarvestPool()[0];
				if (!TestTrue(TEXT("五谷选牌"), K.SubmitDecision(Pick, Err))) return false;
				++Picks;
			}
			else
			{
				if (!TestTrue(TEXT("其他请求放弃"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err))) return false;
			}
		}
		TestTrue(TEXT("席 1 五谷被无懈"), bNullifiedSeat1);
		TestEqual(TEXT("仅 2 席选牌"), Picks, 2);
		TestTrue(TEXT("公开池清空"), K.GetActiveHarvestPool().IsEmpty());
		// 弃牌增量：无懈牌 1 + 五谷底牌 1 + 剩余池牌 1 = 3 张。
		TestEqual(TEXT("五谷底牌与剩余池牌均入弃堆"), K.GetZones().GetDiscardPile().Num(), DiscardBefore + 3);
		TestTrue(TEXT("五谷底牌在弃堆"), K.GetZones().GetDiscardPile().Contains(HarvestId));
		TestTrue(TEXT("借刀五谷守恒"), K.GetZones().VerifyConservation(Err));
	}

	// 6. 嵌套攻击返回外层原攻击重签新号 + 决斗轮询交替出杀。
	{
		FHKBattleFlowStartConfig NestCfg = HeroKillS28ACoreTests::MakeConfig(28215ULL, 3, true);
		NestCfg.Deck.Entries[0].CardId = TEXT("CARD_STRIKE");
		// A03 目标确定时触发席 2 向同一目标席 1 压入内层嵌套攻击，核实栈深增至 2、内层先结清扣 1 血、弹出恢复外层重签新号再扣 1 血。
		FHKFlowListenerSpec NestHit;
		NestHit.Registration.OwnerSeat = 2; NestHit.Registration.SkillId = TEXT("SK_NEST_STRIKE_28A");
		NestHit.Registration.HandlerId = TEXT("EFF_NEST_S"); NestHit.Registration.ListenMoment = EHKAtomicMoment::A03;
		NestHit.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
		NestHit.Registration.EffectTargetRule = EHKEffectTargetRule::FactAffected;
		NestHit.Registration.bMandatory = true; NestHit.Registration.LimitPerTurn = 1;
		NestHit.Action = EHKFlowListenerAction::CounterStrikeBack;
		NestCfg.Listeners.Add(NestHit);
		FHKBattleFlowKernel NK;
		if (!TestTrue(TEXT("嵌套攻击局开局"), NK.TryStart(NestCfg, Err))) return false;
		FHKStrikeActionInput OuterIn; OuterIn.AttackerSeat = 0; OuterIn.BackingCardIds = { NK.GetZones().GetHandCards(0)[0] }; OuterIn.TargetSeats = { 1 };
		uint64 Ev = 0ULL;
		if (!TestTrue(TEXT("发起外层攻击触发内层嵌套攻击"), NK.TryBeginStrike(OuterIn, Ev, Err))) return false;
		TestTrue(TEXT("嵌套攻击压栈深度 >= 2"), NK.GetFrameStackDepth() >= 2);
		TestEqual(TEXT("内层挂起于席 1 出闪"), NK.GetOpenFlowRequestKind(), EHKFlowRequestKind::StrikeDodge);
		TestEqual(TEXT("内层应答席为 1"), NK.GetOpenRequest().ResponderSeat, 1);
		const uint64 InnerSeq = NK.GetOpenRequest().RequestSeq;
		TestTrue(TEXT("内层放弃出闪扣 1 血"), NK.SubmitDecision(HKLoadoutParity::Reply(NK, false), Err));
		TestEqual(TEXT("内层扣血至 3"), NK.FindPlayer(1)->CurrentHp, 3);
		TestEqual(TEXT("弹出恢复外层攻击仍问席 1 出闪"), NK.GetOpenFlowRequestKind(), EHKFlowRequestKind::StrikeDodge);
		TestEqual(TEXT("外层应答席仍为 1"), NK.GetOpenRequest().ResponderSeat, 1);
		TestTrue(TEXT("外层恢复重签更大 RequestSeq"), NK.GetOpenRequest().RequestSeq > InnerSeq);
		TestTrue(TEXT("外层放弃出闪再扣 1 血"), NK.SubmitDecision(HKLoadoutParity::Reply(NK, false), Err));
		TestEqual(TEXT("外层扣血至 2"), NK.FindPlayer(1)->CurrentHp, 2);
		TestEqual(TEXT("嵌套双杀结清清栈"), NK.GetFrameStackDepth(), 0);
		TestTrue(TEXT("嵌套攻击守恒"), NK.GetZones().VerifyConservation(Err));

		// 决斗轮询：席 0 决斗席 2 -> 席 2 交杀 -> 轮换至席 0 -> 席 0 放弃受 1 伤。
		FHKBattleFlowStartConfig DuelCfg = HeroKillS28ACoreTests::MakeConfig(28216ULL, 3, true);
		DuelCfg.Deck.Entries[0].CardId = TEXT("CARD_DUEL");
		DuelCfg.Deck.Entries[2].CardId = TEXT("CARD_STRIKE");
		FHKBattleFlowKernel DK;
		if (!TestTrue(TEXT("决斗轮询局开局"), DK.TryStart(DuelCfg, Err))) return false;
		const int32 DuelCard = DK.GetZones().GetHandCards(0)[0];
		const int32 Seat2Strike = DK.GetZones().GetHandCards(2)[0];
		FHKTrickActionInput DuelIn; DuelIn.ActorSeat = 0; DuelIn.Kind = EHKTrickKind::Duel; DuelIn.EffectiveCardId = TEXT("CARD_DUEL");
		DuelIn.BackingCardIds = { DuelCard }; DuelIn.TargetSeats = { 2 }; DuelIn.Amount = 1;
		if (!TestTrue(TEXT("发起决斗"), DK.TryBeginTrick(DuelIn, Ev, Err))) return false;
		while (DK.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond)
		{
			TestTrue(TEXT("跳过决斗无懈"), DK.SubmitDecision(HKLoadoutParity::Reply(DK, false), Err));
		}
		TestEqual(TEXT("决斗先问席 2"), DK.GetOpenFlowRequestKind(), EHKFlowRequestKind::DuelResponseSlash);
		TestEqual(TEXT("先问席 2 出杀"), DK.GetOpenRequest().ResponderSeat, 2);
		auto DuelS2 = HKLoadoutParity::Reply(DK, true); DuelS2.ChosenEntityCardId = Seat2Strike;
		TestTrue(TEXT("席 2 交杀响应"), DK.SubmitDecision(DuelS2, Err));
		TestEqual(TEXT("轮换至席 0 出杀"), DK.GetOpenRequest().ResponderSeat, 0);
		TestTrue(TEXT("席 0 放弃受 1 伤"), DK.SubmitDecision(HKLoadoutParity::Reply(DK, false), Err));
		TestEqual(TEXT("席 0 扣 1 血"), DK.FindPlayer(0)->CurrentHp, 3);
		TestEqual(TEXT("决斗后栈清空"), DK.GetFrameStackDepth(), 0);
		TestTrue(TEXT("决斗轮询守恒"), DK.GetZones().VerifyConservation(Err));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28AJudgmentAndDelayedTest, "HeroKill.S28A.Judgment.FourStepCancelModifyArmorAndDelayed", HeroKillS28ACoreTests::Flags)
bool FHeroKillS28AJudgmentAndDelayedTest::RunTest(const FString& Parameters)
{
	FString Err;
	// 1. 原防具改判放弃 + 翻前取消费用、禁重判（本次禁重判、下一次独立机会恢复）。
	{
		FHKBattleFlowStartConfig Cfg = HeroKillS28ACoreTests::MakeConfig(2822ULL, 2, true);
		Cfg.SeatProfiles.FindOrAdd(1).bHasArmorDodgeJudge = true;
		Cfg.SeatProfiles.FindOrAdd(0).bHasJudgeModify = true;
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
		FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; In.TargetSeats = { 1 };
		uint64 Ev = 0ULL;
		TestTrue(TEXT("出杀"), K.TryBeginStrike(In, Ev, Err));
		FHKFlowDecisionSubmission Armor = HKLoadoutParity::Reply(K, true); Armor.bUseArmorZeroBacking = true;
		TestTrue(TEXT("席1发动防具判定，触发改判窗"), K.SubmitDecision(Armor, Err));
		TestEqual(TEXT("挂起于改判"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::JudgeModifyCard);
		TestTrue(TEXT("席0放弃改判，防具判红免伤"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		TestEqual(TEXT("席1免伤保持4血"), K.FindPlayer(1)->CurrentHp, 4);

		auto Cancel = Cfg;
		Cancel.Deck.Entries[0].CardId = TEXT("CARD_STRIKE");
		Cancel.Deck.Entries[2].CardId = TEXT("CARD_STRIKE");
		Cancel.Deck.Entries[4].CardId = TEXT("CARD_STRIKE");
		Cancel.OpeningCardsPerSeat = 3;
		Cancel.SeatProfiles.FindOrAdd(0).bHasBeforeJudgeCancel = true;
		FHKBattleFlowKernel B;
		if (!TestTrue(TEXT("取消局开局"), B.TryStart(Cancel, Err))) return false;
		In.BackingCardIds = { B.GetZones().GetHandCards(0)[0] };
		if (!TestTrue(TEXT("取消局出杀"), B.TryBeginStrike(In, Ev, Err))) return false;
		auto Start = HKLoadoutParity::Reply(B, true);
		Start.bUseArmorZeroBacking = true;
		if (!TestTrue(TEXT("防具触发翻前窗口"), B.SubmitDecision(Start, Err) && B.HasOpenRequest())) return false;
		const auto Before = B.GetZones().GetDrawPile();
		auto Pay = HKLoadoutParity::Reply(B, true);
		TestFalse(TEXT("未付费不能取消"), B.SubmitDecision(Pay, Err));
		TestEqual(TEXT("取消保留原号"), B.GetOpenRequest().RequestSeq, Pay.RequestSeq);
		Pay.ChosenEntityCardId = B.GetZones().GetHandCards(0)[0];
		TestTrue(TEXT("翻前取消"), B.SubmitDecision(Pay, Err));
		TestTrue(TEXT("费用入弃堆"), B.GetZones().GetDiscardPile().Contains(Pay.ChosenEntityCardId));
		TestEqual(TEXT("不翻牌"), B.GetZones().GetDrawPile(), Before);
		TestEqual(TEXT("无改判"), B.CountFactsByMoment(EHKAtomicMoment::J04), 0);
		TestEqual(TEXT("防具取消不计判定结果 J07"), B.CountFactsByMoment(EHKAtomicMoment::J07), 0);
		TestEqual(TEXT("恢复出闪"), B.GetOpenFlowRequestKind(), EHKFlowRequestKind::StrikeDodge);
		// B192：同一防御机会禁止再次防具判定，保留原号。
		auto RetryArmor = HKLoadoutParity::Reply(B, true);
		RetryArmor.bUseArmorZeroBacking = true;
		TestFalse(TEXT("本次机会禁止防具重判"), B.SubmitDecision(RetryArmor, Err));
		TestEqual(TEXT("拒重判保留原号"), B.GetOpenRequest().RequestSeq, RetryArmor.RequestSeq);
		TestTrue(TEXT("放弃出闪承伤结束第一次杀"), HKLoadoutParity::DeclineAll(B, Err));
		TestEqual(TEXT("席 1 扣 1 血"), B.FindPlayer(1)->CurrentHp, 3);
		// 下一次独立进攻机会允许防具再次判定（B192）。
		TestTrue(TEXT("推进至下一轮席 0 出牌"), HeroKillS28ACoreTests::AdvanceToNextTurn(B, Err)
			&& HeroKillS28ACoreTests::AdvanceToNextTurn(B, Err)
			&& B.TryAdvancePhase(Err) && B.TryAdvancePhase(Err) && B.TryAdvancePhase(Err));
		int32 SecondStrike = FHeroKillEntityCard::InvalidEntityCardId;
		for (int32 Id : B.GetZones().GetHandCards(0))
		{
			if (const auto* C = B.GetZones().FindEntityCard(Id)) { if (C->CardId == TEXT("CARD_STRIKE")) { SecondStrike = Id; break; } }
		}
		if (!TestTrue(TEXT("找到第二张杀"), SecondStrike != FHeroKillEntityCard::InvalidEntityCardId)) return false;
		In.BackingCardIds = { SecondStrike };
		TestTrue(TEXT("第二次独立出杀"), B.TryBeginStrike(In, Ev, Err));
		auto SecondArmor = HKLoadoutParity::Reply(B, true);
		SecondArmor.bUseArmorZeroBacking = true;
		TestTrue(TEXT("新机会允许防具重新判定"), B.SubmitDecision(SecondArmor, Err));
		TestEqual(TEXT("防具再次进入翻前取消窗"), B.GetOpenFlowRequestKind(), EHKFlowRequestKind::JudgeBeforeCancel);
		TestTrue(TEXT("结清第二次杀"), HKLoadoutParity::DeclineAll(B, Err));
		TestTrue(TEXT("防具局守恒"), K.GetZones().VerifyConservation(Err) && B.GetZones().VerifyConservation(Err));
	}

	// 2. 技能判定翻前取消（B191 本回合封锁该来源，回合末解除）。
	{
		FHKBattleFlowStartConfig Cfg = HeroKillS28ACoreTests::MakeConfig(28221ULL, 2, true);
		Cfg.SeatProfiles.FindOrAdd(0).bHasBeforeJudgeCancel = true;
		FHKFlowListenerSpec JSkill;
		JSkill.Registration.OwnerSeat = 1;
		JSkill.Registration.SkillId = TEXT("SK_JUDGE_LOCK_28A");
		JSkill.Registration.HandlerId = TEXT("EFF_JDRAW");
		JSkill.Registration.ListenMoment = EHKAtomicMoment::H08;
		JSkill.Registration.SubscriptionRelation = EHKSubscriptionRelation::FinalDamaged;
		JSkill.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		JSkill.Registration.bMandatory = true;
		JSkill.Action = EHKFlowListenerAction::JudgmentDraw;
		JSkill.JudgmentColor = EHeroKillCardColor::Red;
		Cfg.Listeners.Add(JSkill);
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("技能取消局开局"), K.TryStart(Cfg, Err))) return false;
		uint64 SrcId = 0ULL;
		for (const auto& Inst : K.GetRegistry().GetAllInstances())
		{
			if (Inst.Spec.SkillId == TEXT("SK_JUDGE_LOCK_28A")) { SrcId = Inst.SourceInstanceId; break; }
		}
		FHKDamageInput Dmg; Dmg.SourceSeat = 0; Dmg.TargetSeat = 1; Dmg.BaseAmount = 1;
		uint64 Ev = 0ULL;
		TestTrue(TEXT("第一次伤害触发技能判定"), K.TryBeginDamage(Dmg, Ev, Err));
		TestEqual(TEXT("进入技能判定翻前取消"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::JudgeBeforeCancel);
		auto Pay = HKLoadoutParity::Reply(K, true);
		Pay.ChosenEntityCardId = K.GetZones().GetHandCards(0)[0];
		TestTrue(TEXT("席 0 付牌取消技能判定"), K.SubmitDecision(Pay, Err));
		TestTrue(TEXT("B191 本回合封锁该技能来源"), K.GetRegistry().FindInstance(SrcId)->DisableTokens.Contains(TEXT("JudgeCancelTurnLock")));
		TestEqual(TEXT("取消不产 J04 翻牌"), K.CountFactsByMoment(EHKAtomicMoment::J04), 0);
		TestEqual(TEXT("取消不计判定失败 J07"), K.CountFactsByMoment(EHKAtomicMoment::J07), 0);
		TestEqual(TEXT("产出 J03 取消事实"), K.CountFactsByMoment(EHKAtomicMoment::J03), 1);
		// 同回合再受伤不再触发该技能判定。
		TestTrue(TEXT("同回合第二次伤害"), K.TryBeginDamage(Dmg, Ev, Err));
		TestFalse(TEXT("封锁期间不再打开判定窗口"), K.HasOpenRequest());
		// 推进至回合末后自动解除封锁，且新回合受伤可再次触发该技能判定。
		TestTrue(TEXT("推进至下回合"), HeroKillS28ACoreTests::AdvanceToNextTurn(K, Err));
		TestFalse(TEXT("回合末解除 B191 封锁"), K.GetRegistry().FindInstance(SrcId)->DisableTokens.Contains(TEXT("JudgeCancelTurnLock")));
		TestTrue(TEXT("新回合解封后再次受伤重新打开判定"), K.TryBeginDamage(Dmg, Ev, Err) && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::JudgeBeforeCancel);
		TestTrue(TEXT("结清新回合判定"), HKLoadoutParity::DeclineAll(K, Err));
		TestTrue(TEXT("技能取消局守恒"), K.GetZones().VerifyConservation(Err));
	}

	// 3. 逐人改判顺序 + 有效花色覆盖（不改实体原花色）+ 取最终牌（不误弃）+ 无牌 B112。
	{
		FHKBattleFlowStartConfig Cfg = HeroKillS28ACoreTests::MakeConfig(28222ULL, 3, true);
		Cfg.Deck.Entries[1].Suit = EHeroKillCardSuit::Spade; // 席 1 手牌为黑桃
		Cfg.SeatProfiles.FindOrAdd(1).bHasJudgeModify = true;
		Cfg.SeatProfiles.FindOrAdd(2).bHasJudgeModify = true;
		Cfg.SeatProfiles.FindOrAdd(0).EffectiveSuitOverride = EHeroKillCardSuit::Heart;
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("改判局开局"), K.TryStart(Cfg, Err))) return false;
		const int32 ModCard = K.GetZones().GetHandCards(1)[0];
		const int32 OrigFlip = K.GetZones().GetDrawPile()[0];
		FHKJudgmentInput JIn; JIn.JudgeSeat = 0; JIn.RequiredSuit = EHeroKillCardSuit::Heart;
		JIn.bAllowTakeFinalCard = true; JIn.TakeFinalCardSeat = 0;
		uint64 Ev = 0ULL;
		TestTrue(TEXT("发起可改判可取牌判定"), K.TryBeginJudgment(JIn, Ev, Err));
		TestEqual(TEXT("先问席 1 改判"), K.GetOpenRequest().ResponderSeat, 1);
		auto Mod = HKLoadoutParity::Reply(K, true); Mod.ChosenEntityCardId = ModCard;
		TestTrue(TEXT("席 1 用黑桃牌改判"), K.SubmitDecision(Mod, Err));
		TestTrue(TEXT("旧翻牌立即入弃堆"), K.GetZones().GetDiscardPile().Contains(OrigFlip));
		TestEqual(TEXT("次问席 2 改判"), K.GetOpenRequest().ResponderSeat, 2);
		TestTrue(TEXT("席 2 看到最新改判牌"), K.GetOpenRequest().Options.Num() > 0 && K.GetOpenRequest().Options[0].PublicEntityCardId == ModCard);
		TestTrue(TEXT("席 2 放弃改判"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		TestTrue(TEXT("J07 有效花色覆盖为红桃命中成功"), K.GetPublishedFacts().ContainsByPredicate([&](const FHKAtomicFactRecord& F)
		{
			return F.Moment == EHKAtomicMoment::J07 && F.Amount == static_cast<int32>(EHKJudgmentOutcome::Matched);
		}));
		TestEqual(TEXT("打开最终牌取牌窗"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::JudgeTakeCard);
		TestTrue(TEXT("席 0 取得最终牌"), K.SubmitDecision(HKLoadoutParity::Reply(K, true), Err));
		TestEqual(TEXT("判定结清返回 Matched"), K.GetLastJudgmentResultCode(), static_cast<int32>(EHKJudgmentOutcome::Matched));
		TestTrue(TEXT("最终牌在席 0 手牌且未误弃"), K.GetZones().GetHandCards(0).Contains(ModCard) && !K.GetZones().GetDiscardPile().Contains(ModCard));
		TestEqual(TEXT("实体原始花色保持黑桃"), K.GetZones().FindEntityCard(ModCard)->Suit, EHeroKillCardSuit::Spade);
		TestTrue(TEXT("改判局守恒"), K.GetZones().VerifyConservation(Err));

		// 无牌可判 B112：不开改判、不算失败。
		FHKBattleFlowStartConfig EmptyCfg = HeroKillS28ACoreTests::MakeConfig(28223ULL, 2, true);
		EmptyCfg.OpeningCardsPerSeat = 1;
		EmptyCfg.Deck.Entries.SetNum(2);
		EmptyCfg.Deck.ExpectedTotalCount = 2;
		EmptyCfg.Deck.bAllowDiscardRecycle = false;
		EmptyCfg.SeatProfiles.FindOrAdd(1).bHasJudgeModify = true;
		FHKBattleFlowKernel E;
		if (!TestTrue(TEXT("双空局开局"), E.TryStart(EmptyCfg, Err))) return false;
		FHKJudgmentInput EmptyJ; EmptyJ.JudgeSeat = 0; EmptyJ.RequiredSuit = EHeroKillCardSuit::Heart;
		TestTrue(TEXT("双空判定执行"), E.TryBeginJudgment(EmptyJ, Ev, Err));
		TestFalse(TEXT("无牌可判不开改判窗"), E.HasOpenRequest());
		TestEqual(TEXT("返回 B112 无牌码"), E.GetLastJudgmentResultCode(), static_cast<int32>(EHKJudgmentOutcome::NoCardB112));
		TestFalse(TEXT("无牌不计判定失败 Unmatched"), E.GetPublishedFacts().ContainsByPredicate([](const FHKAtomicFactRecord& F)
		{
			return F.Moment == EHKAtomicMoment::J07 && F.Amount == static_cast<int32>(EHKJudgmentOutcome::Unmatched);
		}));
		TestEqual(TEXT("无牌无改判事实"), E.CountFactsByMoment(EHKAtomicMoment::J06), 0);
	}

	// 4. 延时同名禁重 + 雷伤救回取得致伤牌 + 雷传递重绑 + 无接收者留原席防死循环。
	{
		// 4A. 同名禁重 + 雷伤救回后取得致伤雷牌（不误弃）。
		FHKBattleFlowStartConfig Cfg = HeroKillS28ACoreTests::MakeConfig(28224ULL, 3, true);
		Cfg.Deck.Entries[0].CardId = TEXT("CARD_LIGHTNING");
		Cfg.Deck.Entries[3].CardId = TEXT("CARD_LIGHTNING");
		Cfg.Deck.Entries[1].CardId = TEXT("CARD_PEACH");
		Cfg.CardEffectParamsByCardId.FindOrAdd(TEXT("CARD_PEACH")).Heal = 1;
		Cfg.Deck.Entries[6].Suit = EHeroKillCardSuit::Spade; // 黑桃 7 必中雷击
		Cfg.Seats[1].InitialHp = 3; // 雷击 3 点致濒死
		FHKFlowListenerSpec TakeThunder;
		TakeThunder.Registration.OwnerSeat = 1;
		TakeThunder.Registration.SkillId = TEXT("SK_TAKE_THUNDER");
		TakeThunder.Registration.HandlerId = TEXT("EFF_TAKE_BASE");
		TakeThunder.Registration.ListenMoment = EHKAtomicMoment::H09;
		TakeThunder.Registration.SubscriptionRelation = EHKSubscriptionRelation::FinalDamaged;
		TakeThunder.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		TakeThunder.Registration.bMandatory = true;
		TakeThunder.Action = EHKFlowListenerAction::ClaimSettlementBaseCard;
		Cfg.Listeners.Add(TakeThunder);
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("雷伤取牌局开局"), K.TryStart(Cfg, Err))) return false;
		const int32 L1 = K.GetZones().GetHandCards(0)[0];
		const int32 L2 = K.GetZones().GetHandCards(0)[1];
		const int32 Peach1 = K.GetZones().GetHandCards(1)[0];
		TestTrue(TEXT("放第一张手捧雷至席 1"), K.TryPlaceDelayedTrick(0, 1, L1, TEXT("CARD_LIGHTNING"), true, Err));
		TestFalse(TEXT("同名延时牌禁重"), K.TryPlaceDelayedTrick(0, 1, L2, TEXT("CARD_LIGHTNING"), true, Err));
		TestTrue(TEXT("推进至席 1 判定阶段"), HeroKillS28ACoreTests::AdvanceToNextTurn(K, Err) && K.TryAdvancePhase(Err));
		while (K.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond)
		{
			TestTrue(TEXT("跳过雷无懈"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
		}
		TestEqual(TEXT("雷击 3 伤致席 1 濒死"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::DyingRescue);
		auto Rescue = HKLoadoutParity::Reply(K, true); Rescue.ChosenEntityCardId = Peach1;
		TestTrue(TEXT("席 1 吃桃自救"), K.SubmitDecision(Rescue, Err));
		TestTrue(TEXT("救回后取得致伤雷牌入手且未被误弃"), K.GetZones().GetHandCards(1).Contains(L1) && !K.GetZones().GetDiscardPile().Contains(L1));
		TestEqual(TEXT("席 1 救回 1 血"), K.FindPlayer(1)->CurrentHp, 1);
		TestTrue(TEXT("雷伤取牌守恒"), K.GetZones().VerifyConservation(Err));

		// 4B. 雷传递重绑（0 -> 1）与无合法接收者留原席防死循环。
		FHKBattleFlowStartConfig PassCfg = HeroKillS28ACoreTests::MakeConfig(28225ULL, 3, true);
		PassCfg.Deck.Entries[0].CardId = TEXT("CARD_LIGHTNING");
		PassCfg.Deck.Entries[6].Suit = EHeroKillCardSuit::Heart; // 红桃安全，触发传递
		FHKBattleFlowKernel P;
		if (!TestTrue(TEXT("雷传递局开局"), P.TryStart(PassCfg, Err))) return false;
		const int32 LPass = P.GetZones().GetHandCards(0)[0];
		TestTrue(TEXT("席 0 置雷于自身"), P.TryPlaceDelayedTrick(0, 0, LPass, TEXT("CARD_LIGHTNING"), true, Err));
		uint64 Ev = 0ULL;
		TestTrue(TEXT("席 0 结算雷安全传递"), P.TryBeginDelayedJudgmentPhase(0, Ev, Err) && HKLoadoutParity::DeclineAll(P, Err));
		TestTrue(TEXT("雷已传至席 1 判定区并重绑"), P.GetZones().GetJudgmentCards(1).Contains(LPass) && P.GetZones().GetJudgmentCards(0).IsEmpty());
		TestTrue(TEXT("J11 记录从席 0 传至席 1"), P.GetPublishedFacts().ContainsByPredicate([&](const FHKAtomicFactRecord& F)
		{
			return F.Moment == EHKAtomicMoment::J11 && F.UnitIndex == static_cast<uint64>(LPass)
				&& F.Participants.ActorSeat == 0 && F.Participants.AffectedSeat == 1;
		}));

		FHKBattleFlowStartConfig StayCfg = HeroKillS28ACoreTests::MakeConfig(28226ULL, 3, true);
		StayCfg.Deck.Entries[6].Suit = EHeroKillCardSuit::Heart;
		FHKBattleFlowKernel S;
		if (!TestTrue(TEXT("雷留原席局开局"), S.TryStart(StayCfg, Err))) return false;
		const int32 S0 = S.GetZones().GetHandCards(0)[0];
		const int32 S1 = S.GetZones().GetHandCards(1)[0];
		const int32 S2 = S.GetZones().GetHandCards(2)[0];
		TestTrue(TEXT("三席各布同名雷"), S.TestOnly_PlaceDelayedTrickSetup(0, S0, TEXT("CARD_LIGHTNING"), true, Err)
			&& S.TestOnly_PlaceDelayedTrickSetup(1, S1, TEXT("CARD_LIGHTNING"), true, Err)
			&& S.TestOnly_PlaceDelayedTrickSetup(2, S2, TEXT("CARD_LIGHTNING"), true, Err));
		TestTrue(TEXT("推进至席 1 判定阶段无接收者留原席"), HeroKillS28ACoreTests::AdvanceToNextTurn(S, Err)
			&& S.TryAdvancePhase(Err) && HKLoadoutParity::DeclineAll(S, Err));
		TestTrue(TEXT("S1 留回原席 1 且无死循环"), S.GetZones().GetJudgmentCards(1).Contains(S1) && !S.HasOpenRequest());
		TestEqual(TEXT("正常进入判定阶段"), S.GetPhase(), EHeroKillTurnPhase::Judgment);
		TestTrue(TEXT("雷留原席守恒"), S.GetZones().VerifyConservation(Err));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28ASixPhaseSuspendTest, "HeroKill.S28A.Phases.SixPhaseSuspendAndResume", HeroKillS28ACoreTests::Flags)
bool FHeroKillS28ASixPhaseSuspendTest::RunTest(const FString& Parameters)
{
	FString Err;
	// 1. 开始阶段挂起恢复并完成正常摸牌进入出牌。
	{
		FHeroKillSkillDefinition Sk = HKLoadoutParity::MakeSkill(TEXT("SK_S28A_PH"), EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("OnPhaseStart"), TEXT("Self"), 9999,
			HKLoadoutParity::MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
		FHKLoadoutTestRequest Req = HeroKillS21TestInternal::MakeBaseRequest(2823ULL, 2823ULL, { TEXT("SK_S28A_PH") }, {}, { { TEXT("SK_S28A_PH"), Sk } });
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("六阶段开局"), K.TryStart(HKLoadoutParity::MakeConfig(Req, false), Err))) return false;
		TestTrue(TEXT("推进触发阶段挂起"), HKLoadoutParity::AdvanceToSkillAsk(K, Err));
		TestTrue(TEXT("结清阶段挂起并推进至出牌"), HKLoadoutParity::AdvanceToPlay(K, Err));
		TestEqual(TEXT("恢复进入出牌阶段"), K.GetPhase(), EHeroKillTurnPhase::Play);
		TestEqual(TEXT("正常摸牌一次"), K.CountFactsByMoment(EHKAtomicMoment::D05), 1);
		TestEqual(TEXT("摸牌计数"), K.FindPlayer(0)->PerTurnCounter, 1);
		TestFalse(TEXT("无挂起"), K.HasOpenRequest());
		TestTrue(TEXT("实体守恒"), K.GetZones().VerifyConservation(Err));
	}

	// 2. 摸牌替代 D01、弃牌后挂起换牌（旧号拒绝）、结束阶段选席跳整回合与跳席清到期。
	{
		FHKBattleFlowStartConfig Cfg = HeroKillS28ACoreTests::MakeConfig(28231ULL, 3, false);
		Cfg.Deck.Entries[0].CardId = TEXT("CARD_DEMO_DELAY_SKIP");
		auto AddHook = [&](const TCHAR* Id, EHKAtomicMoment Moment, EHKFlowListenerAction Action)
		{
			FHKFlowListenerSpec H;
			H.Registration.OwnerSeat = 0; H.Registration.SkillId = Id; H.Registration.HandlerId = TEXT("EFF_PH");
			H.Registration.ListenMoment = Moment; H.Registration.SubscriptionRelation = EHKSubscriptionRelation::Actor;
			H.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
			H.bAskConfirm = true; H.Action = Action; H.IntParam = 1;
			return Cfg.Listeners.Add(H);
		};
		AddHook(TEXT("SK_DRAW_REPLACE"), EHKAtomicMoment::D01, EHKFlowListenerAction::ReplaceNormalDraw);
		const int32 PostIdx = AddHook(TEXT("SK_POST_DISCARD"), EHKAtomicMoment::T06, EHKFlowListenerAction::DrawCards);
		Cfg.Listeners[PostIdx].RequiredPhase = EHeroKillTurnPhase::Discard;
		const int32 EndIdx = AddHook(TEXT("SK_END_SKIP"), EHKAtomicMoment::T08, EHKFlowListenerAction::ScheduleSkipSeatFullTurn);
		Cfg.Listeners[EndIdx].Registration.EffectTargetRule = EHKEffectTargetRule::DeferredSelect;

		FHKBattleFlowKernel B;
		if (!TestTrue(TEXT("六阶段完整链开局"), B.TryStart(Cfg, Err))) return false;
		const int32 HandBeforeDraw = B.GetZones().GetHandCards(0).Num();
		TestTrue(TEXT("进判定与摸牌挂起"), B.TryAdvancePhase(Err) && B.TryAdvancePhase(Err));
		TestEqual(TEXT("替摸挂起"), B.GetOpenRequest().PromptKey, FString(TEXT("SK_DRAW_REPLACE")));
		TestTrue(TEXT("确认替摸"), B.SubmitDecision(HKLoadoutParity::Reply(B, true), Err));
		TestEqual(TEXT("替摸后不补常规摸牌"), B.GetZones().GetHandCards(0).Num(), HandBeforeDraw);
		TestEqual(TEXT("产出 D02 替代摸牌"), B.CountFactsByMoment(EHKAtomicMoment::D02), 1);
		TestEqual(TEXT("常规 D05 为零"), B.CountFactsByMoment(EHKAtomicMoment::D05), 0);
		TestEqual(TEXT("处于摸牌阶段"), B.GetPhase(), EHeroKillTurnPhase::Draw);

		TestTrue(TEXT("摸牌进出牌再进弃牌"), B.TryAdvancePhase(Err) && B.GetPhase() == EHeroKillTurnPhase::Play);
		const int32 DelayCardId = B.GetZones().GetHandCards(0)[0];
		TestTrue(TEXT("席 0 合法对席 1 放延时牌（验证被跳席延时顺延）"), B.TryPlaceDelayedTrick(0, 1, DelayCardId, TEXT("CARD_DEMO_DELAY_SKIP"), false, Err));
		TestTrue(TEXT("结束出牌进入弃牌"), B.TryEndPlay(0, Err));
		const int32 TopCard = B.GetZones().GetDrawPile()[0];
		TestTrue(TEXT("弃牌结束触发弃后换牌挂起"), B.TryAdvancePhase(Err));
		TestEqual(TEXT("弃后挂起"), B.GetOpenRequest().PromptKey, FString(TEXT("SK_POST_DISCARD")));
		const auto PostReply = HKLoadoutParity::Reply(B, true);
		TestTrue(TEXT("确认弃后摸 1 换牌"), B.SubmitDecision(PostReply, Err));
		TestFalse(TEXT("旧号拒绝重换"), B.SubmitDecision(PostReply, Err));
		TestTrue(TEXT("牌顶实体入手"), B.GetZones().GetHandCards(0).Contains(TopCard));
		TestEqual(TEXT("手牌数量正确（放置延时-1后换牌+1）"), B.GetZones().GetHandCards(0).Num(), HandBeforeDraw);
		TestEqual(TEXT("恢复进入结束阶段"), B.GetPhase(), EHeroKillTurnPhase::End);

		FHKFlowTurnStatus Exp;
		Exp.StatusId = TEXT("ST_TEMP_28A");
		Exp.OwnerSeat = 1;
		Exp.AnchorSeat = 1;
		Exp.bExpireOnAnchorTurnArrive = true;
		TestTrue(TEXT("给席 1 添加到点过期状态"), B.TryAddTurnStatus(Exp, Err));
		TestTrue(TEXT("结束阶段触发选席跳回合"), B.TryAdvancePhase(Err));
		TestEqual(TEXT("T08 选席挂起"), B.GetOpenRequest().PromptKey, FString(TEXT("SK_END_SKIP")));
		auto EndChoice = HKLoadoutParity::Reply(B, true);
		EndChoice.ChosenTargetSeat = 1;
		TestTrue(TEXT("选择跳过席 1 整回合"), B.SubmitDecision(EndChoice, Err));
		TestEqual(TEXT("跳整回合后顺延至席 2"), B.GetTurnOwnerSeat(), 2);
		TestEqual(TEXT("跳席仍清理到期状态"), B.GetActiveTurnStatuses().Num(), 0);
		TestEqual(TEXT("发布 T10 跳整回合"), B.CountFactsByMoment(EHKAtomicMoment::T10), 1);
		TestTrue(TEXT("被跳席 1 的延时牌原位顺延"), B.GetZones().GetJudgmentCards(1).Contains(DelayCardId));
		TestEqual(TEXT("被跳席 1 未提前翻牌"), B.CountFactsByMoment(EHKAtomicMoment::J04), 0);
		TestTrue(TEXT("六阶段完整链守恒"), B.GetZones().VerifyConservation(Err));
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
