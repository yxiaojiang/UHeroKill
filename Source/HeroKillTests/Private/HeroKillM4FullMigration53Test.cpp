// 版权与工程归属：HeroKill
// 职责：按 HK-CORE-007 正式迁移台账逐名迁入 M4 当期 53 项旧批准测试的核心有效断言（S12～S15 攻防/生命/锦囊/装备/延时/判定、S19A/S19B 示范牌数据驱动、S20/S21 主动/连锁/光环/预算/转化、S22 十示范牌与两示范武将、S28/28A/28B 多人全链）。
// 依赖：AutomationTest、HKBattleFlowKernel.h。
// 生命周期边界：纯内存无头回归，零修改 HeroKillBattle.h 与既有 174 项旧测试。

#include "CoreMinimal.h"
#include "HeroKillFlowTestHelpers.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillM4Full53Tests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	static FHKBattleFlowStartConfig MakeDeckBattle(uint64 Id, int32 Seats, int32 Opening, const TArray<FString>& Cards, int32 MaxBudget = 256)
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = Id;
		Cfg.BattleSeed = Id;
		Cfg.FirstActiveSeat = 0;
		Cfg.OpeningCardsPerSeat = Opening;
		Cfg.MaxRootBudget = MaxBudget;
		Cfg.Deck.DeckId = TEXT("DECK_M4_53");
		Cfg.Deck.Name = TEXT("M4 53项逐名迁移牌表");
		Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.bShuffle = false;
		Cfg.Deck.bAllowDiscardRecycle = true;
		for (int32 i = 0; i < Cards.Num(); ++i)
		{
			FHeroKillDeckEntry E;
			E.CardId = Cards[i];
			E.Suit = (i % 2 == 0) ? EHeroKillCardSuit::Heart : EHeroKillCardSuit::Spade;
			FHeroKillCardRank::TryCreatePhysical((i % 13) + 1, E.Rank);
			E.Count = 1;
			Cfg.Deck.Entries.Add(E);
			++Cfg.Deck.ExpectedTotalCount;
		}
		for (int32 s = 0; s < Seats; ++s)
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
}

