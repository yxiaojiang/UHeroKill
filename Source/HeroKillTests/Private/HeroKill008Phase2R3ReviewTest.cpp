// 版权与工程归属：HeroKill
// 职责：验证 HK-CORE-008 第二段第 3 轮复审整改（008-P2-R1-03、008-P2-R1-06、008-P2-R3-01、008-P2-R3-02）的失败反例、快照守恒与合法对照。
// 依赖：HeroKill008Fixture.h、HKBattleFlowKernel.h。
// 生命周期边界：Editor 专属 AutomationTest，纯内存无头执行，不修改既有批准测试断言。

#include "HeroKill008Fixture.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HK008P2R3
{
	using namespace HK008;

	static FHKSourceRegistrationSpec MakeAuth(
		int32 Seat,
		const FString& SkillId,
		bool bZeroBacking,
		bool bConvert,
		TArray<EHKSourceAuthPurpose> Purposes,
		TArray<EHKCardRole> Roles,
		TArray<FString> AllowedEffectiveIds = {},
		bool bSingleUse = false,
		int32 LimitPerMatch = 0)
	{
		FHKSourceRegistrationSpec Spec;
		Spec.OwnerSeat = Seat;
		Spec.SkillId = SkillId;
		Spec.HandlerId = TEXT("AUTH_") + SkillId;
		Spec.Category = EHKSourceCategory::Innate;
		Spec.Channel = EHKSourceChannel::Active;
		Spec.SameNamePolicy = EHKSourceMergePolicy::Independent;
		Spec.bAllowZeroBacking = bZeroBacking;
		Spec.bAllowVirtualConvert = bConvert;
		Spec.AllowedAuthPurposes = MoveTemp(Purposes);
		Spec.AllowedAuthRoles = MoveTemp(Roles);
		Spec.AllowedEffectiveCardIds = MoveTemp(AllowedEffectiveIds);
		Spec.bSingleUseOpportunity = bSingleUse;
		Spec.LimitPerMatch = LimitPerMatch;
		return Spec;
	}

	// 双席从席 0 出牌阶段完整推进一轮回到席 0 出牌阶段（不摸牌）。
	static bool AdvanceFullCycleBackToSeat0Play(FHKBattleFlowKernel& K, FString& Err)
	{
		if (!K.TryEndPlay(0, Err)) return false;
		// 席 0 Discard -> End -> 席 1 Start -> Judgment -> Draw -> Play
		for (int32 i = 0; i < 5; ++i)
		{
			if (!K.TryAdvancePhase(Err)) return false;
		}
		if (K.GetTurnOwnerSeat() != 1 || K.GetPhase() != EHeroKillTurnPhase::Play) return false;
		if (!K.TryEndPlay(1, Err)) return false;
		// 席 1 Discard -> End -> 席 0 Start -> Judgment -> Draw -> Play
		for (int32 i = 0; i < 5; ++i)
		{
			if (!K.TryAdvancePhase(Err)) return false;
		}
		return K.GetTurnOwnerSeat() == 0 && K.GetPhase() == EHeroKillTurnPhase::Play;
	}
}

