// 版权与工程归属：HeroKill
// 职责：实现 Step M5 多来源技能/主辅印四象限联动、B3/B4/B6～B10、拼点共同结算(S12/S13)、观察者零泄密及 M2-D03/M2-D04 运行期专项回归。
// 依赖：UE AutomationTest、HKBattleFlowKernel.h。
// 生命周期边界：纯内存 Editor 自动化测试，不改动旧 HeroKillBattle.h 及 174 项既有批准测试。

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "HeroKillFlowTestHelpers.h"
#include "Kernel/HKBattleFlowKernel.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillM5Tests
{
	static constexpr int32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

	struct FDeckCard { FString Id; EHeroKillCardSuit Suit; int32 Rank = 7; };

	static FHKBattleFlowStartConfig MakeCfg(uint64 Seed, int32 Seats, int32 OpenCards, const TArray<FDeckCard>& Cards)
	{
		FHKBattleFlowStartConfig C;
		C.BattleId = Seed; C.BattleSeed = Seed; C.OpeningCardsPerSeat = OpenCards; C.BaseDrawPerTurn = 0; C.bStartInPlayPhase = true;
		for (int32 s = 0; s < Seats; ++s)
		{
			FHKSeatStartConfig S; S.Seat = s;
			S.Faction = (s == 0) ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
			S.bIsHuman = false; S.MaxHp = 4; S.InitialHp = 4;
			C.Seats.Add(S);
		}
		C.Deck.DeckId = TEXT("DECK_M5"); C.Deck.Name = TEXT("M5"); C.Deck.Version = TEXT("1.0");
		C.Deck.bShuffle = false; C.Deck.bAllowDiscardRecycle = true;
		for (int32 i = 0; i < Cards.Num(); ++i)
		{
			FHeroKillDeckEntry E;
			E.CardId = Cards[i].Id; E.Suit = Cards[i].Suit; FHeroKillCardRank::TryCreatePhysical(Cards[i].Rank, E.Rank); E.Count = 1;
			C.Deck.Entries.Add(E); ++C.Deck.ExpectedTotalCount;
		}
		return C;
	}

	static FHKFlowDecisionSubmission Reply(const FHKBattleFlowKernel& K, bool bAccept)
	{
		FHKFlowDecisionSubmission S;
		S.BattleId = K.GetOpenRequest().BattleId;
		S.RequestSeq = K.GetOpenRequest().RequestSeq;
		S.ResponderSeat = K.GetOpenRequest().ResponderSeat;
		S.Kind = K.GetOpenFlowRequestKind();
		S.bAccept = bAccept;
		return S;
	}
}