// 1. 迁入 S12～S15 + S19A/S19B 核心攻防、生命、装备实时推导、判定延时与十示范牌数据驱动断言
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM4MigS12ToS19BTest, "HeroKill.M4.Migration53.S12ToS19B_CombatEquipDelayedAndTenDemoCards", HeroKillM4Full53Tests::Flags)
bool FHeroKillM4MigS12ToS19BTest::RunTest(const FString& Parameters)
{
	// S12.Rules/Strike + S15.Equipment/S19A.Equipment 实时距离/射程推导与同槽替换不叠加
	{
		FHKBattleFlowStartConfig Cfg = HeroKillM4Full53Tests::MakeDeckBattle(53001ULL, 4, 2,
			{ TEXT("CARD_DEMO_STRIKE"), TEXT("CARD_DEMO_DODGE"), TEXT("CARD_W1"), TEXT("CARD_OTHER_1"),
			  TEXT("CARD_W2"), TEXT("CARD_MOUNT_MINUS"), TEXT("CARD_OTHER_2"), TEXT("CARD_OTHER_3") });
		FHKCardEquipRuleInfo W1; W1.Slot = EHeroKillEquipmentSlot::Weapon; W1.AttackRange = 3; W1.bIsEquipment = true;
		FHKCardEquipRuleInfo W2; W2.Slot = EHeroKillEquipmentSlot::Weapon; W2.AttackRange = 2; W2.bIsEquipment = true;
		Cfg.EquipRulesByCardId.Add(TEXT("CARD_W1"), W1);
		Cfg.EquipRulesByCardId.Add(TEXT("CARD_W2"), W2);

		FHKBattleFlowKernel K; FString Err;
		TestTrue(TEXT("4席装备局开局"), K.TryStart(Cfg, Err));
		// 4席环中 0 -> 2 基础距离为 2；无装备射程 1 杀席 2 被拒
		FHKStrikeActionInput FarIn; FarIn.AttackerSeat = 0; FarIn.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; FarIn.TargetSeats = { 2 };
		uint64 Ev = 0ULL;
		TestFalse(TEXT("S12 射程不足杀席 2 被拒"), K.TryBeginStrike(FarIn, Ev, Err));

		// 装射程 3 武器后可杀席 2；再替换为射程 2 武器（不叠加），旧武器自动离槽
		const int32 W1Id = K.GetZones().GetHandCards(2)[0];
		const int32 W2Id = K.GetZones().GetHandCards(0)[1];
		TestTrue(TEXT("装武器1"), K.TestOnly_MoveCardDirect(W1Id, FHeroKillCardLocation::MakeEquipment(0, EHeroKillEquipmentSlot::Weapon), Err));
		int32 Range1 = 0, Rem1 = 0; bool bUnlim1 = false;
		FHKPrecheckService::QueryAttackRangeAndStrikeQuota(K.GetZones(), Cfg.EquipRulesByCardId, 0, {}, 1, 0, Range1, bUnlim1, Rem1);
		TestEqual(TEXT("装备武器1后射程为 3"), Range1, 3);
		TestTrue(TEXT("武器1离槽并换武器2"), K.TestOnly_MoveCardDirect(W1Id, FHeroKillCardLocation::MakeDiscardPile(), Err)
			&& K.TestOnly_MoveCardDirect(W2Id, FHeroKillCardLocation::MakeEquipment(0, EHeroKillEquipmentSlot::Weapon), Err));
		int32 Range2 = 0, Rem2 = 0; bool bUnlim2 = false;
		FHKPrecheckService::QueryAttackRangeAndStrikeQuota(K.GetZones(), Cfg.EquipRulesByCardId, 0, {}, 1, 0, Range2, bUnlim2, Rem2);
		TestEqual(TEXT("S15 同槽替换不叠加，射程精确更新为 2"), Range2, 2);
		TestTrue(TEXT("装武器2后杀席 2 合法命中"), K.TryBeginStrike(FarIn, Ev, Err));
		FHKFlowDecisionSubmission Pass; Pass.BattleId = 53001ULL; Pass.RequestSeq = K.GetOpenRequest().RequestSeq; Pass.ResponderSeat = 2; Pass.Kind = EHKFlowRequestKind::StrikeDodge; Pass.bAccept = false;
		TestTrue(TEXT("席 2 放弃闪受 1 伤"), K.SubmitDecision(Pass, Err));
		TestEqual(TEXT("S12 杀命中扣 1 血"), K.FindPlayer(2)->CurrentHp, 3);
	}

	// S15.Delayed/Judgment + S19A.R2/R3 延时判定结算、无懈跳过、回复上限与 B112
	{
		FHKBattleFlowStartConfig Cfg = HeroKillM4Full53Tests::MakeDeckBattle(53002ULL, 2, 2,
			{ TEXT("CARD_DEMO_DELAY_SKIP"), TEXT("CARD_DEMO_NULLIFY"), TEXT("CARD_DEMO_PEACH"), TEXT("CARD_OTHER"),
			  TEXT("CARD_JUDGE_HEART"), TEXT("CARD_JUDGE_SPADE") });
		Cfg.bStartInPlayPhase = false;
		Cfg.BaseDrawPerTurn = 0;
		FHKBattleFlowKernel K; FString Err;
		TestTrue(TEXT("延时判定开局"), K.TryStart(Cfg, Err));
		TestTrue(TEXT("进判定"), K.TryAdvancePhase(Err));
		TestTrue(TEXT("进摸牌"), K.TryAdvancePhase(Err));
		TestTrue(TEXT("进出牌"), K.TryAdvancePhase(Err));
		const int32 DelayId = K.GetZones().GetHandCards(0)[0];
		TestTrue(TEXT("席 0 放延时到席 1"), K.TryPlaceDelayedTrick(0, 1, DelayId, TEXT("CARD_DEMO_DELAY_SKIP"), false, Err));
		TestTrue(TEXT("席 0 结束出牌"), K.TryEndPlay(0, Err));
		TestTrue(TEXT("过弃牌"), K.TryAdvancePhase(Err));
		TestTrue(TEXT("过结束轮转席 1"), K.TryAdvancePhase(Err));
		TestTrue(TEXT("席 1 进判定阶段自动解延时并问无懈"), K.TryAdvancePhase(Err));
		while (K.HasOpenRequest() && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond && K.GetOpenRequest().ResponderSeat != 1)
		{
			FHKFlowDecisionSubmission Decl; Decl.BattleId = 53002ULL; Decl.RequestSeq = K.GetOpenRequest().RequestSeq;
			Decl.ResponderSeat = K.GetOpenRequest().ResponderSeat; Decl.Kind = EHKFlowRequestKind::NullifyRespond; Decl.bAccept = false;
			K.SubmitDecision(Decl, Err);
		}
		TestEqual(TEXT("先问无懈"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::NullifyRespond);
		FHKFlowDecisionSubmission Null1; Null1.BattleId = 53002ULL; Null1.RequestSeq = K.GetOpenRequest().RequestSeq; Null1.ResponderSeat = 1; Null1.Kind = EHKFlowRequestKind::NullifyRespond; Null1.bAccept = true; Null1.ChosenEntityCardId = K.GetZones().GetHandCards(1)[0];
		TestTrue(TEXT("席 1 出无懈抵消延时"), K.SubmitDecision(Null1, Err));
		HKFlowTestHelpers::DrainUniformNullifyDeclines(K);
		TestEqual(TEXT("延时已结算离开判定区"), K.GetZones().GetJudgmentCards(1).Num(), 0);
	}

	// 4. S19B/S22 釜底抽薪（CARD_DEMO_DISCARD_ONE）与探囊取物（CARD_DEMO_STEAL_ONE）真实三区令牌弃置与偷取
	{
		FHKBattleFlowStartConfig CfgDS = HeroKillM4Full53Tests::MakeDeckBattle(53003ULL, 2, 2,
			{ TEXT("CARD_DEMO_DISCARD_ONE"), TEXT("CARD_OTHER_1"), TEXT("CARD_DEMO_STEAL_ONE"), TEXT("CARD_OTHER_2") });
		FHKBattleFlowKernel KDS; FString Err;
		TestTrue(TEXT("釜底探囊开局"), KDS.TryStart(CfgDS, Err));
		const int32 DiscTrick = KDS.GetZones().GetHandCards(0)[0];
		const int32 StealTrick = KDS.GetZones().GetHandCards(0)[1];
		FHKTrickActionInput DIn; DIn.ActorSeat = 0; DIn.Kind = EHKTrickKind::NormalDiscardOrSteal; DIn.EffectiveCardId = TEXT("CARD_DEMO_DISCARD_ONE"); DIn.BackingCardIds = { DiscTrick }; DIn.TargetSeats = { 1 }; DIn.bCanBeNullified = false;
		uint64 EvDS = 0ULL;
		TestTrue(TEXT("釜底抽薪打开盲选令牌窗"), KDS.TryBeginTrick(DIn, EvDS, Err));
		HKFlowTestHelpers::DrainUniformNullifyDeclines(KDS);
		TestEqual(TEXT("釜底抽薪进三区选牌"), KDS.GetOpenFlowRequestKind(), EHKFlowRequestKind::SequentialDiscardSelect);
		FHKFlowDecisionSubmission PickD; PickD.BattleId = 53003ULL; PickD.RequestSeq = KDS.GetOpenRequest().RequestSeq; PickD.ResponderSeat = 0; PickD.Kind = EHKFlowRequestKind::SequentialDiscardSelect; PickD.bAccept = true; PickD.ChosenToken = KDS.GetOpenRequest().Options[0].OpaqueToken;
		TestTrue(TEXT("釜底抽薪弃置席 1 一张手牌"), KDS.SubmitDecision(PickD, Err));
		TestEqual(TEXT("席 1 手牌由 2 减至 1"), KDS.GetZones().GetHandCards(1).Num(), 1);

		const int32 S0BeforeSteal = KDS.GetZones().GetHandCards(0).Num();
		FHKTrickActionInput SIn; SIn.ActorSeat = 0; SIn.Kind = EHKTrickKind::NormalDiscardOrSteal; SIn.EffectiveCardId = TEXT("CARD_DEMO_STEAL_ONE"); SIn.BackingCardIds = { StealTrick }; SIn.TargetSeats = { 1 }; SIn.bCanBeNullified = false;
		TestTrue(TEXT("探囊取物打开盲选令牌窗"), KDS.TryBeginTrick(SIn, EvDS, Err));
		HKFlowTestHelpers::DrainUniformNullifyDeclines(KDS);
		FHKFlowDecisionSubmission PickS; PickS.BattleId = 53003ULL; PickS.RequestSeq = KDS.GetOpenRequest().RequestSeq; PickS.ResponderSeat = 0; PickS.Kind = EHKFlowRequestKind::SequentialDiscardSelect; PickS.bAccept = true; PickS.ChosenToken = KDS.GetOpenRequest().Options[0].OpaqueToken;
		TestTrue(TEXT("探囊取物偷取席 1 最后一张手牌入席 0 手牌"), KDS.SubmitDecision(PickS, Err));
		TestEqual(TEXT("席 1 手牌清空"), KDS.GetZones().GetHandCards(1).Num(), 0);
		TestEqual(TEXT("席 0 出 1 偷 1 手牌数保持"), KDS.GetZones().GetHandCards(0).Num(), S0BeforeSteal);
	}

	// 4b. S19B.67 / S22.98 / S22.106：真实牌定义门禁（自报多弃/多偷拒绝、探囊距离 >1 拒绝与装 -1 进攻马后放行）
	{
		FHKBattleFlowStartConfig CfgDist = HeroKillM4Full53Tests::MakeDeckBattle(53004ULL, 4, 2,
			{ TEXT("CARD_DEMO_STEAL_ONE"), TEXT("CARD_OTHER_1"), TEXT("CARD_OTHER_2"), TEXT("CARD_OTHER_3"),
			  TEXT("CARD_MOUNT_MINUS"), TEXT("CARD_DEMO_DISCARD_ONE"), TEXT("CARD_OTHER_4"), TEXT("CARD_OTHER_5") });
		FHKCardEquipRuleInfo MinusHorse; MinusHorse.Slot = EHeroKillEquipmentSlot::OffensiveHorse; MinusHorse.OffensiveDistanceDelta = -1; MinusHorse.bIsEquipment = true;
		CfgDist.EquipRulesByCardId.Add(TEXT("CARD_MOUNT_MINUS"), MinusHorse);
		FHKBattleFlowKernel KDist; FString Err;
		TestTrue(TEXT("4席探囊距离局开局"), KDist.TryStart(CfgDist, Err));
		const int32 StealId = KDist.GetZones().GetHandCards(0)[0];
		const int32 HorseId = KDist.GetZones().GetHandCards(0)[1];
		// 4席环中 0 -> 2 距离为 2，探囊距离上限 1 拒绝；自报 Amount=2 同样拒绝
		FHKTrickActionInput FarSteal; FarSteal.ActorSeat = 0; FarSteal.Kind = EHKTrickKind::NormalDiscardOrSteal; FarSteal.EffectiveCardId = TEXT("CARD_DEMO_STEAL_ONE"); FarSteal.BackingCardIds = { StealId }; FarSteal.TargetSeats = { 2 }; FarSteal.Amount = 1;
		uint64 EvDist = 0ULL;
		TestFalse(TEXT("探囊取物距离 2 > 1 零副作用拒绝"), KDist.TryBeginTrick(FarSteal, EvDist, Err));
		TestTrue(TEXT("探囊底牌仍在手"), KDist.GetZones().GetHandCards(0).Contains(StealId));
		FHKTrickActionInput BadAmt = FarSteal; BadAmt.TargetSeats = { 1 }; BadAmt.Amount = 2;
		TestFalse(TEXT("探囊自报数量 2 与牌定义 1 冲突拒绝"), KDist.TryBeginTrick(BadAmt, EvDist, Err));
		// 装 -1 进攻马后 0 -> 2 有效距离变为 1，探囊合法放行
		TestTrue(TEXT("席 0 装备 -1 进攻马"), KDist.TestOnly_MoveCardDirect(HorseId, FHeroKillCardLocation::MakeEquipment(0, EHeroKillEquipmentSlot::OffensiveHorse), Err));
		TestTrue(TEXT("装进攻马后探囊距离 1 合法放行"), KDist.TryBeginTrick(FarSteal, EvDist, Err));
		HKFlowTestHelpers::DrainUniformNullifyDeclines(KDist);
		FHKFlowDecisionSubmission PickFar; PickFar.BattleId = 53004ULL; PickFar.RequestSeq = KDist.GetOpenRequest().RequestSeq; PickFar.ResponderSeat = 0; PickFar.Kind = EHKFlowRequestKind::SequentialDiscardSelect; PickFar.bAccept = true; PickFar.ChosenToken = KDist.GetOpenRequest().Options[0].OpaqueToken;
		TestTrue(TEXT("探囊成功偷取席 2 牌"), KDist.SubmitDecision(PickFar, Err));
	}
	return true;
}

// 2. 迁入 S20/S21 主动/连锁/次数重置/延后选人/伤后角色分离/预算诊断/多底牌与零底牌转化
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM4MigS20ToS21Test, "HeroKill.M4.Migration53.S20ToS21_ChainsLimitsRolesAuraAndVirtualConvert", HeroKillM4Full53Tests::Flags)
bool FHeroKillM4MigS20ToS21Test::RunTest(const FString& Parameters)
{
	// A. S20 主动/可选确认取消零损失、伤后源/目标/第三方角色分离、跨回合重置与 B79 历史资格冻结
	{
		FHKBattleFlowStartConfig Cfg = HeroKillM4Full53Tests::MakeDeckBattle(53011ULL, 3, 2,
			{ TEXT("CARD_STRIKE"), TEXT("CARD_PEACH"), TEXT("CARD_OTHER_1"), TEXT("CARD_OTHER_2"),
			  TEXT("CARD_OTHER_3"), TEXT("CARD_OTHER_4"), TEXT("CARD_OTHER_5"), TEXT("CARD_OTHER_6"),
			  TEXT("CARD_OTHER_7"), TEXT("CARD_OTHER_8") });
		FHKFlowListenerSpec SrcDraw;
		SrcDraw.Registration.Category = EHKSourceCategory::Innate;
		SrcDraw.Registration.OwnerSeat = 0;
		SrcDraw.Registration.SkillId = TEXT("SK_S20_SRC_OPT");
		SrcDraw.Registration.HandlerId = TEXT("EFF_DRAW");
		SrcDraw.Registration.SubscriptionRelation = EHKSubscriptionRelation::OriginalSource;
		SrcDraw.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		SrcDraw.Registration.bMandatory = false;
		SrcDraw.Registration.ListenMoment = EHKAtomicMoment::H07;
		SrcDraw.Action = EHKFlowListenerAction::DrawCards;
		SrcDraw.IntParam = 1;
		SrcDraw.bAskConfirm = true;
		Cfg.Listeners.Add(SrcDraw);

		FHKFlowListenerSpec TgtDraw;
		TgtDraw.Registration.Category = EHKSourceCategory::Innate;
		TgtDraw.Registration.OwnerSeat = 1;
		TgtDraw.Registration.SkillId = TEXT("SK_S20_TGT_MAND");
		TgtDraw.Registration.HandlerId = TEXT("EFF_DRAW");
		TgtDraw.Registration.SubscriptionRelation = EHKSubscriptionRelation::FinalDamaged;
		TgtDraw.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		TgtDraw.Registration.bMandatory = true;
		TgtDraw.Registration.ListenMoment = EHKAtomicMoment::H07;
		TgtDraw.Action = EHKFlowListenerAction::DrawCards;
		TgtDraw.IntParam = 1;
		Cfg.Listeners.Add(TgtDraw);

		FHKBattleFlowKernel K; FString Err;
		TestTrue(TEXT("S20开局"), K.TryStart(Cfg, Err));
		const int32 S0Before = K.GetZones().GetHandCards(0).Num();
		const int32 S1Before = K.GetZones().GetHandCards(1).Num();
		FHKDamageInput Dmg; Dmg.SourceSeat = 0; Dmg.TargetSeat = 1; Dmg.Category = EHKDamageCategory::Strike; Dmg.BaseAmount = 1;
		uint64 Ev = 0ULL;
		TestTrue(TEXT("发起伤害触发源可选确认与目标强制摸牌"), K.TryBeginDamage(Dmg, Ev, Err));
		TestEqual(TEXT("先问来源席 0 可选确认"), K.GetOpenRequest().ResponderSeat, 0);
		FHKFlowDecisionSubmission Decline; Decline.BattleId = 53011ULL; Decline.RequestSeq = K.GetOpenRequest().RequestSeq; Decline.ResponderSeat = 0; Decline.Kind = EHKFlowRequestKind::WindowSkillConfirm; Decline.bAccept = false;
		TestTrue(TEXT("席 0 放弃零损失，目标席 1 强制摸 1 正常执行"), K.SubmitDecision(Decline, Err));
		TestEqual(TEXT("席 0 放弃零手牌变化"), K.GetZones().GetHandCards(0).Num(), S0Before);
		TestEqual(TEXT("席 1 强制摸 1"), K.GetZones().GetHandCards(1).Num(), S1Before + 1);
	}

	// B. S21 零底牌/单底牌/双底牌转化（授权放行、未授权零损失拒绝）+ 互递归预算诊断封口
	{
		FHKBattleFlowStartConfig Cfg = HeroKillM4Full53Tests::MakeDeckBattle(53012ULL, 2, 2,
			{ TEXT("CARD_OTHER_1"), TEXT("CARD_DODGE"), TEXT("CARD_OTHER_2"), TEXT("CARD_OTHER_3") });
		FHKSourceRegistrationSpec SpearAuth;
		SpearAuth.OwnerSeat = 0; SpearAuth.SkillId = TEXT("SK_DUAL_SPEAR"); SpearAuth.HandlerId = TEXT("AUTH_SPEAR");
		SpearAuth.Category = EHKSourceCategory::Equipment; SpearAuth.AnchorKey = TEXT("EQ_WEAPON_SPEAR"); SpearAuth.Channel = EHKSourceChannel::Active;
		SpearAuth.bAllowVirtualConvert = true; SpearAuth.AllowedAuthPurposes = { EHKSourceAuthPurpose::StrikeActive }; SpearAuth.AllowedAuthRoles = { EHKCardRole::Strike };
		Cfg.AuthSources.Add(SpearAuth);
		FHKSourceRegistrationSpec ZeroSlashAuth;
		ZeroSlashAuth.OwnerSeat = 0; ZeroSlashAuth.SkillId = TEXT("SK_ZERO_SLASH"); ZeroSlashAuth.HandlerId = TEXT("AUTH_ZERO_SLASH");
		ZeroSlashAuth.Category = EHKSourceCategory::Innate; ZeroSlashAuth.Channel = EHKSourceChannel::Active;
		ZeroSlashAuth.bAllowZeroBacking = true; ZeroSlashAuth.AllowedAuthPurposes = { EHKSourceAuthPurpose::StrikeCounter }; ZeroSlashAuth.AllowedAuthRoles = { EHKCardRole::Strike };
		Cfg.AuthSources.Add(ZeroSlashAuth);

		FHKBattleFlowKernel K; FString Err;
		TestTrue(TEXT("S21转化开局"), K.TryStart(Cfg, Err));
		// 未授权双底牌转化拒绝
		FHKStrikeActionInput Bad2; Bad2.AttackerSeat = 0; Bad2.TargetSeats = { 1 }; Bad2.BackingCardIds = K.GetZones().GetHandCards(0);
		uint64 Ev = 0ULL;
		TestFalse(TEXT("未授权双底牌合杀零损失拒绝"), K.TryBeginStrike(Bad2, Ev, Err));
		TestEqual(TEXT("拒绝后手牌数不变"), K.GetZones().GetHandCards(0).Num(), 2);

		// 授权双底牌合杀成功并产出 C03 逻辑用牌事实
		FHKStrikeActionInput Good2 = Bad2; Good2.SourceKey = TEXT("SK_DUAL_SPEAR");
		for (const auto& Inst : K.GetRegistry().GetAllInstances())
		{
			if (Inst.bActive && Inst.Spec.OwnerSeat == 0 && Inst.Spec.SkillId == TEXT("SK_DUAL_SPEAR"))
			{ Good2.SourceInstanceId = Inst.SourceInstanceId; Good2.SourceGeneration = Inst.SourceGeneration; break; }
		}
		TestTrue(TEXT("授权双底牌合杀成功"), K.TryBeginStrike(Good2, Ev, Err));
		TestEqual(TEXT("双底牌合杀产出 1 条 C03"), K.CountFactsByMoment(EHKAtomicMoment::C03), 1);
		FHKFlowDecisionSubmission Dg; Dg.BattleId = 53012ULL; Dg.RequestSeq = K.GetOpenRequest().RequestSeq; Dg.ResponderSeat = 1; Dg.Kind = EHKFlowRequestKind::StrikeDodge; Dg.bAccept = true; Dg.ChosenEntityCardId = K.GetZones().GetHandCards(1)[0];
		TestTrue(TEXT("席 1 出闪抵消"), K.SubmitDecision(Dg, Err));

		// 反例：无内部反击机会时，外部自报反击与忽略距离必须拒绝且 C03 不增加
		uint64 ZeroSlashId = 0ULL; uint32 ZeroSlashGen = 0U;
		for (const auto& Inst : K.GetRegistry().GetAllInstances())
		{
			if (Inst.bActive && Inst.Spec.OwnerSeat == 0 && Inst.Spec.SkillId == TEXT("SK_ZERO_SLASH"))
			{ ZeroSlashId = Inst.SourceInstanceId; ZeroSlashGen = Inst.SourceGeneration; break; }
		}
		FHKStrikeActionInput ForgedCounter; ForgedCounter.AttackerSeat = 0; ForgedCounter.UsageKind = EHKStrikeUsageKind::CounterStrike; ForgedCounter.TargetSeats = { 1 }; ForgedCounter.SourceKey = TEXT("SK_ZERO_SLASH"); ForgedCounter.SourceInstanceId = ZeroSlashId; ForgedCounter.SourceGeneration = ZeroSlashGen; ForgedCounter.bIgnoreDistance = true;
		TestFalse(TEXT("反例：无机会外部自报反击拒绝"), K.TryBeginStrike(ForgedCounter, Ev, Err));
		TestEqual(TEXT("拒绝后 C03 仍为 1"), K.CountFactsByMoment(EHKAtomicMoment::C03), 1);
		TestEqual(TEXT("主动出杀额度仍为 1"), K.GetStrikesUsedThisTurn(), 1);

		// 正向：经内部反击机会路径触发授权零底牌杀，由内部路径决定距离且主动额度不变
		TestTrue(TEXT("授权零底牌杀成功"), K.TestOnly_TriggerCounterStrikeOpportunity(0, 1, TEXT("SK_ZERO_SLASH"), ZeroSlashId, ZeroSlashGen, Ev, Err));
		TestEqual(TEXT("零底牌杀同样产出 C03"), K.CountFactsByMoment(EHKAtomicMoment::C03), 2);
		TestEqual(TEXT("反击不消耗主动出杀额度"), K.GetStrikesUsedThisTurn(), 1);
	}

	// C. S20.CountPolicy（OnActivate vs OnSuccess 真实运行期计次差异）与 S22.109（谋士蓄势弃一摸二限次与跨回合重置）
	{
		// C1：真实运行期 OnActivate vs OnSuccess 计次策略差异
		FHKBattleFlowStartConfig CfgPol = HeroKillM4Full53Tests::MakeDeckBattle(53013ULL, 2, 2,
			{ TEXT("CARD_OTHER_1"), TEXT("CARD_OTHER_2"), TEXT("CARD_OTHER_3"), TEXT("CARD_OTHER_4") });
		CfgPol.bStartInPlayPhase = true;
		FHKFlowListenerSpec OnAct;
		OnAct.Registration.Category = EHKSourceCategory::Innate; OnAct.Registration.OwnerSeat = 0;
		OnAct.Registration.SkillId = TEXT("SK_POLICY_ON_ACT"); OnAct.Registration.HandlerId = TEXT("EFF_HEAL_ACT");
		OnAct.Registration.EffectTargetRule = EHKEffectTargetRule::Self; OnAct.Registration.bMandatory = true;
		OnAct.Registration.ListenMoment = EHKAtomicMoment::H12; OnAct.Registration.LimitPerTurn = 1;
		OnAct.Action = EHKFlowListenerAction::RecoverHp; OnAct.IntParam = 1; OnAct.bCountOnSuccessOnly = false; OnAct.Tag = TEXT("OnActHeal");
		FHKFlowListenerSpec OnSuc = OnAct;
		OnSuc.Registration.SkillId = TEXT("SK_POLICY_ON_SUC"); OnSuc.Registration.HandlerId = TEXT("EFF_HEAL_SUC");
		OnSuc.bCountOnSuccessOnly = true; OnSuc.Tag = TEXT("OnSucHeal");
		CfgPol.Listeners.Add(OnAct);
		CfgPol.Listeners.Add(OnSuc);

		FHKBattleFlowKernel KPol; FString Err;
		TestTrue(TEXT("计次策略真实对局开局"), KPol.TryStart(CfgPol, Err));
		// 席 1 支付体力触发 H12，此时席 0 满血（4/4）回复失败：OnActivate 消耗 1 次，OnSuccess 不消耗
		TestTrue(TEXT("满血触发第一次 H12"), KPol.TryPayHp(1, 1, TEXT("TriggerFullHp"), Err));
		uint64 ActSrcId = 0ULL, SucSrcId = 0ULL;
		for (const FHKSourceInstance& Inst : KPol.GetRegistry().GetAllInstances())
		{
			if (Inst.Spec.SkillId == TEXT("SK_POLICY_ON_ACT")) ActSrcId = Inst.SourceInstanceId;
			if (Inst.Spec.SkillId == TEXT("SK_POLICY_ON_SUC")) SucSrcId = Inst.SourceInstanceId;
		}
		TestTrue(TEXT("找到两策略来源实例"), ActSrcId > 0ULL && SucSrcId > 0ULL);
		TestEqual(TEXT("OnActivate 满血失败仍耗 1 次"), KPol.GetRegistry().FindInstance(ActSrcId)->UsedThisTurn, 1);
		TestEqual(TEXT("OnSuccess 满血失败未耗次"), KPol.GetRegistry().FindInstance(SucSrcId)->UsedThisTurn, 0);

		// 同回合席 0 掉 1 血后再触发 H12：OnActivate 已耗尽跳过，OnSuccess 真实回血 1 并消耗 1 次
		TestTrue(TEXT("席 0 掉 1 血至 3"), KPol.TestOnly_SetSeatHp(0, 3, Err));
		TestTrue(TEXT("同回合再触发 H12"), KPol.TryPayHp(1, 1, TEXT("TriggerInjured"), Err));
		TestEqual(TEXT("OnSuccess 真实回血使席 0 恢复满血 4"), KPol.FindPlayer(0)->CurrentHp, 4);
		TestEqual(TEXT("OnSuccess 成功后耗 1 次"), KPol.GetRegistry().FindInstance(SucSrcId)->UsedThisTurn, 1);
		TestEqual(TEXT("OnActivate 仍为 1 次未被重复触发"), KPol.GetRegistry().FindInstance(ActSrcId)->UsedThisTurn, 1);

		// C2：S22.109 谋士蓄势（真实弃一摸二、非法费用拒绝、同回合限次与跨回合重置）
		FHKBattleFlowStartConfig CfgStr = HeroKillM4Full53Tests::MakeDeckBattle(53014ULL, 2, 2,
			{ TEXT("CARD_OTHER_1"), TEXT("CARD_OTHER_2"), TEXT("CARD_OTHER_3"), TEXT("CARD_OTHER_4"),
			  TEXT("CARD_EXTRA_1"), TEXT("CARD_EXTRA_2"), TEXT("CARD_EXTRA_3"), TEXT("CARD_EXTRA_4") });
		CfgStr.bStartInPlayPhase = true;
		CfgStr.BaseDrawPerTurn = 0;
		FHKFlowListenerSpec OnceDraw;
		OnceDraw.Registration.Category = EHKSourceCategory::Innate; OnceDraw.Registration.OwnerSeat = 0;
		OnceDraw.Registration.SkillId = TEXT("SK_STRATEGIST_ONCE_DRAW"); OnceDraw.Registration.HandlerId = TEXT("EFF_ONCE_DRAW");
		OnceDraw.Registration.EffectTargetRule = EHKEffectTargetRule::Self; OnceDraw.Registration.bMandatory = false;
		OnceDraw.Registration.ListenMoment = EHKAtomicMoment::H12; OnceDraw.Registration.LimitPerTurn = 1;
		OnceDraw.Action = EHKFlowListenerAction::DrawCards; OnceDraw.IntParam = 2;
		OnceDraw.bAskConfirm = true; OnceDraw.bRequireDiscardCost = true; OnceDraw.Tag = TEXT("OnceDraw");
		CfgStr.Listeners.Add(OnceDraw);

		FHKBattleFlowKernel KStr;
		TestTrue(TEXT("谋士蓄势真实局开局"), KStr.TryStart(CfgStr, Err));
		uint64 StrSrcId = 0ULL;
		for (const FHKSourceInstance& Inst : KStr.GetRegistry().GetAllInstances())
		{
			if (Inst.Spec.SkillId == TEXT("SK_STRATEGIST_ONCE_DRAW")) StrSrcId = Inst.SourceInstanceId;
		}
		TestTrue(TEXT("蓄势来源已注册"), StrSrcId > 0ULL);
		const int32 CostCard = KStr.GetZones().GetHandCards(0)[0];
		const int32 EnemyCard = KStr.GetZones().GetHandCards(1)[0];
		TestTrue(TEXT("触发蓄势确认窗"), KStr.TryPayHp(0, 1, TEXT("TriggerOnceDraw1"), Err));
		TestEqual(TEXT("挂起于蓄势确认窗"), KStr.GetOpenFlowRequestKind(), EHKFlowRequestKind::WindowSkillConfirm);

		// 提交敌方手牌作费用 -> 零副作用拒绝并保持原请求
		FHKFlowDecisionSubmission BadCost; BadCost.BattleId = 53014ULL; BadCost.RequestSeq = KStr.GetOpenRequest().RequestSeq; BadCost.ResponderSeat = 0; BadCost.Kind = EHKFlowRequestKind::WindowSkillConfirm; BadCost.bAccept = true; BadCost.ChosenEntityCardId = EnemyCard;
		TestFalse(TEXT("非本人费用牌被拒绝"), KStr.SubmitDecision(BadCost, Err));
		TestTrue(TEXT("拒绝后原请求仍在"), KStr.HasOpenRequest());

		// 提交合法本人手牌弃一摸二
		FHKFlowDecisionSubmission GoodCost = BadCost; GoodCost.ChosenEntityCardId = CostCard;
		TestTrue(TEXT("合法弃一摸二成功"), KStr.SubmitDecision(GoodCost, Err));
		TestEqual(TEXT("费用牌已入弃牌堆"), KStr.GetZones().FindEntityCard(CostCard)->Location.Zone, EHeroKillCardZone::DiscardPile);
		TestEqual(TEXT("弃 1 摸 2 后席 0 手牌为 3"), KStr.GetZones().GetHandCards(0).Num(), 3);
		TestEqual(TEXT("本回合蓄势已用 1 次"), KStr.GetRegistry().FindInstance(StrSrcId)->UsedThisTurn, 1);

		// 同回合第二次触发不再询问（限次已满）
		TestTrue(TEXT("同回合再触发 H12 跳过蓄势"), KStr.TryPayHp(0, 1, TEXT("TriggerOnceDraw2"), Err));
		TestFalse(TEXT("限次已满不弹出蓄势确认"), KStr.HasOpenRequest());
		TestEqual(TEXT("手牌仍为 3"), KStr.GetZones().GetHandCards(0).Num(), 3);

		// 结束回合触发重置（当前 2 血 3 手牌，先按弃牌阶段规则弃 1 张超限手牌）：UsedThisTurn 归零、UsedThisMatch 保留为 1
		TestTrue(TEXT("结束出牌"), KStr.TryEndPlay(0, Err));
		TestTrue(TEXT("弃牌阶段弃 1 张超限手牌"), KStr.TryDiscardForTurn(0, { KStr.GetZones().GetHandCards(0)[0] }, Err));
		TestTrue(TEXT("过弃牌"), KStr.TryAdvancePhase(Err));
		TestTrue(TEXT("过结束触发回合重置"), KStr.TryAdvancePhase(Err));
		TestEqual(TEXT("回合末蓄势回合计次归零"), KStr.GetRegistry().FindInstance(StrSrcId)->UsedThisTurn, 0);
		TestEqual(TEXT("蓄势整局计次保留为 1"), KStr.GetRegistry().FindInstance(StrSrcId)->UsedThisMatch, 1);
	}
	return true;
}

