// 版权与工程归属：HeroKill
// 职责：验证 HK-CORE-008 第二段第 1 轮复审整改（008-P2-R1-01～06）的失败反例、可重试拒绝完整快照守恒与合法对照。
// 依赖：HeroKill008Fixture.h、HKBattleFlowKernel.h。
// 生命周期边界：Editor 专属 AutomationTest，纯内存无头执行，不修改既有批准测试断言。

#include "HeroKill008Fixture.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HK008P2R1
{
	using namespace HK008;

	static FHKSourceRegistrationSpec MakeStrictAuth(
		int32 Seat,
		const FString& SkillId,
		bool bZeroBacking,
		bool bConvert,
		TArray<EHKSourceAuthPurpose> Purposes,
		TArray<EHKCardRole> Roles,
		TArray<FString> AllowedEffectiveIds = {},
		uint64 BoundOppSeq = 0ULL,
		bool bSingleUse = false)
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
		Spec.BoundOpportunitySeq = BoundOppSeq;
		Spec.bSingleUseOpportunity = bSingleUse;
		return Spec;
	}
}

// 008-P2-R1-01：主动杀禁止玩家自报距离、强命、欠闪数、三板斧、无视防具、防伤替换、追杀/强命加伤与响应白名单
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKill008P2R1StrikeRuleForgeryTest, "HeroKill.HK008.P2R1.StrikeRuleForgery", HK008::Flags)
bool FHeroKill008P2R1StrikeRuleForgeryTest::RunTest(const FString& Parameters)
{
	using namespace HK008;
	FString Err;
	uint64 Ev = 0ULL;

	// 四席无装备无技能：席 0 手牌杀，席 1 手牌闪，席 0 与席 2 距离 2
	FCards Deck = {
		{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade },
		{ TEXT("CARD_DODGE"), EHeroKillCardSuit::Heart },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart }
	};
	auto Cfg = Make(9001ULL, 4, 1, Deck);
	FHKBattleFlowKernel K;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
	const int32 StrikeId = K.GetZones().GetHandCards(0)[0];
	const auto Snap0 = Snapshot(K);

	{
		FHKStrikeActionInput In;
		In.AttackerSeat = 0; In.BackingCardIds = { StrikeId }; In.TargetSeats = { 1 };
		In.EffectiveCardId = TEXT("CARD_DODGE");
		TestFalse(TEXT("原生杀不能自报其他生效牌名"), K.TryBeginStrike(In, Ev, Err));
		TestTrue(TEXT("错误牌名拒绝零变更"), Snap0 == Snapshot(K));
	}

	// 9001：自报无视距离攻击超距席 2 必须零变更拒绝
	{
		FHKStrikeActionInput In;
		In.AttackerSeat = 0; In.BackingCardIds = { StrikeId }; In.TargetSeats = { 2 };
		In.bIgnoreDistance = true;
		TestFalse(TEXT("008-P2-R1-01: 玩家自报 bIgnoreDistance 拒绝"), K.TryBeginStrike(In, Ev, Err));
		TestTrue(TEXT("自报无视距离拒绝零变更"), Snap0 == Snapshot(K));
	}

	// 9003：自报 bForceHitByCard 跳过问闪必须零变更拒绝
	{
		FHKStrikeActionInput In;
		In.AttackerSeat = 0; In.BackingCardIds = { StrikeId }; In.TargetSeats = { 1 };
		In.bForceHitByCard = true;
		TestFalse(TEXT("008-P2-R1-01: 玩家自报 bForceHitByCard 拒绝"), K.TryBeginStrike(In, Ev, Err));
		TestTrue(TEXT("自报强命拒绝零变更"), Snap0 == Snapshot(K));
	}

	// 9007：自报 RequiredDodgeCount=5 必须零变更拒绝
	{
		FHKStrikeActionInput In;
		In.AttackerSeat = 0; In.BackingCardIds = { StrikeId }; In.TargetSeats = { 1 };
		In.RequiredDodgeCount = 5;
		TestFalse(TEXT("008-P2-R1-01: 玩家自报 RequiredDodgeCount=5 拒绝"), K.TryBeginStrike(In, Ev, Err));
		TestTrue(TEXT("自报欠闪数拒绝零变更"), Snap0 == Snapshot(K));
	}

	// 其余规则参数：三板斧、无视防具、防伤替换、追杀、闪避后强命加伤、自定义响应白名单均禁止自报
	{
		FHKStrikeActionInput In;
		In.AttackerSeat = 0; In.BackingCardIds = { StrikeId }; In.TargetSeats = { 1 };
		In.bIsThreeAxe = true;
		TestFalse(TEXT("008-P2-R1-01: 玩家自报 bIsThreeAxe 拒绝"), K.TryBeginStrike(In, Ev, Err));
		TestTrue(TEXT("自报三板斧拒绝零变更"), Snap0 == Snapshot(K));
	}
	{
		FHKStrikeActionInput In;
		In.AttackerSeat = 0; In.BackingCardIds = { StrikeId }; In.TargetSeats = { 1 };
		In.bIgnoreArmor = true;
		TestFalse(TEXT("008-P2-R1-01: 玩家自报 bIgnoreArmor 拒绝"), K.TryBeginStrike(In, Ev, Err));
		TestTrue(TEXT("自报无视防具拒绝零变更"), Snap0 == Snapshot(K));
	}
	{
		FHKStrikeActionInput In;
		In.AttackerSeat = 0; In.BackingCardIds = { StrikeId }; In.TargetSeats = { 1 };
		In.bEnablePreventReplace = true;
		TestFalse(TEXT("008-P2-R1-01: 玩家自报 bEnablePreventReplace 拒绝"), K.TryBeginStrike(In, Ev, Err));
		TestTrue(TEXT("自报防伤替换拒绝零变更"), Snap0 == Snapshot(K));
	}
	{
		FHKStrikeActionInput In;
		In.AttackerSeat = 0; In.BackingCardIds = { StrikeId }; In.TargetSeats = { 1 };
		In.bAllowFollowupOnFullDodge = true;
		TestFalse(TEXT("008-P2-R1-01: 玩家自报 bAllowFollowupOnFullDodge 拒绝"), K.TryBeginStrike(In, Ev, Err));
		TestTrue(TEXT("自报追杀拒绝零变更"), Snap0 == Snapshot(K));
	}
	{
		FHKStrikeActionInput In;
		In.AttackerSeat = 0; In.BackingCardIds = { StrikeId }; In.TargetSeats = { 1 };
		In.bAllowForceHitOnFullDodge = true; In.ForceHitExtraDamage = 2;
		TestFalse(TEXT("008-P2-R1-01: 玩家自报 bAllowForceHitOnFullDodge 拒绝"), K.TryBeginStrike(In, Ev, Err));
		TestTrue(TEXT("自报闪避后强命拒绝零变更"), Snap0 == Snapshot(K));
	}
	{
		FHKStrikeActionInput In;
		In.AttackerSeat = 0; In.BackingCardIds = { StrikeId }; In.TargetSeats = { 1 };
		In.AllowedResponseCardIds = { TEXT("CARD_OTHER") };
		TestFalse(TEXT("008-P2-R1-01: 玩家自报 AllowedResponseCardIds 拒绝"), K.TryBeginStrike(In, Ev, Err));
		TestTrue(TEXT("自报响应白名单拒绝零变更"), Snap0 == Snapshot(K));
	}

	// 合法对照：普通攻席 1 正常签问出闪，交闪后零伤害
	FHKStrikeActionInput GoodIn;
	GoodIn.AttackerSeat = 0; GoodIn.BackingCardIds = { StrikeId }; GoodIn.TargetSeats = { 1 };
	TestTrue(TEXT("合法主动杀攻席 1 成功"), K.TryBeginStrike(GoodIn, Ev, Err));
	TestEqual(TEXT("正常签问席 1 出闪"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::StrikeDodge);
	auto DodgeSub = Reply(K, true);
	DodgeSub.ChosenEntityCardId = K.GetZones().GetHandCards(1)[0];
	TestTrue(TEXT("席 1 交闪抵消"), K.SubmitDecision(DodgeSub, Err));
	TestEqual(TEXT("席 1 满血"), K.FindPlayer(1)->CurrentHp, 4);
	return true;
}

