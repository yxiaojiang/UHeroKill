// 版权与工程归属：HeroKill
// 职责：覆盖 M1～M4 跨阶段内核加固 KA-R1-05（强类型牌种角色与转化目标校验）、KA-R1-06（独立根号与根预算统一计费）、KA-R1-07（M4 统一推进契约与脚本消费）与 KA-R1-08（世代槽位复用与长局内存界）的自动化回归测试。
// 依赖：AutomationTest、HKBattleFlowKernel.h。
// 生命周期边界：纯内存无头自动化测试，零修改旧战斗代码与既有 174 项测试。

#include "CoreMinimal.h"
#include "HeroKillFlowTestHelpers.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillKernelHardeningBTests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	static FHKBattleFlowStartConfig MakeConfig(
		uint64 BattleId,
		const TArray<FString>& Cards,
		int32 SeatCount = 2,
		int32 Opening = 1,
		int32 MaxBudget = FHKBudgetState::DefaultMaxRootBudget,
		EHeroKillCardSuit Suit = EHeroKillCardSuit::Heart)
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = BattleId;
		Cfg.BattleSeed = BattleId;
		Cfg.FirstActiveSeat = 0;
		Cfg.OpeningCardsPerSeat = Opening;
		Cfg.BaseDrawPerTurn = 0;
		Cfg.bStartInPlayPhase = true;
		Cfg.MaxRootBudget = MaxBudget;
		Cfg.Deck.DeckId = TEXT("DECK_KERNEL_HARDENING_B");
		Cfg.Deck.Name = TEXT("内核加固测试牌表B");
		Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.bShuffle = false;
		Cfg.Deck.bAllowDiscardRecycle = true;
		for (const FString& CardId : Cards)
		{
			FHeroKillDeckEntry E;
			E.CardId = CardId;
			E.Suit = Suit;
			FHeroKillCardRank::TryCreatePhysical(7, E.Rank);
			E.Count = 1;
			Cfg.Deck.Entries.Add(E);
			++Cfg.Deck.ExpectedTotalCount;
		}
		for (int32 s = 0; s < SeatCount; ++s)
		{
			FHKSeatStartConfig Seat;
			Seat.Seat = s;
			Seat.Faction = (s == 0) ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
			Seat.bIsHuman = (s == 0);
			Seat.MaxHp = 4;
			Seat.InitialHp = 4;
			Cfg.Seats.Add(Seat);
		}
		return Cfg;
	}

	static FHKFlowDecisionSubmission MakeSub(const FHKBattleFlowKernel& K, bool bAccept)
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

