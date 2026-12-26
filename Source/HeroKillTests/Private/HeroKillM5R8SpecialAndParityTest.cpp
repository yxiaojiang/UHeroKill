// 版权与工程归属：HeroKill
// 职责：覆盖 Step M5 第 8 轮第 3 批专项验证（攻心 32D-10~13 重建、舍身 009-R2-N1 重建与嵌套选择、目录与观察者公开投影、28C-11 实战补证、装备监听与五窗配装换卸对照）。
// 依赖：UE AutomationTest、HeroKillLoadoutParityFixture.h、HKAtomicCatalog.h、HKBattleFlowKernel.h。
// 生命周期边界：纯内存 Editor 自动化测试，不改动旧核与 174 批准测试。

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "HeroKillFlowTestHelpers.h"
#include "HeroKillLoadoutParityFixture.h"
#include "Kernel/HKAtomicCatalog.h"
#include "Kernel/HKBattleFlowKernel.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillM5R8SpecialTests
{
	static constexpr int32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	struct FDeckEntry
	{
		FString CardId;
		EHeroKillCardSuit Suit = EHeroKillCardSuit::Spade;
		int32 Rank = 5;
	};

	static FHKBattleFlowStartConfig MakeConfig(uint64 BattleId, int32 Seats, int32 OpeningCards, const TArray<FDeckEntry>& Cards)
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = BattleId;
		Cfg.BattleSeed = BattleId * 13ULL + 7ULL;
		Cfg.OpeningCardsPerSeat = OpeningCards;
		Cfg.BaseDrawPerTurn = 0;
		Cfg.bStartInPlayPhase = true;
		Cfg.Deck.DeckId = TEXT("DECK_M5R8_SPECIAL");
		Cfg.Deck.Name = TEXT("M5R8");
		Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.bShuffle = false;
		Cfg.Deck.bAllowDiscardRecycle = true;
		for (int32 i = 0; i < Seats; ++i)
		{
			FHKSeatStartConfig S;
			S.Seat = i;
			S.Faction = (i == 0) ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
			S.bIsHuman = (i == 0);
			S.MaxHp = 4;
			S.InitialHp = 4;
			Cfg.Seats.Add(S);
		}
		for (const FDeckEntry& E : Cards)
		{
			FHeroKillDeckEntry Spec;
			Spec.CardId = E.CardId;
			Spec.Suit = E.Suit;
			FHeroKillCardRank::TryCreatePhysical(E.Rank, Spec.Rank);
			Spec.Count = 1;
			Cfg.Deck.Entries.Add(Spec);
			++Cfg.Deck.ExpectedTotalCount;
		}
		return Cfg;
	}

	static FHKSourceRegistrationSpec MakeSpecialAuth(int32 OwnerSeat, const FString& SkillId, EHKSourceAuthPurpose Purpose, int32 MaxAssign = 2)
	{
		FHKSourceRegistrationSpec Spec;
		Spec.OwnerSeat = OwnerSeat;
		Spec.SkillId = SkillId;
		Spec.HandlerId = TEXT("AUTH_") + SkillId;
		Spec.Category = EHKSourceCategory::Innate;
		Spec.Channel = EHKSourceChannel::Active;
		Spec.bAllowZeroBacking = true;
		Spec.bSingleUseOpportunity = true;
		Spec.AllowedAuthPurposes = { Purpose };
		Spec.MaxAssignDrawCount = MaxAssign;
		return Spec;
	}

	static bool FindAuth(const FHKBattleFlowKernel& K, const FString& SkillId, uint64& OutId, uint32& OutGen)
	{
		for (const FHKSourceInstance& Inst : K.GetRegistry().GetAllInstances())
		{
			if (Inst.bActive && Inst.Spec.SkillId == SkillId)
			{
				OutId = Inst.SourceInstanceId;
				OutGen = Inst.SourceGeneration;
				return true;
			}
		}
		return false;
	}

	static FHKFlowDecisionSubmission MakeReply(const FHKBattleFlowKernel& K, bool bAccept)
	{
		FHKFlowDecisionSubmission Sub;
		Sub.BattleId = K.GetBattleId();
		Sub.RequestSeq = K.GetOpenRequest().RequestSeq;
		Sub.ResponderSeat = K.GetOpenRequest().ResponderSeat;
		Sub.Kind = K.GetOpenFlowRequestKind();
		Sub.bAccept = bAccept;
		return Sub;
	}
}