// 008-P2-R1-03：未使用的单次特殊交互机会在窗口/回合结束后失效，跨回合不得继续使用；新回合新签发机会有效
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKill008P2R3SpecialOppExpiryTest, "HeroKill.HK008.P2R3.SpecialOpportunityTurnExpiry", HK008::Flags)
bool FHeroKill008P2R3SpecialOppExpiryTest::RunTest(const FString& Parameters)
{
	using namespace HK008;
	using namespace HK008P2R3;
	FString Err;
	uint64 Ev = 0ULL;

	FCards Deck = {
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart }
	};

	// 9350：当场使用单次分配机会成功
	{
		auto Cfg = Make(9350ULL, 2, 1, Deck);
		Cfg.BaseDrawPerTurn = 0;
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("9350开局"), K.TryStart(Cfg, Err))) return false;
		auto Spec = MakeAuth(0, TEXT("SK_ASSIGN_ONCE"), true, false, { EHKSourceAuthPurpose::SpecialDirectAssign }, {}, {}, true);
		Spec.MaxAssignDrawCount = 1;
		uint64 Id = 0ULL; uint32 Gen = 0U;
		TestTrue(TEXT("注册当场分配机会"), K.TestOnly_RegisterAuthSource(Spec, Id, Gen, Err));
		FHKSpecialInteractionInput In;
		In.Kind = EHKSpecialInteractionKind::DirectAssignDraw; In.ActorSeat = 0; In.AssignTargetSeats = { 0 };
		In.SourceKey = TEXT("SK_ASSIGN_ONCE"); In.SourceInstanceId = Id; In.SourceGeneration = Gen;
		TestTrue(TEXT("9350 当场分配成功"), K.TryBeginSpecialInteraction(In, Ev, Err));
		TestEqual(TEXT("9350 挂起直接分配选择"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::DirectAssignSelect);
		auto Sub = Reply(K, true); Sub.ChosenTargetSeats = { 0 };
		TestTrue(TEXT("9350 提交分配目标"), K.SubmitDecision(Sub, Err));
		TestEqual(TEXT("9350 席 0 手牌 1->2"), K.GetZones().GetHandCards(0).Num(), 2);
	}

	// 9351 & 9352：未使用的单次机会跨回合失效（覆盖 DirectAssignDraw / Pindian / Gongxin），新回合新签发机会成功
	for (EHKSpecialInteractionKind Kind : { EHKSpecialInteractionKind::DirectAssignDraw, EHKSpecialInteractionKind::Pindian, EHKSpecialInteractionKind::Gongxin })
	{
		auto Cfg = Make(9351ULL + static_cast<uint64>(Kind), 2, 1, Deck);
		Cfg.BaseDrawPerTurn = 0;
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("跨回合开局"), K.TryStart(Cfg, Err))) return false;

		const EHKSourceAuthPurpose Purpose = (Kind == EHKSpecialInteractionKind::DirectAssignDraw) ? EHKSourceAuthPurpose::SpecialDirectAssign
			: ((Kind == EHKSpecialInteractionKind::Pindian) ? EHKSourceAuthPurpose::SpecialPindian : EHKSourceAuthPurpose::SpecialGongxin);
		auto Spec = MakeAuth(0, TEXT("SK_SP_ONCE"), true, false, { Purpose }, {}, {}, true);
		if (Kind == EHKSpecialInteractionKind::DirectAssignDraw) Spec.MaxAssignDrawCount = 1;

		uint64 OldId = 0ULL; uint32 OldGen = 0U;
		TestTrue(TEXT("首回合签发未用单次机会"), K.TestOnly_RegisterAuthSource(Spec, OldId, OldGen, Err));
		if (!TestTrue(TEXT("推进完整两席回合回到席 0 出牌阶段"), AdvanceFullCycleBackToSeat0Play(K, Err))) return false;

		const auto SnapBeforeOld = Snapshot(K);
		FHKSpecialInteractionInput OldIn;
		OldIn.Kind = Kind; OldIn.ActorSeat = 0; OldIn.TargetSeat = 1;
		if (Kind == EHKSpecialInteractionKind::DirectAssignDraw) OldIn.AssignTargetSeats = { 0 };
		OldIn.SourceKey = TEXT("SK_SP_ONCE"); OldIn.SourceInstanceId = OldId; OldIn.SourceGeneration = OldGen;
		TestFalse(TEXT("008-P2-R1-03: 跨回合旧单次机会必须失效拒绝"), K.TryBeginSpecialInteraction(OldIn, Ev, Err));
		TestTrue(TEXT("跨回合旧机会拒绝零变更"), SnapBeforeOld == Snapshot(K));

		// 9352：新回合重新签发单次机会必须成功
		uint64 NewId = 0ULL; uint32 NewGen = 0U;
		TestTrue(TEXT("新回合重新签发单次机会"), K.TestOnly_RegisterAuthSource(Spec, NewId, NewGen, Err));
		FHKSpecialInteractionInput NewIn = OldIn;
		NewIn.SourceInstanceId = NewId; NewIn.SourceGeneration = NewGen;
		TestTrue(TEXT("新回合新签发机会成功"), K.TryBeginSpecialInteraction(NewIn, Ev, Err));
	}
	return true;
}