// 008-P2-R1-02：无授权手牌禁止冒充延时牌，原生与转化均拒绝矛盾类型
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKill008P2R1DelayedCardForgeryTest, "HeroKill.HK008.P2R1.DelayedCardForgery", HK008::Flags)
bool FHeroKill008P2R1DelayedCardForgeryTest::RunTest(const FString& Parameters)
{
	using namespace HK008;
	using namespace HK008P2R1;
	FString Err;

	// 按 2 席轮转发牌：席 0 依次得索引 0,2,4（CARD_STRIKE, CARD_IMPRISON, CARD_LIGHTNING）
	FCards Deck = {
		{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club },
		{ TEXT("CARD_IMPRISON"), EHeroKillCardSuit::Heart },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond },
		{ TEXT("CARD_LIGHTNING"), EHeroKillCardSuit::Spade },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart }
	};
	auto Cfg = Make(9004ULL, 2, 3, Deck);
	Cfg.AuthSources.Add(MakeStrictAuth(0, TEXT("SK_DELAY_IMPRISON"), false, true,
		{ EHKSourceAuthPurpose::DelayedPlace }, { EHKCardRole::Trick }, { TEXT("CARD_IMPRISON") }));
	FHKBattleFlowKernel K;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;

	const TArray<int32> S0Hand = K.GetZones().GetHandCards(0);
	const int32 StrikeId = S0Hand[0];
	const int32 ImprisonId = S0Hand[1];
	const int32 LightningId = S0Hand[2];
	const auto Snap0 = Snapshot(K);

	// 9004：无来源用 CARD_STRIKE 冒充画地必须零变更拒绝
	TestFalse(TEXT("008-P2-R1-02: 无来源杀冒充画地拒绝"), K.TryPlaceDelayedTrick(0, 1, StrikeId, TEXT("CARD_IMPRISON"), false, Err));
	TestTrue(TEXT("冒充画地拒绝零变更"), Snap0 == Snapshot(K));

	// 9008：无来源用 CARD_STRIKE 冒充雷必须零变更拒绝
	TestFalse(TEXT("008-P2-R1-02: 无来源杀冒充手捧雷拒绝"), K.TryPlaceDelayedTrick(0, 1, StrikeId, TEXT("CARD_LIGHTNING"), true, Err));
	TestTrue(TEXT("冒充雷拒绝零变更"), Snap0 == Snapshot(K));

	// 原生延时牌声明矛盾类型或冒充他牌名均拒绝
	TestFalse(TEXT("008-P2-R1-02: 原生画地标为雷拒绝"), K.TryPlaceDelayedTrick(0, 1, ImprisonId, TEXT("CARD_IMPRISON"), true, Err));
	TestTrue(TEXT("原生画地矛盾类型零变更"), Snap0 == Snapshot(K));
	TestFalse(TEXT("008-P2-R1-02: 原生雷标为画地拒绝"), K.TryPlaceDelayedTrick(0, 0, LightningId, TEXT("CARD_LIGHTNING"), false, Err));
	TestTrue(TEXT("原生雷矛盾类型零变更"), Snap0 == Snapshot(K));
	TestFalse(TEXT("008-P2-R1-02: 原生画地冒充雷名拒绝"), K.TryPlaceDelayedTrick(0, 1, ImprisonId, TEXT("CARD_LIGHTNING"), true, Err));
	TestTrue(TEXT("原生画地冒充雷名零变更"), Snap0 == Snapshot(K));

	// 转化延时牌声明矛盾类型必须拒绝
	uint64 ConvId = 0ULL; uint32 ConvGen = 0U;
	for (const auto& Inst : K.GetRegistry().GetAllInstances())
	{
		if (Inst.Spec.SkillId == TEXT("SK_DELAY_IMPRISON")) { ConvId = Inst.SourceInstanceId; ConvGen = Inst.SourceGeneration; break; }
	}
	TestFalse(TEXT("008-P2-R1-02: 转化画地标为雷拒绝"), K.TryPlaceDelayedTrick(0, 1, StrikeId, TEXT("CARD_IMPRISON"), true, Err, TEXT("SK_DELAY_IMPRISON"), ConvId, ConvGen));
	TestTrue(TEXT("转化矛盾类型零变更"), Snap0 == Snapshot(K));

	// 正向对照：合法转化放画地成功，随后同名画地禁重拒绝
	TestTrue(TEXT("合法转化放画地成功"), K.TryPlaceDelayedTrick(0, 1, StrikeId, TEXT("CARD_IMPRISON"), false, Err, TEXT("SK_DELAY_IMPRISON"), ConvId, ConvGen));
	const auto SnapAfterPlace = Snapshot(K);
	TestFalse(TEXT("原生同名画地禁重拒绝"), K.TryPlaceDelayedTrick(0, 1, ImprisonId, TEXT("CARD_IMPRISON"), false, Err));
	TestTrue(TEXT("同名禁重拒绝零变更"), SnapAfterPlace == Snapshot(K));
	return true;
}