// 1. 攻心 32D-10~13 完整矩阵：发动者须有手牌、目标先猜锁 S14、盲抽暂存防强运换牌、有效花色揭示 S15、猜对无伤/猜错独立伤 1、杀伤印零判、存活交目标/死亡退发动者/终局优先
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHKM5R8Gongxin32DMatrixTest, "HeroKill.M5.R8.Special.Gongxin32DMatrix", HeroKillM5R8SpecialTests::Flags)
bool FHKM5R8Gongxin32DMatrixTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillM5R8SpecialTests;
	FString Err;
	uint64 Ev = 0ULL;

	// 1A. 拒绝校验：发动者无手牌、选自己均零副作用拒绝
	{
		auto Cfg = MakeConfig(830101ULL, 2, 0, { { TEXT("CARD_A"), EHeroKillCardSuit::Spade, 5 } });
		Cfg.AuthSources.Add(MakeSpecialAuth(0, TEXT("SK_GX_EMPTY"), EHKSourceAuthPurpose::SpecialGongxin));
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("无手牌攻心开局"), K.TryStart(Cfg, Err))) return false;
		FHKSpecialInteractionInput In;
		In.Kind = EHKSpecialInteractionKind::Gongxin; In.ActorSeat = 0; In.TargetSeat = 1; In.SourceKey = TEXT("SK_GX_EMPTY");
		FindAuth(K, TEXT("SK_GX_EMPTY"), In.SourceInstanceId, In.SourceGeneration);
		const auto IdsBefore = K.TestOnly_GetNextIds();
		TestFalse(TEXT("发动者无手牌拒绝攻心"), K.TryBeginSpecialInteraction(In, Ev, Err));
		TestEqual(TEXT("无手牌拒绝序号不变"), K.TestOnly_GetNextIds(), IdsBefore);

		In.TargetSeat = 0;
		TestFalse(TEXT("目标为自己拒绝攻心"), K.TryBeginSpecialInteraction(In, Ev, Err));
		TestEqual(TEXT("选自己拒绝序号不变"), K.TestOnly_GetNextIds(), IdsBefore);
	}

	// 1B. 固定同牌仅改猜测对照（猜对无伤交目标 vs 猜错独立伤 1、杀伤印零判、暂存药不可自救、救回交目标 / 死亡非终局退发动者 / 终局停派）
	enum class EGongxinBranch : uint8 { GuessRight, GuessWrongAlive, GuessWrongRescued, GuessWrongDeadNonTerminal, GuessWrongTerminal };
	for (EGongxinBranch Branch : { EGongxinBranch::GuessRight, EGongxinBranch::GuessWrongAlive,
		EGongxinBranch::GuessWrongRescued, EGongxinBranch::GuessWrongDeadNonTerminal, EGongxinBranch::GuessWrongTerminal })
	{
		const int32 SeatCount = (Branch == EGongxinBranch::GuessWrongTerminal) ? 2 : 3;
		auto Cfg = MakeConfig(830110ULL + static_cast<uint64>(Branch), SeatCount, 1, {
			{ TEXT("CARD_PEACH"), EHeroKillCardSuit::Spade, 7 }, // 席 0 手牌（黑桃药）
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 4 },  // 席 1 手牌
			{ TEXT("CARD_PEACH"), EHeroKillCardSuit::Heart, 6 }, // 席 2 手牌（友方救援药）
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 8 }
		});
		if (SeatCount == 3)
		{
			Cfg.Seats[1].Faction = EHeroKillBattleFaction::Enemy;
			Cfg.Seats[2].Faction = EHeroKillBattleFaction::Enemy;
		}
		Cfg.AuthSources.Add(MakeSpecialAuth(0, TEXT("SK_GX_CMP"), EHKSourceAuthPurpose::SpecialGongxin));
		// 挂杀伤限定概率印：攻心为 IndependentSkill 独立伤，必须零判定、零消耗技能流。
		FHKProbSourceSpec Greed; Greed.OwnerSeat = 0; Greed.SkillId = TEXT("SUP_GREED_GX"); Greed.HookKind = EHKProbHookKind::StrikeGreed;
		Greed.UnitKind = EHKProbUnitGranularity::PerTargetItem; Greed.BasePermyriad = 9999;
		Cfg.ProbSources.Add(Greed);

		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("攻心对照开局"), K.TryStart(Cfg, Err))) return false;
		if (Branch == EGongxinBranch::GuessWrongRescued || Branch == EGongxinBranch::GuessWrongDeadNonTerminal || Branch == EGongxinBranch::GuessWrongTerminal)
		{
			TestTrue(TEXT("目标设 1 血"), K.TestOnly_SetSeatHp(1, 1, Err));
		}
		const int32 ActorCard = K.GetZones().GetHandCards(0)[0];
		FHKSpecialInteractionInput In;
		In.Kind = EHKSpecialInteractionKind::Gongxin; In.ActorSeat = 0; In.TargetSeat = 1; In.SourceKey = TEXT("SK_GX_CMP");
		FindAuth(K, TEXT("SK_GX_CMP"), In.SourceInstanceId, In.SourceGeneration);
		if (!TestTrue(TEXT("发起攻心"), K.TryBeginSpecialInteraction(In, Ev, Err))) return false;

		TestEqual(TEXT("目标席 1 先猜"), K.GetOpenRequest().ResponderSeat, 1);
		TestEqual(TEXT("猜前揭示牌为空"), K.BuildObserverView(1).RevealedGongxinCardId, FHeroKillEntityCard::InvalidEntityCardId);
		TestEqual(TEXT("猜前牌仍在发动者手牌"), K.GetZones().FindEntityCard(ActorCard)->Location, FHeroKillCardLocation::MakeHand(0));

		auto Guess = MakeReply(K, true);
		const auto Ids = K.TestOnly_GetNextIds();
		const auto Budget = K.GetBudget().UsedCount;
		const auto Uses = K.GetRegistry().FindInstance(In.SourceInstanceId)->UsedThisMatch;
		const auto Streams = [&K]() {
			return TArray<uint64>{ K.GetBattleRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle),
				K.GetBattleRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill),
				K.GetBattleRng().GetStreamConsumedDraws(EHeroKillRngStream::AI) };
		};
		const auto Before = Streams();
		const int32 Hp = K.FindPlayer(1)->CurrentHp;
		for (int32 Value : { 0, 5, 255, -1 })
		{
			auto Bad = Guess;
			Bad.bAccept = Value >= 0;
			Bad.ChosenSuit = Value < 0 ? EHeroKillCardSuit::Heart : static_cast<EHeroKillCardSuit>(Value);
			TestFalse(TEXT("非法花色及放弃拒绝"), K.SubmitDecision(Bad, Err));
			TestTrue(TEXT("保留请求与序号"), K.HasOpenRequest() && K.GetOpenRequest().RequestSeq == Guess.RequestSeq && Ids == K.TestOnly_GetNextIds());
			TestTrue(TEXT("不锁定不揭示"), K.CountFactsByMoment(EHKAtomicMoment::S14) == 0 && K.CountFactsByMoment(EHKAtomicMoment::S15) == 0);
			TestTrue(TEXT("费用计次三流预算不变"), Streams() == Before && Uses == K.GetRegistry().FindInstance(In.SourceInstanceId)->UsedThisMatch
				&& Budget == K.GetBudget().UsedCount && K.FindPlayer(1)->CurrentHp == Hp && K.GetZones().GetHandCards(0).Contains(ActorCard));
		}
		Guess.ChosenSuit = (Branch == EGongxinBranch::GuessRight) ? EHeroKillCardSuit::Spade : EHeroKillCardSuit::Heart;
		if (!TestTrue(TEXT("目标提交猜测"), K.SubmitDecision(Guess, Err))) return false;

		if (Branch == EGongxinBranch::GuessRight)
		{
			TestFalse(TEXT("猜对无挂起"), K.HasOpenRequest());
			TestEqual(TEXT("猜对无伤"), K.FindPlayer(1)->CurrentHp, 4);
			TestEqual(TEXT("猜对牌交目标手牌"), K.GetZones().FindEntityCard(ActorCard)->Location, FHeroKillCardLocation::MakeHand(1));
		}
		else if (Branch == EGongxinBranch::GuessWrongAlive)
		{
			TestEqual(TEXT("猜错扣 1 血"), K.FindPlayer(1)->CurrentHp, 3);
			TestEqual(TEXT("存活交目标手牌"), K.GetZones().FindEntityCard(ActorCard)->Location, FHeroKillCardLocation::MakeHand(1));
		}
		else
		{
			// 濒死期间：暂存牌为桃且位于结算区，目标席 1 无法用该暂存桃自救！
			TestEqual(TEXT("濒死期间暂存结算区"), K.GetZones().FindEntityCard(ActorCard)->Location.Zone, EHeroKillCardZone::Settlement);
			TestEqual(TEXT("揭示后全席可见"), K.BuildObserverView(1).RevealedGongxinCardId, ActorCard);
			if (K.HasOpenRequest() && K.GetOpenRequest().ResponderSeat == 1)
			{
				auto BadSelfRescue = MakeReply(K, true);
				BadSelfRescue.ChosenEntityCardId = ActorCard;
				TestFalse(TEXT("暂存牌不可用于自救"), K.SubmitDecision(BadSelfRescue, Err));
			}
			while (K.HasOpenRequest())
			{
				if (Branch == EGongxinBranch::GuessWrongRescued && K.GetOpenRequest().ResponderSeat == 2)
				{
					auto Rescue = MakeReply(K, true);
					Rescue.ChosenEntityCardId = K.GetZones().GetHandCards(2)[0];
					if (!TestTrue(TEXT("友方席 2 交桃救回"), K.SubmitDecision(Rescue, Err))) return false;
				}
				else
				{
					if (!TestTrue(TEXT("放弃救援"), K.SubmitDecision(MakeReply(K, false), Err))) return false;
				}
			}
			if (Branch == EGongxinBranch::GuessWrongRescued)
			{
				TestTrue(TEXT("救回存活"), K.FindPlayer(1)->bAlive);
				TestEqual(TEXT("救回后暂存牌交目标手牌"), K.GetZones().FindEntityCard(ActorCard)->Location, FHeroKillCardLocation::MakeHand(1));
			}
			else if (Branch == EGongxinBranch::GuessWrongDeadNonTerminal)
			{
				TestFalse(TEXT("目标死亡"), K.FindPlayer(1)->bAlive);
				TestEqual(TEXT("非终局死亡退发动者手牌"), K.GetZones().FindEntityCard(ActorCard)->Location, FHeroKillCardLocation::MakeHand(0));
			}
			else
			{
				TestEqual(TEXT("终局立即判定我方胜"), K.GetOutcome(), EHKBattleOutcome::AllyWin);
				TestEqual(TEXT("终局优先停派不退牌"), K.GetZones().FindEntityCard(ActorCard)->Location.Zone, EHeroKillCardZone::Settlement);
			}
		}

		TestEqual(TEXT("发布唯一 S14"), K.CountFactsByMoment(EHKAtomicMoment::S14), 1);
		TestEqual(TEXT("发布唯一 S15"), K.CountFactsByMoment(EHKAtomicMoment::S15), 1);
		TestEqual(TEXT("杀伤限定印零判定"), K.GetBattleRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill), 0ULL);
		TestTrue(TEXT("实体守恒"), K.GetZones().VerifyConservation(Err));
	}

	// 1C. 交出最后手牌触发强运补牌后不得换牌 + 发动者有效花色光环生效
	{
		auto Cfg = MakeConfig(830120ULL, 2, 1, {
			{ TEXT("CARD_LAST_SPADE"), EHeroKillCardSuit::Spade, 9 }, // 席 0 唯一手牌（原始黑桃）
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 4 },       // 席 1 手牌
			{ TEXT("CARD_DRAW_1"), EHeroKillCardSuit::Heart, 2 },
			{ TEXT("CARD_DRAW_2"), EHeroKillCardSuit::Heart, 3 }
		});
		Cfg.AuthSources.Add(MakeSpecialAuth(0, TEXT("SK_GX_LUCKY"), EHKSourceAuthPurpose::SpecialGongxin));
		// 发动者有效花色光环：黑桃视为红桃；强运监听 M07 摸 2 张
		FHKSeatCombatProfile P0; P0.EffectiveSuitOverride = EHeroKillCardSuit::Heart;
		Cfg.SeatProfiles.Add(0, P0);
		FHKFlowListenerSpec Lucky;
		Lucky.Registration.OwnerSeat = 0; Lucky.Registration.SkillId = TEXT("SK_LUCKY_GX"); Lucky.Registration.HandlerId = TEXT("H_LUCKY");
		Lucky.Registration.ListenMoment = EHKAtomicMoment::M07; Lucky.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
		Lucky.Registration.EffectTargetRule = EHKEffectTargetRule::Self; Lucky.Registration.bMandatory = true;
		Lucky.Action = EHKFlowListenerAction::DrawCards; Lucky.IntParam = 2; Lucky.bNeedEmptyHandNonExcluded = true;
		Cfg.Listeners.Add(Lucky);

		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("强运与有效花色攻心开局"), K.TryStart(Cfg, Err))) return false;
		const int32 LastCard = K.GetZones().GetHandCards(0)[0];
		FHKSpecialInteractionInput In;
		In.Kind = EHKSpecialInteractionKind::Gongxin; In.ActorSeat = 0; In.TargetSeat = 1; In.SourceKey = TEXT("SK_GX_LUCKY");
		FindAuth(K, TEXT("SK_GX_LUCKY"), In.SourceInstanceId, In.SourceGeneration);
		if (!TestTrue(TEXT("发起攻心"), K.TryBeginSpecialInteraction(In, Ev, Err))) return false;

		// 目标猜红桃（匹配发动者有效花色）→ 交出最后手牌触强运摸 2，仍揭示原锁定牌且猜对无伤，原牌交目标！
		auto Guess = MakeReply(K, true); Guess.ChosenSuit = EHeroKillCardSuit::Heart;
		if (!TestTrue(TEXT("按有效花色猜对"), K.SubmitDecision(Guess, Err))) return false;
		TestEqual(TEXT("强运触发发动者补 2 张"), K.GetZones().GetHandCards(0).Num(), 2);
		TestEqual(TEXT("猜牌未被补牌替换"), K.BuildObserverView(0).RevealedGongxinCardId, LastCard);
		TestEqual(TEXT("按发动者有效花色判猜对无伤"), K.FindPlayer(1)->CurrentHp, 4);
		TestEqual(TEXT("原锁定牌交目标"), K.GetZones().FindEntityCard(LastCard)->Location, FHeroKillCardLocation::MakeHand(1));
		TestTrue(TEXT("实体守恒"), K.GetZones().VerifyConservation(Err));
	}
	return true;
}