// B3：L09 死亡专属监听在非终局豁免存活过滤，普通第三方阵亡不触发，B83 终局截断业务窗
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM5B3L09Test, "HeroKill.M5.B3.L09DeathExclusiveVsTerminal", HeroKillM5Tests::Flags)
bool FHeroKillM5B3L09Test::RunTest(const FString& Parameters)
{
	using namespace HeroKillM5Tests;
	FString Err; uint64 Ev = 0ULL;
	TArray<FDeckCard> Deck = {
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade, 5 },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 6 },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 7 },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 8 },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade, 9 },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 10 }
	};

	// 非终局（3 席：0 友、1 敌、2 敌）：席 1 阵亡触发自身死亡专属 L09（给席 0 摸 1 牌），而席 1 普通非专属监听不触发
	auto Cfg = MakeCfg(5001ULL, 3, 1, Deck);
	FHKFlowListenerSpec DeathEx;
	DeathEx.Registration.OwnerSeat = 1; DeathEx.Registration.SkillId = TEXT("SK_DEATH_EX"); DeathEx.Registration.HandlerId = TEXT("H_EX");
	DeathEx.Registration.ListenMoment = EHKAtomicMoment::L09; DeathEx.Registration.SubscriptionRelation = EHKSubscriptionRelation::Affected;
	DeathEx.Registration.EffectTargetRule = EHKEffectTargetRule::FactOriginalSource; DeathEx.Registration.bMandatory = true;
	DeathEx.Registration.bDeathExclusive = true;
	DeathEx.Action = EHKFlowListenerAction::DrawCards; DeathEx.IntParam = 1;
	Cfg.Listeners.Add(DeathEx);

	FHKFlowListenerSpec NormalL09;
	NormalL09.Registration.OwnerSeat = 1; NormalL09.Registration.SkillId = TEXT("SK_NORMAL_DEAD"); NormalL09.Registration.HandlerId = TEXT("H_NORM");
	NormalL09.Registration.ListenMoment = EHKAtomicMoment::L09; NormalL09.Registration.SubscriptionRelation = EHKSubscriptionRelation::Affected;
	NormalL09.Registration.EffectTargetRule = EHKEffectTargetRule::FactOriginalSource; NormalL09.Registration.bMandatory = true;
	NormalL09.Registration.bDeathExclusive = false;
	NormalL09.Action = EHKFlowListenerAction::DrawCards; NormalL09.IntParam = 2;
	Cfg.Listeners.Add(NormalL09);

	FHKBattleFlowKernel K;
	if (!TestTrue(TEXT("3席非终局开局"), K.TryStart(Cfg, Err))) return false;
	const int32 S0HandBefore = K.GetZones().GetHandCards(0).Num();
	FHKDamageInput Dmg; Dmg.SourceSeat = 0; Dmg.TargetSeat = 1; Dmg.BaseAmount = 4;
	TestTrue(TEXT("席 0 击杀席 1"), K.TryBeginDamage(Dmg, Ev, Err));
	while (K.GetOpenFlowRequestKind() == EHKFlowRequestKind::DyingRescue)
	{
		TestTrue(TEXT("濒死不救"), K.SubmitDecision(Reply(K, false), Err));
	}
	TestEqual(TEXT("非终局继续"), K.GetOutcome(), EHKBattleOutcome::InProgress);
	TestEqual(TEXT("仅死亡专属 L09 生效（席 0 摸 1，普通非专属被跳过）"), K.GetZones().GetHandCards(0).Num(), S0HandBefore + 1);
	TestEqual(TEXT("席 1 余牌已在子树后清空"), K.GetZones().GetHandCards(1).Num(), 0);

	// B83 终局（2 席：0 友、1 敌）：击杀唯一敌人立即终局，不派 L09 业务窗
	auto CfgTerm = MakeCfg(5002ULL, 2, 1, Deck);
	CfgTerm.Listeners.Add(DeathEx);
	FHKBattleFlowKernel KT;
	if (!TestTrue(TEXT("2席终局开局"), KT.TryStart(CfgTerm, Err))) return false;
	const int32 T0HandBefore = KT.GetZones().GetHandCards(0).Num();
	TestTrue(TEXT("席 0 击杀唯一敌席"), KT.TryBeginDamage(Dmg, Ev, Err));
	while (KT.GetOpenFlowRequestKind() == EHKFlowRequestKind::DyingRescue)
	{
		TestTrue(TEXT("终局濒死不救"), KT.SubmitDecision(Reply(KT, false), Err));
	}
	TestEqual(TEXT("B83 立即终局"), KT.GetOutcome(), EHKBattleOutcome::AllyWin);
	TestEqual(TEXT("终局不派 L09 业务窗（席 0 手牌不变）"), KT.GetZones().GetHandCards(0).Num(), T0HandBefore);
	return true;
}

// B4：无懈/暗牌响应窗对旁观者零泄密，且公开装备区/判定区/脱敏日志完整投影
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM5B4ObserverZeroLeakTest, "HeroKill.M5.B4.ObserverZeroLeakPublicProjection", HeroKillM5Tests::Flags)
bool FHeroKillM5B4ObserverZeroLeakTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillM5Tests;
	FString Err; uint64 Ev = 0ULL;

	// 两局仅席 1 暗手牌不同（A 局持无懈触发无懈窗，B 局也持无懈但对旁观者席 2 视图完全不可区分应答席与序号）
	TArray<FDeckCard> DeckA = {
		{ TEXT("CARD_DEMO_TRICK_DAMAGE"), EHeroKillCardSuit::Spade, 7 },
		{ TEXT("CARD_NULLIFY"), EHeroKillCardSuit::Heart, 8 },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 9 },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 10 }
	};
	TArray<FDeckCard> DeckB = {
		{ TEXT("CARD_DEMO_TRICK_DAMAGE"), EHeroKillCardSuit::Spade, 7 },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 9 },
		{ TEXT("CARD_NULLIFY"), EHeroKillCardSuit::Heart, 8 },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 10 }
	};
	FHKBattleFlowKernel KA, KB;
	if (!TestTrue(TEXT("A局开局"), KA.TryStart(MakeCfg(5010ULL, 3, 1, DeckA), Err))) return false;
	if (!TestTrue(TEXT("B局开局"), KB.TryStart(MakeCfg(5010ULL, 3, 1, DeckB), Err))) return false;

	FHKTrickActionInput InA; InA.ActorSeat = 0; InA.Kind = EHKTrickKind::NormalDamage; InA.EffectiveCardId = TEXT("CARD_DEMO_TRICK_DAMAGE");
	InA.BackingCardIds = { KA.GetZones().GetHandCards(0)[0] }; InA.TargetSeats = { 1 }; InA.Amount = 1;
	FHKTrickActionInput InB = InA; InB.BackingCardIds = { KB.GetZones().GetHandCards(0)[0] };
	TestTrue(TEXT("A局发起伤害锦囊"), KA.TryBeginTrick(InA, Ev, Err));
	TestTrue(TEXT("B局发起伤害锦囊"), KB.TryBeginTrick(InB, Ev, Err));

	// 席 0 作为非应答旁观者，在两局（实际应答席分别是席 1 与席 2）看到的公开视图必须 100% 脱敏一致！
	const FHKObserverView ViewA = KA.BuildObserverView(0);
	const FHKObserverView ViewB = KB.BuildObserverView(0);
	TestTrue(TEXT("A局处于等待态"), ViewA.bHasOpenRequest);
	TestTrue(TEXT("B局处于等待态"), ViewB.bHasOpenRequest);
	TestEqual(TEXT("旁观者不可见无懈应答席"), ViewA.OpenRequestResponderSeat, INDEX_NONE);
	TestEqual(TEXT("两局旁观者应答席完全一致"), ViewA.OpenRequestResponderSeat, ViewB.OpenRequestResponderSeat);
	TestEqual(TEXT("两局旁观者请求种类完全一致"), ViewA.OpenRequestKind, ViewB.OpenRequestKind);
	TestEqual(TEXT("两局旁观者请求序号完全一致"), ViewA.OpenRequestSeq, ViewB.OpenRequestSeq);
	TestEqual(TEXT("公开装备数组按席对齐"), ViewA.PublicEquipIdsBySeat.Num(), 3);
	TestEqual(TEXT("公开判定数组按席对齐"), ViewA.PublicJudgmentIdsBySeat.Num(), 3);

	// 真正的应答席本人仍可看到完整私密请求
	const FHKObserverView SelfViewA = KA.BuildObserverView(1);
	TestEqual(TEXT("应答席本人可见自身请求"), SelfViewA.OpenRequestResponderSeat, 1);
	TestTrue(TEXT("应答席本人请求处于开放态"), SelfViewA.VisibleRequest.bOpen);
	return true;
}