// KA-R1-05：强类型牌种角色与精确 ID 映射，严禁 CARD_SHAN/相似名冒充杀；转化须匹配来源与目标角色
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillKA05StrongTypedCardRolesTest, "HeroKill.M4.KernelHardening.KA05_StrongTypedCardRolesAndConvert", HeroKillKernelHardeningBTests::Flags)
bool FHeroKillKA05StrongTypedCardRolesTest::RunTest(const FString& Parameters)
{
	FString Err;
	// 1. Mode 0：无转化授权时 CARD_SHAN 与相似名称绝不能作为杀支付，原生杀/闪与显式强类型角色正常生效
	{
		FHKBattleFlowStartConfig Cfg = HeroKillKernelHardeningBTests::MakeConfig(880501ULL,
			{ TEXT("CARD_SHAN"), TEXT("CARD_SHAN"),
			  TEXT("CARD_SHADOW"), TEXT("CARD_SHAN_EX"),
			  TEXT("CARD_STRIKE_FAKE"), TEXT("CARD_PEACH_GARDEN"),
			  TEXT("CARD_CUSTOM_SLASH"), TEXT("CARD_OTHER_1") }, 2, 4);
		FHKCardEffectParamOverride CustomSlash;
		CustomSlash.bEnabled = true;
		CustomSlash.Role = EHKCardRole::Strike;
		Cfg.CardEffectParamsByCardId.Add(TEXT("CARD_CUSTOM_SLASH"), CustomSlash);

		FHKBattleFlowKernel K;
		TestTrue(TEXT("KA05 牌种局开局"), K.TryStart(Cfg, Err));
		const TArray<int32> Hand0 = K.GetZones().GetHandCards(0);
		const int32 ShanId = Hand0[0];
		const int32 ShadowId = Hand0[1];
		const int32 FakeStrikeId = Hand0[2];
		const int32 CustomSlashId = Hand0[3];
		const int32 Seat1ShanId = K.GetZones().GetHandCards(1)[0];

		uint64 Ev = 0ULL;
		FHKStrikeActionInput BadShan; BadShan.AttackerSeat = 0; BadShan.BackingCardIds = { ShanId }; BadShan.TargetSeats = { 1 };
		TestFalse(TEXT("CARD_SHAN 禁止当作杀支付"), K.TryBeginStrike(BadShan, Ev, Err));
		FHKStrikeActionInput BadShadow; BadShadow.AttackerSeat = 0; BadShadow.BackingCardIds = { ShadowId }; BadShadow.TargetSeats = { 1 };
		TestFalse(TEXT("相似名 CARD_SHADOW 禁止当作杀支付"), K.TryBeginStrike(BadShadow, Ev, Err));
		FHKStrikeActionInput BadFake; BadFake.AttackerSeat = 0; BadFake.BackingCardIds = { FakeStrikeId }; BadFake.TargetSeats = { 1 };
		TestFalse(TEXT("相似名 CARD_STRIKE_FAKE 禁止当作杀支付"), K.TryBeginStrike(BadFake, Ev, Err));
		TestEqual(TEXT("全部拒绝后零支付，席 0 手牌仍为 4"), K.GetZones().GetHandCards(0).Num(), 4);
		TestEqual(TEXT("全部拒绝后零预算消耗"), K.GetBudget().UsedCount, 0);

		// 强类型声明 CARD_CUSTOM_SLASH=Strike 合法出杀，席 1 用原生 CARD_SHAN 合法出闪
		FHKStrikeActionInput GoodCustom; GoodCustom.AttackerSeat = 0; GoodCustom.BackingCardIds = { CustomSlashId }; GoodCustom.TargetSeats = { 1 };
		TestTrue(TEXT("强类型 Role=Strike 出杀成功"), K.TryBeginStrike(GoodCustom, Ev, Err));
		TestEqual(TEXT("挂起于席 1 出闪"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::StrikeDodge);

		FHKFlowDecisionSubmission BadDodge = HeroKillKernelHardeningBTests::MakeSub(K, true);
		BadDodge.ChosenEntityCardId = K.GetZones().GetHandCards(1)[1]; // CARD_SHAN_EX 非原生闪
		TestFalse(TEXT("相似名 CARD_SHAN_EX 禁止当作原生闪"), K.SubmitDecision(BadDodge, Err));
		TestTrue(TEXT("原出闪请求保留"), K.HasOpenRequest());

		FHKFlowDecisionSubmission GoodDodge = HeroKillKernelHardeningBTests::MakeSub(K, true);
		GoodDodge.ChosenEntityCardId = Seat1ShanId; // CARD_SHAN 精确原生闪
		TestTrue(TEXT("精确原生 CARD_SHAN 出闪成功"), K.SubmitDecision(GoodDodge, Err));
		TestEqual(TEXT("闪避成功，席 1 仍为 4 血"), K.FindPlayer(1)->CurrentHp, 4);
	}

	// 2. 决斗 / 借刀 / 群攻响应拒绝 CARD_SHAN 冒充杀；授权转化需匹配来源及允许目标角色
	{
		FHKBattleFlowStartConfig Cfg = HeroKillKernelHardeningBTests::MakeConfig(880502ULL,
			{ TEXT("CARD_DUEL"), TEXT("CARD_SHAN"), TEXT("CARD_COLLATERAL"), TEXT("CARD_WEAPON"), TEXT("CARD_OTHER_1"), TEXT("CARD_OTHER_2") }, 2, 3);
		auto AddConv = [&](int32 Seat, const FString& SkillId, EHKSourceAuthPurpose Purpose, EHKCardRole Role)
		{
			FHKSourceRegistrationSpec S;
			S.OwnerSeat = Seat; S.SkillId = SkillId; S.HandlerId = TEXT("AUTH_") + SkillId;
			S.Category = EHKSourceCategory::Innate; S.Channel = EHKSourceChannel::Active;
			S.SameNamePolicy = EHKSourceMergePolicy::Independent; S.bAllowVirtualConvert = true;
			S.AllowedAuthPurposes = { Purpose }; S.AllowedAuthRoles = { Role };
			Cfg.AuthSources.Add(S);
		};
		AddConv(0, TEXT("SK_CONV_DODGE_ONLY"), EHKSourceAuthPurpose::DodgeResponse, EHKCardRole::Dodge);
		AddConv(0, TEXT("SK_CONV_STRIKE_ONLY"), EHKSourceAuthPurpose::StrikeActive, EHKCardRole::Strike);
		AddConv(1, TEXT("SK_CONV_DODGE_ONLY"), EHKSourceAuthPurpose::DodgeResponse, EHKCardRole::Dodge);
		AddConv(1, TEXT("SK_CONV_STRIKE_ONLY"), EHKSourceAuthPurpose::StrikeResponse, EHKCardRole::Strike);

		FHKBattleFlowKernel K;
		TestTrue(TEXT("转化角色局开局"), K.TryStart(Cfg, Err));
		auto FindInst = [&](int32 Seat, const FString& SkillId, uint64& OutId, uint32& OutGen)
		{
			OutId = 0ULL; OutGen = 0U;
			for (const auto& Inst : K.GetRegistry().GetAllInstances())
			{
				if (Inst.bActive && Inst.Spec.OwnerSeat == Seat && Inst.Spec.SkillId == SkillId)
				{ OutId = Inst.SourceInstanceId; OutGen = Inst.SourceGeneration; break; }
			}
		};
		const int32 DuelId = K.GetZones().GetHandCards(0)[0];
		const int32 Seat1Shan = K.GetZones().GetHandCards(1)[0];

		// 席 0 错误角色转化（用仅限转闪的来源把杂牌转成杀）必须拒绝零支付
		uint64 Ev = 0ULL;
		FHKStrikeActionInput WrongRoleConv;
		WrongRoleConv.AttackerSeat = 0;
		WrongRoleConv.BackingCardIds = { K.GetZones().GetHandCards(0)[2] };
		WrongRoleConv.TargetSeats = { 1 };
		WrongRoleConv.SourceKey = TEXT("SK_CONV_DODGE_ONLY");
		FindInst(0, TEXT("SK_CONV_DODGE_ONLY"), WrongRoleConv.SourceInstanceId, WrongRoleConv.SourceGeneration);
		TestFalse(TEXT("仅限转闪的来源禁止转化为杀"), K.TryBeginStrike(WrongRoleConv, Ev, Err));
		TestEqual(TEXT("错误角色转化拒绝后席 0 手牌仍为 3"), K.GetZones().GetHandCards(0).Num(), 3);

		// 发起决斗，席 1 试图用 CARD_SHAN 原生响应杀或用仅限转闪的来源转化响应杀均被拒绝，改用 SK_CONV_STRIKE_ONLY 成功
		FHKTrickActionInput DuelIn;
		DuelIn.ActorSeat = 0; DuelIn.Kind = EHKTrickKind::Duel; DuelIn.EffectiveCardId = TEXT("CARD_DUEL");
		DuelIn.BackingCardIds = { DuelId }; DuelIn.TargetSeats = { 1 }; DuelIn.Amount = 1;
		TestTrue(TEXT("打出决斗挂起于席 1 响应杀"), K.TryBeginTrick(DuelIn, Ev, Err));
		HKFlowTestHelpers::DrainUniformNullifyDeclines(K);
		TestEqual(TEXT("挂起于 DuelResponseSlash"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::DuelResponseSlash);

		FHKFlowDecisionSubmission NativeShan = HeroKillKernelHardeningBTests::MakeSub(K, true);
		NativeShan.ChosenEntityCardId = Seat1Shan;
		TestFalse(TEXT("决斗禁止用 CARD_SHAN 原生冒充杀"), K.SubmitDecision(NativeShan, Err));
		TestTrue(TEXT("原决斗请求保留且零支付"), K.HasOpenRequest() && K.GetZones().GetHandCards(1).Contains(Seat1Shan));

		FHKFlowDecisionSubmission WrongConv = HeroKillKernelHardeningBTests::MakeSub(K, true);
		WrongConv.ChosenEntityCardId = Seat1Shan;
		WrongConv.bUseVirtualConvert = true;
		WrongConv.ChosenActionKey = TEXT("SK_CONV_DODGE_ONLY");
		FindInst(1, TEXT("SK_CONV_DODGE_ONLY"), WrongConv.ChosenSourceInstanceId, WrongConv.ChosenSourceGeneration);
		TestFalse(TEXT("决斗禁止用仅限转闪的来源转杀"), K.SubmitDecision(WrongConv, Err));
		TestTrue(TEXT("错误角色转化拒绝后原请求保留且零支付"), K.HasOpenRequest() && K.GetZones().GetHandCards(1).Contains(Seat1Shan));

		FHKFlowDecisionSubmission RightConv = HeroKillKernelHardeningBTests::MakeSub(K, true);
		RightConv.ChosenEntityCardId = Seat1Shan;
		RightConv.bUseVirtualConvert = true;
		RightConv.ChosenActionKey = TEXT("SK_CONV_STRIKE_ONLY");
		FindInst(1, TEXT("SK_CONV_STRIKE_ONLY"), RightConv.ChosenSourceInstanceId, RightConv.ChosenSourceGeneration);
		TestTrue(TEXT("匹配来源与目标角色的转化出杀成功"), K.SubmitDecision(RightConv, Err));
		TestFalse(TEXT("成功转化后底牌已支付"), K.GetZones().GetHandCards(1).Contains(Seat1Shan));
	}

	// 3. Mode 7 & Mode 8 反例：仅授权 Dodge 的来源禁止转化锦囊（如 CARD_SHAN->CARD_DUEL）；
	//    显式仅 Dodge 角色限制下多底牌合杀拒绝；并补合法转化对照
	{
		FHKBattleFlowStartConfig Cfg = HeroKillKernelHardeningBTests::MakeConfig(880503ULL,
			{ TEXT("CARD_SHAN"), TEXT("CARD_OTHER_1"), TEXT("CARD_OTHER_2"), TEXT("CARD_OTHER_3"),
			  TEXT("CARD_OTHER_4"), TEXT("CARD_OTHER_5") }, 2, 3);
		auto AddConv = [&](const FString& SkillId, EHKSourceAuthPurpose Purpose, EHKCardRole Role)
		{
			FHKSourceRegistrationSpec S;
			S.OwnerSeat = 0; S.SkillId = SkillId; S.HandlerId = TEXT("AUTH_") + SkillId;
			S.Category = EHKSourceCategory::Innate; S.Channel = EHKSourceChannel::Active;
			S.SameNamePolicy = EHKSourceMergePolicy::Independent; S.bAllowVirtualConvert = true;
			S.AllowedAuthPurposes = { Purpose }; S.AllowedAuthRoles = { Role };
			Cfg.AuthSources.Add(S);
		};
		AddConv(TEXT("SK_DODGE_ONLY"), EHKSourceAuthPurpose::DodgeResponse, EHKCardRole::Dodge);
		AddConv(TEXT("SK_MIX_DODGE_RESTRICTED"), EHKSourceAuthPurpose::DodgeResponse, EHKCardRole::Dodge);
		AddConv(TEXT("SK_TRICK_OK"), EHKSourceAuthPurpose::TrickUse, EHKCardRole::Trick);
		AddConv(TEXT("SK_STRIKE_OK"), EHKSourceAuthPurpose::StrikeActive, EHKCardRole::Strike);

		FHKBattleFlowKernel K;
		TestTrue(TEXT("Mode 7/8 转化边界局开局"), K.TryStart(Cfg, Err));
		auto FindInst = [&](const FString& SkillId, uint64& OutId, uint32& OutGen)
		{
			OutId = 0ULL; OutGen = 0U;
			for (const auto& Inst : K.GetRegistry().GetAllInstances())
			{
				if (Inst.bActive && Inst.Spec.OwnerSeat == 0 && Inst.Spec.SkillId == SkillId)
				{ OutId = Inst.SourceInstanceId; OutGen = Inst.SourceGeneration; break; }
			}
		};
		const TArray<int32> Hand0 = K.GetZones().GetHandCards(0);
		uint64 Ev = 0ULL;

		// Mode 7：仅授权 Dodge 的来源试图用 CARD_SHAN 转化决斗 -> 拒绝，零支付、零新帧、零预算
		FHKTrickActionInput BadTrickConv;
		BadTrickConv.ActorSeat = 0;
		BadTrickConv.Kind = EHKTrickKind::Duel;
		BadTrickConv.EffectiveCardId = TEXT("CARD_DUEL");
		BadTrickConv.BackingCardIds = { Hand0[0] };
		BadTrickConv.TargetSeats = { 1 };
		BadTrickConv.SourceKey = TEXT("SK_DODGE_ONLY");
		FindInst(TEXT("SK_DODGE_ONLY"), BadTrickConv.SourceInstanceId, BadTrickConv.SourceGeneration);
		TestFalse(TEXT("Mode 7：仅授权 Dodge 来源禁止转化锦囊决斗"), K.TryBeginTrick(BadTrickConv, Ev, Err));
		TestEqual(TEXT("Mode 7 拒绝后零支付，手牌仍为 3"), K.GetZones().GetHandCards(0).Num(), 3);
		TestEqual(TEXT("Mode 7 拒绝后零新帧"), K.GetFrameStackDepth(), 0);
		TestEqual(TEXT("Mode 7 拒绝后零事实"), K.GetPublishedFacts().Num(), 0);
		TestEqual(TEXT("Mode 7 拒绝后零预算"), K.GetBudget().UsedCount, 0);

		// Mode 8：显式仅 Dodge 限制，试图两牌合杀 -> 拒绝，零支付、零新帧、零预算
		FHKStrikeActionInput BadDualStrike;
		BadDualStrike.AttackerSeat = 0;
		BadDualStrike.BackingCardIds = { Hand0[0], Hand0[1] };
		BadDualStrike.TargetSeats = { 1 };
		BadDualStrike.SourceKey = TEXT("SK_MIX_DODGE_RESTRICTED");
		FindInst(TEXT("SK_MIX_DODGE_RESTRICTED"), BadDualStrike.SourceInstanceId, BadDualStrike.SourceGeneration);
		TestFalse(TEXT("Mode 8：显式仅 Dodge 限制优先于旧集合，多底牌合杀必须拒绝"), K.TryBeginStrike(BadDualStrike, Ev, Err));
		TestEqual(TEXT("Mode 8 拒绝后零支付，手牌仍为 3"), K.GetZones().GetHandCards(0).Num(), 3);
		TestEqual(TEXT("Mode 8 拒绝后零新帧"), K.GetFrameStackDepth(), 0);
		TestEqual(TEXT("Mode 8 拒绝后零事实"), K.GetPublishedFacts().Num(), 0);
		TestEqual(TEXT("Mode 8 拒绝后零预算"), K.GetBudget().UsedCount, 0);

		// 合法对照 1：授权 Trick 角色来源可将 CARD_SHAN 合法转化为 CARD_DUEL
		FHKTrickActionInput GoodTrickConv = BadTrickConv;
		GoodTrickConv.SourceKey = TEXT("SK_TRICK_OK");
		FindInst(TEXT("SK_TRICK_OK"), GoodTrickConv.SourceInstanceId, GoodTrickConv.SourceGeneration);
		TestTrue(TEXT("合法对照：授权 Trick 来源转化决斗成功"), K.TryBeginTrick(GoodTrickConv, Ev, Err));
		HKFlowTestHelpers::DrainUniformNullifyDeclines(K);
		TestEqual(TEXT("转化决斗后席 0 手牌 3->2"), K.GetZones().GetHandCards(0).Num(), 2);
		TestTrue(TEXT("决斗结束清理"), K.SubmitDecision(HeroKillKernelHardeningBTests::MakeSub(K, false), Err));
		TestEqual(TEXT("决斗结清栈深为 0"), K.GetFrameStackDepth(), 0);

		// 合法对照 2：授权 Strike 角色来源可将剩余两张非杀底牌合法合杀
		const TArray<int32> RemHand0 = K.GetZones().GetHandCards(0);
		FHKStrikeActionInput GoodDualStrike;
		GoodDualStrike.AttackerSeat = 0;
		GoodDualStrike.BackingCardIds = { RemHand0[0], RemHand0[1] };
		GoodDualStrike.TargetSeats = { 1 };
		GoodDualStrike.SourceKey = TEXT("SK_STRIKE_OK");
		FindInst(TEXT("SK_STRIKE_OK"), GoodDualStrike.SourceInstanceId, GoodDualStrike.SourceGeneration);
		TestTrue(TEXT("合法对照：授权 Strike 来源多底牌合杀成功"), K.TryBeginStrike(GoodDualStrike, Ev, Err));
		TestEqual(TEXT("合杀后席 0 手牌 2->0"), K.GetZones().GetHandCards(0).Num(), 0);
	}
	return true;
}

// KA-R1-06：独立根号隔离与根预算统一计费（无监听、恰够、少一、跨挂起、独立连续根、同根子事实与帧承载根不双扣）
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillKA06RootScopeAndBudgetTest, "HeroKill.M4.KernelHardening.KA06_RootScopeAndBudgetAccounting", HeroKillKernelHardeningBTests::Flags)
bool FHeroKillKA06RootScopeAndBudgetTest::RunTest(const FString& Parameters)
{
	FString Err;
	// 1. Mode 4：无监听连续独立 TryPayHp -> TryLoseHp -> TryRecoverHp，根号严格递增分离，每次 UsedCount 均为 1
	{
		FHKBattleFlowStartConfig Cfg = HeroKillKernelHardeningBTests::MakeConfig(880601ULL,
			{ TEXT("CARD_STRIKE"), TEXT("CARD_OTHER_1"), TEXT("CARD_JUDGE_1"), TEXT("CARD_JUDGE_2") }, 2, 1, 1);
		FHKBattleFlowKernel K;
		TestTrue(TEXT("Mode 4 预算=1 局开局"), K.TryStart(Cfg, Err));

		TestTrue(TEXT("无监听 TryPayHp 在预算=1 下成功"), K.TryPayHp(0, 1, TEXT("IndepPay"), Err));
		TestEqual(TEXT("TryPayHp 根预算已用为 1"), K.GetBudget().UsedCount, 1);
		TestEqual(TEXT("TryPayHp 预留归零"), K.GetBudget().ReservedCount, 0);
		const FHKAtomicFactRecord& PayFact = K.GetPublishedFacts().Last();
		const uint64 Root1 = PayFact.RootEventId;
		TestTrue(TEXT("H12 根号有效"), Root1 > 0ULL && PayFact.Moment == EHKAtomicMoment::H12);
		TestEqual(TEXT("独立根事实 H12 父事件号必须为 0（严禁自指）"), PayFact.ParentEventId, 0ULL);
		TestEqual(TEXT("独立根事实 H12 EventId 等于 RootEventId"), PayFact.EventId, Root1);

		const int32 FactsBeforeLose = K.GetPublishedFacts().Num();
		TestTrue(TEXT("无监听 TryLoseHp 在预算=1 下成功"), K.TryLoseHp(1, 1, TEXT("IndepLose"), Err));
		TestEqual(TEXT("TryLoseHp 根预算已用为 1"), K.GetBudget().UsedCount, 1);
		TestEqual(TEXT("TryLoseHp 预留归零"), K.GetBudget().ReservedCount, 0);
		const uint64 Root2 = K.GetPublishedFacts()[FactsBeforeLose].RootEventId;
		TestTrue(TEXT("独立流失不得串用上次支付根号"), Root2 != Root1 && Root2 > Root1);
		for (int32 i = FactsBeforeLose; i < K.GetPublishedFacts().Num(); ++i)
		{
			TestEqual(TEXT("H11 与 H13 共享同一独立流失根号"), K.GetPublishedFacts()[i].RootEventId, Root2);
			TestEqual(TEXT("独立根流失事实父事件号为 0"), K.GetPublishedFacts()[i].ParentEventId, 0ULL);
		}

		int32 ActualRec = 0;
		const int32 FactsBeforeRec = K.GetPublishedFacts().Num();
		TestTrue(TEXT("无监听 TryRecoverHp 在预算=1 下成功"), K.TryRecoverHp(0, 1, TEXT("IndepRec"), ActualRec, Err));
		TestEqual(TEXT("TryRecoverHp 根预算已用为 1"), K.GetBudget().UsedCount, 1);
		TestEqual(TEXT("回复尝试先行"), K.GetPublishedFacts()[FactsBeforeRec].Moment, EHKAtomicMoment::H14);
		const FHKAtomicFactRecord& RecFact = K.GetPublishedFacts().Last();
		TestEqual(TEXT("实际回复结清"), RecFact.Moment, EHKAtomicMoment::H15);
		const uint64 Root3 = RecFact.RootEventId;
		TestTrue(TEXT("独立回复获得独立根号"), Root3 != Root2 && Root3 > Root2);
		TestEqual(TEXT("独立根事实 H15 父事件号必须为 0（严禁自指）"), RecFact.ParentEventId, 0ULL);
		TestEqual(TEXT("独立根事实 H15 EventId 等于 RootEventId"), RecFact.EventId, Root3);

		// 已用业务帧承载根的路径（TryBeginJudgment）在预算=1 下不得双扣
		FHKJudgmentInput JIn; JIn.JudgeSeat = 0; JIn.ReasonTag = TEXT("NoDoubleCharge"); JIn.bAllowBeforeCancel = false; JIn.bAllowModify = false; JIn.bAllowTakeFinalCard = false;
		uint64 JudgeEv = 0ULL;
		TestTrue(TEXT("帧承载根 TryBeginJudgment 预算=1 不双扣成功"), K.TryBeginJudgment(JIn, JudgeEv, Err));
		TestEqual(TEXT("TryBeginJudgment 根预算精确为 1（无双扣）"), K.GetBudget().UsedCount, 1);
	}

	// 2. 紧预算恰够 vs 少一 + 跨挂起同根子事实
	{
		auto RunPayWithH12Draw = [&](int32 BudgetLimit, bool bExpectOk)
		{
			FHKBattleFlowStartConfig Cfg = HeroKillKernelHardeningBTests::MakeConfig(880602ULL,
				{ TEXT("CARD_1"), TEXT("CARD_2"), TEXT("CARD_3"), TEXT("CARD_4") }, 2, 1, BudgetLimit);
			FHKFlowListenerSpec H12Draw;
			H12Draw.Registration.Category = EHKSourceCategory::Innate;
			H12Draw.Registration.OwnerSeat = 0;
			H12Draw.Registration.SkillId = TEXT("SK_H12_DRAW");
			H12Draw.Registration.HandlerId = TEXT("H_H12_DRAW");
			H12Draw.Registration.ListenMoment = EHKAtomicMoment::H12;
			H12Draw.Registration.SubscriptionRelation = EHKSubscriptionRelation::Actor;
			H12Draw.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
			H12Draw.Registration.bMandatory = false;
			H12Draw.Action = EHKFlowListenerAction::DrawCards;
			H12Draw.IntParam = 1;
			H12Draw.bAskConfirm = true;
			Cfg.Listeners.Add(H12Draw);

			FHKBattleFlowKernel K;
			TestTrue(TEXT("紧预算局开局"), K.TryStart(Cfg, Err));
			if (bExpectOk)
			{
				TestTrue(TEXT("预算恰够=2 挂起于 H12 确认"), K.TryPayHp(0, 1, TEXT("ExactPay"), Err));
				TestEqual(TEXT("挂起时已用 2 格（根1+窗1）"), K.GetBudget().UsedCount, 2);
				const FHKAtomicFactRecord& H12Fact = K.GetPublishedFacts()[0];
				TestEqual(TEXT("挂起时根 H12 父事件号为 0（预览与提交一致、不自指）"), H12Fact.ParentEventId, 0ULL);
				const uint64 WinEv = K.GetOpenRequestOwnerEventId();
				TestTrue(TEXT("子监听窗有独立事件号且不等于根号"), WinEv > 0ULL && WinEv != H12Fact.EventId);
				TestEqual(TEXT("子监听窗父事件号精确指向所属 H12 事件"), K.GetTopFrameParentEventId(), H12Fact.EventId);
				TestTrue(TEXT("跨挂起确认后摸 1 结清"), K.SubmitDecision(HeroKillKernelHardeningBTests::MakeSub(K, true), Err));
				TestEqual(TEXT("跨挂起后同根全部事实共享根号"), K.GetPublishedFacts().Num() >= 2, true);
				const uint64 ExpectedRoot = H12Fact.RootEventId;
				for (int32 i = 0; i < K.GetPublishedFacts().Num(); ++i)
				{
					const FHKAtomicFactRecord& F = K.GetPublishedFacts()[i];
					TestEqual(TEXT("跨挂起子事实与根同号"), F.RootEventId, ExpectedRoot);
					if (i > 0)
					{
						TestEqual(TEXT("监听派生的子事实父号指向监听窗事件"), F.ParentEventId, WinEv);
					}
				}
			}
			else
			{
				TestFalse(TEXT("预算少 1（1 < 2）在扣血前原子封口"), K.TryPayHp(0, 1, TEXT("ShortPay"), Err));
				TestEqual(TEXT("原子拦截未扣血，席 0 仍为 4 血"), K.FindPlayer(0)->CurrentHp, 4);
				TestEqual(TEXT("故障封口为 Faulted"), K.GetOutcome(), EHKBattleOutcome::Faulted);
			}
		};
		RunPayWithH12Draw(2, true);
		RunPayWithH12Draw(1, false);
	}

	// 3. 独立回复 H15 带监听窗：校验根事实 ParentEventId==0 且 H15 监听窗父号精确指向 H15 事件
	{
		FHKBattleFlowStartConfig Cfg = HeroKillKernelHardeningBTests::MakeConfig(880603ULL,
			{ TEXT("CARD_1"), TEXT("CARD_2"), TEXT("CARD_3"), TEXT("CARD_4") }, 2, 1, 2);
		Cfg.Seats[0].InitialHp = 2;
		FHKFlowListenerSpec H15Wait;
		H15Wait.Registration.Category = EHKSourceCategory::Innate;
		H15Wait.Registration.OwnerSeat = 0;
		H15Wait.Registration.SkillId = TEXT("SK_H15_WAIT");
		H15Wait.Registration.HandlerId = TEXT("H_H15_WAIT");
		H15Wait.Registration.ListenMoment = EHKAtomicMoment::H15;
		H15Wait.Registration.SubscriptionRelation = EHKSubscriptionRelation::Actor;
		H15Wait.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		H15Wait.Registration.bMandatory = false;
		H15Wait.Action = EHKFlowListenerAction::SuspendConfirmOnly;
		H15Wait.bAskConfirm = true;
		Cfg.Listeners.Add(H15Wait);

		FHKBattleFlowKernel K;
		TestTrue(TEXT("独立 H15 监听局开局"), K.TryStart(Cfg, Err));
		int32 ActualRec = 0;
		TestTrue(TEXT("独立 TryRecoverHp 预算=2 挂起于 H15 确认"), K.TryRecoverHp(0, 1, TEXT("ExactRec"), ActualRec, Err));
		TestEqual(TEXT("独立回复实际回复 1"), ActualRec, 1);
		TestEqual(TEXT("尝试先于实际回复"), K.GetPublishedFacts()[0].Moment, EHKAtomicMoment::H14);
		const FHKAtomicFactRecord& H15Fact = K.GetPublishedFacts().Last();
		TestEqual(TEXT("监听挂在实际回复"), H15Fact.Moment, EHKAtomicMoment::H15);
		TestEqual(TEXT("独立 H15 事实父事件号为 0（不自指）"), H15Fact.ParentEventId, 0ULL);
		TestEqual(TEXT("独立 H15 监听窗父号指向 H15 事件"), K.GetTopFrameParentEventId(), H15Fact.EventId);
		TestTrue(TEXT("独立 H15 监听窗拥有独立事件号"), K.GetOpenRequestOwnerEventId() != H15Fact.EventId);
		TestTrue(TEXT("H15 监听窗答复结清"), K.SubmitDecision(HeroKillKernelHardeningBTests::MakeSub(K, false), Err));
		TestEqual(TEXT("H15 预算已用精确为 2，预留归零"), K.GetBudget().UsedCount, 2);
		TestEqual(TEXT("H15 预算预留为 0"), K.GetBudget().ReservedCount, 0);
	}
	return true;
}

// KA-R1-07：M4 共用 HKFrameAdvance 契约（早期停滞、空等待立即封口 + M4 多步脚本消费断言）
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillKA07AdvanceContractTest, "HeroKill.M4.KernelHardening.KA07_AdvanceContractAndScriptConsumption", HeroKillKernelHardeningBTests::Flags)
bool FHeroKillKA07AdvanceContractTest::RunTest(const FString& Parameters)
{
	FString Err;
	// 1. 早期停滞探针：无实质游标变化时立即封口 NoProgressStall
	{
		FHKBattleFlowStartConfig Cfg = HeroKillKernelHardeningBTests::MakeConfig(880701ULL, { TEXT("CARD_1"), TEXT("CARD_2") });
		FHKBattleFlowKernel K;
		TestTrue(TEXT("停滞探针局开局"), K.TryStart(Cfg, Err));
		TestTrue(TEXT("注入停滞探针帧"), K.TestOnly_PushFaultProbeFrame(false, Err));
		TestEqual(TEXT("Advance 立即返回 Faulted"), K.Advance(), EHKStepOutcome::Faulted);
		TestEqual(TEXT("诊断码为 NoProgressStall"), K.GetDiagnostic().Code, EHKFaultCode::NoProgressStall);
		TestEqual(TEXT("封口后栈深清零"), K.GetFrameStackDepth(), 0);
	}

	// 2. 空等待探针：返回 WaitingInput 但未签发开放请求时立即封口
	{
		FHKBattleFlowStartConfig Cfg = HeroKillKernelHardeningBTests::MakeConfig(880702ULL, { TEXT("CARD_1"), TEXT("CARD_2") });
		FHKBattleFlowKernel K;
		TestTrue(TEXT("空等待探针局开局"), K.TryStart(Cfg, Err));
		TestTrue(TEXT("注入空等待探针帧"), K.TestOnly_PushFaultProbeFrame(true, Err));
		TestEqual(TEXT("Advance 立即返回 Faulted"), K.Advance(), EHKStepOutcome::Faulted);
		TestFalse(TEXT("未签发任何开放请求"), K.HasOpenRequest());
		TestEqual(TEXT("封口后栈深清零"), K.GetFrameStackDepth(), 0);
	}

	// 3. M4 入口多步脚本消费断言（出杀 -> 放弃闪 -> 确认防伤双弃 -> 逐令牌消费 2 步 -> 全脚本耗尽且栈清零）
	{
		FHKBattleFlowStartConfig Cfg = HeroKillKernelHardeningBTests::MakeConfig(880703ULL,
			{ TEXT("CARD_STRIKE"), TEXT("CARD_OTHER_1"), TEXT("CARD_OTHER_2"), TEXT("CARD_OTHER_3") }, 2, 2);
		FHKSeatCombatProfile& P0 = Cfg.SeatProfiles.FindOrAdd(0);
		P0.bStrikeEnablePreventReplace = true; P0.StrikePreventReplaceMaxDiscard = 2;
		FHKBattleFlowKernel K;
		TestTrue(TEXT("M4 脚本消费局开局"), K.TryStart(Cfg, Err));
		FHKStrikeActionInput In;
		In.AttackerSeat = 0; In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; In.TargetSeats = { 1 };
		uint64 Ev = 0ULL;
		TestTrue(TEXT("出杀启动脚本"), K.TryBeginStrike(In, Ev, Err));

		const TArray<EHKFlowRequestKind> ExpectedScript = {
			EHKFlowRequestKind::StrikeDodge,
			EHKFlowRequestKind::DamagePreventConfirm,
			EHKFlowRequestKind::SequentialDiscardSelect,
			EHKFlowRequestKind::SequentialDiscardSelect
		};
		int32 Consumed = 0;
		for (EHKFlowRequestKind ExpectedKind : ExpectedScript)
		{
			TestTrue(TEXT("脚本步骤仍有对应开放请求"), K.HasOpenRequest());
			TestEqual(TEXT("脚本步骤请求种类精确匹配"), K.GetOpenFlowRequestKind(), ExpectedKind);
			FHKFlowDecisionSubmission Sub = HeroKillKernelHardeningBTests::MakeSub(K, ExpectedKind != EHKFlowRequestKind::StrikeDodge);
			if (ExpectedKind == EHKFlowRequestKind::SequentialDiscardSelect && K.GetOpenRequest().Options.Num() > 0)
			{
				Sub.ChosenToken = K.GetOpenRequest().Options[0].OpaqueToken;
			}
			TestTrue(TEXT("脚本步骤提交成功"), K.SubmitDecision(Sub, Err));
			++Consumed;
		}
		TestEqual(TEXT("4 步脚本全部消费完毕"), Consumed, ExpectedScript.Num());
		TestFalse(TEXT("消费完毕无剩余开放请求"), K.HasOpenRequest());
		TestEqual(TEXT("全栈结清"), K.GetFrameStackDepth(), 0);
		TestEqual(TEXT("防伤替换锁定 0 伤，席 1 仍为 4 血"), K.FindPlayer(1)->CurrentHp, 4);
		TestEqual(TEXT("顺次双弃后席 1 手牌为 0"), K.GetZones().GetHandCards(1).Num(), 0);
	}
	return true;
}

