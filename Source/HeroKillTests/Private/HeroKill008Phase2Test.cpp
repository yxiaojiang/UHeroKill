// 版权与工程归属：HeroKill
// 职责：验证 HK-CORE-008 第二段 A6 权限收口与注册表授权、决斗逐轮双杀、B1/B2 鸩杀射程与普通救援阵营及 A7 监听动作白名单。
// 依赖：HeroKill008Fixture.h、HKBattleFlowKernel.h。
// 生命周期边界：Editor 专属 AutomationTest，纯内存无头执行，不修改既有批准测试断言。

#include "HeroKill008Fixture.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HK008P2
{
	using namespace HK008;

	static FHKSourceRegistrationSpec MakeAuth(
		int32 Seat,
		const FString& SkillId,
		bool bZeroBacking,
		bool bConvert,
		TArray<EHKSourceAuthPurpose> Purposes,
		TArray<EHKCardRole> Roles,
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
		Spec.bSingleUseOpportunity = bSingleUse;
		return Spec;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKill008AuthBoundaryTest, "HeroKill.HK008.AuthBoundary", HK008::Flags)
bool FHeroKill008AuthBoundaryTest::RunTest(const FString& Parameters)
{
	using namespace HK008;
	using namespace HK008P2;
	FString Err;
	uint64 Ev = 0ULL;

	// 1. 跨用途拒绝、跨席拒绝、旧世代与单次机会重放拒绝、禁止玩家自报伤害/非主动杀/攻心非法牌/越权延时
	{
		FCards Deck = {
			{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade },
			{ TEXT("CARD_PEACH"), EHeroKillCardSuit::Heart },
			{ TEXT("CARD_DODGE"), EHeroKillCardSuit::Diamond },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade }
		};
		auto Cfg = Make(8201ULL, 2, 2, Deck);
		Cfg.AuthSources.Add(MakeAuth(0, TEXT("SK_ONLY_STRIKE"), true, false, { EHKSourceAuthPurpose::StrikeActive }, { EHKCardRole::Strike }));
		Cfg.AuthSources.Add(MakeAuth(0, TEXT("SK_ONLY_RESCUE"), true, false, { EHKSourceAuthPurpose::DyingRescue }, { EHKCardRole::Peach }));
		Cfg.AuthSources.Add(MakeAuth(1, TEXT("SK_ONLY_COLLATERAL"), true, false, { EHKSourceAuthPurpose::StrikeCollateral }, { EHKCardRole::Strike }));

		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
		const auto SnapBefore = Snapshot(K);

		// 杀键不可放锦囊
		FHKTrickActionInput TrickWithStrikeKey;
		TrickWithStrikeKey.ActorSeat = 0; TrickWithStrikeKey.Kind = EHKTrickKind::NormalDamage;
		TrickWithStrikeKey.TargetSeats = { 1 }; TrickWithStrikeKey.SourceKey = TEXT("SK_ONLY_STRIKE");
		TestFalse(TEXT("杀键不可放锦囊"), K.TryBeginTrick(TrickWithStrikeKey, Ev, Err));
		TestTrue(TEXT("跨用途拒绝零变更"), SnapBefore == Snapshot(K));

		// 救援键不可出杀
		FHKStrikeActionInput StrikeWithRescueKey;
		StrikeWithRescueKey.AttackerSeat = 0; StrikeWithRescueKey.TargetSeats = { 1 };
		StrikeWithRescueKey.SourceKey = TEXT("SK_ONLY_RESCUE");
		TestFalse(TEXT("救援键不可出杀"), K.TryBeginStrike(StrikeWithRescueKey, Ev, Err));
		TestTrue(TEXT("救援键出杀拒绝零变更"), SnapBefore == Snapshot(K));

		// 借刀键不可充当反击
		TestFalse(TEXT("借刀键不可充当反击"), K.TestOnly_TriggerCounterStrikeOpportunity(1, 0, TEXT("SK_ONLY_COLLATERAL"), 0ULL, 0U, Ev, Err));
		TestTrue(TEXT("借刀键反击拒绝零变更"), SnapBefore == Snapshot(K));

		// 玩家入口禁止自报伤害 = 3、禁止外部伪造反击、禁止伪造决斗 5 杀、禁止用他人手牌放延时、禁止攻心自报自己手牌
		FHKStrikeActionInput ForgedDmg;
		ForgedDmg.AttackerSeat = 0; ForgedDmg.TargetSeats = { 1 }; ForgedDmg.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; ForgedDmg.BaseDamage = 3;
		TestFalse(TEXT("外部自报伤害3拒绝"), K.TryBeginStrike(ForgedDmg, Ev, Err));
		TestTrue(TEXT("自报伤害拒绝零变更"), SnapBefore == Snapshot(K));

		FHKStrikeActionInput ForgedCounter;
		ForgedCounter.AttackerSeat = 0; ForgedCounter.UsageKind = EHKStrikeUsageKind::CounterStrike; ForgedCounter.TargetSeats = { 1 }; ForgedCounter.SourceKey = TEXT("SK_ONLY_STRIKE");
		TestFalse(TEXT("外部伪造反击拒绝"), K.TryBeginStrike(ForgedCounter, Ev, Err));
		TestTrue(TEXT("伪造反击拒绝零变更"), SnapBefore == Snapshot(K));

		FHKTrickActionInput ForgedDuel;
		ForgedDuel.ActorSeat = 0; ForgedDuel.Kind = EHKTrickKind::Duel; ForgedDuel.TargetSeats = { 1 }; ForgedDuel.Amount = 5; ForgedDuel.SourceKey = TEXT("SK_ONLY_STRIKE");
		TestFalse(TEXT("伪造决斗5杀拒绝"), K.TryBeginTrick(ForgedDuel, Ev, Err));
		TestTrue(TEXT("伪造决斗拒绝零变更"), SnapBefore == Snapshot(K));

		TestFalse(TEXT("席0用席1手牌放延时拒绝"), K.TryPlaceDelayedTrick(0, 1, K.GetZones().GetHandCards(1)[0], TEXT("CARD_IMPRISON"), false, Err));
		TestTrue(TEXT("越权延时拒绝零变更"), SnapBefore == Snapshot(K));

		FHKSpecialInteractionInput BadGx;
		BadGx.Kind = EHKSpecialInteractionKind::Gongxin; BadGx.ActorSeat = 0; BadGx.TargetSeat = 1;
		BadGx.GongxinHeldEntityId = K.GetZones().GetHandCards(0)[0];
		TestFalse(TEXT("攻心自报非目标手牌拒绝"), K.TryBeginSpecialInteraction(BadGx, Ev, Err));
		TestTrue(TEXT("攻心非法牌拒绝零变更"), SnapBefore == Snapshot(K));

		// 单次机会授权：跨席拒绝、旧世代拒绝、首次成功、重放拒绝、显式失活后拒绝
		uint64 SingleId = 0ULL; uint32 SingleGen = 0U;
		TestTrue(TEXT("注册单次反击授权"), K.TestOnly_RegisterAuthSource(
			MakeAuth(0, TEXT("SK_SINGLE_COUNTER"), true, false, { EHKSourceAuthPurpose::StrikeCounter }, { EHKCardRole::Strike }, true),
			SingleId, SingleGen, Err));
		TestFalse(TEXT("跨席使用实例拒绝"), K.TestOnly_TriggerCounterStrikeOpportunity(1, 0, TEXT("SK_SINGLE_COUNTER"), SingleId, SingleGen, Ev, Err));
		TestFalse(TEXT("错误世代拒绝"), K.TestOnly_TriggerCounterStrikeOpportunity(0, 1, TEXT("SK_SINGLE_COUNTER"), SingleId, SingleGen + 1U, Ev, Err));
		TestTrue(TEXT("单次授权首次成功"), K.TestOnly_TriggerCounterStrikeOpportunity(0, 1, TEXT("SK_SINGLE_COUNTER"), SingleId, SingleGen, Ev, Err));
		if (K.HasOpenRequest())
		{
			TestTrue(TEXT("目标放弃出闪结算"), K.SubmitDecision(Reply(K, false), Err));
		}
		TestFalse(TEXT("单次授权重放拒绝"), K.TestOnly_TriggerCounterStrikeOpportunity(0, 1, TEXT("SK_SINGLE_COUNTER"), SingleId, SingleGen, Ev, Err));

		uint64 ExpId = 0ULL; uint32 ExpGen = 0U;
		TestTrue(TEXT("注册待过期授权"), K.TestOnly_RegisterAuthSource(
			MakeAuth(0, TEXT("SK_EXPIRE_COUNTER"), true, false, { EHKSourceAuthPurpose::StrikeCounter }, { EHKCardRole::Strike }),
			ExpId, ExpGen, Err));
		TestTrue(TEXT("使授权失活"), K.TestOnly_DeactivateSource(ExpId, ExpGen, Err));
		TestFalse(TEXT("过期失活后使用拒绝"), K.TestOnly_TriggerCounterStrikeOpportunity(0, 1, TEXT("SK_EXPIRE_COUNTER"), ExpId, ExpGen, Ev, Err));
	}

	// 2. 杀键不可在濒死窗空手救友
	{
		FCards Deck = {
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond }
		};
		auto Cfg = Make(8202ULL, 3, 1, Deck);
		Cfg.Seats[1].Faction = EHeroKillBattleFaction::Ally;
		Cfg.AuthSources.Add(MakeAuth(0, TEXT("SK_ONLY_STRIKE"), true, false, { EHKSourceAuthPurpose::StrikeActive }, { EHKCardRole::Strike }));
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("开局2"), K.TryStart(Cfg, Err))) return false;
		TestTrue(TEXT("席1设1血"), K.TestOnly_SetSeatHp(1, 1, Err));
		FHKDamageInput Dmg; Dmg.SourceSeat = 2; Dmg.TargetSeat = 1; Dmg.BaseAmount = 1;
		TestTrue(TEXT("打入濒死"), K.TryBeginDamage(Dmg, Ev, Err));
		TestEqual(TEXT("先问席0"), K.GetOpenRequest().ResponderSeat, 0);
		const uint64 ReqSeq = K.GetOpenRequest().RequestSeq;
		auto BadRescue = Reply(K, true);
		BadRescue.ChosenActionKey = TEXT("SK_ONLY_STRIKE");
		TestFalse(TEXT("杀键空手救友拒绝"), K.SubmitDecision(BadRescue, Err));
		TestTrue(TEXT("原求药请求保持开放"), K.HasOpenRequest() && K.GetOpenRequest().RequestSeq == ReqSeq);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKill008DuelDynamicSlashTest, "HeroKill.HK008.DuelDynamicSlash", HK008::Flags)