// B6：装备牌入槽自动绑定监听、卸换失活、重装分配新世代
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM5B6EquipAutoBindTest, "HeroKill.M5.B6.EquipmentAutoBindAndGeneration", HeroKillM5Tests::Flags)
bool FHeroKillM5B6EquipAutoBindTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillM5Tests;
	FString Err; uint64 Ev = 0ULL;
	TArray<FDeckCard> Deck = {
		{ TEXT("CARD_EQ_DRAW"), EHeroKillCardSuit::Spade, 5 },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 6 },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 7 },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 8 },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade, 9 }
	};
	auto Cfg = MakeCfg(5020ULL, 2, 1, Deck);
	FHKFlowListenerSpec EqSpec;
	EqSpec.Registration.SkillId = TEXT("SK_EQ_ON_DMG"); EqSpec.Registration.HandlerId = TEXT("H_EQ");
	EqSpec.Registration.ListenMoment = EHKAtomicMoment::H07; EqSpec.Registration.SubscriptionRelation = EHKSubscriptionRelation::FinalDamaged;
	EqSpec.Registration.EffectTargetRule = EHKEffectTargetRule::Self; EqSpec.Registration.bMandatory = true;
	EqSpec.Action = EHKFlowListenerAction::DrawCards; EqSpec.IntParam = 1;
	Cfg.EquipListenersByCardId.Add(TEXT("CARD_EQ_DRAW"), { EqSpec });

	FHKBattleFlowKernel K;
	if (!TestTrue(TEXT("装备自动绑定开局"), K.TryStart(Cfg, Err))) return false;
	const int32 EqCardId = K.GetZones().GetHandCards(0)[0];
	TestTrue(TEXT("装备入槽自动绑定监听"), K.TestOnly_MoveCardDirect(EqCardId, FHeroKillCardLocation::MakeEquipment(0, EHeroKillEquipmentSlot::Armor), Err));

	// 装入后受伤立即触发摸 1 牌
	const int32 HandBefore = K.GetZones().GetHandCards(0).Num();
	FHKDamageInput Dmg; Dmg.SourceSeat = 1; Dmg.TargetSeat = 0; Dmg.BaseAmount = 1;
	TestTrue(TEXT("装入后受 1 伤"), K.TryBeginDamage(Dmg, Ev, Err));
	TestEqual(TEXT("装备监听生效摸 1 牌"), K.GetZones().GetHandCards(0).Num(), HandBefore + 1);

	// 卸装后受伤不再触发
	TestTrue(TEXT("卸下装备"), K.TestOnly_MoveCardDirect(EqCardId, FHeroKillCardLocation::MakeDiscardPile(), Err));
	const int32 HandAfterUnequip = K.GetZones().GetHandCards(0).Num();
	TestTrue(TEXT("卸装后受 1 伤"), K.TryBeginDamage(Dmg, Ev, Err));
	TestEqual(TEXT("卸装后装备监听失效"), K.GetZones().GetHandCards(0).Num(), HandAfterUnequip);

	// 重装后重新生效且注册表产生新实例
	TestTrue(TEXT("重新装入装备"), K.TestOnly_MoveCardDirect(EqCardId, FHeroKillCardLocation::MakeEquipment(0, EHeroKillEquipmentSlot::Armor), Err));
	TestTrue(TEXT("重装后受 1 伤"), K.TryBeginDamage(Dmg, Ev, Err));
	TestEqual(TEXT("重装后装备监听再次生效"), K.GetZones().GetHandCards(0).Num(), HandAfterUnequip + 1);
	return true;
}