// 2. 舍身 009-R2-N1 完整矩阵：私密暂存区、双堆空 0 挂起、跨回收、S16 原序号非法零副作用重试与合法 S17、嵌套选择链
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHKM5R8SheshenN1MatrixTest, "HeroKill.M5.R8.Special.SheshenN1AndNestedSelect", HeroKillM5R8SpecialTests::Flags)
bool FHKM5R8SheshenN1MatrixTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillM5R8SpecialTests;
	FString Err;
	uint64 Ev = 0ULL;

	// 2A. 双堆耗尽 0 张：不故障、不挂起、不发 S16/S17
	{
		auto Cfg = MakeConfig(830201ULL, 3, 0, { { TEXT("CARD_1"), EHeroKillCardSuit::Spade, 5 } });
		Cfg.AuthSources.Add(MakeSpecialAuth(0, TEXT("SK_SS_ZERO"), EHKSourceAuthPurpose::SpecialDirectAssign, 2));
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("双空舍身开局"), K.TryStart(Cfg, Err))) return false;
		TestTrue(TEXT("移空摸牌堆至席 2 手牌"), K.TestOnly_MoveCardDirect(K.GetZones().GetDrawPile()[0], FHeroKillCardLocation::MakeHand(2), Err));
		FHKSpecialInteractionInput In;
		In.Kind = EHKSpecialInteractionKind::DirectAssignDraw; In.ActorSeat = 0; In.DrawCount = 2; In.SourceKey = TEXT("SK_SS_ZERO");
		FindAuth(K, TEXT("SK_SS_ZERO"), In.SourceInstanceId, In.SourceGeneration);
		TestTrue(TEXT("双堆耗尽正常返回"), K.TryBeginSpecialInteraction(In, Ev, Err));
		TestFalse(TEXT("双空不故障"), K.GetOutcome() == EHKBattleOutcome::Faulted);
		TestFalse(TEXT("双空不挂起"), K.HasOpenRequest());
		TestEqual(TEXT("双空 S16 为 0"), K.CountFactsByMoment(EHKAtomicMoment::S16), 0);
		TestEqual(TEXT("双空 S17 为 0"), K.CountFactsByMoment(EHKAtomicMoment::S17), 0);
		TestTrue(TEXT("双空守恒"), K.GetZones().VerifyConservation(Err));
	}

	// 2B. 跨弃牌堆回收 + S16 + 非法 [1,7] / 数量不符 / 阵亡席零副作用拒绝保留原 RequestSeq + 合法 [1,2] 重试发 M11/M12/M06/S17
	{
		auto Cfg = MakeConfig(830202ULL, 4, 0, {
			{ TEXT("CARD_1"), EHeroKillCardSuit::Spade, 2 },
			{ TEXT("CARD_2"), EHeroKillCardSuit::Heart, 3 },
			{ TEXT("CARD_3"), EHeroKillCardSuit::Club, 4 }
		});
		Cfg.AuthSources.Add(MakeSpecialAuth(0, TEXT("SK_SS_RECYCLE"), EHKSourceAuthPurpose::SpecialDirectAssign, 2));
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("跨回收舍身开局"), K.TryStart(Cfg, Err))) return false;
		// 保留 1 张在摸牌堆，其余 2 张放入弃牌堆；标记席 3 阵亡
		const auto Pile = K.GetZones().GetDrawPile();
		TestTrue(TEXT("移牌 2 入弃牌堆"), K.TestOnly_MoveCardDirect(Pile[1], FHeroKillCardLocation::MakeDiscardPile(), Err));
		TestTrue(TEXT("移牌 3 入弃牌堆"), K.TestOnly_MoveCardDirect(Pile[2], FHeroKillCardLocation::MakeDiscardPile(), Err));
		TestTrue(TEXT("置席 3 阵亡"), K.TestOnly_SetSeatAliveTransition(3, false, Err));

		FHKSpecialInteractionInput In;
		In.Kind = EHKSpecialInteractionKind::DirectAssignDraw; In.ActorSeat = 0; In.DrawCount = 2; In.SourceKey = TEXT("SK_SS_RECYCLE");
		FindAuth(K, TEXT("SK_SS_RECYCLE"), In.SourceInstanceId, In.SourceGeneration);
		if (!TestTrue(TEXT("跨回收发起舍身"), K.TryBeginSpecialInteraction(In, Ev, Err))) return false;

		TestTrue(TEXT("挂起 DirectAssignSelect"), K.HasOpenRequest() && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::DirectAssignSelect);
		TestEqual(TEXT("发布唯一 S16"), K.CountFactsByMoment(EHKAtomicMoment::S16), 1);
		TestEqual(TEXT("触发跨堆回收 D07"), K.CountFactsByMoment(EHKAtomicMoment::D07), 1);
		TestEqual(TEXT("发动者零中转手牌"), K.GetZones().GetHandCards(0).Num(), 0);
		TestEqual(TEXT("旁观席脱敏隐藏"), K.BuildObserverView(1).OpenRequestResponderSeat, INDEX_NONE);

		const uint64 OrigSeq = K.GetOpenRequest().RequestSeq;
		const auto IdsBeforeBad = K.TestOnly_GetNextIds();
		const uint64 ShuffleBefore = K.GetBattleRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle);
		const uint64 SkillBefore = K.GetBattleRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill);
		const uint64 AiBefore = K.GetBattleRng().GetStreamConsumedDraws(EHeroKillRngStream::AI);

		// 依次提交 4 种非法分配，均须零副作用拒绝且保留原 RequestSeq
		auto Bad1 = MakeReply(K, true); Bad1.ChosenTargetSeats = { 1, 7 };
		TestFalse(TEXT("越界席 [1,7] 拒绝"), K.SubmitDecision(Bad1, Err));
		auto Bad2 = MakeReply(K, true); Bad2.ChosenTargetSeats = { 1 };
		TestFalse(TEXT("数量不符 [1] 拒绝"), K.SubmitDecision(Bad2, Err));
		auto Bad3 = MakeReply(K, true); Bad3.ChosenTargetSeats = { 1, 3 };
		TestFalse(TEXT("阵亡席 [1,3] 拒绝"), K.SubmitDecision(Bad3, Err));
		auto Bad4 = MakeReply(K, false);
		TestFalse(TEXT("放弃分配拒绝"), K.SubmitDecision(Bad4, Err));

		TestEqual(TEXT("全部非法后保留原 RequestSeq"), K.GetOpenRequest().RequestSeq, OrigSeq);
		TestEqual(TEXT("全部非法后内部序号不变"), K.TestOnly_GetNextIds(), IdsBeforeBad);
		TestEqual(TEXT("洗牌流不变"), K.GetBattleRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle), ShuffleBefore);
		TestEqual(TEXT("技能流不变"), K.GetBattleRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill), SkillBefore);
		TestEqual(TEXT("AI 流不变"), K.GetBattleRng().GetStreamConsumedDraws(EHeroKillRngStream::AI), AiBefore);
		TestFalse(TEXT("诊断未故障"), K.GetDiagnostic().bValid);

		// 同序号合法重试 [1, 2]
		auto Good = MakeReply(K, true); Good.ChosenTargetSeats = { 1, 2 };
		TestTrue(TEXT("同序号合法提交 [1,2]"), K.SubmitDecision(Good, Err));
		TestFalse(TEXT("分配完成无挂起"), K.HasOpenRequest());
		TestEqual(TEXT("发动者零中转"), K.GetZones().GetHandCards(0).Num(), 0);
		TestEqual(TEXT("席 1 得 1 张"), K.GetZones().GetHandCards(1).Num(), 1);
		TestEqual(TEXT("席 2 得 1 张"), K.GetZones().GetHandCards(2).Num(), 1);
		TestEqual(TEXT("每批唯一 S17"), K.CountFactsByMoment(EHKAtomicMoment::S17), 1);
		TestEqual(TEXT("产 M11 两张"), K.CountFactsByMoment(EHKAtomicMoment::M11), 2);
		TestEqual(TEXT("产 M12 两席"), K.CountFactsByMoment(EHKAtomicMoment::M12), 2);
		TestEqual(TEXT("产 M06 两席"), K.CountFactsByMoment(EHKAtomicMoment::M06), 2);
		TestEqual(TEXT("不产发动者假 M07"), K.CountFactsByMoment(EHKAtomicMoment::M07), 0);
		TestTrue(TEXT("实体守恒"), K.GetZones().VerifyConservation(Err));
	}

	// 2C. 监听嵌套（HKWindowListenerExecution）统一走 S16 + DirectAssignSelect + S17 真实选择链
	{
		auto Cfg = MakeConfig(830203ULL, 3, 0, {
			{ TEXT("CARD_1"), EHeroKillCardSuit::Spade, 2 },
			{ TEXT("CARD_2"), EHeroKillCardSuit::Heart, 3 },
			{ TEXT("CARD_3"), EHeroKillCardSuit::Club, 4 }
		});
		FHKFlowListenerSpec Nest;
		Nest.Registration.OwnerSeat = 0; Nest.Registration.SkillId = TEXT("SK_NEST_SS"); Nest.Registration.HandlerId = TEXT("H_NEST_SS");
		Nest.Registration.ListenMoment = EHKAtomicMoment::H07; Nest.Registration.SubscriptionRelation = EHKSubscriptionRelation::FinalDamaged;
		Nest.Registration.EffectTargetRule = EHKEffectTargetRule::Self; Nest.Registration.bMandatory = true;
		Nest.Action = EHKFlowListenerAction::BeginSpecialInteraction;
		Nest.NestedSpecialKind = EHKSpecialInteractionKind::DirectAssignDraw;
		Nest.IntParam = 2;
		Cfg.Listeners.Add(Nest);

		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("嵌套舍身开局"), K.TryStart(Cfg, Err))) return false;
		FHKDamageInput Dmg; Dmg.SourceSeat = 1; Dmg.TargetSeat = 0; Dmg.BaseAmount = 1;
		if (!TestTrue(TEXT("受伤触发嵌套舍身"), K.TryBeginDamage(Dmg, Ev, Err))) return false;
		TestTrue(TEXT("嵌套舍身挂起选择"), K.HasOpenRequest() && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::DirectAssignSelect);
		TestEqual(TEXT("嵌套舍身发 S16"), K.CountFactsByMoment(EHKAtomicMoment::S16), 1);
		auto Good = MakeReply(K, true); Good.ChosenTargetSeats = { 1, 2 };
		TestTrue(TEXT("提交嵌套分配 [1,2]"), K.SubmitDecision(Good, Err));
		TestEqual(TEXT("嵌套分配席 1 得 1"), K.GetZones().GetHandCards(1).Num(), 1);
		TestEqual(TEXT("嵌套分配席 2 得 1"), K.GetZones().GetHandCards(2).Num(), 1);
		TestEqual(TEXT("嵌套舍身发 S17"), K.CountFactsByMoment(EHKAtomicMoment::S17), 1);
		TestTrue(TEXT("嵌套守恒"), K.GetZones().VerifyConservation(Err));
	}
	return true;
}