// 008-P2-R1-06：原生响应不得携带多余或错误来源字段（覆盖群攻、决斗、闪、借刀、追杀、救援），拒绝零变更且原问可合法改答
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKill008P2R3ExplicitSourceNativeRespTest, "HeroKill.HK008.P2R3.ExplicitSourceOnNativeResponse", HK008::Flags)
bool FHeroKill008P2R3ExplicitSourceNativeRespTest::RunTest(const FString& Parameters)
{
	using namespace HK008;
	FString Err;
	uint64 Ev = 0ULL;

	// 1. 9341：群攻响应原生实体杀附带 SK_MISSING/999/1 拒绝零变更，原问改答纯原生成功
	{
		FCards Deck = {
			{ TEXT("CARD_SAVAGE"), EHeroKillCardSuit::Spade },
			{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Heart },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond }
		};
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("9341群攻开局"), K.TryStart(Make(9341ULL, 2, 1, Deck), Err))) return false;
		FHKTrickActionInput Sav; Sav.ActorSeat = 0; Sav.Kind = EHKTrickKind::GroupSavage; Sav.EffectiveCardId = TEXT("CARD_SAVAGE");
		Sav.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; Sav.TargetSeats = { 1 }; Sav.Amount = 1;
		TestTrue(TEXT("发动烽火"), K.TryBeginTrick(Sav, Ev, Err));
		HKFlowTestHelpers::DrainUniformNullifyDeclines(K);
		const auto SnapAsk = Snapshot(K);
		const int32 S1Slash = K.GetZones().GetHandCards(1)[0];

		auto Bad = Reply(K, true);
		Bad.ChosenEntityCardId = S1Slash;
		Bad.bUseVirtualConvert = false;
		Bad.ChosenActionKey = TEXT("SK_MISSING"); Bad.ChosenSourceInstanceId = 999ULL; Bad.ChosenSourceGeneration = 1U;
		TestFalse(TEXT("008-P2-R1-06: 群攻原生杀附带错误来源拒绝"), K.SubmitDecision(Bad, Err));
		TestTrue(TEXT("群攻错误来源拒绝零变更且保留原问"), SnapAsk == Snapshot(K));

		auto Good = Reply(K, true); Good.ChosenEntityCardId = S1Slash;
		TestTrue(TEXT("群攻原问改答纯原生杀成功"), K.SubmitDecision(Good, Err));
		TestEqual(TEXT("席 1 满血"), K.FindPlayer(1)->CurrentHp, 4);
	}

	// 2. 决斗响应原生杀附带错误来源拒绝，原问改答纯原生成功
	{
		FCards Deck = {
			{ TEXT("CARD_DUEL"), EHeroKillCardSuit::Spade },
			{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Heart },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond }
		};
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("决斗开局"), K.TryStart(Make(9343ULL, 2, 1, Deck), Err))) return false;
		FHKTrickActionInput Duel; Duel.ActorSeat = 0; Duel.Kind = EHKTrickKind::Duel; Duel.EffectiveCardId = TEXT("CARD_DUEL");
		Duel.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; Duel.TargetSeats = { 1 }; Duel.Amount = 1;
		TestTrue(TEXT("发动决斗"), K.TryBeginTrick(Duel, Ev, Err));
		HKFlowTestHelpers::DrainUniformNullifyDeclines(K);
		const auto SnapAsk = Snapshot(K);
		const int32 S1Slash = K.GetZones().GetHandCards(1)[0];

		auto Bad = Reply(K, true); Bad.ChosenEntityCardId = S1Slash;
		Bad.ChosenActionKey = TEXT("SK_MISSING"); Bad.ChosenSourceInstanceId = 999ULL; Bad.ChosenSourceGeneration = 1U;
		TestFalse(TEXT("008-P2-R1-06: 决斗原生杀附带错误来源拒绝"), K.SubmitDecision(Bad, Err));
		TestTrue(TEXT("决斗错误来源拒绝零变更"), SnapAsk == Snapshot(K));

		auto Good = Reply(K, true); Good.ChosenEntityCardId = S1Slash;
		TestTrue(TEXT("决斗原问改答纯原生杀成功"), K.SubmitDecision(Good, Err));
	}

	// 3. 出闪与追杀：原生闪附带错误来源拒绝；原生追杀保留动作键 FollowupSlash 但附带错误实例号拒绝，原问改答纯原生追杀成功
	{
		FCards Deck = {
			{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade },
			{ TEXT("CARD_DODGE"), EHeroKillCardSuit::Heart },
			{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Club },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond }
		};
		auto Cfg = Make(9344ULL, 2, 2, Deck);
		Cfg.SeatProfiles.Add(0).bStrikeAllowFollowupOnFullDodge = true;
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("闪与追杀开局"), K.TryStart(Cfg, Err))) return false;
		FHKStrikeActionInput SIn; SIn.AttackerSeat = 0; SIn.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; SIn.TargetSeats = { 1 };
		TestTrue(TEXT("发起出杀"), K.TryBeginStrike(SIn, Ev, Err));
		const auto SnapDodge = Snapshot(K);
		const int32 S1Dodge = K.GetZones().GetHandCards(1)[0];

		auto BadDodge = Reply(K, true); BadDodge.ChosenEntityCardId = S1Dodge;
		BadDodge.ChosenActionKey = TEXT("SK_MISSING"); BadDodge.ChosenSourceInstanceId = 999ULL; BadDodge.ChosenSourceGeneration = 1U;
		TestFalse(TEXT("008-P2-R1-06: 原生闪附带错误来源拒绝"), K.SubmitDecision(BadDodge, Err));
		TestTrue(TEXT("原生闪错误来源拒绝零变更"), SnapDodge == Snapshot(K));

		auto GoodDodge = Reply(K, true); GoodDodge.ChosenEntityCardId = S1Dodge;
		TestTrue(TEXT("原问改答纯原生闪成功"), K.SubmitDecision(GoodDodge, Err));
		TestEqual(TEXT("进入追杀选择"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::StrikeAfterDodgeChoice);
		const auto SnapFollow = Snapshot(K);
		const int32 S0FollowSlash = K.GetZones().GetHandCards(0).Num() > 0 ? K.GetZones().GetHandCards(0)[0] : FHeroKillEntityCard::InvalidEntityCardId;

		auto BadFollow = Reply(K, true); BadFollow.ChosenActionKey = TEXT("FollowupSlash");
		BadFollow.ChosenEntityCardId = S0FollowSlash;
		BadFollow.ChosenSourceInstanceId = 999ULL; BadFollow.ChosenSourceGeneration = 1U;
		TestFalse(TEXT("008-P2-R1-06: 原生实体追杀附带多余实例号拒绝"), K.SubmitDecision(BadFollow, Err));
		TestTrue(TEXT("追杀错误来源拒绝零变更"), SnapFollow == Snapshot(K));

		auto GoodFollow = Reply(K, true); GoodFollow.ChosenActionKey = TEXT("FollowupSlash");
		GoodFollow.ChosenEntityCardId = S0FollowSlash;
		TestTrue(TEXT("追杀保留合法动作键纯原生改答成功"), K.SubmitDecision(GoodFollow, Err));
	}

	// 4. 借刀与救援：借刀原生杀附带错误来源拒绝；救援原生药附带错误来源拒绝，原问改答纯原生成功
	{
		FCards Deck = {
			{ TEXT("CARD_COLLATERAL"), EHeroKillCardSuit::Spade },
			{ TEXT("CARD_WEAPON"), EHeroKillCardSuit::Heart },
			{ TEXT("CARD_PEACH"), EHeroKillCardSuit::Club },
			{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Diamond }
		};
		auto Cfg = Make(9345ULL, 2, 2, Deck);
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("借刀与救援开局"), K.TryStart(Cfg, Err))) return false;
		TestTrue(TEXT("席 1 装备武器"), K.TestOnly_MoveCardDirect(K.GetZones().GetHandCards(1)[0], FHeroKillCardLocation::MakeEquipment(1, EHeroKillEquipmentSlot::Weapon), Err));
		FHKTrickActionInput Coll; Coll.ActorSeat = 0; Coll.Kind = EHKTrickKind::Collateral; Coll.EffectiveCardId = TEXT("CARD_COLLATERAL");
		Coll.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; Coll.TargetSeats = { 1 }; Coll.CollateralVictimSeat = 0; Coll.Amount = 1;
		TestTrue(TEXT("发起借刀"), K.TryBeginTrick(Coll, Ev, Err));
		HKFlowTestHelpers::DrainUniformNullifyDeclines(K);
		const auto SnapColl = Snapshot(K);
		const int32 S1CollSlash = K.GetZones().GetHandCards(1)[0];

		auto BadColl = Reply(K, true); BadColl.ChosenEntityCardId = S1CollSlash;
		BadColl.ChosenActionKey = TEXT("SK_MISSING"); BadColl.ChosenSourceInstanceId = 999ULL; BadColl.ChosenSourceGeneration = 1U;
		TestFalse(TEXT("008-P2-R1-06: 借刀原生杀附带错误来源拒绝"), K.SubmitDecision(BadColl, Err));
		TestTrue(TEXT("借刀错误来源拒绝零变更"), SnapColl == Snapshot(K));

		auto GoodColl = Reply(K, true); GoodColl.ChosenEntityCardId = S1CollSlash;
		TestTrue(TEXT("借刀原问改答纯原生杀成功"), K.SubmitDecision(GoodColl, Err));
		TestTrue(TEXT("席 0 不闪"), K.SubmitDecision(Reply(K, false), Err));

		// 打入濒死验证原生药附带错误来源拒绝
		TestTrue(TEXT("席 0 设 1 血"), K.TestOnly_SetSeatHp(0, 1, Err));
		FHKDamageInput Dmg; Dmg.SourceSeat = 1; Dmg.TargetSeat = 0; Dmg.BaseAmount = 1;
		TestTrue(TEXT("席 0 濒死"), K.TryBeginDamage(Dmg, Ev, Err));
		const auto SnapDie = Snapshot(K);
		const int32 S0Peach = K.GetZones().GetHandCards(0)[0];

		auto BadPeach = Reply(K, true); BadPeach.ChosenEntityCardId = S0Peach;
		BadPeach.ChosenActionKey = TEXT("SK_MISSING"); BadPeach.ChosenSourceInstanceId = 999ULL; BadPeach.ChosenSourceGeneration = 1U;
		TestFalse(TEXT("008-P2-R1-06: 原生药救援附带错误来源拒绝"), K.SubmitDecision(BadPeach, Err));
		TestTrue(TEXT("原生药错误来源拒绝零变更"), SnapDie == Snapshot(K));

		auto GoodPeach = Reply(K, true); GoodPeach.ChosenEntityCardId = S0Peach;
		TestTrue(TEXT("原问改答纯原生药成功"), K.SubmitDecision(GoodPeach, Err));
		TestEqual(TEXT("席 0 救回至 1 血"), K.FindPlayer(0)->CurrentHp, 1);
	}
	return true;
}