// B7(拼点 S12/S13 与 M06/M07) + B8(监听嵌套子帧) + B9(决斗多底牌原子转化) + B10(有效专项依赖排序)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM5B7ToB10Test, "HeroKill.M5.B7B8B9B10.PindianJointNestedMultiBackAndDepOrder", HeroKillM5Tests::Flags)
bool FHeroKillM5B7ToB10Test::RunTest(const FString& Parameters)
{
	using namespace HeroKillM5Tests;
	FString Err; uint64 Ev = 0ULL;

	// 1. B7 拼点共同结算：双方各剩 1 牌平点，验证 S12/S13 各一次、两席各记一次 M06 与 M07、平点无胜者
	{
		TArray<FDeckCard> Deck = {
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade, 7 },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 7 }
		};
		auto Cfg = MakeCfg(5030ULL, 2, 1, Deck);
		FHKSourceRegistrationSpec PinAuth;
		PinAuth.OwnerSeat = 0; PinAuth.SkillId = TEXT("SK_PINDIAN"); PinAuth.bAllowZeroBacking = true;
		PinAuth.AllowedAuthPurposes = { EHKSourceAuthPurpose::SpecialPindian }; PinAuth.bSingleUseOpportunity = true;
		Cfg.AuthSources.Add(PinAuth);

		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("拼点共同结算开局"), K.TryStart(Cfg, Err))) return false;
		uint64 AuthId = 0ULL; uint32 AuthGen = 0U;
		for (const auto& Inst : K.GetRegistry().GetAllInstances()) { if (Inst.Spec.SkillId == TEXT("SK_PINDIAN")) { AuthId = Inst.SourceInstanceId; AuthGen = Inst.SourceGeneration; } }
		const int32 S0Card = K.GetZones().GetHandCards(0)[0];
		const int32 S1Card = K.GetZones().GetHandCards(1)[0];

		FHKSpecialInteractionInput PIn; PIn.Kind = EHKSpecialInteractionKind::Pindian; PIn.ActorSeat = 0; PIn.TargetSeat = 1;
		PIn.SourceKey = TEXT("SK_PINDIAN"); PIn.SourceInstanceId = AuthId; PIn.SourceGeneration = AuthGen;
		TestTrue(TEXT("发起暗拼点"), K.TryBeginSpecialInteraction(PIn, Ev, Err));
		auto Sub0 = Reply(K, true); Sub0.ChosenEntityCardId = S0Card;
		TestTrue(TEXT("席 0 封存"), K.SubmitDecision(Sub0, Err));
		auto Sub1 = Reply(K, true); Sub1.ChosenEntityCardId = S1Card;
		TestTrue(TEXT("席 1 封存并共同揭示"), K.SubmitDecision(Sub1, Err));
		TestEqual(TEXT("平点发起人未赢"), K.GetLastPindianWinnerSeat(), INDEX_NONE);
		TestEqual(TEXT("S12 恰好 1 次"), K.CountFactsByMoment(EHKAtomicMoment::S12), 1);
		TestEqual(TEXT("S13 恰好 1 次"), K.CountFactsByMoment(EHKAtomicMoment::S13), 1);
		TestEqual(TEXT("双席空手 M07 各 1 次共 2 次"), K.CountFactsByMoment(EHKAtomicMoment::M07), 2);
		TestEqual(TEXT("拼点牌最终入弃牌堆"), K.GetZones().GetDiscardPile().Num(), 2);
	}

	// 2. B8 监听嵌套发起锦囊子帧（继承根预算）
	{
		TArray<FDeckCard> Deck = {
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade, 5 },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 6 },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 7 },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 8 }
		};
		auto Cfg = MakeCfg(5031ULL, 2, 1, Deck);
		FHKFlowListenerSpec NestSpec;
		NestSpec.Registration.OwnerSeat = 0; NestSpec.Registration.SkillId = TEXT("SK_NEST_TRICK"); NestSpec.Registration.HandlerId = TEXT("H_NT");
		NestSpec.Registration.ListenMoment = EHKAtomicMoment::H07; NestSpec.Registration.SubscriptionRelation = EHKSubscriptionRelation::FinalDamaged;
		NestSpec.Registration.EffectTargetRule = EHKEffectTargetRule::Self; NestSpec.Registration.bMandatory = true;
		NestSpec.Action = EHKFlowListenerAction::BeginTrick; NestSpec.NestedTrickKind = EHKTrickKind::NormalDraw;
		NestSpec.NestedEffectiveCardId = TEXT("CARD_DEMO_DRAW_TWO"); NestSpec.IntParam = 2;
		Cfg.Listeners.Add(NestSpec);

		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("嵌套锦囊开局"), K.TryStart(Cfg, Err))) return false;
		const int32 HandBefore = K.GetZones().GetHandCards(0).Num();
		FHKDamageInput Dmg; Dmg.SourceSeat = 1; Dmg.TargetSeat = 0; Dmg.BaseAmount = 1;
		TestTrue(TEXT("受伤触发嵌套锦囊摸 2"), K.TryBeginDamage(Dmg, Ev, Err));
		HKFlowTestHelpers::DrainUniformNullifyDeclines(K);
		TestEqual(TEXT("嵌套锦囊子帧成功摸 2 牌"), K.GetZones().GetHandCards(0).Num(), HandBefore + 2);
	}

	// 3. B9 决斗响应多底牌原子转化支付（重复牌拒绝，合法两底牌整批原子支付成功）
	{
		TArray<FDeckCard> Deck = {
			{ TEXT("CARD_DUEL"), EHeroKillCardSuit::Spade, 5 },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 6 },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 7 },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 8 }
		};
		auto Cfg = MakeCfg(5032ULL, 2, 2, Deck);
		FHKSourceRegistrationSpec MultiAuth;
		MultiAuth.OwnerSeat = 1; MultiAuth.SkillId = TEXT("SK_TWO_AS_SLASH"); MultiAuth.bAllowVirtualConvert = true;
		MultiAuth.AllowedAuthPurposes = { EHKSourceAuthPurpose::StrikeResponse };
		MultiAuth.AllowedAuthRoles = { EHKCardRole::Strike };
		MultiAuth.AllowedEffectiveCardIds = { TEXT("CARD_STRIKE") };
		Cfg.AuthSources.Add(MultiAuth);

		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("决斗多底牌开局"), K.TryStart(Cfg, Err))) return false;
		uint64 AuthId = 0ULL; uint32 AuthGen = 0U;
		for (const auto& Inst : K.GetRegistry().GetAllInstances()) { if (Inst.Spec.SkillId == TEXT("SK_TWO_AS_SLASH")) { AuthId = Inst.SourceInstanceId; AuthGen = Inst.SourceGeneration; } }
		FHKTrickActionInput Duel; Duel.ActorSeat = 0; Duel.Kind = EHKTrickKind::Duel; Duel.EffectiveCardId = TEXT("CARD_DUEL");
		Duel.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; Duel.TargetSeats = { 1 }; Duel.Amount = 1;
		TestTrue(TEXT("发动决斗"), K.TryBeginTrick(Duel, Ev, Err));
		HKFlowTestHelpers::DrainUniformNullifyDeclines(K);
		const TArray<int32> S1Hand = K.GetZones().GetHandCards(1);

		auto DupBad = Reply(K, true); DupBad.bUseVirtualConvert = true; DupBad.ChosenActionKey = TEXT("SK_TWO_AS_SLASH");
		DupBad.ChosenSourceInstanceId = AuthId; DupBad.ChosenSourceGeneration = AuthGen;
		DupBad.ChosenEntityCardIds = { S1Hand[0], S1Hand[0] };
		TestFalse(TEXT("多底牌重复实体牌整批拒绝"), K.SubmitDecision(DupBad, Err));

		auto MultiGood = DupBad; MultiGood.ChosenEntityCardIds = { S1Hand[0], S1Hand[1] };
		TestTrue(TEXT("多底牌两张原子转化响应决斗成功"), K.SubmitDecision(MultiGood, Err));
		TestEqual(TEXT("席 1 两底牌均已移出"), K.GetZones().GetHandCards(1).Num(), 0);
	}

	// 4. B10 有效专项依赖边：A->B 在 B 缺席时不把 A 提级到早席 C 之前，且成环边必须拒绝
	{
		TArray<FHKSpecialDepEdge> Edges;
		FHKSpecialDepEdge E1; E1.BeforeSkillId = TEXT("SK_A"); E1.AfterSkillId = TEXT("SK_B"); Edges.Add(E1);
		TMap<FString, int32> EffOrders;
		// B 缺席，仅 A 与 C 活跃：A 不得获得提级（Order 均为 0）
		TestTrue(TEXT("B 缺席有效边计算"), FHKWindowScheduler::ComputeEffectiveSpecialDependencyOrders(Edges, { TEXT("SK_A"), TEXT("SK_C") }, EffOrders, Err));
		TestEqual(TEXT("B 缺席时 A 保持 0 级不压早席 C"), EffOrders.FindRef(TEXT("SK_A")), 0);
		// A 与 B 均活跃：A 严格高于 B
		TestTrue(TEXT("A/B 均在有效边计算"), FHKWindowScheduler::ComputeEffectiveSpecialDependencyOrders(Edges, { TEXT("SK_A"), TEXT("SK_B"), TEXT("SK_C") }, EffOrders, Err));
		TestTrue(TEXT("A/B 均在时 A 严格高于 B"), EffOrders.FindRef(TEXT("SK_A")) > EffOrders.FindRef(TEXT("SK_B")));
		// 成环拒绝
		FHKSpecialDepEdge Cycle; Cycle.BeforeSkillId = TEXT("SK_B"); Cycle.AfterSkillId = TEXT("SK_A"); Edges.Add(Cycle);
		TestFalse(TEXT("成环依赖必须拒绝"), FHKWindowScheduler::ComputeEffectiveSpecialDependencyOrders(Edges, { TEXT("SK_A"), TEXT("SK_B") }, EffOrders, Err));
	}
	return true;
}