// 3. 目录归属更正与观察者公开投影（S14/S15->32D、S16/S17->32I；拼点/攻心/五谷逐席公开）
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHKM5R8CatalogAndObserverTest, "HeroKill.M5.R8.CatalogAndObserverPublicProjections", HeroKillM5R8SpecialTests::Flags)
bool FHKM5R8CatalogAndObserverTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillM5R8SpecialTests;
	const FHKAtomicMomentDescriptor* S14 = FHKAtomicCatalog::FindByCode(TEXT("S14"));
	const FHKAtomicMomentDescriptor* S15 = FHKAtomicCatalog::FindByCode(TEXT("S15"));
	const FHKAtomicMomentDescriptor* S16 = FHKAtomicCatalog::FindByCode(TEXT("S16"));
	const FHKAtomicMomentDescriptor* S17 = FHKAtomicCatalog::FindByCode(TEXT("S17"));
	TestTrue(TEXT("S14 归属 32D"), S14 != nullptr && S14->FormalReverifyStep == TEXT("32D"));
	TestTrue(TEXT("S15 归属 32D"), S15 != nullptr && S15->FormalReverifyStep == TEXT("32D"));
	TestTrue(TEXT("S16 归属 32I"), S16 != nullptr && S16->FormalReverifyStep == TEXT("32I"));
	TestTrue(TEXT("S17 归属 32I"), S17 != nullptr && S17->FormalReverifyStep == TEXT("32I"));

	// 五谷亮牌池逐席公开投影
	auto Cfg = MakeConfig(830301ULL, 3, 1, {
		{ TEXT("CARD_HARVEST"), EHeroKillCardSuit::Heart, 3 },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade, 4 },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 5 },
		{ TEXT("CARD_A"), EHeroKillCardSuit::Diamond, 6 },
		{ TEXT("CARD_B"), EHeroKillCardSuit::Spade, 7 },
		{ TEXT("CARD_C"), EHeroKillCardSuit::Heart, 8 }
	});
	FHKBattleFlowKernel K; FString Err; uint64 Ev = 0ULL;
	if (!TestTrue(TEXT("五谷公开投影开局"), K.TryStart(Cfg, Err))) return false;
	FHKTrickActionInput Harv; Harv.ActorSeat = 0; Harv.Kind = EHKTrickKind::Harvest; Harv.EffectiveCardId = TEXT("CARD_HARVEST");
	Harv.BackingCardIds = { K.GetZones().GetHandCards(0)[0] };
	if (!TestTrue(TEXT("发起五谷"), K.TryBeginTrick(Harv, Ev, Err))) return false;
	HKFlowTestHelpers::DrainUniformNullifyDeclines(K);
	TestEqual(TEXT("亮牌池 3 张"), K.GetActiveHarvestPool().Num(), 3);
	for (int32 Seat = 0; Seat < 3; ++Seat)
	{
		TestEqual(FString::Printf(TEXT("席 %d 公开亮牌池一致"), Seat), K.BuildObserverView(Seat).PublicHarvestPoolCardIds, K.GetActiveHarvestPool());
	}
	return true;
}