// 008-P2-R3-01：转化药与授权零底牌救援必须按生效药定义结算回复量与禁用/非法拦截，原生药按实体定义，谪仙不受药定义阻断
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKill008P2R3RescueEffectiveDefTest, "HeroKill.HK008.P2R3.RescueEffectiveCardDefinition", HK008::Flags)
bool FHeroKill008P2R3RescueEffectiveDefTest::RunTest(const FString& Parameters)
{
	using namespace HK008;
	using namespace HK008P2R3;
	FString Err;
	uint64 Ev = 0ULL;

	FCards Deck = {
		{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart },
		{ TEXT("CARD_PEACH"), EHeroKillCardSuit::Club },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond }
	};

	auto MakeDyingKernel = [&](uint64 Seed, int32 PeachHeal, bool bPeachEnabled, bool bZheXian, FHKBattleFlowKernel& K, uint64& OutId, uint32& OutGen) -> bool
	{
		auto Cfg = Make(Seed, 2, 2, Deck);
		FHKCardEffectParamOverride StrikeOv; StrikeOv.Heal = 3;
		Cfg.CardEffectParamsByCardId.Add(TEXT("CARD_STRIKE"), StrikeOv);
		FHKCardEffectParamOverride PeachOv; PeachOv.bEnabled = bPeachEnabled; PeachOv.Heal = PeachHeal;
		Cfg.CardEffectParamsByCardId.Add(TEXT("CARD_PEACH"), PeachOv);
		Cfg.AuthSources.Add(MakeAuth(0, TEXT("SK_RESCUE_DEF"), true, true, { EHKSourceAuthPurpose::DyingRescue }, { EHKCardRole::Peach }, { TEXT("CARD_PEACH") }, false, 1));
		if (bZheXian) Cfg.SeatProfiles.Add(0).bHasZheXianSelfRescue = true;
		if (!K.TryStart(Cfg, Err)) return false;
		FindAuth(K, 0, TEXT("SK_RESCUE_DEF"), OutId, OutGen);
		FHKDamageInput Dmg; Dmg.SourceSeat = 1; Dmg.TargetSeat = 0; Dmg.BaseAmount = 4; // 4 -> 0
		return K.TryBeginDamage(Dmg, Ev, Err);
	};

	// 9300：底牌 CARD_STRIKE Heal=3，生效药 CARD_PEACH Heal=1 -> 转化药必须按生效药回 1（而非 3）且扣 1 次
	{
		FHKBattleFlowKernel K; uint64 Id = 0ULL; uint32 Gen = 0U;
		if (!TestTrue(TEXT("9300开局濒死"), MakeDyingKernel(9300ULL, 1, true, false, K, Id, Gen))) return false;
		auto Sub = Reply(K, true);
		Sub.ChosenEntityCardId = K.GetZones().GetHandCards(0)[0]; // CARD_STRIKE
		Sub.bUseVirtualConvert = true; Sub.ChosenActionKey = TEXT("SK_RESCUE_DEF");
		Sub.ChosenSourceInstanceId = Id; Sub.ChosenSourceGeneration = Gen;
		TestTrue(TEXT("9300 转化药提交成功"), K.SubmitDecision(Sub, Err));
		TestEqual(TEXT("008-P2-R3-01: 转化药按生效药 Heal=1 回复（不得按底牌回 3）"), K.FindPlayer(0)->CurrentHp, 1);
		TestEqual(TEXT("9300 扣次 1"), K.GetRegistry().FindInstance(Id)->UsedThisMatch, 1);
	}

	// 9301：生效药 CARD_PEACH Heal=2 -> 授权零底牌救援必须按生效药回 2（而非默认 1）且扣 1 次
	{
		FHKBattleFlowKernel K; uint64 Id = 0ULL; uint32 Gen = 0U;
		if (!TestTrue(TEXT("9301开局濒死"), MakeDyingKernel(9301ULL, 2, true, false, K, Id, Gen))) return false;
		auto Sub = Reply(K, true);
		Sub.ChosenActionKey = TEXT("SK_RESCUE_DEF"); Sub.ChosenSourceInstanceId = Id; Sub.ChosenSourceGeneration = Gen;
		TestTrue(TEXT("9301 零底牌救援成功"), K.SubmitDecision(Sub, Err));
		TestEqual(TEXT("008-P2-R3-01: 零底牌救援按生效药 Heal=2 回复"), K.FindPlayer(0)->CurrentHp, 2);
		TestEqual(TEXT("9301 扣次 1"), K.GetRegistry().FindInstance(Id)->UsedThisMatch, 1);
	}

	// 9302：生效药 Heal=0 或禁用 -> 转化药与零底牌救援在支付/扣次前零变更拒绝，保留原问，谪仙对照仍可自救
	{
		FHKBattleFlowKernel K; uint64 Id = 0ULL; uint32 Gen = 0U;
		if (!TestTrue(TEXT("9302开局濒死"), MakeDyingKernel(9302ULL, 0, true, true, K, Id, Gen))) return false;
		const auto SnapBefore = Snapshot(K);
		const int32 S0Strike = K.GetZones().GetHandCards(0)[0];
		const int32 S0Peach = K.GetZones().GetHandCards(0)[1];

		auto BadConv = Reply(K, true);
		BadConv.ChosenEntityCardId = S0Strike;
		BadConv.bUseVirtualConvert = true; BadConv.ChosenActionKey = TEXT("SK_RESCUE_DEF");
		BadConv.ChosenSourceInstanceId = Id; BadConv.ChosenSourceGeneration = Gen;
		TestFalse(TEXT("008-P2-R3-01: 生效药 Heal=0 时转化药拒绝"), K.SubmitDecision(BadConv, Err));
		TestTrue(TEXT("转化药拒绝零支付零扣次并保留原问"), SnapBefore == Snapshot(K));

		auto BadZero = Reply(K, true);
		BadZero.ChosenActionKey = TEXT("SK_RESCUE_DEF"); BadZero.ChosenSourceInstanceId = Id; BadZero.ChosenSourceGeneration = Gen;
		TestFalse(TEXT("008-P2-R3-01: 生效药 Heal=0 时零底牌救援拒绝"), K.SubmitDecision(BadZero, Err));
		TestTrue(TEXT("零底牌拒绝零扣次并保留原问"), SnapBefore == Snapshot(K));

		auto BadNative = Reply(K, true); BadNative.ChosenEntityCardId = S0Peach; // CARD_PEACH
		TestFalse(TEXT("008-P2-R3-01: 生效药 Heal=0 时原生药同样拒绝"), K.SubmitDecision(BadNative, Err));
		TestTrue(TEXT("原生药拒绝零变更"), SnapBefore == Snapshot(K));

		// 谪仙对照：不走药牌，原问改答谪仙自救成功
		auto ZheXian = Reply(K, true);
		TestTrue(TEXT("原问改答谪仙自救对照成功"), K.SubmitDecision(ZheXian, Err));
		TestEqual(TEXT("谪仙回至 1 血"), K.FindPlayer(0)->CurrentHp, 1);
	}
	return true;
}