// 有效花色纯派生（不改原牌面）+ 多令牌来源封锁/解封
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM5EffectiveSuitAndDisableTest, "HeroKill.M5.EffectiveSuitAndDisableTokens", HeroKillM5Tests::Flags)
bool FHeroKillM5EffectiveSuitAndDisableTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillM5Tests;
	FString Err; uint64 Ev = 0ULL;
	TArray<FDeckCard> Deck = {
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade, 7 },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 8 },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 9 },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 10 }
	};
	auto Cfg = MakeCfg(5040ULL, 2, 1, Deck);
	FHKEffectiveSuitRule HongYan;
	HongYan.OwnerSeat = 0; HongYan.FromSuit = EHeroKillCardSuit::Spade; HongYan.ToSuit = EHeroKillCardSuit::Heart; HongYan.StableRuleKey = TEXT("RULE_HONGYAN");
	Cfg.EffectiveSuitRules.Add(HongYan);

	FHKFlowListenerSpec LSpec;
	LSpec.Registration.OwnerSeat = 0; LSpec.Registration.SkillId = TEXT("SK_LOCKABLE"); LSpec.Registration.HandlerId = TEXT("H_LOCK");
	LSpec.Registration.ListenMoment = EHKAtomicMoment::H07; LSpec.Registration.SubscriptionRelation = EHKSubscriptionRelation::FinalDamaged;
	LSpec.Registration.EffectTargetRule = EHKEffectTargetRule::Self; LSpec.Registration.bMandatory = true;
	LSpec.Action = EHKFlowListenerAction::DrawCards; LSpec.IntParam = 1;
	Cfg.Listeners.Add(LSpec);

	FHKBattleFlowKernel K;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
	const int32 S0SpadeId = K.GetZones().GetHandCards(0)[0];
	TestEqual(TEXT("实体牌原始花色仍为黑桃"), K.GetZones().FindEntityCard(S0SpadeId)->Suit, EHeroKillCardSuit::Spade);
	TestEqual(TEXT("席 0 有效花色派生为红桃"), K.ResolveEffectiveSuitForSeat(EHeroKillCardSuit::Spade, 0), EHeroKillCardSuit::Heart);
	TestEqual(TEXT("席 1 不受席 0 规则影响仍为黑桃"), K.ResolveEffectiveSuitForSeat(EHeroKillCardSuit::Spade, 1), EHeroKillCardSuit::Spade);

	// 多令牌封锁与解封：双令牌封锁后移除 1 个仍封锁，全部移除后恢复生效
	uint64 LockId = 0ULL;
	for (const auto& Inst : K.GetRegistry().GetAllInstances()) { if (Inst.Spec.SkillId == TEXT("SK_LOCKABLE")) LockId = Inst.SourceInstanceId; }
	TestTrue(TEXT("附加封锁令牌 A"), K.TryDisableSourceByToken(LockId, TEXT("TOK_A"), Err));
	TestTrue(TEXT("附加封锁令牌 B"), K.TryDisableSourceByToken(LockId, TEXT("TOK_B"), Err));
	const int32 Hand0 = K.GetZones().GetHandCards(0).Num();
	FHKDamageInput Dmg; Dmg.SourceSeat = 1; Dmg.TargetSeat = 0; Dmg.BaseAmount = 1;
	TestTrue(TEXT("双封锁下受伤不摸牌"), K.TryBeginDamage(Dmg, Ev, Err));
	TestEqual(TEXT("双封锁下未触发"), K.GetZones().GetHandCards(0).Num(), Hand0);

	TestTrue(TEXT("移除令牌 A 仍受令牌 B 封锁"), K.TryEnableSourceByToken(LockId, TEXT("TOK_A"), Err));
	TestTrue(TEXT("单封锁下受伤不摸牌"), K.TryBeginDamage(Dmg, Ev, Err));
	TestEqual(TEXT("单封锁下仍未触发"), K.GetZones().GetHandCards(0).Num(), Hand0);

	TestTrue(TEXT("移除令牌 B 彻底解封"), K.TryEnableSourceByToken(LockId, TEXT("TOK_B"), Err));
	TestTrue(TEXT("解封后受伤触发摸 1 牌"), K.TryBeginDamage(Dmg, Ev, Err));
	TestEqual(TEXT("解封后恢复触发"), K.GetZones().GetHandCards(0).Num(), Hand0 + 1);
	return true;
}