// 4. 28C-11 实战缺口补证：03 精准失败入盾、04-05 两杀多目标、06-08 真实拆马/反死同窗后继、09 仿用连续实战
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHKM5R8S28C11RealBattleTest, "HeroKill.M5.R8.S28C11RealBattleCombatParity", HeroKillM5R8SpecialTests::Flags)
bool FHKM5R8S28C11RealBattleTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillM5R8SpecialTests;
	FString Err; uint64 Ev = 0ULL;

	// 4A. 11.03：精准自然失败 -> 进入红杀盾免杀，黑杀盾不判；无色杀跳过双盾
	{
		auto Cfg = MakeConfig(830401ULL, 2, 2, {
			{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Heart, 5 },
			{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade, 6 },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 7 },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 8 }
		});
		FHKProbSourceSpec Prec; Prec.OwnerSeat = 0; Prec.SkillId = TEXT("SUP_PREC_03"); Prec.HookKind = EHKProbHookKind::Precision;
		Prec.UnitKind = EHKProbUnitGranularity::PerTargetItem; Prec.BasePermyriad = 1;
		FHKProbSourceSpec RedS; RedS.OwnerSeat = 1; RedS.SkillId = TEXT("SUP_REDS_03"); RedS.HookKind = EHKProbHookKind::RedShield;
		RedS.UnitKind = EHKProbUnitGranularity::PerTargetItem; RedS.BasePermyriad = 9999;
		FHKProbSourceSpec BlkS; BlkS.OwnerSeat = 1; BlkS.SkillId = TEXT("SUP_BLKS_03"); BlkS.HookKind = EHKProbHookKind::BlackShield;
		BlkS.UnitKind = EHKProbUnitGranularity::PerTargetItem; BlkS.BasePermyriad = 9999;
		Cfg.ProbSources = { Prec, RedS, BlkS };

		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("11.03 实战开局"), K.TryStart(Cfg, Err))) return false;
		FHKStrikeActionInput RedStrike; RedStrike.AttackerSeat = 0; RedStrike.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; RedStrike.TargetSeats = { 1 };
		if (!TestTrue(TEXT("红杀出杀"), K.TryBeginStrike(RedStrike, Ev, Err))) return false;
		TestFalse(TEXT("精准失败后红杀盾免杀不开闪窗"), K.HasOpenRequest());
		TestEqual(TEXT("防方满血免伤"), K.FindPlayer(1)->CurrentHp, 4);
		TestEqual(TEXT("精准+红盾共 2 次判定（黑盾跳过）"), K.GetProbabilityRuntime().GetRecords().Num(), 2);
	}

	// 4B. 11.04-05：同一实战局两杀各伤 2 人 -> 杀之贪 4 次、强化 2 次；满血吸血与空装杀之卸跳过
	{
		auto Cfg = MakeConfig(830402ULL, 3, 2, {
			{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade, 5 }, // 席 0 第 1 张
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 7 },  // 席 1 第 1 张
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 8 },// 席 2 第 1 张
			{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Club, 6 },  // 席 0 第 2 张
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade, 9 },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 10 },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 11 },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 12 },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade, 13 },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 2 }
		});
		Cfg.Seats[1].MaxHp = 10; Cfg.Seats[1].InitialHp = 10;
		Cfg.Seats[2].MaxHp = 10; Cfg.Seats[2].InitialHp = 10;
		FHKSeatCombatProfile P0; P0.MaxStrikeTargets = 2; Cfg.SeatProfiles.Add(0, P0);
		FHKSealSlotBinding TwoStrike; TwoStrike.SlotIndex = 0; TwoStrike.SealId = TEXT("SEAL_2S"); TwoStrike.TargetSkillId = TEXT("CARD_STRIKE");
		TwoStrike.Quadrant = EHKSealQuadrant::QuotaCostCondition; TwoStrike.ExtraLimitPerTurn = 1;
		Cfg.SeatSealLoadouts.Add(0, { TwoStrike });
		FHKProbSourceSpec Emp; Emp.OwnerSeat = 0; Emp.SkillId = TEXT("SUP_EMP_04"); Emp.HookKind = EHKProbHookKind::Empower; Emp.UnitKind = EHKProbUnitGranularity::PerCard; Emp.BasePermyriad = 9999;
		FHKProbSourceSpec Grd; Grd.OwnerSeat = 0; Grd.SkillId = TEXT("SUP_GRD_04"); Grd.HookKind = EHKProbHookKind::StrikeGreed; Grd.UnitKind = EHKProbUnitGranularity::PerTargetItem; Grd.BasePermyriad = 9999;
		FHKProbSourceSpec Lee; Lee.OwnerSeat = 0; Lee.SkillId = TEXT("SUP_LEE_05"); Lee.HookKind = EHKProbHookKind::Leech; Lee.UnitKind = EHKProbUnitGranularity::PerDamageEvent; Lee.BasePermyriad = 9999;
		FHKProbSourceSpec Dis; Dis.OwnerSeat = 0; Dis.SkillId = TEXT("SUP_DIS_05"); Dis.HookKind = EHKProbHookKind::StrikeDisarm; Dis.UnitKind = EHKProbUnitGranularity::PerHit; Dis.BasePermyriad = 9999;
		Cfg.ProbSources = { Emp, Grd, Lee, Dis };

		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("11.04-05 实战开局"), K.TryStart(Cfg, Err))) return false;
		for (int32 i = 0; i < 2; ++i)
		{
			int32 StrikeId = FHeroKillEntityCard::InvalidEntityCardId;
			for (int32 CId : K.GetZones().GetHandCards(0))
			{
				if (K.GetZones().FindEntityCard(CId)->CardId == TEXT("CARD_STRIKE")) { StrikeId = CId; break; }
			}
			FHKStrikeActionInput S; S.AttackerSeat = 0; S.BackingCardIds = { StrikeId }; S.TargetSeats = { 1, 2 };
			if (!TestTrue(TEXT("出双目标杀"), K.TryBeginStrike(S, Ev, Err))) return false;
			while (K.HasOpenRequest()) { if (!TestTrue(TEXT("目标放弃闪"), K.SubmitDecision(MakeReply(K, false), Err))) return false; }
		}
		int32 EmpCnt = 0, GrdCnt = 0, LeeCnt = 0, DisCnt = 0;
		for (const FHKProbJudgmentRecord& R : K.GetProbabilityRuntime().GetRecords())
		{
			if (R.SourceId == TEXT("SUP_EMP_04")) ++EmpCnt;
			else if (R.SourceId == TEXT("SUP_GRD_04")) ++GrdCnt;
			else if (R.SourceId == TEXT("SUP_LEE_05")) ++LeeCnt;
			else if (R.SourceId == TEXT("SUP_DIS_05")) ++DisCnt;
		}
		TestEqual(TEXT("两杀强化精确 2 次"), EmpCnt, 2);
		TestEqual(TEXT("两杀各伤 2 人杀之贪精确 4 次"), GrdCnt, 4);
		TestEqual(TEXT("满血吸血 0 判"), LeeCnt, 0);
		TestEqual(TEXT("空装杀之卸 0 判"), DisCnt, 0);
	}

	// 4C. 11.06-08：实战杀之卸拆末马后同窗霸王弓跳过 + 伤之仇反死来源后同窗伤之卸跳过
	for (bool bDies : { true, false })
	{
		auto Cfg = MakeConfig(830403ULL, 3, 1, {
			{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade, 5 },
			{ TEXT("CARD_HORSE_DEF"), EHeroKillCardSuit::Heart, 6 },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 7 },
			{ TEXT("CARD_WEAPON"), EHeroKillCardSuit::Diamond, 8 }
		});
		FHKCardEquipRuleInfo HorseRule; HorseRule.bIsEquipment = true; HorseRule.Slot = EHeroKillEquipmentSlot::DefensiveHorse;
		FHKCardEquipRuleInfo WeaponRule; WeaponRule.bIsEquipment = true; WeaponRule.Slot = EHeroKillEquipmentSlot::Weapon; WeaponRule.AttackRange = 2;
		Cfg.EquipRulesByCardId.Add(TEXT("CARD_HORSE_DEF"), HorseRule);
		Cfg.EquipRulesByCardId.Add(TEXT("CARD_WEAPON"), WeaponRule);
		FHKProbSourceSpec SDis; SDis.OwnerSeat = 0; SDis.SkillId = TEXT("SUP_SDIS_06"); SDis.HookKind = EHKProbHookKind::StrikeDisarm; SDis.UnitKind = EHKProbUnitGranularity::PerHit; SDis.BasePermyriad = 9999;
		FHKProbSourceSpec Bow; Bow.OwnerSeat = 0; Bow.SkillId = TEXT("SUP_BOW_06"); Bow.HookKind = EHKProbHookKind::OverlordBow; Bow.UnitKind = EHKProbUnitGranularity::PerHit; Bow.BasePermyriad = 9999;
		FHKProbSourceSpec Rev; Rev.OwnerSeat = 1; Rev.SkillId = TEXT("SUP_REV_07"); Rev.HookKind = EHKProbHookKind::DamageRevenge; Rev.UnitKind = EHKProbUnitGranularity::PerDamageEvent; Rev.BasePermyriad = 9999;
		FHKProbSourceSpec DDis; DDis.OwnerSeat = 1; DDis.SkillId = TEXT("SUP_DDIS_07"); DDis.HookKind = EHKProbHookKind::DamageDisarm; DDis.UnitKind = EHKProbUnitGranularity::PerDamageEvent; DDis.BasePermyriad = 9999;
		Cfg.ProbSources = { SDis, Bow, Rev, DDis };
		Cfg.Seats[0].bIsHuman = false;
		Cfg.Seats[2].Faction = EHeroKillBattleFaction::Ally;
		Cfg.Seats[2].bIsHuman = true;

		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("11.06-07 实战开局"), K.TryStart(Cfg, Err))) return false;
		const int32 Horse = K.GetZones().GetHandCards(1)[0];
		const int32 Weapon = K.GetZones().GetDrawPile()[0];
		TestTrue(TEXT("席 1 装备末马"), K.TestOnly_MoveCardDirect(K.GetZones().GetHandCards(1)[0], FHeroKillCardLocation::MakeEquipment(1, EHeroKillEquipmentSlot::DefensiveHorse), Err));
		TestTrue(TEXT("席 0 装备武器"), K.TestOnly_MoveCardDirect(K.GetZones().GetDrawPile()[0], FHeroKillCardLocation::MakeEquipment(0, EHeroKillEquipmentSlot::Weapon), Err));
		TestTrue(TEXT("来源生死对照"), K.TestOnly_SetSeatHp(0, bDies ? 1 : 3, Err));

		FHKStrikeActionInput S; S.AttackerSeat = 0; S.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; S.TargetSeats = { 1 };
		if (!TestTrue(TEXT("实战出杀"), K.TryBeginStrike(S, Ev, Err))) return false;
		while (K.HasOpenRequest()) { if (!TestTrue(TEXT("推进响应"), K.SubmitDecision(MakeReply(K, false), Err))) return false; }

		int32 SDisCnt = 0, BowCnt = 0, RevCnt = 0, DDisCnt = 0;
		for (const FHKProbJudgmentRecord& R : K.GetProbabilityRuntime().GetRecords())
		{
			if (R.SourceId == TEXT("SUP_SDIS_06")) ++SDisCnt;
			else if (R.SourceId == TEXT("SUP_BOW_06")) ++BowCnt;
			else if (R.SourceId == TEXT("SUP_REV_07")) ++RevCnt;
			else if (R.SourceId == TEXT("SUP_DDIS_07")) ++DDisCnt;
		}
		TestEqual(TEXT("杀之卸拆末马判 1 次"), SDisCnt, 1);
		TestEqual(TEXT("末马被拆后同窗霸王弓跳过 0 判"), BowCnt, 0);
		TestEqual(TEXT("伤之仇反死来源判 1 次"), RevCnt, 1);
		TestEqual(TEXT("同窗伤之卸仅存活时判"), DDisCnt, bDies ? 0 : 1);
		TestTrue(TEXT("同阵营仍有存活者，对局未结束"), K.GetOutcome() == EHKBattleOutcome::InProgress && K.FindPlayer(0)->bAlive != bDies);
		TestTrue(TEXT("最后一马实际入弃堆"), K.GetZones().FindEntityCard(Horse)->Location.Zone == EHeroKillCardZone::DiscardPile);
		TestTrue(TEXT("死亡清理或存活伤之卸移除武器"), K.GetZones().FindEntityCard(Weapon)->Location.Zone == EHeroKillCardZone::DiscardPile);
	}

	// 4D. 11.09：群攻全被无懈抵消仍按牌判 1 次 + 仿用新事件独立再判 1 次
	for (bool bArrows : { false, true })
	{
		const TCHAR* Card = bArrows ? TEXT("CARD_ARROWS") : TEXT("CARD_SAVAGE");
		auto Cfg = MakeConfig(830404ULL, 2, 2, {
			{ Card, EHeroKillCardSuit::Spade, 7 },  // 原牌
			{ TEXT("CARD_NULLIFY"), EHeroKillCardSuit::Heart, 9 }, // 席 1 第 1 张
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 8 },   // 仿用底牌
			{ TEXT("CARD_NULLIFY"), EHeroKillCardSuit::Diamond, 10 } // 席 1 第 2 张
		});
		FHKProbSourceSpec Grp; Grp.OwnerSeat = 0; Grp.SkillId = TEXT("SUP_GRP_09"); Grp.HookKind = EHKProbHookKind::GroupCardTrigger;
		Grp.UnitKind = EHKProbUnitGranularity::PerCard; Grp.BasePermyriad = 9999;
		Cfg.ProbSources.Add(Grp);
		FHKSourceRegistrationSpec Copy;
		Copy.OwnerSeat = 0;
		Copy.SkillId = TEXT("SK_IMITATE");
		Copy.HandlerId = TEXT("AUTH_IMITATE");
		Copy.Category = EHKSourceCategory::Innate;
		Copy.Channel = EHKSourceChannel::Active;
		Copy.bAllowVirtualConvert = true;
		Copy.AllowedAuthRoles = { EHKCardRole::Trick };
		Copy.AllowedAuthPurposes = { EHKSourceAuthPurpose::ImitateTrick };
		Copy.AllowedEffectiveCardIds = { TEXT("CARD_SAVAGE"), TEXT("CARD_ARROWS") };
		Copy.LimitPerTurn = 1;
		Cfg.AuthSources.Add(Copy);

		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("11.09 实战开局"), K.TryStart(Cfg, Err))) return false;
		FHKTrickActionInput Imitation;
		Imitation.ActorSeat = 0;
		Imitation.Kind = bArrows ? EHKTrickKind::GroupArrows : EHKTrickKind::GroupSavage;
		Imitation.EffectiveCardId = Card;
		Imitation.SourceKey = Copy.SkillId;
		Imitation.BackingCardIds = { K.GetZones().GetHandCards(0)[1] };
		if (!TestTrue(TEXT("正式仿用授权"), FindAuth(K, Copy.SkillId, Imitation.SourceInstanceId, Imitation.SourceGeneration))) return false;
		TestFalse(TEXT("无前牌不可仿用"), K.TryBeginTrick(Imitation, Ev, Err));
		uint64 First = 0;
		for (int32 Round = 0; Round < 2; ++Round)
		{
			FHKTrickActionInput Tr;
			Tr.ActorSeat = 0;
			Tr.Kind = Imitation.Kind;
			Tr.EffectiveCardId = Card;
			if (Round == 1)
			{
				auto Wrong = Imitation;
				Wrong.Kind = bArrows ? EHKTrickKind::GroupSavage : EHKTrickKind::GroupArrows;
				Wrong.EffectiveCardId = bArrows ? TEXT("CARD_SAVAGE") : TEXT("CARD_ARROWS");
				TestFalse(TEXT("不可仿用其他群攻"), K.TryBeginTrick(Wrong, Ev, Err));
				TestEqual(TEXT("非法仿用未扣次"), K.GetRegistry().FindInstance(Imitation.SourceInstanceId)->UsedThisTurn, 0);
				Tr = Imitation;
			}
			Tr.BackingCardIds = { K.GetZones().GetHandCards(0)[0] };
			if (!TestTrue(TEXT("发动群攻"), K.TryBeginTrick(Tr, Ev, Err))) { AddError(Err); return false; }
			if (Round == 0) First = Ev;
			else TestTrue(TEXT("独立事件"), Ev != First);
			bool bNullifiedThisRound = false;
			while (K.HasOpenRequest())
			{
				if (!bNullifiedThisRound && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond && K.GetOpenRequest().ResponderSeat == 1 && !K.GetZones().GetHandCards(1).IsEmpty())
				{
					bNullifiedThisRound = true;
					auto NullSub = MakeReply(K, true); NullSub.ChosenEntityCardId = K.GetZones().GetHandCards(1)[0];
					if (!TestTrue(TEXT("席 1 无懈抵消"), K.SubmitDecision(NullSub, Err))) return false;
				}
				else
				{
					if (!TestTrue(TEXT("放弃响应"), K.SubmitDecision(MakeReply(K, false), Err))) return false;
				}
			}
			TestTrue(TEXT("当次目标确实被无懈抵消"), bNullifiedThisRound);
		}
		TestEqual(TEXT("仿用成立一次"), K.CountFactsByMoment(EHKAtomicMoment::C08), 1);
		TestEqual(TEXT("未冒充转化"), K.CountFactsByMoment(EHKAtomicMoment::C07), 0);
		TestEqual(TEXT("授权消耗一次"), K.GetRegistry().FindInstance(Imitation.SourceInstanceId)->UsedThisTurn, 1);
		const auto& Records = K.GetProbabilityRuntime().GetRecords();
		TestTrue(TEXT("原牌仿用判定键独立"), Records.Num() == 2 && !(Records[0].JudgmentKey == Records[1].JudgmentKey));
		TestEqual(TEXT("全抵消原牌与仿用连续实战合计独立 2 判"), K.GetProbabilityRuntime().GetRecords().Num(), 2);
		TestEqual(TEXT("目标无伤"), K.FindPlayer(1)->CurrentHp, 4);
	}
	return true;
}