bool FHeroKill008DuelDynamicSlashTest::RunTest(const FString& Parameters)
{
	using namespace HK008;
	using namespace HK008P2;
	FString Err;
	uint64 Ev = 0ULL;

	// 分支 A：单方双杀（席 0 具备 bHasDuelDoubleSlash，两次轮到席 1 均欠 2 杀、轮到席 0 仅欠 1 杀，含挂起不重算已付）
	{
		FCards Deck = {
			{ TEXT("CARD_DUEL"), EHeroKillCardSuit::Spade },
			{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Heart },
			{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Club },
			{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Diamond },
			{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade },
			{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Heart },
			{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Club },
			{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Diamond },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart }
		};
		auto Cfg = Make(8210ULL, 2, 4, Deck);
		Cfg.SeatProfiles.Add(0).bHasDuelDoubleSlash = true;
		auto L = Listener(0, EHKAtomicMoment::M02, EHKFlowListenerAction::SuspendConfirmOnly, 1, EHKEffectTargetRule::Self, TEXT("SK_DUEL_M02"));
		L.Registration.bMandatory = false;
		L.bAskConfirm = true;
		Cfg.Listeners.Add(L);

		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("单方双杀开局"), K.TryStart(Cfg, Err))) return false;
		const int32 DuelCard = K.GetZones().GetHandCards(0)[0];
		FHKTrickActionInput In; In.ActorSeat = 0; In.Kind = EHKTrickKind::Duel; In.EffectiveCardId = TEXT("CARD_DUEL");
		In.BackingCardIds = { DuelCard }; In.TargetSeats = { 1 }; In.Amount = 1;
		TestTrue(TEXT("发起决斗"), K.TryBeginTrick(In, Ev, Err));
		if (K.GetOpenFlowRequestKind() == EHKFlowRequestKind::WindowSkillConfirm)
		{
			TestTrue(TEXT("结清出牌M02窗"), K.SubmitDecision(Reply(K, false), Err));
		}
		HKFlowTestHelpers::DrainUniformNullifyDeclines(K);

		// 席 1 第 1 轮：欠 2 杀 -> 交 1 杀后不换边，挂起恢复后仍问席 1
		TestEqual(TEXT("第1轮先问席1"), K.GetOpenRequest().ResponderSeat, 1);
		auto S1A = Reply(K, true); S1A.ChosenEntityCardId = K.GetZones().GetHandCards(1)[0];
		TestTrue(TEXT("席1交第1杀"), K.SubmitDecision(S1A, Err));
		TestEqual(TEXT("触发M02挂起"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::WindowSkillConfirm);
		const auto First = K.GetOpenRequest().RequestSeq;
		TestTrue(TEXT("恢复M02挂起"), K.SubmitDecision(Reply(K, false), Err));
		TestTrue(TEXT("响应结算回收另起移牌窗"), K.GetOpenFlowRequestKind() == EHKFlowRequestKind::WindowSkillConfirm
			&& K.GetOpenRequest().RequestSeq > First && K.GetZones().GetDiscardPile().Contains(S1A.ChosenEntityCardId));
		TestTrue(TEXT("结束回收窗"), K.SubmitDecision(Reply(K, false), Err));
		TestEqual(TEXT("仍只支付一次"), K.CountFactsByMoment(EHKAtomicMoment::C05), 1);
		TestEqual(TEXT("交1未足不换边，仍问席1"), K.GetOpenRequest().ResponderSeat, 1);

		auto S1B = Reply(K, true); S1B.ChosenEntityCardId = K.GetZones().GetHandCards(1)[0];
		TestTrue(TEXT("席1交第2杀换边"), K.SubmitDecision(S1B, Err));
		for (int32 Window = 0; Window < 2 && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::WindowSkillConfirm; ++Window)
		{
			TestTrue(TEXT("结清M02"), K.SubmitDecision(Reply(K, false), Err));
		}

		// 席 0 轮：对手席 1 无双杀，仅欠 1 杀
		TestEqual(TEXT("换边问席0"), K.GetOpenRequest().ResponderSeat, 0);
		auto S0A = Reply(K, true); S0A.ChosenEntityCardId = K.GetZones().GetHandCards(0)[0];
		TestTrue(TEXT("席0仅交1杀即换边"), K.SubmitDecision(S0A, Err));
		for (int32 Window = 0; Window < 2 && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::WindowSkillConfirm; ++Window)
		{
			TestTrue(TEXT("结清M02"), K.SubmitDecision(Reply(K, false), Err));
		}

		// 席 1 第 2 轮：再次欠 2 杀 -> 交 1 杀仍问席 1，放弃后仅受 1 点伤
		TestEqual(TEXT("再次轮到席1"), K.GetOpenRequest().ResponderSeat, 1);
		auto S1C = Reply(K, true); S1C.ChosenEntityCardId = K.GetZones().GetHandCards(1)[0];
		TestTrue(TEXT("席1第二轮交第1杀"), K.SubmitDecision(S1C, Err));
		for (int32 Window = 0; Window < 2 && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::WindowSkillConfirm; ++Window)
		{
			TestTrue(TEXT("结清M02"), K.SubmitDecision(Reply(K, false), Err));
		}
		TestEqual(TEXT("第二轮仍欠2杀不换边"), K.GetOpenRequest().ResponderSeat, 1);
		TestTrue(TEXT("席1放弃受伤"), K.SubmitDecision(Reply(K, false), Err));
		while (K.HasOpenRequest() && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::WindowSkillConfirm)
		{
			TestTrue(TEXT("结清收尾M02"), K.SubmitDecision(Reply(K, false), Err));
		}
		TestEqual(TEXT("放弃仅受1点伤"), K.FindPlayer(1)->CurrentHp, 3);
		TestEqual(TEXT("席0满血"), K.FindPlayer(0)->CurrentHp, 4);
	}

	// 分支 B：双方双杀（席 0 与席 1 各欠 2 杀）
	{
		FCards Deck = {
			{ TEXT("CARD_DUEL"), EHeroKillCardSuit::Spade },
			{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Heart },
			{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Club },
			{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Diamond },
			{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade },
			{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Heart },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond }
		};
		auto Cfg = Make(8211ULL, 2, 3, Deck);
		Cfg.SeatProfiles.Add(0).bHasDuelDoubleSlash = true;
		Cfg.SeatProfiles.Add(1).bHasDuelDoubleSlash = true;
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("双方双杀开局"), K.TryStart(Cfg, Err))) return false;
		FHKTrickActionInput In; In.ActorSeat = 0; In.Kind = EHKTrickKind::Duel; In.EffectiveCardId = TEXT("CARD_DUEL");
		In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; In.TargetSeats = { 1 }; In.Amount = 1;
		TestTrue(TEXT("发起双方双杀决斗"), K.TryBeginTrick(In, Ev, Err));
		HKFlowTestHelpers::DrainUniformNullifyDeclines(K);

		auto S1A = Reply(K, true); S1A.ChosenEntityCardId = K.GetZones().GetHandCards(1)[0];
		TestTrue(TEXT("席1第1杀"), K.SubmitDecision(S1A, Err));
		TestEqual(TEXT("席1仍欠第2杀"), K.GetOpenRequest().ResponderSeat, 1);
		auto S1B = Reply(K, true); S1B.ChosenEntityCardId = K.GetZones().GetHandCards(1)[0];
		TestTrue(TEXT("席1第2杀换边"), K.SubmitDecision(S1B, Err));

		TestEqual(TEXT("换边问席0"), K.GetOpenRequest().ResponderSeat, 0);
		auto S0A = Reply(K, true); S0A.ChosenEntityCardId = K.GetZones().GetHandCards(0)[0];
		TestTrue(TEXT("席0第1杀"), K.SubmitDecision(S0A, Err));
		TestEqual(TEXT("双方双杀：席0同样欠2杀不换边"), K.GetOpenRequest().ResponderSeat, 0);
		TestTrue(TEXT("席0放弃受1伤"), K.SubmitDecision(Reply(K, false), Err));
		TestEqual(TEXT("席0掉1血"), K.FindPlayer(0)->CurrentHp, 3);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKill008DyingPoisonAndFactionTest, "HeroKill.HK008.DyingPoisonAndFaction", HK008::Flags)