// 008-P2-R3-02：通用锦囊名 CARD_TRICK 禁止用于转化或零底牌自选效果；保留原生按实体解析与明确具体牌名授权
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKill008P2R3GenericTrickRejectTest, "HeroKill.HK008.P2R3.GenericTrickNameRejection", HK008::Flags)
bool FHeroKill008P2R3GenericTrickRejectTest::RunTest(const FString& Parameters)
{
	using namespace HK008;
	using namespace HK008P2R3;
	FString Err;
	uint64 Ev = 0ULL;

	FCards Deck = {
		{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart },
		{ TEXT("CARD_DEMO_TRICK_DAMAGE"), EHeroKillCardSuit::Club },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond }
	};
	auto Cfg = Make(9310ULL, 2, 2, Deck);
	Cfg.AuthSources.Add(MakeAuth(0, TEXT("SK_GENERIC_TRICK"), true, true, { EHKSourceAuthPurpose::TrickUse }, { EHKCardRole::Trick }, { TEXT("CARD_TRICK") }, false, 1));
	Cfg.AuthSources.Add(MakeAuth(0, TEXT("SK_CONCRETE_DUEL"), true, true, { EHKSourceAuthPurpose::TrickUse }, { EHKCardRole::Trick }, { TEXT("CARD_DUEL") }, false, 1));
	FHKBattleFlowKernel K;
	if (!TestTrue(TEXT("9310开局"), K.TryStart(Cfg, Err))) return false;

	uint64 GenId = 0ULL; uint32 GenGen = 0U;
	uint64 DuelId = 0ULL; uint32 DuelGen = 0U;
	FindAuth(K, 0, TEXT("SK_GENERIC_TRICK"), GenId, GenGen);
	FindAuth(K, 0, TEXT("SK_CONCRETE_DUEL"), DuelId, DuelGen);
	const int32 StrikeId = K.GetZones().GetHandCards(0)[0];
	const int32 NativeDmgTrickId = K.GetZones().GetHandCards(0)[1];
	const auto Snap0 = Snapshot(K);

	// 9310：转化 CARD_TRICK 申报 NormalDraw 必须零变更拒绝且不扣次
	{
		FHKTrickActionInput In;
		In.ActorSeat = 0; In.Kind = EHKTrickKind::NormalDraw; In.EffectiveCardId = TEXT("CARD_TRICK");
		In.BackingCardIds = { StrikeId }; In.TargetSeats = { 0 }; In.Amount = 2;
		In.SourceKey = TEXT("SK_GENERIC_TRICK"); In.SourceInstanceId = GenId; In.SourceGeneration = GenGen;
		TestFalse(TEXT("008-P2-R3-02: 转化通用名 CARD_TRICK 自选摸牌拒绝"), K.TryBeginTrick(In, Ev, Err));
		TestTrue(TEXT("9310 拒绝零变更且零扣次"), Snap0 == Snapshot(K));
	}

	// 9311：同授权改报 NormalDamage 必须零变更拒绝且不扣次
	{
		FHKTrickActionInput In;
		In.ActorSeat = 0; In.Kind = EHKTrickKind::NormalDamage; In.EffectiveCardId = TEXT("CARD_TRICK");
		In.BackingCardIds = { StrikeId }; In.TargetSeats = { 1 }; In.Amount = 1;
		In.SourceKey = TEXT("SK_GENERIC_TRICK"); In.SourceInstanceId = GenId; In.SourceGeneration = GenGen;
		TestFalse(TEXT("008-P2-R3-02: 转化通用名 CARD_TRICK 自选伤害拒绝"), K.TryBeginTrick(In, Ev, Err));
		TestTrue(TEXT("9311 拒绝零变更且零扣次"), Snap0 == Snapshot(K));
	}

	// 9312：零底牌 CARD_TRICK 申报 NormalDamage 必须零变更拒绝且不扣次
	{
		FHKTrickActionInput In;
		In.ActorSeat = 0; In.Kind = EHKTrickKind::NormalDamage; In.EffectiveCardId = TEXT("CARD_TRICK");
		In.TargetSeats = { 1 }; In.Amount = 1;
		In.SourceKey = TEXT("SK_GENERIC_TRICK"); In.SourceInstanceId = GenId; In.SourceGeneration = GenGen;
		TestFalse(TEXT("008-P2-R3-02: 零底牌通用名 CARD_TRICK 自选伤害拒绝"), K.TryBeginTrick(In, Ev, Err));
		TestTrue(TEXT("9312 拒绝零变更且零扣次"), Snap0 == Snapshot(K));
	}

	// 正向对照 1：原生实体锦囊传默认 CARD_TRICK 仍按实体牌定义解析成功
	{
		FHKTrickActionInput In;
		In.ActorSeat = 0; In.Kind = EHKTrickKind::NormalDamage; In.EffectiveCardId = TEXT("CARD_TRICK");
		In.BackingCardIds = { NativeDmgTrickId }; In.TargetSeats = { 1 }; In.Amount = 1;
		TestTrue(TEXT("原生实体锦囊按实体定义解析成功"), K.TryBeginTrick(In, Ev, Err));
		HKFlowTestHelpers::DrainUniformNullifyDeclines(K);
		TestEqual(TEXT("席 1 扣 1 血"), K.FindPlayer(1)->CurrentHp, 3);
	}

	// 正向对照 2：明确授权具体牌名 CARD_DUEL 的转化成功
	{
		FHKTrickActionInput In;
		In.ActorSeat = 0; In.Kind = EHKTrickKind::Duel; In.EffectiveCardId = TEXT("CARD_DUEL");
		In.BackingCardIds = { StrikeId }; In.TargetSeats = { 1 }; In.Amount = 1;
		In.SourceKey = TEXT("SK_CONCRETE_DUEL"); In.SourceInstanceId = DuelId; In.SourceGeneration = DuelGen;
		TestTrue(TEXT("明确具体牌名 CARD_DUEL 转化成功"), K.TryBeginTrick(In, Ev, Err));
		HKFlowTestHelpers::DrainUniformNullifyDeclines(K);
		TestEqual(TEXT("进入决斗响应"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::DuelResponseSlash);
	}
	return true;
}