// 5. 装备监听与正式辅印适用/不适用边界 + 五窗正式配装换卸恢复对照
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHKM5R8EquipAndFiveWindowParityTest, "HeroKill.M5.R8.EquipBoundariesAndFiveWindowLoadoutParity", HeroKillM5R8SpecialTests::Flags)
bool FHKM5R8EquipAndFiveWindowParityTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillM5R8SpecialTests;
	using namespace HKLoadoutParity;
	FString Err; uint64 Ev = 0ULL;

	// 5A. 装备自动监听装入/卸除/重装换代，且正式辅印不越界劫持装备自动监听
	{
		const FString InnateId = TEXT("SK_LOADOUT_M06");
		FHeroKillSkillDefinition Innate = MakeSkill(*InnateId, EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("OnCardsMoved"), TEXT("Self"), 10000, MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
		auto Req = HeroKillS21TestInternal::MakeBaseRequest(830501ULL, 830501ULL, { InnateId }, {}, { { InnateId, Innate } });
		Req.Seat0Hero.SupportSealSlotCount = 1;
		FHeroKillSupportSealDefinition EquipTargetSeal;
		EquipTargetSeal.SealId = TEXT("SUP_FOR_EQUIP_NONEXIST");
		EquipTargetSeal.Levels.AddDefaulted_GetRef().Level = 1;
		auto& Mod = EquipTargetSeal.Modifiers.AddDefaulted_GetRef();
		Mod.ModifierId = TEXT("MOD_EQ_BOUNDARY"); Mod.Scope = EHeroKillSealBindingScope::Owner;
		Mod.TargetSkillId = TEXT("SK_EQUIP_AUTO"); Mod.Kind = EHeroKillSealModifierKind::Probability;
		Mod.Op = EHeroKillSealModifierOp::Add; Mod.Parameter = TEXT("ProbBp"); Mod.Value = FHeroKillSealModifierValue::MakeInt(500);
		Req.SupportSealsById.Add(EquipTargetSeal.SealId, EquipTargetSeal);
		Req.Seat0Seals = { { EHeroKillSealCategory::Support, 0, EquipTargetSeal.SealId, 1 } };

		auto Cfg = HKLoadoutParity::MakeConfig(Req, false);
		FHKCardEquipRuleInfo EqRule; EqRule.bIsEquipment = true; EqRule.Slot = EHeroKillEquipmentSlot::Weapon; EqRule.AttackRange = 2;
		Cfg.EquipRulesByCardId.Add(TEXT("CARD_STRIKE"), EqRule);
		FHKFlowListenerSpec EqLis;
		EqLis.Registration.SkillId = TEXT("SK_EQUIP_AUTO"); EqLis.Registration.HandlerId = TEXT("H_EQ");
		EqLis.Registration.ListenMoment = EHKAtomicMoment::H09; EqLis.Registration.SubscriptionRelation = EHKSubscriptionRelation::FinalDamaged;
		EqLis.Registration.EffectTargetRule = EHKEffectTargetRule::Self; EqLis.Registration.bMandatory = true;
		EqLis.Action = EHKFlowListenerAction::DrawCards; EqLis.IntParam = 1;
		Cfg.EquipListenersByCardId.Add(TEXT("CARD_STRIKE"), { EqLis });

		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("装备边界开局"), K.TryStart(Cfg, Err)) || !AdvanceToPlay(K, Err)) return false;
		const int32 EqCard = FindCard(K, 0, TEXT("CARD_STRIKE"));
		TestTrue(TEXT("装入装备触发自动注册"), K.TestOnly_MoveCardDirect(EqCard, FHeroKillCardLocation::MakeEquipment(0, EHeroKillEquipmentSlot::Weapon), Err));
		// 装备自动监听不在正式配装宿主列表中，辅印必须如实报告不适用（TargetSkillMissing）
		const auto Diags = K.GetSeatLoadoutDiagnostics(0);
		TestTrue(TEXT("辅印不越界劫持装备自动监听"), Diags.ContainsByPredicate([](const FHeroKillSealBindingDiagnostic& D) {
			return D.ModifierId == TEXT("MOD_EQ_BOUNDARY") && D.Reason == TEXT("Inactive: TargetSkillMissing");
		}));
		// 卸载装备后再重装：旧实例失活、新实例换代
		uint64 Gen1Id = 0ULL;
		for (const auto& I : K.GetRegistry().GetAllInstances()) { if (I.bActive && I.Spec.SkillId == TEXT("SK_EQUIP_AUTO")) Gen1Id = I.SourceInstanceId; }
		TestTrue(TEXT("首次装入已注册装备监听"), Gen1Id != 0ULL);
		TestTrue(TEXT("卸除装备"), K.TestOnly_MoveCardDirect(EqCard, FHeroKillCardLocation::MakeDiscardPile(), Err));
		TestFalse(TEXT("卸除后旧装备监听失活"), K.GetRegistry().FindInstance(Gen1Id)->bActive);
		TestTrue(TEXT("重装装备"), K.TestOnly_MoveCardDirect(EqCard, FHeroKillCardLocation::MakeEquipment(0, EHeroKillEquipmentSlot::Weapon), Err));
		uint64 Gen2Id = 0ULL;
		for (const auto& I : K.GetRegistry().GetAllInstances()) { if (I.bActive && I.Spec.SkillId == TEXT("SK_EQUIP_AUTO")) Gen2Id = I.SourceInstanceId; }
		TestTrue(TEXT("重装生成新实例"), Gen2Id != 0ULL && Gen2Id != Gen1Id);
	}

	// 5B. 五窗正式配装换卸恢复对照（伤害 H08、判定 J07、濒死 L01、移牌 M06 窗口中换卸槽位后恢复与后续正常）
	{
		const FString SkDmg = TEXT("SK_W_DMG");
		const FString SkJudge = TEXT("SK_W_JDG");
		const FString SkDying = TEXT("SK_W_DYN");
		auto S1 = MakeSkill(*SkDmg, EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("AfterDealDamage"), TEXT("Self"), 10000, MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
		auto S2 = MakeSkill(*SkJudge, EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("OnJudgmentFinal"), TEXT("Self"), 10000, MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
		auto S3 = MakeSkill(*SkDying, EHeroKillSkillTriggerMode::OptionalTrigger, TEXT("OnDying"), TEXT("Self"), 10000, MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
		auto Req = HeroKillS21TestInternal::MakeBaseRequest(830502ULL, 830502ULL, { SkDmg, SkJudge, SkDying }, {}, { { SkDmg, S1 }, { SkJudge, S2 }, { SkDying, S3 } });
		Req.Seat0Hero.SupportSealSlotCount = 1;
		FHeroKillSupportSealDefinition SupDraw; SupDraw.SealId = TEXT("SUP_W_DRAW"); SupDraw.Levels.AddDefaulted_GetRef().Level = 1;
		auto& M = SupDraw.Modifiers.AddDefaulted_GetRef();
		M.ModifierId = TEXT("MOD_W_DRAW"); M.Scope = EHeroKillSealBindingScope::Owner; M.TargetSkillId = SkJudge;
		M.Kind = EHeroKillSealModifierKind::NumericParam; M.Op = EHeroKillSealModifierOp::Add; M.Parameter = TEXT("DrawCount"); M.Value = FHeroKillSealModifierValue::MakeInt(1);
		Req.SupportSealsById.Add(SupDraw.SealId, SupDraw);
		Req.Seat0Seals = { { EHeroKillSealCategory::Support, 0, SupDraw.SealId, 1 } };

		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("五窗配装开局"), K.TryStart(HKLoadoutParity::MakeConfig(Req, false), Err)) || !AdvanceToPlay(K, Err)) return false;
		// 判定窗挂起前卸印 -> 确认后按卸印后的 1 张摸牌（非 2 张），后续窗口不受污染
		const int32 HandBefore = K.GetZones().GetHandCards(0).Num();
		FHKJudgmentInput JIn; JIn.JudgeSeat = 0; JIn.ReasonTag = TEXT("FiveWinJudge"); JIn.RequiredColor = EHeroKillCardColor::Red;
		if (!TestTrue(TEXT("发起四步判定"), K.TryBeginJudgment(JIn, Ev, Err))) return false;
		TestTrue(TEXT("判定窗挂起配装确认"), K.HasOpenRequest() && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::WindowSkillConfirm);
		TestTrue(TEXT("确认前卸下加摸辅印"), K.TrySetSeatLoadoutSlot(0, { EHeroKillSealCategory::Support, 0, TEXT(""), 0 }, Err));
		TestTrue(TEXT("确认判定配装技"), K.SubmitDecision(MakeReply(K, true), Err));
		TestEqual(TEXT("卸印后按最新定义摸 1 张"), K.GetZones().GetHandCards(0).Num(), HandBefore + 1);

		// 紧接伤害窗（H08）与濒死窗（L01）：验证后续窗口正常触发配装确认且无残留污染
		int32 ConfirmedCount = 0;
		FHKDamageInput Dmg1; Dmg1.SourceSeat = 0; Dmg1.TargetSeat = 1; Dmg1.BaseAmount = 1;
		if (!TestTrue(TEXT("发起伤后配装窗伤害"), K.TryBeginDamage(Dmg1, Ev, Err))) return false;
		while (K.HasOpenRequest())
		{
			if (K.GetOpenFlowRequestKind() == EHKFlowRequestKind::WindowSkillConfirm)
			{
				++ConfirmedCount;
				if (!TestTrue(TEXT("确认伤后配装窗"), K.SubmitDecision(MakeReply(K, true), Err))) return false;
			}
			else
			{
				if (!TestTrue(TEXT("推进其他窗"), K.SubmitDecision(MakeReply(K, false), Err))) return false;
			}
		}
		TestTrue(TEXT("席 0 设 1 血测试濒死窗"), K.TestOnly_SetSeatHp(0, 1, Err));
		FHKDamageInput Dmg2; Dmg2.SourceSeat = 1; Dmg2.TargetSeat = 0; Dmg2.BaseAmount = 1;
		if (!TestTrue(TEXT("发起濒死配装窗伤害"), K.TryBeginDamage(Dmg2, Ev, Err))) return false;
		while (K.HasOpenRequest())
		{
			if (K.GetOpenFlowRequestKind() == EHKFlowRequestKind::WindowSkillConfirm)
			{
				++ConfirmedCount;
				if (!TestTrue(TEXT("确认濒死配装窗"), K.SubmitDecision(MakeReply(K, true), Err))) return false;
			}
			else
			{
				if (!TestTrue(TEXT("推进濒死救援"), K.SubmitDecision(MakeReply(K, false), Err))) return false;
			}
		}
		TestTrue(TEXT("伤后与濒死配装窗均正常触发"), ConfirmedCount >= 2);
		TestTrue(TEXT("五窗对照牌区守恒"), K.GetZones().VerifyConservation(Err));
	}
	return true;
}

#endif