// 008-P2-R1-03：特殊交互必须由受信规则生成机会，禁止无机会自发分配或猜测他人真实暗手牌发动攻心
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKill008P2R1SpecialInteractionOppTest, "HeroKill.HK008.P2R1.SpecialInteractionOpportunity", HK008::Flags)
bool FHeroKill008P2R1SpecialInteractionOppTest::RunTest(const FString& Parameters)
{
	using namespace HK008;
	FString Err;
	uint64 Ev = 0ULL;

	FCards Deck = {
		{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade },
		{ TEXT("CARD_DODGE"), EHeroKillCardSuit::Heart },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart }
	};
	auto Cfg = Make(9005ULL, 2, 1, Deck);
	FHKBattleFlowKernel K;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
	const auto Snap0 = Snapshot(K);

	// 9005：无技能席直接提交 DirectAssignDraw [0,0,0] 必须零变更拒绝
	{
		FHKSpecialInteractionInput In;
		In.Kind = EHKSpecialInteractionKind::DirectAssignDraw;
		In.ActorSeat = 0;
		In.AssignTargetSeats = { 0, 0, 0 };
		TestFalse(TEXT("008-P2-R1-03: 无机会 DirectAssignDraw 拒绝"), K.TryBeginSpecialInteraction(In, Ev, Err));
		TestTrue(TEXT("无机会分配拒绝零变更"), Snap0 == Snapshot(K));
	}

	// 9006：无技能席猜中席 1 真实暗手牌 ID 发起攻心必须零变更拒绝
	{
		FHKSpecialInteractionInput In;
		In.Kind = EHKSpecialInteractionKind::Gongxin;
		In.ActorSeat = 0;
		In.TargetSeat = 1;
		In.GongxinHeldEntityId = K.GetZones().GetHandCards(1)[0];
		TestFalse(TEXT("008-P2-R1-03: 无机会猜中真实手牌发起攻心拒绝"), K.TryBeginSpecialInteraction(In, Ev, Err));
		TestTrue(TEXT("无机会攻心拒绝零变更"), Snap0 == Snapshot(K));
	}

	// 无机会发起暗拼点同样必须零变更拒绝
	{
		FHKSpecialInteractionInput In;
		In.Kind = EHKSpecialInteractionKind::Pindian;
		In.ActorSeat = 0;
		In.TargetSeat = 1;
		TestFalse(TEXT("008-P2-R1-03: 无机会暗拼点拒绝"), K.TryBeginSpecialInteraction(In, Ev, Err));
		TestTrue(TEXT("无机会拼点拒绝零变更"), Snap0 == Snapshot(K));
	}

	// 有合法攻心机会时，玩家猜中目标真实手牌 ID 自报仍必须拒绝；不自报时由受信规则封存成功
	{
		uint64 GxId = 0ULL; uint32 GxGen = 0U;
		TestTrue(TEXT("注册合法攻心机会"), K.TestOnly_RegisterAuthSource(
			HK008P2R1::MakeStrictAuth(0, TEXT("SK_GONGXIN"), true, false, { EHKSourceAuthPurpose::SpecialGongxin }, {}, {}, 0ULL, true),
			GxId, GxGen, Err));
		const auto SnapGx = Snapshot(K);
		FHKSpecialInteractionInput BadGuess;
		BadGuess.Kind = EHKSpecialInteractionKind::Gongxin; BadGuess.ActorSeat = 0; BadGuess.TargetSeat = 1;
		BadGuess.SourceKey = TEXT("SK_GONGXIN"); BadGuess.SourceInstanceId = GxId; BadGuess.SourceGeneration = GxGen;
		BadGuess.GongxinHeldEntityId = K.GetZones().GetHandCards(1)[0];
		TestFalse(TEXT("008-P2-R1-03: 有机会但玩家自报目标真实手牌 ID 仍拒绝"), K.TryBeginSpecialInteraction(BadGuess, Ev, Err));
		TestTrue(TEXT("自报攻心手牌拒绝零变更"), SnapGx == Snapshot(K));

		FHKSpecialInteractionInput GoodGx;
		GoodGx.Kind = EHKSpecialInteractionKind::Gongxin; GoodGx.ActorSeat = 0; GoodGx.TargetSeat = 1;
		GoodGx.SourceKey = TEXT("SK_GONGXIN"); GoodGx.SourceInstanceId = GxId; GoodGx.SourceGeneration = GxGen;
		TestTrue(TEXT("合法攻心对照成功"), K.TryBeginSpecialInteraction(GoodGx, Ev, Err));
		TestEqual(TEXT("合法攻心签问目标猜花色"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::GongxinGuessSuit);
		TestEqual(TEXT("攻心猜测席为目标席 1"), K.GetOpenRequest().ResponderSeat, 1);
		auto MissSub = Reply(K, true); MissSub.ChosenSuit = EHeroKillCardSuit::Club;
		TestTrue(TEXT("猜错扣血后存活交目标手牌结清"), K.SubmitDecision(MissSub, Err));
		TestEqual(TEXT("目标存活获得攻心牌"), K.GetZones().GetHandCards(1).Num(), 2);
	}

	// 有合法分配机会（上限 2）时，超额名单 [0,0,0] 拒绝零变更；合法名单 [0,1] 成功
	{
		auto AssignSpec = HK008P2R1::MakeStrictAuth(0, TEXT("SK_ASSIGN"), true, false, { EHKSourceAuthPurpose::SpecialDirectAssign }, {}, {}, 0ULL, true);
		AssignSpec.MaxAssignDrawCount = 2;
		uint64 AsId = 0ULL; uint32 AsGen = 0U;
		TestTrue(TEXT("注册合法分配机会"), K.TestOnly_RegisterAuthSource(AssignSpec, AsId, AsGen, Err));
		auto Reusable = AssignSpec;
		Reusable.bSingleUseOpportunity = false;
		FHKSpecialInteractionInput NoOpportunity;
		NoOpportunity.Kind = EHKSpecialInteractionKind::DirectAssignDraw;
		NoOpportunity.ActorSeat = 0;
		NoOpportunity.AssignTargetSeats = { 0 };
		NoOpportunity.SourceKey = Reusable.SkillId;
		TestTrue(TEXT("注册常驻来源"), K.TestOnly_RegisterAuthSource(Reusable, NoOpportunity.SourceInstanceId, NoOpportunity.SourceGeneration, Err));
		const auto SnapAs = Snapshot(K);
		TestFalse(TEXT("常驻来源不能替代单次分配机会"), K.TryBeginSpecialInteraction(NoOpportunity, Ev, Err));
		TestTrue(TEXT("无单次机会拒绝零变更"), SnapAs == Snapshot(K));
		FHKSpecialInteractionInput OverIn;
		OverIn.Kind = EHKSpecialInteractionKind::DirectAssignDraw; OverIn.ActorSeat = 0;
		OverIn.AssignTargetSeats = { 0, 0, 0 };
		OverIn.SourceKey = TEXT("SK_ASSIGN"); OverIn.SourceInstanceId = AsId; OverIn.SourceGeneration = AsGen;
		TestFalse(TEXT("008-P2-R1-03: 超过规则上限的分配名单拒绝"), K.TryBeginSpecialInteraction(OverIn, Ev, Err));
		TestTrue(TEXT("超额分配拒绝零变更"), SnapAs == Snapshot(K));

		const int32 H0Before = K.GetZones().GetHandCards(0).Num();
		const int32 H1Before = K.GetZones().GetHandCards(1).Num();
		FHKSpecialInteractionInput OkIn = OverIn;
		OkIn.AssignTargetSeats = { 0, 1 };
		TestTrue(TEXT("合法分配对照成功"), K.TryBeginSpecialInteraction(OkIn, Ev, Err));
		TestEqual(TEXT("挂起分配选择"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::DirectAssignSelect);
		auto AssignSub = Reply(K, true); AssignSub.ChosenTargetSeats = { 0, 1 };
		TestTrue(TEXT("提交合法分配目标"), K.SubmitDecision(AssignSub, Err));
		TestEqual(TEXT("席 0 实得 1 张"), K.GetZones().GetHandCards(0).Num(), H0Before + 1);
		TestEqual(TEXT("席 1 实得 1 张"), K.GetZones().GetHandCards(1).Num(), H1Before + 1);
		const auto After = Snapshot(K);
		TestFalse(TEXT("分配机会禁止重放"), K.TryBeginSpecialInteraction(OkIn, Ev, Err));
		TestTrue(TEXT("重放拒绝零变更"), After == Snapshot(K));
	}
	return true;
}

// 008-P2-R1-04：锦囊禁止玩家在预检后自报目标改写、免疫、五谷优先与无懈白名单替换原生资格
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKill008P2R1TrickTargetForgeryTest, "HeroKill.HK008.P2R1.TrickTargetAndWhitelistForgery", HK008::Flags)
bool FHeroKill008P2R1TrickTargetForgeryTest::RunTest(const FString& Parameters)
{
	using namespace HK008;
	FString Err;
	uint64 Ev = 0ULL;

	FCards Deck = {
		{ TEXT("CARD_DEMO_TRICK_DAMAGE"), EHeroKillCardSuit::Spade },
		{ TEXT("CARD_HARVEST"), EHeroKillCardSuit::Heart },
		{ TEXT("CARD_NULLIFY"), EHeroKillCardSuit::Club },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart }
	};
	auto Cfg = Make(9101ULL, 2, 2, Deck);
	FHKBattleFlowKernel K;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
	const int32 DmgTrickId = K.GetZones().GetHandCards(0)[0];
	const int32 HarvestId = K.GetZones().GetHandCards(0)[1];
	const auto Snap0 = Snapshot(K);

	{
		FHKTrickActionInput In;
		In.ActorSeat = 0; In.Kind = EHKTrickKind::NormalDamage;
		In.EffectiveCardId = TEXT("CARD_DEMO_TRICK_DAMAGE");
		In.BackingCardIds = { DmgTrickId }; In.TargetSeats = { 1 };
		In.SourceKey = TEXT("SK_MISSING");
		TestFalse(TEXT("显式无效来源不得回退为原生锦囊"), K.TryBeginTrick(In, Ev, Err));
		TestTrue(TEXT("无效来源拒绝零变更"), Snap0 == Snapshot(K));
	}

	// 9101：无技能自报 RewriteTargetFromSeat=1 -> RewriteTargetToSeat=0 必须零变更拒绝
	{
		FHKTrickActionInput In;
		In.ActorSeat = 0; In.Kind = EHKTrickKind::NormalDamage;
		In.EffectiveCardId = TEXT("CARD_DEMO_TRICK_DAMAGE");
		In.BackingCardIds = { DmgTrickId }; In.TargetSeats = { 1 }; In.Amount = 1;
		In.RewriteTargetFromSeat = 1; In.RewriteTargetToSeat = 0;
		TestFalse(TEXT("008-P2-R1-04: 玩家自报目标改写拒绝"), K.TryBeginTrick(In, Ev, Err));
		TestTrue(TEXT("自报改写拒绝零变更"), Snap0 == Snapshot(K));
	}

	// 自报 ImmuneSeats 必须零变更拒绝
	{
		FHKTrickActionInput In;
		In.ActorSeat = 0; In.Kind = EHKTrickKind::NormalDamage;
		In.EffectiveCardId = TEXT("CARD_DEMO_TRICK_DAMAGE");
		In.BackingCardIds = { DmgTrickId }; In.TargetSeats = { 1 }; In.Amount = 1;
		In.ImmuneSeats = { 1 };
		TestFalse(TEXT("008-P2-R1-04: 玩家自报 ImmuneSeats 拒绝"), K.TryBeginTrick(In, Ev, Err));
		TestTrue(TEXT("自报免疫拒绝零变更"), Snap0 == Snapshot(K));
	}

	// 自报 PriorityHarvestSeat 必须零变更拒绝
	{
		FHKTrickActionInput In;
		In.ActorSeat = 0; In.Kind = EHKTrickKind::Harvest;
		In.EffectiveCardId = TEXT("CARD_HARVEST");
		In.BackingCardIds = { HarvestId }; In.TargetSeats = { 0, 1 }; In.Amount = 1;
		In.PriorityHarvestSeat = 1;
		TestFalse(TEXT("008-P2-R1-04: 玩家自报 PriorityHarvestSeat 拒绝"), K.TryBeginTrick(In, Ev, Err));
		TestTrue(TEXT("自报五谷优先拒绝零变更"), Snap0 == Snapshot(K));
	}

	// 自报 AllowedNullifyCardIds 替换原生无懈资格必须零变更拒绝
	{
		FHKTrickActionInput In;
		In.ActorSeat = 0; In.Kind = EHKTrickKind::NormalDamage;
		In.EffectiveCardId = TEXT("CARD_DEMO_TRICK_DAMAGE");
		In.BackingCardIds = { DmgTrickId }; In.TargetSeats = { 1 }; In.Amount = 1;
		In.AllowedNullifyCardIds = { TEXT("CARD_FAKE_NEVER_EXIST") };
		TestFalse(TEXT("008-P2-R1-04: 玩家自报 AllowedNullifyCardIds 拒绝"), K.TryBeginTrick(In, Ev, Err));
		TestTrue(TEXT("自报无懈白名单拒绝零变更"), Snap0 == Snapshot(K));
	}

	// 正向对照：规则推导改写与借刀重新锁定（原目标 1 改写为 2，借刀按席 2 武器重锁）
	{
		FCards Deck2 = {
			{ TEXT("CARD_COLLATERAL"), EHeroKillCardSuit::Spade },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart },
			{ TEXT("CARD_WEAPON"), EHeroKillCardSuit::Club },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart }
		};
		auto Cfg2 = Make(9102ULL, 3, 1, Deck2);
		Cfg2.SeatProfiles.Add(1).TrickRewriteTargetSeat = 2;
		FHKBattleFlowKernel K2;
		if (!TestTrue(TEXT("借刀改写对照开局"), K2.TryStart(Cfg2, Err))) return false;
		const int32 Wep2 = K2.GetZones().GetHandCards(2)[0];
		TestTrue(TEXT("仅席 2 装备武器"), K2.TestOnly_MoveCardDirect(Wep2, FHeroKillCardLocation::MakeEquipment(2, EHeroKillEquipmentSlot::Weapon), Err));
		FHKTrickActionInput CollIn;
		CollIn.ActorSeat = 0; CollIn.Kind = EHKTrickKind::Collateral;
		CollIn.EffectiveCardId = TEXT("CARD_COLLATERAL");
		CollIn.BackingCardIds = { K2.GetZones().GetHandCards(0)[0] };
		CollIn.TargetSeats = { 1 }; CollIn.CollateralVictimSeat = 0; CollIn.Amount = 1;
		TestTrue(TEXT("规则改写后按席 2 武器重新锁定借刀成功"), K2.TryBeginTrick(CollIn, Ev, Err));
		HKFlowTestHelpers::DrainUniformNullifyDeclines(K2);
		TestEqual(TEXT("改写后询问新持刀席 2"), K2.GetOpenRequest().ResponderSeat, 2);
	}
	return true;
}