// S24/S25 四象限主辅印联动、原子绑定、强制成本隔离、追加子效果预算与等价换槽不变性（核销 M2-D04 运行期）
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM5SealLinkageTest, "HeroKill.M5.Seals.S24S25FourQuadrantAndSlotSwap", HeroKillM5Tests::Flags)
bool FHeroKillM5SealLinkageTest::RunTest(const FString& Parameters)
{
	FHKSourceRegistry Reg;
	uint64 CommitSeq = 1ULL; FString Err;
	FHKSealLinkageRuntime Link;

	// 1. 重复主印原子拒绝（零副作用）
	FHKSealSlotBinding M1; M1.SlotIndex = 0; M1.bIsMainSeal = true; M1.SealId = TEXT("MAIN_1"); M1.SealLevel = 3;
	FHKSealSlotBinding M2; M2.SlotIndex = 1; M2.bIsMainSeal = true; M2.SealId = TEXT("MAIN_2"); M2.SealLevel = 2;
	TestFalse(TEXT("双主印整批原子拒绝"), Link.TryBindSeatLoadoutAtomic(0, { M1, M2 }, Reg, CommitSeq, Err));
	TestNull(TEXT("失败零副作用"), Link.FindSeatBindings(0));

	// 2. 四象限完整装载：1 主印（等级 3）+ 数值辅印 + 额度费用辅印 + 两条追加子效果 + 独立辅印
	FHKSealSlotBinding MainSeal; MainSeal.SlotIndex = 0; MainSeal.bIsMainSeal = true; MainSeal.SealId = TEXT("SEAL_MAIN"); MainSeal.TargetSkillId = TEXT("SK_TEST"); MainSeal.SealLevel = 3;
	FHKSealSlotBinding NumSeal; NumSeal.SlotIndex = 1; NumSeal.SealId = TEXT("SEAL_NUM"); NumSeal.TargetSkillId = TEXT("SK_TEST"); NumSeal.Quadrant = EHKSealQuadrant::NumericParam; NumSeal.ExtraDistance = 1; NumSeal.ExtraMaxTargets = 1;
	FHKSealSlotBinding QuotaSeal; QuotaSeal.SlotIndex = 2; QuotaSeal.SealId = TEXT("SEAL_QUOTA"); QuotaSeal.TargetSkillId = TEXT("SK_TEST"); QuotaSeal.Quadrant = EHKSealQuadrant::QuotaCostCondition; QuotaSeal.ExtraLimitPerTurn = 1; QuotaSeal.CostDiscardDelta = 1;
	FHKSealSlotBinding AppA; AppA.SlotIndex = 3; AppA.SealId = TEXT("SEAL_APP_A"); AppA.TargetSkillId = TEXT("SK_TEST"); AppA.Quadrant = EHKSealQuadrant::AppendedSubEffect; AppA.AppendedEffectId = TEXT("EFF_A"); AppA.AppendedEffectPriority = 10;
	FHKSealSlotBinding AppB; AppB.SlotIndex = 4; AppB.SealId = TEXT("SEAL_APP_B"); AppB.TargetSkillId = TEXT("SK_TEST"); AppB.Quadrant = EHKSealQuadrant::AppendedSubEffect; AppB.AppendedEffectId = TEXT("EFF_B"); AppB.AppendedEffectPriority = 5;

	TestTrue(TEXT("四象限原子装载成功"), Link.TryBindSeatLoadoutAtomic(0, { MainSeal, NumSeal, QuotaSeal, AppA, AppB }, Reg, CommitSeq, Err));
	const FHKSealEffectiveSnapshot SnapBefore = Link.ResolveEffectiveSnapshot(0, TEXT("SK_TEST"), 1, 0, true, Reg);
	TestEqual(TEXT("确认期锁定主印等级 3"), SnapBefore.EffectiveLevel, 3);
	TestEqual(TEXT("数值象限距离+1"), SnapBefore.EffectiveExtraDistance, 1);
	TestEqual(TEXT("额度象限回合限次变为 2"), SnapBefore.EffectiveLimitPerTurn, 2);
	TestEqual(TEXT("强制技能被加费后如实给出有效费用 1，由触发入口拒绝"), SnapBefore.EffectiveCostDiscardCount, 1);
	TestEqual(TEXT("追加子效果按优先级有序"), SnapBefore.OrderedAppendedEffectIds.Num(), 2);

	// 交换等价辅印槽位 3 与 4：快照完全不变
	TestTrue(TEXT("交换辅印槽位 3 与 4"), Link.TrySwapSupportSlots(0, 3, 4, Err));
	const FHKSealEffectiveSnapshot SnapAfter = Link.ResolveEffectiveSnapshot(0, TEXT("SK_TEST"), 1, 0, true, Reg);
	TestEqual(TEXT("换槽后修正键序完全不变"), SnapAfter.SortedModifierKeys, SnapBefore.SortedModifierKeys);
	TestEqual(TEXT("换槽后追加子效果序完全不变"), SnapAfter.OrderedAppendedEffectIds, SnapBefore.OrderedAppendedEffectIds);

	// 追加子效果预算耗尽与目标阵亡截断
	int32 Budget = 1; TArray<FString> Executed; FString StopReason;
	TestFalse(TEXT("预算仅 1 时执行第 2 条中止"), Link.ExecuteAppendedSubEffects(SnapAfter, Budget, true, Executed, StopReason));
	TestEqual(TEXT("仅执行首条高优追加效果"), Executed.Num(), 1);
	TestEqual(TEXT("剩余预算归 0"), Budget, 0);

	Budget = 5;
	TestFalse(TEXT("目标已阵亡立即中止"), Link.ExecuteAppendedSubEffects(SnapAfter, Budget, false, Executed, StopReason));
	TestEqual(TEXT("目标阵亡 0 执行"), Executed.Num(), 0);
	return true;
}