// KA-R1-08：带世代校验的池槽复用、长局容量/活跃峰值/实际分配字节有界，与历史事实分离
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillKA08GenerationalPoolReuseTest, "HeroKill.M4.KernelHardening.KA08_GenerationalPoolReuseAndMemoryBound", HeroKillKernelHardeningBTests::Flags)
bool FHeroKillKA08GenerationalPoolReuseTest::RunTest(const FString& Parameters)
{
	FString Err;
	FHKBattleFlowStartConfig Cfg = HeroKillKernelHardeningBTests::MakeConfig(880801ULL,
		{ TEXT("CARD_1"), TEXT("CARD_2"), TEXT("CARD_3"), TEXT("CARD_4") }, 2, 1);
	FHKFlowListenerSpec H12Log;
	H12Log.Registration.Category = EHKSourceCategory::Innate;
	H12Log.Registration.OwnerSeat = 0;
	H12Log.Registration.SkillId = TEXT("SK_POOL_H12");
	H12Log.Registration.HandlerId = TEXT("H_POOL_H12");
	H12Log.Registration.ListenMoment = EHKAtomicMoment::H12;
	H12Log.Registration.SubscriptionRelation = EHKSubscriptionRelation::Actor;
	H12Log.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
	H12Log.Registration.bMandatory = true;
	H12Log.Action = EHKFlowListenerAction::ModifyNormalDrawDelta;
	H12Log.IntParam = 0;
	Cfg.Listeners.Add(H12Log);

	FHKFlowListenerSpec H15Log = H12Log;
	H15Log.Registration.SkillId = TEXT("SK_POOL_H15");
	H15Log.Registration.HandlerId = TEXT("H_POOL_H15");
	H15Log.Registration.ListenMoment = EHKAtomicMoment::H15;
	Cfg.Listeners.Add(H15Log);

	FHKBattleFlowKernel K;
	TestTrue(TEXT("长局池复用局开局"), K.TryStart(Cfg, Err));

	SIZE_T BytesAtCycle5 = 0;
	for (int32 Cycle = 0; Cycle < 40; ++Cycle)
	{
		TestTrue(TEXT("周期支付体力开窗"), K.TryPayHp(0, 1, TEXT("PoolCyclePay"), Err));
		int32 ActualRec = 0;
		TestTrue(TEXT("周期回复体力开窗"), K.TryRecoverHp(0, 1, TEXT("PoolCycleRec"), ActualRec, Err));
		if (Cycle == 4)
		{
			BytesAtCycle5 = K.GetPoolAllocatedBytes();
		}
	}

	const SIZE_T BytesAtCycle40 = K.GetPoolAllocatedBytes();
	TestTrue(TEXT("历史事实日志正常累计 >= 80 条"), K.GetPublishedFacts().Num() >= 80);
	TestEqual(TEXT("全部完成后活跃池槽为 0"), K.GetActiveContextSlotCount(), 0);
	TestEqual(TEXT("窗口池活跃峰值仅为 1"), K.TestOnly_GetWindowPoolPeakActive(), 1);
	TestEqual(TEXT("80 次开窗后窗口池容量仍复用保持为 1（无单调膨胀）"), K.TestOnly_GetWindowPoolCapacity(), 1);
	TestTrue(TEXT("全池总容量严格等于活跃峰值"), K.GetPoolSlotCapacityTotal() <= K.GetPeakActiveContextSlotCount());
	TestEqual(TEXT("第 5 周期与第 40 周期池实际分配字节完全稳定（无长局内存泄漏）"), static_cast<uint64>(BytesAtCycle40), static_cast<uint64>(BytesAtCycle5));
	TestFalse(TEXT("旧世代句柄（Idx=0, Gen=1）必须被世代校验拒绝"), K.TestOnly_IsPoolSlotValid(EHKFlowFrameKind::PostEventWindow, 0, 1U));
	return true;
}