// 008-P2-R1-05：绑定本次请求号的合法追杀来源不得被二次校验误拒
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKill008P2R1FollowupBoundOppTest, "HeroKill.HK008.P2R1.FollowupBoundOpportunity", HK008::Flags)
bool FHeroKill008P2R1FollowupBoundOppTest::RunTest(const FString& Parameters)
{
	using namespace HK008;
	using namespace HK008P2R1;
	FString Err;
	uint64 Ev = 0ULL;

	FCards Deck = {
		{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade },
		{ TEXT("CARD_DODGE"), EHeroKillCardSuit::Heart },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond }
	};
	auto Cfg = Make(9103ULL, 2, 1, Deck);
	Cfg.SeatProfiles.Add(0).bStrikeAllowFollowupOnFullDodge = true;
	FHKBattleFlowKernel K;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;

	FHKStrikeActionInput In;
	In.AttackerSeat = 0;
	In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] };
	In.TargetSeats = { 1 };
	TestTrue(TEXT("发起带追杀能力的杀"), K.TryBeginStrike(In, Ev, Err));
	auto DodgeSub = Reply(K, true);
	DodgeSub.ChosenEntityCardId = K.GetZones().GetHandCards(1)[0];
	TestTrue(TEXT("席 1 交闪"), K.SubmitDecision(DodgeSub, Err));
	TestEqual(TEXT("进入闪避后追杀窗口"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::StrikeAfterDodgeChoice);
	const uint64 ReqSeq = K.GetOpenRequest().RequestSeq;

	// 错误机会号反例：零变更拒绝且原问保持开放
	uint64 WrongId = 0ULL; uint32 WrongGen = 0U;
	TestTrue(TEXT("注册错机会号追杀来源"), K.TestOnly_RegisterAuthSource(
		MakeStrictAuth(0, TEXT("FollowupSlash"), true, false, { EHKSourceAuthPurpose::StrikeFollowup }, { EHKCardRole::Strike }, { TEXT("CARD_STRIKE") }, ReqSeq + 99ULL, true),
		WrongId, WrongGen, Err));
	const auto SnapBeforeWrong = Snapshot(K);
	auto BadSub = Reply(K, true);
	BadSub.ChosenActionKey = TEXT("FollowupSlash");
	BadSub.ChosenSourceInstanceId = WrongId;
	BadSub.ChosenSourceGeneration = WrongGen;
	TestFalse(TEXT("错机会号追杀拒绝"), K.SubmitDecision(BadSub, Err));
	TestTrue(TEXT("错机会号拒绝零变更且原问保留"), SnapBeforeWrong == Snapshot(K));

	// 9103：绑定本次 ReqSeq 的合法零底牌追杀必须成功，且重放/预算失败受控
	uint64 GoodId = 0ULL; uint32 GoodGen = 0U;
	TestTrue(TEXT("注册绑定本次请求号的追杀来源"), K.TestOnly_RegisterAuthSource(
		MakeStrictAuth(0, TEXT("FollowupSlash"), true, false, { EHKSourceAuthPurpose::StrikeFollowup }, { EHKCardRole::Strike }, { TEXT("CARD_STRIKE") }, ReqSeq, true),
		GoodId, GoodGen, Err));
	auto GoodSub = Reply(K, true);
	GoodSub.ChosenActionKey = TEXT("FollowupSlash");
	GoodSub.ChosenSourceInstanceId = GoodId;
	GoodSub.ChosenSourceGeneration = GoodGen;
	TestTrue(TEXT("008-P2-R1-05: 合法绑定本次请求号的追杀必须成功"), K.SubmitDecision(GoodSub, Err));
	TestFalse(TEXT("单次追杀重放拒绝"), K.SubmitDecision(GoodSub, Err));

	// 转化追杀绑定本次请求号正例 + 预算不足失败
	{
		FCards DeckC = {
			{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade },
			{ TEXT("CARD_DODGE"), EHeroKillCardSuit::Heart },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond }
		};
		auto CfgC = Make(9104ULL, 2, 2, DeckC);
		CfgC.SeatProfiles.Add(0).bStrikeAllowFollowupOnFullDodge = true;
		FHKBattleFlowKernel KC;
		if (!TestTrue(TEXT("转化追杀开局"), KC.TryStart(CfgC, Err))) return false;
		FHKStrikeActionInput S0; S0.AttackerSeat = 0; S0.BackingCardIds = { KC.GetZones().GetHandCards(0)[0] }; S0.TargetSeats = { 1 };
		TestTrue(TEXT("出杀"), KC.TryBeginStrike(S0, Ev, Err));
		auto D0 = Reply(KC, true); D0.ChosenEntityCardId = KC.GetZones().GetHandCards(1)[0];
		TestTrue(TEXT("交闪"), KC.SubmitDecision(D0, Err));
		const uint64 ConvReqSeq = KC.GetOpenRequest().RequestSeq;
		uint64 ConvId = 0ULL; uint32 ConvGen = 0U;
		TestTrue(TEXT("注册绑定请求号的转化追杀"), KC.TestOnly_RegisterAuthSource(
			MakeStrictAuth(0, TEXT("FollowupSlash"), false, true, { EHKSourceAuthPurpose::StrikeFollowup }, { EHKCardRole::Strike }, { TEXT("CARD_STRIKE") }, ConvReqSeq, true),
			ConvId, ConvGen, Err));
		auto ConvSub = Reply(KC, true);
		ConvSub.ChosenActionKey = TEXT("FollowupSlash");
		ConvSub.bUseVirtualConvert = true;
		ConvSub.ChosenEntityCardId = KC.GetZones().GetHandCards(0)[0];
		ConvSub.ChosenSourceInstanceId = ConvId;
		ConvSub.ChosenSourceGeneration = ConvGen;
		TestTrue(TEXT("008-P2-R1-05: 绑定请求号的转化追杀成功"), KC.SubmitDecision(ConvSub, Err));
	}
	{
		auto CfgB = Make(9105ULL, 2, 1, Deck);
		CfgB.SeatProfiles.Add(0).bStrikeAllowFollowupOnFullDodge = true;
		FHKBattleFlowKernel KB;
		if (!TestTrue(TEXT("预算追杀开局"), KB.TryStart(CfgB, Err))) return false;
		FHKStrikeActionInput S0; S0.AttackerSeat = 0; S0.BackingCardIds = { KB.GetZones().GetHandCards(0)[0] }; S0.TargetSeats = { 1 };
		TestTrue(TEXT("出杀"), KB.TryBeginStrike(S0, Ev, Err));
		auto D0 = Reply(KB, true); D0.ChosenEntityCardId = KB.GetZones().GetHandCards(1)[0];
		TestTrue(TEXT("交闪"), KB.SubmitDecision(D0, Err));
		const uint64 BReqSeq = KB.GetOpenRequest().RequestSeq;
		uint64 BId = 0ULL; uint32 BGen = 0U;
		TestTrue(TEXT("注册追杀"), KB.TestOnly_RegisterAuthSource(
			MakeStrictAuth(0, TEXT("FollowupSlash"), true, false, { EHKSourceAuthPurpose::StrikeFollowup }, { EHKCardRole::Strike }, { TEXT("CARD_STRIKE") }, BReqSeq, true),
			BId, BGen, Err));
		TestTrue(TEXT("收紧预算至已用量"), KB.TestOnly_SetMaxRootBudget(KB.GetBudget().UsedCount, Err));
		auto BSub = Reply(KB, true);
		BSub.ChosenActionKey = TEXT("FollowupSlash");
		BSub.ChosenSourceInstanceId = BId;
		BSub.ChosenSourceGeneration = BGen;
		TestFalse(TEXT("追杀预算不足失败"), KB.SubmitDecision(BSub, Err));
		TestEqual(TEXT("预算耗尽封口为 Faulted"), KB.GetOutcome(), EHKBattleOutcome::Faulted);
	}
	return true;
}