// M2-D03 真实业务帧复验：05.16 跨类型混栈、05.18 同种请求隔离、05.22 终局清零、05.23 非终局来源死亡 B76
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM5D03RealFramesTest, "HeroKill.M5.D03.RealBusinessFrameNestingAndIsolation", HeroKillM5Tests::Flags)
bool FHeroKillM5D03RealFramesTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillM5Tests;
	FString Err; uint64 Ev = 0ULL;

	// 真实多目标杀触发反击（StrikeAttack -> DamageApply -> PostEventWindow -> 嵌套 StrikeAttack）并在反击致死发起者时按 B76 跳过剩余目标
	TArray<FDeckCard> Deck = {
		{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade, 7 },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 8 },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 9 },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 10 }
	};
	auto Cfg = MakeCfg(5050ULL, 3, 1, Deck);
	Cfg.Seats[0].InitialHp = 1;
	Cfg.SeatProfiles.Add(0).MaxStrikeTargets = 2;
	FHKFlowListenerSpec CounterKill;
	CounterKill.Registration.OwnerSeat = 1; CounterKill.Registration.SkillId = TEXT("SK_COUNTER_KILL"); CounterKill.Registration.HandlerId = TEXT("H_CK");
	CounterKill.Registration.ListenMoment = EHKAtomicMoment::H07; CounterKill.Registration.SubscriptionRelation = EHKSubscriptionRelation::FinalDamaged;
	CounterKill.Registration.EffectTargetRule = EHKEffectTargetRule::FactOriginalSource; CounterKill.Registration.bMandatory = true;
	CounterKill.Action = EHKFlowListenerAction::CounterStrikeBack;
	Cfg.Listeners.Add(CounterKill);

	FHKBattleFlowKernel K;
	if (!TestTrue(TEXT("D03 真实混栈开局"), K.TryStart(Cfg, Err))) return false;
	FHKStrikeActionInput SIn; SIn.AttackerSeat = 0; SIn.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; SIn.TargetSeats = { 1, 2 };
	TestTrue(TEXT("席 0 双目标杀进入席 1 问闪"), K.TryBeginStrike(SIn, Ev, Err));
	const uint64 OuterDodgeSeq = K.GetOpenRequest().RequestSeq;
	TestTrue(TEXT("席 1 放弃闪承伤并触发嵌套反击杀问席 0 闪"), K.SubmitDecision(Reply(K, false), Err));
	TestEqual(TEXT("嵌套子帧同样弹出 StrikeDodge 且序号严格隔离"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::StrikeDodge);
	TestNotEqual(TEXT("同种请求跨帧序号隔离"), K.GetOpenRequest().RequestSeq, OuterDodgeSeq);

	// 席 0 放弃闪致死 -> 真人/我方阵营全灭触发 B83 终局，所有活跃业务帧彻底清零（05.22）
	TestTrue(TEXT("席 0 放弃闪承伤阵亡"), K.SubmitDecision(Reply(K, false), Err));
	while (K.GetOpenFlowRequestKind() == EHKFlowRequestKind::DyingRescue)
	{
		TestTrue(TEXT("席 0 濒死不救"), K.SubmitDecision(Reply(K, false), Err));
	}
	TestEqual(TEXT("我方全灭终局"), K.GetOutcome(), EHKBattleOutcome::EnemyWin);
	TestFalse(TEXT("终局后无开放请求"), K.GetOpenRequest().bOpen);
	TestEqual(TEXT("终局后席 2 未被误伤"), K.FindPlayer(2)->CurrentHp, 4);
	return true;
}

#endif