bool FHeroKill008DyingPoisonAndFactionTest::RunTest(const FString& Parameters)
{
	using namespace HK008;
	using namespace HK008P2;
	FString Err;
	uint64 Ev = 0ULL;

	auto MakeWeaponRule = []()
	{
		FHKCardEquipRuleInfo W;
		W.CardId = TEXT("CARD_SPEAR_R2");
		W.Slot = EHeroKillEquipmentSlot::Weapon;
		W.AttackRange = 2;
		W.bIsEquipment = true;
		return W;
	};

	// 1. B1 射程校验（距离 2 射程 1 不询问敌方吕雉；装射程 2 武器后询问；B2 敌方伪普通药拒绝保留原问；合法鸩杀截断谪仙并保留伤源）
	{
		FCards Deck = {
			{ TEXT("CARD_PEACH"), EHeroKillCardSuit::Heart },
			{ TEXT("CARD_PEACH"), EHeroKillCardSuit::Heart },
			{ TEXT("CARD_PEACH"), EHeroKillCardSuit::Heart },
			{ TEXT("CARD_PEACH"), EHeroKillCardSuit::Heart },
			{ TEXT("CARD_SPEAR_R2"), EHeroKillCardSuit::Spade },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade }
		};
		// 4 席：席 0/1 Ally，席 2/3 Enemy；席 0 与席 2 距离 2
		auto Cfg = Make(8220ULL, 4, 2, Deck);
		Cfg.Seats[1].Faction = EHeroKillBattleFaction::Ally;
		Cfg.FirstActiveSeat = 2;
		Cfg.EquipRulesByCardId.Add(TEXT("CARD_SPEAR_R2"), MakeWeaponRule());
		Cfg.SeatProfiles.Add(0).bHasZheXianSelfRescue = true;
		Cfg.SeatProfiles.Add(2).bHasLvZhiPoisonKill = true;

		// 1A：席 2 无武器（射程 1 < 距离 2），开问直接跳过席 2，轮到席 0
		{
			FHKBattleFlowKernel K;
			if (!TestTrue(TEXT("射程1开局"), K.TryStart(Cfg, Err))) return false;
			TestTrue(TEXT("席0设1血"), K.TestOnly_SetSeatHp(0, 1, Err));
			FHKDamageInput Dmg; Dmg.SourceSeat = 3; Dmg.TargetSeat = 0; Dmg.BaseAmount = 1;
			TestTrue(TEXT("席0濒死"), K.TryBeginDamage(Dmg, Ev, Err));
			TestEqual(TEXT("距离2射程1直接跳过敌方吕雉，先问席0"), K.GetOpenRequest().ResponderSeat, 0);
		}

		// 1B：席 2 装射程 2 武器（射程 2 >= 距离 2），先问席 2；伪普通药拒绝、转化药拒绝、原生实体药鸩杀截断谪仙并保留伤源席 3
		{
			FHKBattleFlowKernel K;
			if (!TestTrue(TEXT("射程2开局"), K.TryStart(Cfg, Err))) return false;
			int32 WeaponId = FHeroKillEntityCard::InvalidEntityCardId;
			int32 PeachId = FHeroKillEntityCard::InvalidEntityCardId;
			for (int32 s = 0; s < 4; ++s)
			{
				for (int32 CId : K.GetZones().GetHandCards(s))
				{
					const auto* C = K.GetZones().FindEntityCard(CId);
					if (C && C->CardId == TEXT("CARD_SPEAR_R2")) WeaponId = CId;
					if (s == 2 && C && C->CardId == TEXT("CARD_PEACH")) PeachId = CId;
				}
			}
			TestTrue(TEXT("席2装射程2武器"), K.TestOnly_MoveCardDirect(WeaponId, FHeroKillCardLocation::MakeEquipment(2, EHeroKillEquipmentSlot::Weapon), Err));
			TestTrue(TEXT("席0设1血"), K.TestOnly_SetSeatHp(0, 1, Err));
			FHKDamageInput Dmg; Dmg.SourceSeat = 3; Dmg.TargetSeat = 0; Dmg.BaseAmount = 1;
			TestTrue(TEXT("席0濒死"), K.TryBeginDamage(Dmg, Ev, Err));
			TestEqual(TEXT("射程2询问席2"), K.GetOpenRequest().ResponderSeat, 2);
			const uint64 PoisonSeq = K.GetOpenRequest().RequestSeq;

			// B2 反例：敌方席 2 提交普通救援药 -> 拒绝且原请求保留
			auto FakeRescue = Reply(K, true);
			FakeRescue.bIsLvZhiPoisonKill = false;
			FakeRescue.ChosenEntityCardId = PeachId;
			TestFalse(TEXT("敌方伪普通药救援拒绝"), K.SubmitDecision(FakeRescue, Err));
			TestTrue(TEXT("原请求保持不变"), K.HasOpenRequest() && K.GetOpenRequest().RequestSeq == PoisonSeq);

			// B1 反例：转化药鸩杀拒绝
			auto ConvPoison = Reply(K, true);
			ConvPoison.bIsLvZhiPoisonKill = true;
			ConvPoison.bUseVirtualConvert = true;
			ConvPoison.ChosenEntityCardId = PeachId;
			TestFalse(TEXT("鸩杀拒绝转化药"), K.SubmitDecision(ConvPoison, Err));
			TestTrue(TEXT("原请求仍保留"), K.HasOpenRequest() && K.GetOpenRequest().RequestSeq == PoisonSeq);

			// 正向：原生实体药鸩杀成功，截断席 0 谪仙与席 1 友救，保留原伤源席 3
			auto RealPoison = Reply(K, true);
			RealPoison.bIsLvZhiPoisonKill = true;
			RealPoison.ChosenEntityCardId = PeachId;
			TestTrue(TEXT("原生实体药鸩杀成功"), K.SubmitDecision(RealPoison, Err));
			TestFalse(TEXT("席0已死"), K.FindPlayer(0)->bAlive);
			TestFalse(TEXT("截断后续求药与谪仙"), K.HasOpenRequest());
			bool bOrigSource3 = false;
			for (const auto& F : K.GetPublishedFacts())
			{
				if (F.Moment == EHKAtomicMoment::L09 && F.Participants.OriginalSourceSeat == 3) bOrigSource3 = true;
			}
			TestTrue(TEXT("保留原伤害来源席3"), bOrigSource3);
		}
	}

	// 2. B1 本人禁止毒杀 & B2 友方射程外仍可普通救援但禁止鸩杀
	{
		FCards Deck = {
			{ TEXT("CARD_PEACH"), EHeroKillCardSuit::Heart },
			{ TEXT("CARD_PEACH"), EHeroKillCardSuit::Heart },
			{ TEXT("CARD_PEACH"), EHeroKillCardSuit::Heart },
			{ TEXT("CARD_PEACH"), EHeroKillCardSuit::Heart }
		};
		// 4 席：席 0/1/2 Ally，席 3 Enemy；席 0 与席 2 距离 2（同阵营但超射程 1）
		auto Cfg = Make(8221ULL, 4, 1, Deck);
		Cfg.Seats[1].Faction = EHeroKillBattleFaction::Ally;
		Cfg.Seats[2].Faction = EHeroKillBattleFaction::Ally;
		Cfg.FirstActiveSeat = 0;
		Cfg.SeatProfiles.Add(0).bHasLvZhiPoisonKill = true;
		Cfg.SeatProfiles.Add(2).bHasLvZhiPoisonKill = true;

		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("友方对照开局"), K.TryStart(Cfg, Err))) return false;
		TestTrue(TEXT("席0设1血"), K.TestOnly_SetSeatHp(0, 1, Err));
		FHKDamageInput Dmg; Dmg.SourceSeat = 3; Dmg.TargetSeat = 0; Dmg.BaseAmount = 1;
		TestTrue(TEXT("席0濒死"), K.TryBeginDamage(Dmg, Ev, Err));

		// 本人禁止毒杀
		TestEqual(TEXT("先问本人席0"), K.GetOpenRequest().ResponderSeat, 0);
		auto SelfPoison = Reply(K, true);
		SelfPoison.bIsLvZhiPoisonKill = true;
		SelfPoison.ChosenEntityCardId = K.GetZones().GetHandCards(0)[0];
		TestFalse(TEXT("本人禁止鸩杀自己"), K.SubmitDecision(SelfPoison, Err));
		TestTrue(TEXT("本人放弃"), K.SubmitDecision(Reply(K, false), Err));
		TestTrue(TEXT("席1放弃"), K.SubmitDecision(Reply(K, false), Err));

		// 轮到同阵营但距离 2（射程 1）的席 2：仍被询问，鸩杀拒绝，普通救援成功
		TestEqual(TEXT("友方射程外仍询问席2"), K.GetOpenRequest().ResponderSeat, 2);
		const uint64 AllySeq = K.GetOpenRequest().RequestSeq;
		auto AllyPoison = Reply(K, true);
		AllyPoison.bIsLvZhiPoisonKill = true;
		AllyPoison.ChosenEntityCardId = K.GetZones().GetHandCards(2)[0];
		TestFalse(TEXT("友方射程外鸩杀拒绝"), K.SubmitDecision(AllyPoison, Err));
		TestTrue(TEXT("原问保留"), K.HasOpenRequest() && K.GetOpenRequest().RequestSeq == AllySeq);

		auto AllyRescue = Reply(K, true);
		AllyRescue.bIsLvZhiPoisonKill = false;
		AllyRescue.ChosenEntityCardId = K.GetZones().GetHandCards(2)[0];
		TestTrue(TEXT("友方射程外普通救援成功"), K.SubmitDecision(AllyRescue, Err));
		TestEqual(TEXT("席0救回1血"), K.FindPlayer(0)->CurrentHp, 1);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKill008ListenerActionGuardTest, "HeroKill.HK008.ListenerActionGuard", HK008::Flags)