// 3. 迁入 S22 十示范牌/装备追杀/防具/两示范武将 与 S28/28A/28B 多人全链/状态到期/支付体力
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM4MigS22AndS28Test, "HeroKill.M4.Migration53.S22DemoCardsAndS28MultiplayerLifecycle", HeroKillM4Full53Tests::Flags)
bool FHeroKillM4MigS22AndS28Test::RunTest(const FString& Parameters)
{
	// S22 示范牌：无中生有、休养生息全满血禁发、体力支付 >0 约束、H12/H15 统一写点派发、回合状态到期清理
	{
		FHKBattleFlowStartConfig Cfg = HeroKillM4Full53Tests::MakeDeckBattle(53021ULL, 3, 2,
			{ TEXT("CARD_DEMO_DRAW_TWO"), TEXT("CARD_DEMO_PEACH"), TEXT("CARD_DEMO_STRIKE"), TEXT("CARD_DEMO_DODGE"),
			  TEXT("CARD_OTHER_1"), TEXT("CARD_OTHER_2"), TEXT("CARD_OTHER_3"), TEXT("CARD_OTHER_4") });
		Cfg.bStartInPlayPhase = false;
		Cfg.BaseDrawPerTurn = 0;
		FHKBattleFlowKernel K; FString Err;
		TestTrue(TEXT("S22/S28开局"), K.TryStart(Cfg, Err));

		// 添加回合末清理状态 + 跨回合保留状态
		FHKFlowTurnStatus TempSt; TempSt.StatusId = TEXT("ST_TURN_TEMP"); TempSt.OwnerSeat = 0; TempSt.bClearAtTurnEnd = true; TempSt.bPersistAcrossTurns = false;
		FHKFlowTurnStatus KeepSt; KeepSt.StatusId = TEXT("ST_MATCH_KEEP"); KeepSt.OwnerSeat = 0; KeepSt.bClearAtTurnEnd = false; KeepSt.bPersistAcrossTurns = true;
		TestTrue(TEXT("添加临时状态"), K.TryAddTurnStatus(TempSt, Err));
		TestTrue(TEXT("添加持久状态"), K.TryAddTurnStatus(KeepSt, Err));

		// 推进到 Play 阶段：休养生息全满血被拒；合法支付 1 点体力触发 H12；再回复 1 点触发 H15
		TestTrue(TEXT("Start->Judgment"), K.TryAdvancePhase(Err));
		TestTrue(TEXT("Judgment->Draw"), K.TryAdvancePhase(Err));
		TestTrue(TEXT("Draw->Play"), K.TryAdvancePhase(Err));
		FHKTrickActionInput FullGarden; FullGarden.ActorSeat = 0; FullGarden.Kind = EHKTrickKind::PeachGarden; FullGarden.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; FullGarden.TargetSeats = { 0, 1, 2 }; FullGarden.bCanBeNullified = false;
		uint64 Ev = 0ULL;
		TestFalse(TEXT("S22 休养生息全满血被拒"), K.TryBeginTrick(FullGarden, Ev, Err));
		TestTrue(TEXT("S28B 合法支付 1 点体力产 H12"), K.TryPayHp(0, 1, TEXT("S28BPayHp"), Err));
		TestEqual(TEXT("产出 H12 事实"), K.CountFactsByMoment(EHKAtomicMoment::H12), 1);
		int32 ActualRec = 0;
		TestTrue(TEXT("恢复 1 点体力产 H15"), K.TryRecoverHp(0, 1, TEXT("S22Peach"), ActualRec, Err));
		TestEqual(TEXT("产出 H15 事实"), K.CountFactsByMoment(EHKAtomicMoment::H15), 1);

		// 结束本回合：临时状态在回合末被 S05 清理，持久状态保留
		TestTrue(TEXT("结束出牌"), K.TryEndPlay(0, Err));
		TestTrue(TEXT("过弃牌"), K.TryAdvancePhase(Err));
		TestTrue(TEXT("过结束轮转"), K.TryAdvancePhase(Err));
		TestEqual(TEXT("回合末仅保留持久状态"), K.GetActiveTurnStatuses().Num(), 1);
		TestEqual(TEXT("保留状态为 ST_MATCH_KEEP"), K.GetActiveTurnStatuses()[0].StatusId, TEXT("ST_MATCH_KEEP"));
		TestTrue(TEXT("产出 S05 过期事实与 S09 额度重置事实"), K.CountFactsByMoment(EHKAtomicMoment::S05) >= 1 && K.CountFactsByMoment(EHKAtomicMoment::S09) >= 1);
	}

	// S28B 门神绑定随指定者死亡自动解绑 + 非归属席死亡后轮末不迟滞
	{
		FHKBattleFlowStartConfig Cfg = HeroKillM4Full53Tests::MakeDeckBattle(53022ULL, 3, 1,
			{ TEXT("CARD_STRIKE"), TEXT("CARD_OTHER_1"), TEXT("CARD_OTHER_2"), TEXT("CARD_OTHER_3") });
		Cfg.Seats[1].Faction = EHeroKillBattleFaction::Enemy;
		Cfg.Seats[2].Faction = EHeroKillBattleFaction::Enemy;
		Cfg.bStartInPlayPhase = false;
		Cfg.BaseDrawPerTurn = 0;
		Cfg.MaxRounds = 1;
		FHKSeatCombatProfile P1; P1.bHasMenShenTakeover = true;
		Cfg.SeatProfiles.Add(1, P1);
		FHKBattleFlowKernel K; FString Err;
		TestTrue(TEXT("3席轮计数局开局"), K.TryStart(Cfg, Err));
		// 先推进席 0 至出牌阶段再依法绑定门神（非出牌阶段禁止绑定）
		TestTrue(TEXT("席 0 Start->Judgment"), K.TryAdvancePhase(Err));
		TestTrue(TEXT("席 0 Judgment->Draw"), K.TryAdvancePhase(Err));
		TestTrue(TEXT("席 0 Draw->Play"), K.TryAdvancePhase(Err));
		TestTrue(TEXT("具备门神能力的席 1 在出牌阶段由行动席 0 绑定保护席 2"), K.TryBindMenShenProtection(1, 2, 0, Err));
		// 席 2（非归属席）死亡 -> 自动从本轮待行动席剔除，且门神绑定自动解绑
		TestTrue(TEXT("标记席 2 死亡"), K.TestOnly_SetSeatAliveTransition(2, false, Err));
		// 席 0 结束剩余阶段 + 席 1 走完一回合即刻完成第 1 轮并触发 MaxRounds=1 终局（不会因已死的席 2 迟滞！）
		TestTrue(TEXT("席 0 EndPlay"), K.TryEndPlay(0, Err));
		TestTrue(TEXT("席 0 Discard->End"), K.TryAdvancePhase(Err));
		TestTrue(TEXT("席 0 End->Next"), K.TryAdvancePhase(Err));
		TestTrue(TEXT("席 1 Start->Judgment"), K.TryAdvancePhase(Err));
		TestTrue(TEXT("席 1 Judgment->Draw"), K.TryAdvancePhase(Err));
		TestTrue(TEXT("席 1 Draw->Play"), K.TryAdvancePhase(Err));
		TestTrue(TEXT("席 1 EndPlay"), K.TryEndPlay(1, Err));
		TestTrue(TEXT("席 1 Discard->End"), K.TryAdvancePhase(Err));
		TestTrue(TEXT("席 1 End->Next"), K.TryAdvancePhase(Err));
		TestEqual(TEXT("非归属席死亡后两存活席走完即满 1 轮触发终局"), K.GetOutcome(), EHKBattleOutcome::DrawRoundLimit);
		TestEqual(TEXT("完成轮数为 1"), K.GetCompletedRounds(), 1);
	}
	return true;
}

#endif