// 008-P2-R1-06：禁止缺实例号/缺世代回退、禁止同名替补、禁止旧角色表隐式扩权、群攻响应必须核验生效牌名
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKill008P2R1SourceStrictnessTest, "HeroKill.HK008.P2R1.SourceIdentityStrictness", HK008::Flags)
bool FHeroKill008P2R1SourceStrictnessTest::RunTest(const FString& Parameters)
{
	using namespace HK008;
	using namespace HK008P2R1;
	FString Err;
	uint64 Ev = 0ULL;

	// 1. 缺实例号 (0) 或缺世代 (0) 禁止回退匹配，旧实例失活后再注册同名新实例也不得替补
	{
		FCards Deck = {
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond }
		};
		auto Cfg = Make(9106ULL, 2, 1, Deck);
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
		uint64 OldId = 0ULL; uint32 OldGen = 0U;
		TestTrue(TEXT("注册旧实例"), K.TestOnly_RegisterAuthSource(
			MakeStrictAuth(0, TEXT("SK_STRICT"), true, false, { EHKSourceAuthPurpose::StrikeActive }, { EHKCardRole::Strike }),
			OldId, OldGen, Err));
		const auto Snap0 = Snapshot(K);

		// 缺实例号 (0, OldGen)
		FHKStrikeActionInput NoId;
		NoId.AttackerSeat = 0; NoId.TargetSeats = { 1 }; NoId.SourceKey = TEXT("SK_STRICT"); NoId.SourceInstanceId = 0ULL; NoId.SourceGeneration = OldGen;
		TestFalse(TEXT("008-P2-R1-06: 缺实例号禁止按键回退"), K.TryBeginStrike(NoId, Ev, Err));
		TestTrue(TEXT("缺实例号拒绝零变更"), Snap0 == Snapshot(K));

		// 缺世代 (OldId, 0)
		FHKStrikeActionInput NoGen;
		NoGen.AttackerSeat = 0; NoGen.TargetSeats = { 1 }; NoGen.SourceKey = TEXT("SK_STRICT"); NoGen.SourceInstanceId = OldId; NoGen.SourceGeneration = 0U;
		TestFalse(TEXT("008-P2-R1-06: 缺世代禁止跳过世代比较"), K.TryBeginStrike(NoGen, Ev, Err));
		TestTrue(TEXT("缺世代拒绝零变更"), Snap0 == Snapshot(K));

		// 旧实例失活并注册同名新实例，使用旧实例号或 0 号均拒绝
		TestTrue(TEXT("失活旧实例"), K.TestOnly_DeactivateSource(OldId, OldGen, Err));
		uint64 NewId = 0ULL; uint32 NewGen = 0U;
		TestTrue(TEXT("注册同名新实例"), K.TestOnly_RegisterAuthSource(
			MakeStrictAuth(0, TEXT("SK_STRICT"), true, false, { EHKSourceAuthPurpose::StrikeActive }, { EHKCardRole::Strike }),
			NewId, NewGen, Err));
		const auto Snap1 = Snapshot(K);

		FHKStrikeActionInput StaleUse;
		StaleUse.AttackerSeat = 0; StaleUse.TargetSeats = { 1 }; StaleUse.SourceKey = TEXT("SK_STRICT"); StaleUse.SourceInstanceId = OldId; StaleUse.SourceGeneration = OldGen;
		TestFalse(TEXT("008-P2-R1-06: 失活旧实例禁止被同名新实例替补"), K.TryBeginStrike(StaleUse, Ev, Err));
		TestTrue(TEXT("旧实例拒绝零变更"), Snap1 == Snapshot(K));

		FHKStrikeActionInput ZeroFallback;
		ZeroFallback.AttackerSeat = 0; ZeroFallback.TargetSeats = { 1 }; ZeroFallback.SourceKey = TEXT("SK_STRICT");
		TestFalse(TEXT("008-P2-R1-06: 同名新实例下 0 号同样拒绝"), K.TryBeginStrike(ZeroFallback, Ev, Err));
		TestTrue(TEXT("0号拒绝零变更"), Snap1 == Snapshot(K));

		// 只授权借刀却主动出杀拒绝，传入新实例号+世代的合法主动杀正例通过
		uint64 CollOnlyId = 0ULL; uint32 CollOnlyGen = 0U;
		TestTrue(TEXT("注册仅借刀授权"), K.TestOnly_RegisterAuthSource(
			MakeStrictAuth(0, TEXT("SK_COLL_ONLY"), true, false, { EHKSourceAuthPurpose::StrikeCollateral }, { EHKCardRole::Strike }),
			CollOnlyId, CollOnlyGen, Err));
		const auto Snap2 = Snapshot(K);
		FHKStrikeActionInput CollAsActive;
		CollAsActive.AttackerSeat = 0; CollAsActive.TargetSeats = { 1 }; CollAsActive.SourceKey = TEXT("SK_COLL_ONLY");
		CollAsActive.SourceInstanceId = CollOnlyId; CollAsActive.SourceGeneration = CollOnlyGen;
		TestFalse(TEXT("008-P2-R1-06: 仅授权借刀不可主动出杀"), K.TryBeginStrike(CollAsActive, Ev, Err));
		TestTrue(TEXT("仅借刀主动出杀拒绝零变更"), Snap2 == Snapshot(K));

		FHKStrikeActionInput ValidNew;
		ValidNew.AttackerSeat = 0; ValidNew.TargetSeats = { 1 }; ValidNew.SourceKey = TEXT("SK_STRICT");
		ValidNew.SourceInstanceId = NewId; ValidNew.SourceGeneration = NewGen;
		TestTrue(TEXT("绑定新实例号与世代的正向主动杀成功"), K.TryBeginStrike(ValidNew, Ev, Err));
	}

	{
		auto Cfg = Make(9108ULL, 2, 2, {
			{ TEXT("CARD_OTHER"), S }, { TEXT("CARD_OTHER"), H },
			{ TEXT("CARD_OTHER"), S }, { TEXT("CARD_OTHER"), H } });
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("转化杀开局"), K.TryStart(Cfg, Err))) return false;
		auto Spec = MakeStrictAuth(0, TEXT("SK_CONVERT"), false, true,
			{ EHKSourceAuthPurpose::StrikeActive }, { EHKCardRole::Strike }, { TEXT("CARD_STRIKE") });
		Spec.LimitPerMatch = 1;
		FHKStrikeActionInput In;
		In.AttackerSeat = 0; In.TargetSeats = { 1 }; In.SourceKey = Spec.SkillId;
		In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] };
		TestTrue(TEXT("注册限次转化"), K.TestOnly_RegisterAuthSource(Spec, In.SourceInstanceId, In.SourceGeneration, Err));
		const auto Before = Snapshot(K);
		In.bUseOverrideColor = true;
		In.OverrideColor = EHeroKillCardColor::Red;
		TestFalse(TEXT("转化授权不能自报颜色"), K.TryBeginStrike(In, Ev, Err));
		TestTrue(TEXT("颜色拒绝零变更"), Before == Snapshot(K));
		In.bUseOverrideColor = false;
		In.OverrideColor = EHeroKillCardColor::None;
		TestTrue(TEXT("按底牌颜色合法转化"), K.TryBeginStrike(In, Ev, Err));
		TestEqual(TEXT("合法转化扣一次额度"), K.GetRegistry().FindInstance(In.SourceInstanceId)->UsedThisMatch, 1);
		TestFalse(TEXT("整局额度已用尽"), K.GetRegistry().HasAvailableQuota(In.SourceInstanceId));
	}

	// 2. 群攻响应必须传入实际所需生效牌名，限定牌名不符时拒绝并保留原问
	{
		FCards Deck = {
			{ TEXT("CARD_SAVAGE"), EHeroKillCardSuit::Spade },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond }
		};
		auto Cfg = Make(9107ULL, 2, 1, Deck);
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("开局2"), K.TryStart(Cfg, Err))) return false;
		uint64 BadNameId = 0ULL; uint32 BadNameGen = 0U;
		TestTrue(TEXT("注册限定非杀牌名的转化来源"), K.TestOnly_RegisterAuthSource(
			MakeStrictAuth(1, TEXT("SK_BAD_SAVAGE"), false, true, { EHKSourceAuthPurpose::StrikeResponse }, { EHKCardRole::Strike }, { TEXT("CARD_NOT_STRIKE") }),
			BadNameId, BadNameGen, Err));

		FHKTrickActionInput Sav;
		Sav.ActorSeat = 0; Sav.Kind = EHKTrickKind::GroupSavage; Sav.EffectiveCardId = TEXT("CARD_SAVAGE");
		Sav.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; Sav.TargetSeats = { 1 }; Sav.Amount = 1;
		TestTrue(TEXT("发动烽火"), K.TryBeginTrick(Sav, Ev, Err));
		HKFlowTestHelpers::DrainUniformNullifyDeclines(K);
		TestEqual(TEXT("询问席 1 响应烽火"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::GroupTrickRespond);
		const auto SnapAsk = Snapshot(K);

		auto BadResp = Reply(K, true);
		BadResp.ChosenEntityCardId = K.GetZones().GetHandCards(1)[0];
		BadResp.bUseVirtualConvert = true;
		BadResp.ChosenActionKey = TEXT("SK_BAD_SAVAGE");
		BadResp.ChosenSourceInstanceId = BadNameId;
		BadResp.ChosenSourceGeneration = BadNameGen;
		TestFalse(TEXT("008-P2-R1-06: 群攻转化限定牌名不符必须拒绝"), K.SubmitDecision(BadResp, Err));
		TestTrue(TEXT("群攻转化牌名不符拒绝零变更且保留原问"), SnapAsk == Snapshot(K));
		auto GoodSpec = MakeStrictAuth(1, TEXT("SK_SAVAGE"), false, true,
			{ EHKSourceAuthPurpose::StrikeResponse }, { EHKCardRole::Strike }, { TEXT("CARD_STRIKE") }, BadResp.RequestSeq);
		GoodSpec.LimitPerTurn = 1;
		auto GoodResp = BadResp;
		GoodResp.ChosenActionKey = GoodSpec.SkillId;
		TestTrue(TEXT("注册本次响应来源"), K.TestOnly_RegisterAuthSource(GoodSpec, GoodResp.ChosenSourceInstanceId, GoodResp.ChosenSourceGeneration, Err));
		TestTrue(TEXT("原问可改答合法转化"), K.SubmitDecision(GoodResp, Err));
		TestEqual(TEXT("群攻响应扣一次额度"), K.GetRegistry().FindInstance(GoodResp.ChosenSourceInstanceId)->UsedThisTurn, 1);
	}
	return true;
}

#endif