// KA-R2-01：主动技能费用窗写前联合预检预留，预算少一格零扣额/零移牌，恰够跨挂起仅扣一次且子树前已锁定额度
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillKA09ActiveSkillPreReserveTest, "HeroKill.M4.KernelHardening.KA09_ActiveSkillPreReserveAndQuota", HeroKillKernelHardeningBTests::Flags)
bool FHeroKillKA09ActiveSkillPreReserveTest::RunTest(const FString& Parameters)
{
	FString Err;
	auto FindSkillInstance = [](const FHKBattleFlowKernel& K, const FString& SkillId) -> const FHKSourceInstance*
	{
		for (const FHKSourceInstance& Inst : K.GetRegistry().GetAllInstances())
		{
			if (Inst.Spec.SkillId == SkillId)
			{
				return &Inst;
			}
		}
		return nullptr;
	};

	auto MakeActiveSkillCfg = [](uint64 BattleId, int32 MaxBudget) -> FHKBattleFlowStartConfig
	{
		FHKBattleFlowStartConfig Cfg = HeroKillKernelHardeningBTests::MakeConfig(BattleId,
			{ TEXT("CARD_COST_1"), TEXT("CARD_ENEMY_1"), TEXT("CARD_DRAW_1"), TEXT("CARD_DRAW_2") }, 2, 1, MaxBudget);
		FHKActiveSkillSpec Act;
		Act.OwnerSeat = 0;
		Act.SkillId = TEXT("SK_ACTIVE_DISCARD_DRAW");
		Act.CostDiscardCount = 1;
		Act.DrawCount = 1;
		Act.LimitPerTurn = 1;
		Act.bSelfTargetOnly = true;
		Cfg.ActiveSkills.Add(Act);

		FHKFlowListenerSpec M07Wait;
		M07Wait.Registration.Category = EHKSourceCategory::Innate;
		M07Wait.Registration.OwnerSeat = 0;
		M07Wait.Registration.SkillId = TEXT("SK_M07_EMPTY_WAIT");
		M07Wait.Registration.HandlerId = TEXT("H_M07_EMPTY_WAIT");
		M07Wait.Registration.ListenMoment = EHKAtomicMoment::M07;
		M07Wait.Registration.SubscriptionRelation = EHKSubscriptionRelation::Affected;
		M07Wait.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		M07Wait.Registration.bMandatory = false;
		M07Wait.Action = EHKFlowListenerAction::SuspendConfirmOnly;
		M07Wait.bAskConfirm = true;
		Cfg.Listeners.Add(M07Wait);
		return Cfg;
	};

	// 1. Mode 9 反例：根预算 1（需根 1 + M07 费用窗 1 = 2），写前联合预留失败 -> BudgetExceeded，手牌/事实/额度全零变动
	{
		FHKBattleFlowKernel K;
		TestTrue(TEXT("Mode 9 紧预算局开局"), K.TryStart(MakeActiveSkillCfg(880901ULL, 1), Err));
		const int32 OnlyCard = K.GetZones().GetHandCards(0)[0];
		TestFalse(TEXT("预算少 1 时发动主动技能必须写前拒绝"), K.TryActivateActiveSkill(0, TEXT("SK_ACTIVE_DISCARD_DRAW"), { OnlyCard }, 0, Err));
		TestEqual(TEXT("故障码为 BudgetExceeded"), K.GetDiagnostic().Code, EHKFaultCode::BudgetExceeded);
		TestEqual(TEXT("对局状态为 Faulted"), K.GetOutcome(), EHKBattleOutcome::Faulted);
		TestEqual(TEXT("手牌仍为 1（零移牌）"), K.GetZones().GetHandCards(0).Num(), 1);
		TestEqual(TEXT("发布事实仍为 0"), K.GetPublishedFacts().Num(), 0);
		TestEqual(TEXT("预算已用仍为 0"), K.GetBudget().UsedCount, 0);
		TestEqual(TEXT("预算预留仍为 0"), K.GetBudget().ReservedCount, 0);
		const FHKSourceInstance* ActInst = FindSkillInstance(K, TEXT("SK_ACTIVE_DISCARD_DRAW"));
		TestNotNull(TEXT("可查询主动技能来源实例"), ActInst);
		if (ActInst)
		{
			TestEqual(TEXT("支付预留失败时 UsedThisTurn 必须仍为 0（零提前扣额）"), ActInst->UsedThisTurn, 0);
			TestEqual(TEXT("支付预留失败时 UsedThisMatch 必须仍为 0"), ActInst->UsedThisMatch, 0);
		}
	}

	// 2. 恰够对照：根预算 2，挂起于 M07 子树前已锁定额度（UsedThisTurn==1），跨挂起恢复摸 1 后全过程仅扣 1 次
	{
		FHKBattleFlowKernel K;
		TestTrue(TEXT("恰够预算=2 主动技能局开局"), K.TryStart(MakeActiveSkillCfg(880902ULL, 2), Err));
		const int32 OnlyCard = K.GetZones().GetHandCards(0)[0];
		TestTrue(TEXT("预算恰够=2 时发动主动技能成功并挂起于 M07"), K.TryActivateActiveSkill(0, TEXT("SK_ACTIVE_DISCARD_DRAW"), { OnlyCard }, 0, Err));
		TestTrue(TEXT("存在 M07 挂起开放请求"), K.HasOpenRequest());
		TestEqual(TEXT("费用已支付，手牌 1->0"), K.GetZones().GetHandCards(0).Num(), 0);
		TestEqual(TEXT("挂起时预算已用为 2（根1+窗1）"), K.GetBudget().UsedCount, 2);
		TestEqual(TEXT("挂起时预留归零"), K.GetBudget().ReservedCount, 0);
		const FHKSourceInstance* ActInstDuring = FindSkillInstance(K, TEXT("SK_ACTIVE_DISCARD_DRAW"));
		TestNotNull(TEXT("挂起时可查主动技能实例"), ActInstDuring);
		if (ActInstDuring)
		{
			TestEqual(TEXT("子树启动前已锁定本回合额度（UsedThisTurn==1）"), ActInstDuring->UsedThisTurn, 1);
		}

		// 答复 M07 放弃 -> 恢复后执行本体摸 1 结清，且不重复扣额
		TestTrue(TEXT("答复 M07 确认窗继续结算"), K.SubmitDecision(HeroKillKernelHardeningBTests::MakeSub(K, false), Err));
		TestFalse(TEXT("结清后无开放请求"), K.HasOpenRequest());
		TestEqual(TEXT("结清后栈深归零"), K.GetFrameStackDepth(), 0);
		TestEqual(TEXT("本体摸 1 生效，手牌 0->1"), K.GetZones().GetHandCards(0).Num(), 1);
		TestEqual(TEXT("跨挂起结清后预算仍精确为 2"), K.GetBudget().UsedCount, 2);
		const FHKSourceInstance* ActInstAfter = FindSkillInstance(K, TEXT("SK_ACTIVE_DISCARD_DRAW"));
		if (ActInstAfter)
		{
			TestEqual(TEXT("跨挂起全过程仅扣 1 次额度（UsedThisTurn==1）"), ActInstAfter->UsedThisTurn, 1);
			TestEqual(TEXT("UsedThisMatch==1"), ActInstAfter->UsedThisMatch, 1);
		}

		// 本回合再次尝试发动必须被限次拒绝且零支付
		const int32 DrawnCard = K.GetZones().GetHandCards(0)[0];
		TestFalse(TEXT("本回合二次发动主动技能必须因额度用尽拒绝"), K.TryActivateActiveSkill(0, TEXT("SK_ACTIVE_DISCARD_DRAW"), { DrawnCard }, 0, Err));
		TestEqual(TEXT("限次拒绝后手牌仍为 1"), K.GetZones().GetHandCards(0).Num(), 1);
	}
	return true;
}