bool FHeroKill008ListenerActionGuardTest::RunTest(const FString& Parameters)
{
	using namespace HK008;
	FString Err;

	TArray<EHKFlowListenerAction> BadActions = {
		EHKFlowListenerAction::None,
		EHKFlowListenerAction::InheritDiscardedCards,
		EHKFlowListenerAction::ModifyDamageDelta,
		EHKFlowListenerAction::DisableSourceThisTurn,
		static_cast<EHKFlowListenerAction>(250)
	};
	FCards Deck = {
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond }
	};

	// 1. TryStart 路径：全部未支持与 None/未知动作均在注册前拒绝并指明动作
	for (int32 i = 0; i < BadActions.Num(); ++i)
	{
		auto Cfg = Make(8230ULL + i, 2, 1, Deck);
		auto L = Listener(0, EHKAtomicMoment::H12, BadActions[i], 1, EHKEffectTargetRule::Self, *FString::Printf(TEXT("SK_BAD_%d"), i));
		Cfg.Listeners.Add(L);
		FHKBattleFlowKernel K;
		TestFalse(TEXT("开局拒绝未支持或None监听动作"), K.TryStart(Cfg, Err));
		TestFalse(TEXT("拒绝错误信息非空"), Err.IsEmpty());
	}

	// 2. TestOnly_AddListener 路径：三动作 + None/未知，各验发动耗次与成功耗次两种策略及费用，注册表与手牌均不变
	{
		auto Cfg = Make(8240ULL, 2, 1, Deck);
		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("正常开局"), K.TryStart(Cfg, Err))) return false;
		const auto Snap = Snapshot(K);
		const int32 BaseSources = K.GetRegistry().GetAllInstances().Num();

		for (int32 i = 0; i < BadActions.Num(); ++i)
		{
			for (bool bOnSuccess : { false, true })
			{
				auto L = Listener(0, EHKAtomicMoment::H12, BadActions[i], 1, EHKEffectTargetRule::Self,
					*FString::Printf(TEXT("SK_ADD_BAD_%d_%d"), i, bOnSuccess ? 1 : 0));
				L.Registration.LimitPerTurn = 1;
				L.bCountOnSuccessOnly = bOnSuccess;
				L.bRequireDiscardCost = true;
				uint64 SrcId = 0ULL;
				TestFalse(TEXT("动态注册拒绝未支持动作"), K.TestOnly_AddListener(L, SrcId, Err));
				TestEqual(TEXT("注册表实例数不变"), K.GetRegistry().GetAllInstances().Num(), BaseSources);
			}
		}
		TestTrue(TEXT("所有拒绝后全局状态与手牌费用零变更"), Snap == Snapshot(K));

		// 正向对照：显式 SuspendConfirmOnly 在测试构造下允许注册并正常挂起
		auto OkL = Listener(0, EHKAtomicMoment::H12, EHKFlowListenerAction::SuspendConfirmOnly, 1, EHKEffectTargetRule::Self, TEXT("SK_OK_CONFIRM"));
		OkL.Registration.bMandatory = false;
		OkL.bAskConfirm = true;
		uint64 OkId = 0ULL;
		TestTrue(TEXT("显式SuspendConfirmOnly允许注册"), K.TestOnly_AddListener(OkL, OkId, Err));
		TestTrue(TEXT("触发H12挂起确认"), K.TryPayHp(0, 1, TEXT("ConfirmProbe"), Err));
		TestEqual(TEXT("确实停在监听确认窗"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::WindowSkillConfirm);
		TestTrue(TEXT("确认通过"), K.SubmitDecision(Reply(K, true), Err));
		TestFalse(TEXT("结清"), K.HasOpenRequest());
	}
	return true;
}

#endif