// 008-P2-R1-06（第 4 轮复审）：统一决策提交策略门禁覆盖原生无懈（9360/9361/9362）、零底牌追杀（9370/9371）及其他非转化请求
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKill008P2R4UnifiedDecisionSourcePolicyTest, "HeroKill.HK008.P2R4.UnifiedDecisionSourcePolicy", HK008::Flags)
bool FHeroKill008P2R4UnifiedDecisionSourcePolicyTest::RunTest(const FString& Parameters)
{
	using namespace HK008;
	using namespace HK008P2R3;
	FString Err;
	uint64 Ev = 0ULL;

	auto MakeNullifyCase = [&](uint64 Seed, FHKBattleFlowKernel& K, int32& OutNullifyCardId) -> bool
	{
		FCards Deck = {
			{ TEXT("CARD_DEMO_TRICK_DAMAGE"), EHeroKillCardSuit::Spade },
			{ TEXT("CARD_NULLIFY"), EHeroKillCardSuit::Heart },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond }
		};
		auto Cfg = Make(Seed, 2, 1, Deck);
		if (!TestTrue(TEXT("无懈对照开局"), K.TryStart(Cfg, Err))) return false;
		FHKTrickActionInput In;
		In.ActorSeat = 0; In.Kind = EHKTrickKind::NormalDamage; In.EffectiveCardId = TEXT("CARD_DEMO_TRICK_DAMAGE");
		In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; In.TargetSeats = { 1 }; In.Amount = 1;
		if (!TestTrue(TEXT("席 0 使用伤害锦囊触发无懈询问"), K.TryBeginTrick(In, Ev, Err))) return false;
		if (!TestEqual(TEXT("进入无懈响应"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::NullifyRespond)) return false;
		OutNullifyCardId = K.GetZones().GetHandCards(1)[0];
		return true;
	};

	// 9360：纯原生无懈成功，席 1 手牌 1->0，体力仍为 4，锦囊被抵消
	{
		FHKBattleFlowKernel K; int32 NullifyId = FHeroKillEntityCard::InvalidEntityCardId;
		if (!MakeNullifyCase(9360ULL, K, NullifyId)) return false;
		auto Good = Reply(K, true); Good.ChosenEntityCardId = NullifyId;
		TestTrue(TEXT("9360 纯原生无懈成功"), K.SubmitDecision(Good, Err));
		TestEqual(TEXT("9360 席 1 手牌耗尽"), K.GetZones().GetHandCards(1).Num(), 0);
		TestEqual(TEXT("9360 席 1 体力仍为 4"), K.FindPlayer(1)->CurrentHp, 4);
	}

	// 9361：原生无懈附带 SK_MISSING/999/1 必须在预算与移牌前拒绝并保留原问，随后纯原生改答成功
	{
		FHKBattleFlowKernel K; int32 NullifyId = FHeroKillEntityCard::InvalidEntityCardId;
		if (!MakeNullifyCase(9361ULL, K, NullifyId)) return false;
		const auto SnapAsk = Snapshot(K);
		auto Bad = Reply(K, true); Bad.ChosenEntityCardId = NullifyId;
		Bad.bUseVirtualConvert = false;
		Bad.ChosenActionKey = TEXT("SK_MISSING"); Bad.ChosenSourceInstanceId = 999ULL; Bad.ChosenSourceGeneration = 1U;
		TestFalse(TEXT("008-P2-R1-06: 9361 原生无懈携带无效来源拒绝"), K.SubmitDecision(Bad, Err));
		TestTrue(TEXT("9361 拒绝零变更且保留原问"), SnapAsk == Snapshot(K));
		auto Good = Reply(K, true); Good.ChosenEntityCardId = NullifyId;
		TestTrue(TEXT("9361 原问改答纯原生无懈成功"), K.SubmitDecision(Good, Err));
		TestEqual(TEXT("9361 席 1 体力仍为 4"), K.FindPlayer(1)->CurrentHp, 4);
	}

	// 9362：原生无懈同时声明转化标志与无效来源必须在预算与移牌前拒绝并保留原问，随后纯原生改答成功
	{
		FHKBattleFlowKernel K; int32 NullifyId = FHeroKillEntityCard::InvalidEntityCardId;
		if (!MakeNullifyCase(9362ULL, K, NullifyId)) return false;
		const auto SnapAsk = Snapshot(K);
		auto Bad = Reply(K, true); Bad.ChosenEntityCardId = NullifyId;
		Bad.bUseVirtualConvert = true;
		Bad.ChosenActionKey = TEXT("SK_MISSING"); Bad.ChosenSourceInstanceId = 999ULL; Bad.ChosenSourceGeneration = 1U;
		TestFalse(TEXT("008-P2-R1-06: 9362 原生无懈声明转化标志拒绝"), K.SubmitDecision(Bad, Err));
		TestTrue(TEXT("9362 拒绝零变更且保留原问"), SnapAsk == Snapshot(K));
		auto Good = Reply(K, true); Good.ChosenEntityCardId = NullifyId;
		TestTrue(TEXT("9362 原问改答纯原生无懈成功"), K.SubmitDecision(Good, Err));
		TestEqual(TEXT("9362 席 1 体力仍为 4"), K.FindPlayer(1)->CurrentHp, 4);
	}

	auto MakeZeroBackingFollowupCase = [&](uint64 Seed, FHKBattleFlowKernel& K, uint64& OutAuthId, uint32& OutAuthGen) -> bool
	{
		FCards Deck = {
			{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade },
			{ TEXT("CARD_DODGE"), EHeroKillCardSuit::Heart },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond }
		};
		auto Cfg = Make(Seed, 2, 1, Deck);
		Cfg.SeatProfiles.Add(0).bStrikeAllowFollowupOnFullDodge = true;
		if (!TestTrue(TEXT("追杀对照开局"), K.TryStart(Cfg, Err))) return false;
		FHKStrikeActionInput SIn; SIn.AttackerSeat = 0; SIn.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; SIn.TargetSeats = { 1 };
		if (!TestTrue(TEXT("席 0 出杀"), K.TryBeginStrike(SIn, Ev, Err))) return false;
		auto DodgeSub = Reply(K, true); DodgeSub.ChosenEntityCardId = K.GetZones().GetHandCards(1)[0];
		if (!TestTrue(TEXT("席 1 交闪"), K.SubmitDecision(DodgeSub, Err))) return false;
		if (!TestEqual(TEXT("进入闪避后追杀窗口"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::StrikeAfterDodgeChoice)) return false;

		FHKSourceRegistrationSpec Spec;
		Spec.OwnerSeat = 0; Spec.SkillId = TEXT("FollowupSlash");
		Spec.AllowedAuthPurposes = { EHKSourceAuthPurpose::StrikeFollowup };
		Spec.AllowedAuthRoles = { EHKCardRole::Strike };
		Spec.AllowedEffectiveCardIds = { TEXT("CARD_STRIKE") };
		Spec.bAllowZeroBacking = true; Spec.bAllowVirtualConvert = false;
		Spec.bSingleUseOpportunity = true; Spec.LimitPerTurn = 1;
		Spec.BoundOpportunitySeq = K.GetOpenRequest().RequestSeq;
		return TestTrue(TEXT("签发绑定本次请求的零底牌单次追杀"), K.TestOnly_RegisterAuthSource(Spec, OutAuthId, OutAuthGen, Err));
	};

	// 9370：合法绑定零底牌追杀提交成功并扣 1 次
	{
		FHKBattleFlowKernel K; uint64 AuthId = 0ULL; uint32 AuthGen = 0U;
		if (!MakeZeroBackingFollowupCase(9370ULL, K, AuthId, AuthGen)) return false;
		auto Good = Reply(K, true); Good.ChosenActionKey = TEXT("FollowupSlash");
		Good.bUseVirtualConvert = false; Good.ChosenSourceInstanceId = AuthId; Good.ChosenSourceGeneration = AuthGen;
		TestTrue(TEXT("9370 合法零底牌追杀成功"), K.SubmitDecision(Good, Err));
		TestEqual(TEXT("9370 授权扣 1 次"), K.GetRegistry().FindInstance(AuthId)->UsedThisTurn, 1);
		TestFalse(TEXT("9370 单次追杀已失活"), K.GetRegistry().FindInstance(AuthId)->bActive);
	}

	// 9371：零底牌追杀附带矛盾 bUseVirtualConvert=true 必须清问前拒绝、零扣次且快照相同，随后合法改答成功
	{
		FHKBattleFlowKernel K; uint64 AuthId = 0ULL; uint32 AuthGen = 0U;
		if (!MakeZeroBackingFollowupCase(9371ULL, K, AuthId, AuthGen)) return false;
		const auto SnapFollow = Snapshot(K);
		auto Bad = Reply(K, true); Bad.ChosenActionKey = TEXT("FollowupSlash");
		Bad.bUseVirtualConvert = true; Bad.ChosenSourceInstanceId = AuthId; Bad.ChosenSourceGeneration = AuthGen;
		TestFalse(TEXT("008-P2-R1-06: 9371 零底牌追杀声明转化标志拒绝"), K.SubmitDecision(Bad, Err));
		TestTrue(TEXT("9371 拒绝零变更且保留原问"), SnapFollow == Snapshot(K));
		TestEqual(TEXT("9371 拒绝后零扣次"), K.GetRegistry().FindInstance(AuthId)->UsedThisTurn, 0);
		TestTrue(TEXT("9371 拒绝后单次授权仍有效"), K.GetRegistry().FindInstance(AuthId)->bActive);

		auto Good = Reply(K, true); Good.ChosenActionKey = TEXT("FollowupSlash");
		Good.bUseVirtualConvert = false; Good.ChosenSourceInstanceId = AuthId; Good.ChosenSourceGeneration = AuthGen;
		TestTrue(TEXT("9371 原问合法零底牌追杀改答成功"), K.SubmitDecision(Good, Err));
		TestEqual(TEXT("9371 合法改答扣 1 次"), K.GetRegistry().FindInstance(AuthId)->UsedThisTurn, 1);
	}

	// 系统性统一入口验证：五谷选牌等非转化请求携带转化标志或显式来源字段同样在统一入口零变更拒绝并允许合法改答
	{
		FCards Deck = {
			{ TEXT("CARD_HARVEST"), EHeroKillCardSuit::Spade },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond }
		};
		auto Cfg = Make(9372ULL, 2, 1, Deck);
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("五谷对照开局"), K.TryStart(Cfg, Err))) return false;
		FHKTrickActionInput Harv; Harv.ActorSeat = 0; Harv.Kind = EHKTrickKind::Harvest; Harv.EffectiveCardId = TEXT("CARD_HARVEST");
		Harv.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; Harv.TargetSeats = { 0, 1 }; Harv.Amount = 1;
		TestTrue(TEXT("发动五谷丰登"), K.TryBeginTrick(Harv, Ev, Err));
		while (K.HasOpenRequest() && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond)
		{
			auto Decl = Reply(K, false);
			if (!TestTrue(TEXT("B4统一无懈轮询放弃"), K.SubmitDecision(Decl, Err))) return false;
		}
		if (!TestEqual(TEXT("进入五谷选牌"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::HarvestPickCard)) return false;
		const auto SnapHarv = Snapshot(K);
		const int32 PoolCardId = K.GetOpenRequest().Options[0].PublicEntityCardId;

		auto BadHarv = Reply(K, true); BadHarv.ChosenEntityCardId = PoolCardId;
		BadHarv.ChosenActionKey = TEXT("SK_MISSING"); BadHarv.ChosenSourceInstanceId = 999ULL; BadHarv.ChosenSourceGeneration = 1U;
		TestFalse(TEXT("统一入口: 五谷选牌携带多余来源字段拒绝"), K.SubmitDecision(BadHarv, Err));
		TestTrue(TEXT("五谷选牌拒绝零变更"), SnapHarv == Snapshot(K));

		auto GoodHarv = Reply(K, true); GoodHarv.ChosenEntityCardId = PoolCardId;
		TestTrue(TEXT("五谷选牌原问合法改答成功"), K.SubmitDecision(GoodHarv, Err));
	}
	return true;
}

#endif