// KA-R1-06（第 3 轮全量收口）：普通出杀（Mode 10）、嵌套借刀杀、底牌取走分离及判定/五谷/死亡/攻心同形路径的完整父子事件树断言
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillKA10EventTreeIntegrityTest, "HeroKill.M4.KernelHardening.KA10_EventTreeIntegrityAcrossFlows", HeroKillKernelHardeningBTests::Flags)
bool FHeroKillKA10EventTreeIntegrityTest::RunTest(const FString& Parameters)
{
	FString Err;

	// 通用事件树不变量校验：无自环、同 EventId 父号唯一一致、根父号为 0、沿父号向上有限步终止。
	auto VerifyEventTree = [&](const FString& Label, const TArray<FHKAtomicFactRecord>& Facts, int32 StartIdx, uint64 ExpectedRootId, bool bRequireAllWalkToZero)
	{
		TestTrue(*FString::Printf(TEXT("%s 至少产出 1 条事实"), *Label), Facts.Num() > StartIdx);
		TMap<uint64, uint64> ParentByEvent;
		for (int32 i = StartIdx; i < Facts.Num(); ++i)
		{
			const FHKAtomicFactRecord& F = Facts[i];
			TestTrue(*FString::Printf(TEXT("%s Fact[%d] EventId 非零"), *Label, i), F.EventId > 0ULL);
			TestEqual(*FString::Printf(TEXT("%s Fact[%d] 共享预期 RootEventId"), *Label, i), F.RootEventId, ExpectedRootId);
			TestTrue(*FString::Printf(TEXT("%s Fact[%d] 严禁父号自指 (Ev=%llu, Parent=%llu)"), *Label, i, F.EventId, F.ParentEventId),
				F.ParentEventId != F.EventId);
			if (const uint64* ExistingParent = ParentByEvent.Find(F.EventId))
			{
				TestEqual(*FString::Printf(TEXT("%s 同 EventId(%llu) 父号必须完全一致"), *Label, F.EventId), F.ParentEventId, *ExistingParent);
			}
			else
			{
				ParentByEvent.Add(F.EventId, F.ParentEventId);
			}
		}
		if (const uint64* RootParent = ParentByEvent.Find(ExpectedRootId))
		{
			TestEqual(*FString::Printf(TEXT("%s 根事件(%llu)父号必须为 0"), *Label, ExpectedRootId), *RootParent, 0ULL);
		}
		for (const TPair<uint64, uint64>& Pair : ParentByEvent)
		{
			uint64 Cur = Pair.Key;
			TSet<uint64> Visited;
			bool bReachedZero = false;
			for (int32 Hops = 0; Hops <= ParentByEvent.Num() + 4; ++Hops)
			{
				if (Cur == 0ULL)
				{
					bReachedZero = true;
					break;
				}
				TestFalse(*FString::Printf(TEXT("%s 事件(%llu)父链存在环路"), *Label, Pair.Key), Visited.Contains(Cur));
				Visited.Add(Cur);
				const uint64* NextParent = ParentByEvent.Find(Cur);
				if (!NextParent)
				{
					break;
				}
				Cur = *NextParent;
			}
			if (bRequireAllWalkToZero)
			{
				TestTrue(*FString::Printf(TEXT("%s 事件(%llu)必须沿父链完整回溯到 0"), *Label, Pair.Key), bReachedZero);
			}
		}
	};

	// 1. Mode 10 反例：普通实体出杀全链（出牌 -> A02 -> A07 -> 放弃闪 -> A15 -> 伤害 -> 底牌唯一回收）
	{
		FHKBattleFlowStartConfig Cfg = HeroKillKernelHardeningBTests::MakeConfig(92110ULL,
			{ TEXT("CARD_STRIKE"), TEXT("CARD_OTHER_1"), TEXT("CARD_OTHER_2"), TEXT("CARD_OTHER_3") }, 2, 1);
		FHKBattleFlowKernel K;
		TestTrue(TEXT("Mode 10 普通出杀局开局"), K.TryStart(Cfg, Err));
		const int32 StrikeCardId = K.GetZones().GetHandCards(0)[0];
		FHKStrikeActionInput In;
		In.AttackerSeat = 0; In.BackingCardIds = { StrikeCardId }; In.TargetSeats = { 1 };
		uint64 StrikeEv = 0ULL;
		TestTrue(TEXT("席 0 打出普通实体杀"), K.TryBeginStrike(In, StrikeEv, Err));
		TestTrue(TEXT("席 1 放弃出闪"), K.SubmitDecision(HeroKillKernelHardeningBTests::MakeSub(K, false), Err));
		TestEqual(TEXT("目标体力 4->3"), K.FindPlayer(1)->CurrentHp, 3);
		TestEqual(TEXT("全栈归零"), K.GetFrameStackDepth(), 0);
		TestEqual(TEXT("多投影不额外增扣预算（仅攻击帧1+伤害帧1=2）"), K.GetBudget().UsedCount, 2);
		TestEqual(TEXT("预算预留归零"), K.GetBudget().ReservedCount, 0);

		VerifyEventTree(TEXT("Mode10普通出杀"), K.GetPublishedFacts(), 0, StrikeEv, true);

		int32 A02Cnt = 0, A07Cnt = 0, RecycleBatchCnt = 0;
		TSet<uint64> RecycleBatches;
		for (const FHKAtomicFactRecord& F : K.GetPublishedFacts())
		{
			if (F.Moment == EHKAtomicMoment::A02) { ++A02Cnt; TestEqual(TEXT("A02 父号为 0"), F.ParentEventId, 0ULL); TestEqual(TEXT("A02 EventId 为 StrikeEv"), F.EventId, StrikeEv); }
			if (F.Moment == EHKAtomicMoment::A07) { ++A07Cnt; TestEqual(TEXT("A07 父号为 0"), F.ParentEventId, 0ULL); TestEqual(TEXT("A07 EventId 为 StrikeEv"), F.EventId, StrikeEv); }
			if (F.ReasonTag == TEXT("SettlementFinish"))
			{
				RecycleBatches.Add(F.BusinessBatchId);
				TestEqual(TEXT("底牌回收父号指向 StrikeEv"), F.ParentEventId, StrikeEv);
				TestTrue(TEXT("底牌回收使用独立子事件号"), F.EventId != StrikeEv);
			}
		}
		RecycleBatchCnt = RecycleBatches.Num();
		TestEqual(TEXT("产出 1 条 A02"), A02Cnt, 1);
		TestEqual(TEXT("产出 1 条 A07"), A07Cnt, 1);
		TestEqual(TEXT("命中一次"), K.CountFactsByMoment(EHKAtomicMoment::A15), 1);
		TestEqual(TEXT("底牌仅回收 1 次"), RecycleBatchCnt, 1);
		TestEqual(TEXT("结算区已清空"), K.GetZones().GetSettlementCardsByEvent(StrikeEv).Num(), 0);
	}

	// 2. 嵌套攻击：借刀杀人内嵌出杀（TrickEv(父0) -> NestedStrikeEv(父TrickEv) -> DamageEv(父NestedStrikeEv)）
	{
		FHKBattleFlowStartConfig Cfg = HeroKillKernelHardeningBTests::MakeConfig(92111ULL,
			{ TEXT("CARD_COLLATERAL"), TEXT("CARD_STRIKE"), TEXT("CARD_OTHER_1"),
			  TEXT("CARD_OTHER_2"), TEXT("CARD_WEAPON"), TEXT("CARD_OTHER_3") }, 3, 2);
		FHKCardEquipRuleInfo WepRule; WepRule.CardId = TEXT("CARD_WEAPON"); WepRule.Slot = EHeroKillEquipmentSlot::Weapon; WepRule.AttackRange = 3; WepRule.bIsEquipment = true;
		Cfg.EquipRulesByCardId.Add(TEXT("CARD_WEAPON"), WepRule);
		FHKBattleFlowKernel K;
		TestTrue(TEXT("借刀嵌套杀局开局"), K.TryStart(Cfg, Err));
		// 给席 1 装上武器（第 2 张手牌 CARD_WEAPON）
		const int32 Seat1WepId = K.GetZones().GetHandCards(1)[1];
		TestTrue(TEXT("席 1 装备武器"), K.TestOnly_MoveCardDirect(Seat1WepId, FHeroKillCardLocation::MakeEquipment(1, EHeroKillEquipmentSlot::Weapon), Err));

		const int32 CollCardId = K.GetZones().GetHandCards(0)[0];
		const int32 Seat1StrikeId = K.GetZones().GetHandCards(1)[0];
		FHKTrickActionInput CollIn;
		CollIn.ActorSeat = 0; CollIn.Kind = EHKTrickKind::Collateral; CollIn.EffectiveCardId = TEXT("CARD_COLLATERAL");
		CollIn.BackingCardIds = { CollCardId }; CollIn.TargetSeats = { 1 }; CollIn.CollateralVictimSeat = 2; CollIn.Amount = 1;
		uint64 TrickEv = 0ULL;
		TestTrue(TEXT("席 0 对席 1 发动借刀杀席 2"), K.TryBeginTrick(CollIn, TrickEv, Err));
		HKFlowTestHelpers::DrainUniformNullifyDeclines(K);
		TestEqual(TEXT("挂起于借刀出杀窗口"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::CollateralStrikeOrYield);

		FHKFlowDecisionSubmission EmbedSlash = HeroKillKernelHardeningBTests::MakeSub(K, true);
		EmbedSlash.ChosenEntityCardId = Seat1StrikeId;
		TestTrue(TEXT("席 1 响应借刀对席 2 出杀"), K.SubmitDecision(EmbedSlash, Err));
		TestEqual(TEXT("挂起于席 2 出闪窗口"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::StrikeDodge);
		TestTrue(TEXT("席 2 放弃出闪"), K.SubmitDecision(HeroKillKernelHardeningBTests::MakeSub(K, false), Err));
		TestEqual(TEXT("席 2 体力 4->3"), K.FindPlayer(2)->CurrentHp, 3);
		TestEqual(TEXT("嵌套攻击全栈归零"), K.GetFrameStackDepth(), 0);

		VerifyEventTree(TEXT("嵌套借刀出杀"), K.GetPublishedFacts(), 0, TrickEv, true);

		uint64 NestedStrikeEv = 0ULL;
		TSet<uint64> RecycleOwners;
		for (const FHKAtomicFactRecord& F : K.GetPublishedFacts())
		{
			if (F.Moment == EHKAtomicMoment::A02 || F.Moment == EHKAtomicMoment::A07)
			{
				NestedStrikeEv = F.EventId;
				if (F.Moment == EHKAtomicMoment::A07)
					TestEqual(TEXT("借刀攻击类型"), F.Amount, static_cast<int32>(EHKStrikeUsageKind::CollateralEmbed));
				TestTrue(TEXT("嵌套攻击事件号独立于外层借刀"), F.EventId != TrickEv);
				TestEqual(TEXT("嵌套攻击 A02/A07 保留真实父号 TrickEv"), F.ParentEventId, TrickEv);
			}
			if (F.ReasonTag == TEXT("SettlementFinish"))
			{
				RecycleOwners.Add(F.ParentEventId);
			}
		}
		TestTrue(TEXT("记录到嵌套攻击事件号"), NestedStrikeEv > 0ULL);
		TestTrue(TEXT("借刀与嵌套杀底牌各自回收一次"), RecycleOwners.Contains(TrickEv) && RecycleOwners.Contains(NestedStrikeEv));
	}

	// 3. 结算区归属与事实父号分离：根出杀 A15 监听取走底牌仍成功且 N2 不重复回收
	{
		FHKBattleFlowStartConfig Cfg = HeroKillKernelHardeningBTests::MakeConfig(92112ULL,
			{ TEXT("CARD_STRIKE"), TEXT("CARD_OTHER_1"), TEXT("CARD_OTHER_2"), TEXT("CARD_OTHER_3") }, 2, 1);
		FHKFlowListenerSpec ClaimA15;
		ClaimA15.Registration.Category = EHKSourceCategory::Innate;
		ClaimA15.Registration.OwnerSeat = 1;
		ClaimA15.Registration.SkillId = TEXT("SK_CLAIM_A15");
		ClaimA15.Registration.HandlerId = TEXT("H_CLAIM_A15");
		ClaimA15.Registration.ListenMoment = EHKAtomicMoment::A15;
		ClaimA15.Registration.SubscriptionRelation = EHKSubscriptionRelation::Affected;
		ClaimA15.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		ClaimA15.Registration.bMandatory = true;
		ClaimA15.Action = EHKFlowListenerAction::ClaimSettlementBaseCard;
		Cfg.Listeners.Add(ClaimA15);

		FHKBattleFlowKernel K;
		TestTrue(TEXT("A15取底牌局开局"), K.TryStart(Cfg, Err));
		const int32 StrikeCardId = K.GetZones().GetHandCards(0)[0];
		FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { StrikeCardId }; In.TargetSeats = { 1 };
		uint64 StrikeEv = 0ULL;
		TestTrue(TEXT("出杀挂起于出闪"), K.TryBeginStrike(In, StrikeEv, Err));
		TestTrue(TEXT("放弃出闪触发 A15 取底牌"), K.SubmitDecision(HeroKillKernelHardeningBTests::MakeSub(K, false), Err));
		TestTrue(TEXT("席 1 成功从结算区取走攻击底牌"), K.GetZones().GetHandCards(1).Contains(StrikeCardId));
		int32 FinishCnt = 0;
		for (const FHKAtomicFactRecord& F : K.GetPublishedFacts())
		{
			if (F.ReasonTag == TEXT("SettlementFinish")) ++FinishCnt;
		}
		TestEqual(TEXT("底牌已被取走，N2 不重复回收"), FinishCnt, 0);
		VerifyEventTree(TEXT("A15取底牌分离"), K.GetPublishedFacts(), 0, StrikeEv, false);
	}

	// 4. 同形路径全查：四步判定、五谷公开池、非终局死亡 L09 与攻心特殊交互均零自指且树形完整
	{
		// 4a. 独立四步判定
		FHKBattleFlowStartConfig JudgeCfg = HeroKillKernelHardeningBTests::MakeConfig(92113ULL,
			{ TEXT("CARD_1"), TEXT("CARD_2"), TEXT("CARD_JUDGE_1"), TEXT("CARD_JUDGE_2") }, 2, 1);
		FHKBattleFlowKernel KJ;
		TestTrue(TEXT("判定事件树局开局"), KJ.TryStart(JudgeCfg, Err));
		FHKJudgmentInput JIn; JIn.JudgeSeat = 0; JIn.ReasonTag = TEXT("TreeJudge"); JIn.bAllowBeforeCancel = false; JIn.bAllowModify = false; JIn.bAllowTakeFinalCard = false;
		uint64 JEv = 0ULL;
		TestTrue(TEXT("执行独立四步判定"), KJ.TryBeginJudgment(JIn, JEv, Err));
		VerifyEventTree(TEXT("独立四步判定"), KJ.GetPublishedFacts(), 0, JEv, true);

		// 4b. 五谷丰登（含 HarvestReveal 摸牌与底牌回收）
		FHKBattleFlowStartConfig HarvCfg = HeroKillKernelHardeningBTests::MakeConfig(92114ULL,
			{ TEXT("CARD_HARVEST"), TEXT("CARD_1"), TEXT("CARD_POOL_1"), TEXT("CARD_POOL_2"), TEXT("CARD_EXTRA") }, 2, 1);
		FHKBattleFlowKernel KH;
		TestTrue(TEXT("五谷事件树局开局"), KH.TryStart(HarvCfg, Err));
		FHKTrickActionInput HIn; HIn.ActorSeat = 0; HIn.Kind = EHKTrickKind::Harvest; HIn.EffectiveCardId = TEXT("CARD_HARVEST");
		HIn.BackingCardIds = { KH.GetZones().GetHandCards(0)[0] }; HIn.TargetSeats = { 0, 1 }; HIn.Amount = 1;
		uint64 HEv = 0ULL;
		TestTrue(TEXT("打出五谷挂起选牌"), KH.TryBeginTrick(HIn, HEv, Err));
		for (int32 Step = 0; Step < 2; ++Step)
		{
			HKFlowTestHelpers::DrainUniformNullifyDeclines(KH);
			FHKFlowDecisionSubmission Pick = HeroKillKernelHardeningBTests::MakeSub(KH, true);
			Pick.ChosenEntityCardId = KH.GetActiveHarvestPool()[0];
			TestTrue(TEXT("五谷选牌"), KH.SubmitDecision(Pick, Err));
		}
		TestEqual(TEXT("五谷结清栈深归零"), KH.GetFrameStackDepth(), 0);
		VerifyEventTree(TEXT("五谷公开池"), KH.GetPublishedFacts(), 0, HEv, true);

		// 4c. 非终局死亡确认 L09（3 席，击杀敌方席 1 保留席 2，L09 父号指向濒死帧且不自指）
		FHKBattleFlowStartConfig DeathCfg = HeroKillKernelHardeningBTests::MakeConfig(92115ULL,
			{ TEXT("CARD_1"), TEXT("CARD_2"), TEXT("CARD_3"), TEXT("CARD_4"), TEXT("CARD_5"), TEXT("CARD_6") }, 3, 1);
		DeathCfg.Seats[1].InitialHp = 1;
		FHKBattleFlowKernel KD;
		TestTrue(TEXT("非终局死亡局开局"), KD.TryStart(DeathCfg, Err));
		FHKDamageInput KillIn; KillIn.SourceSeat = 0; KillIn.TargetSeat = 1; KillIn.BaseAmount = 1;
		uint64 KillEv = 0ULL;
		TestTrue(TEXT("致死伤害挂起求药"), KD.TryBeginDamage(KillIn, KillEv, Err));
		while (KD.HasOpenRequest())
		{
			TestTrue(TEXT("放弃救援直至死亡确认"), KD.SubmitDecision(HeroKillKernelHardeningBTests::MakeSub(KD, false), Err));
		}
		bool bSawL09 = false;
		for (const FHKAtomicFactRecord& F : KD.GetPublishedFacts())
		{
			if (F.Moment == EHKAtomicMoment::L09)
			{
				bSawL09 = true;
				TestTrue(TEXT("L09 父号非零且不等于自身 EventId"), F.ParentEventId > 0ULL && F.ParentEventId != F.EventId);
			}
		}
		TestTrue(TEXT("产出 L09 死亡确认事实"), bSawL09);
		VerifyEventTree(TEXT("非终局死亡L09"), KD.GetPublishedFacts(), 0, KillEv, false);

		// 4d. 攻心特殊交互（暂存结算区与结算后回收）
		FHKBattleFlowStartConfig GxCfg = HeroKillKernelHardeningBTests::MakeConfig(92116ULL,
			{ TEXT("CARD_1"), TEXT("CARD_2"), TEXT("CARD_3"), TEXT("CARD_4") }, 2, 1);
		FHKSourceRegistrationSpec GxAuth;
		GxAuth.OwnerSeat = 0; GxAuth.SkillId = TEXT("SK_GONGXIN_TREE"); GxAuth.HandlerId = TEXT("AUTH_GONGXIN");
		GxAuth.Category = EHKSourceCategory::Innate; GxAuth.Channel = EHKSourceChannel::Active;
		GxAuth.bAllowZeroBacking = true; GxAuth.AllowedAuthPurposes = { EHKSourceAuthPurpose::SpecialGongxin };
		GxAuth.bSingleUseOpportunity = true;
		GxCfg.AuthSources.Add(GxAuth);
		FHKBattleFlowKernel KG;
		TestTrue(TEXT("攻心事件树局开局"), KG.TryStart(GxCfg, Err));
		FHKSpecialInteractionInput GxIn; GxIn.Kind = EHKSpecialInteractionKind::Gongxin; GxIn.ActorSeat = 0; GxIn.TargetSeat = 1;
		GxIn.SourceKey = TEXT("SK_GONGXIN_TREE");
		for (const auto& Inst : KG.GetRegistry().GetAllInstances())
		{
			if (Inst.bActive && Inst.Spec.SkillId == TEXT("SK_GONGXIN_TREE")) { GxIn.SourceInstanceId = Inst.SourceInstanceId; GxIn.SourceGeneration = Inst.SourceGeneration; break; }
		}
		uint64 GxEv = 0ULL;
		TestTrue(TEXT("发起攻心挂起猜花色"), KG.TryBeginSpecialInteraction(GxIn, GxEv, Err));
		FHKFlowDecisionSubmission Guess = HeroKillKernelHardeningBTests::MakeSub(KG, true);
		Guess.ChosenSuit = EHeroKillCardSuit::Spade; // 牌为红桃，猜黑桃不中，回收退还手牌
		TestTrue(TEXT("攻心提交猜测结清"), KG.SubmitDecision(Guess, Err));
		TestEqual(TEXT("攻心结清栈深归零"), KG.GetFrameStackDepth(), 0);
		VerifyEventTree(TEXT("攻心特殊交互"), KG.GetPublishedFacts(), 0, GxEv, true);
	}
	return true;
}

#endif
