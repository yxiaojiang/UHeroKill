// 版权与工程归属：HeroKill
// 职责：Step 21 高级技能 5 项（光环禁用恢复、互递归预算诊断、父子链恢复防重入、同名策略 Reject/Merge/Independent、零/单/多底牌虚拟转化）等价切流至 FHKBattleFlowKernel + FHKSourceRegistry。
// 依赖：AutomationTest、Kernel/HKBattleFlowKernel.h、Kernel/HKSourceRegistry.h、HeroKillLoadoutParityFixture.h。
// 生命周期边界：纯内存无头回归，原名与有效断言全量保留。

#include "CoreMinimal.h"
#include "HeroKillLoadoutParityFixture.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Kernel/HKSourceRegistry.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillS21AdvTests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	static FHKBattleFlowStartConfig MakeConfig(uint64 Id, int32 MaxBudget = 256)
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = Id; Cfg.BattleSeed = Id; Cfg.FirstActiveSeat = 0;
		Cfg.OpeningCardsPerSeat = 3; Cfg.MaxRootBudget = MaxBudget; Cfg.bStartInPlayPhase = true;
		Cfg.Deck.DeckId = TEXT("DECK_S21A"); Cfg.Deck.Name = TEXT("S21 高级技能牌表"); Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.bShuffle = false; Cfg.Deck.bAllowDiscardRecycle = true;
		for (int32 i = 0; i < 16; ++i)
		{
			FHeroKillDeckEntry E; E.CardId = TEXT("CARD_OTHER");
			E.Suit = (i % 2 == 0) ? EHeroKillCardSuit::Heart : EHeroKillCardSuit::Spade;
			FHeroKillCardRank::TryCreatePhysical(7, E.Rank);
			E.Count = 1; Cfg.Deck.Entries.Add(E); ++Cfg.Deck.ExpectedTotalCount;
		}
		for (int32 s = 0; s < 2; ++s)
		{
			FHKSeatStartConfig Seat; Seat.Seat = s; Seat.Faction = (s == 0) ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
			Seat.bIsHuman = (s == 0); Seat.MaxHp = 4; Seat.InitialHp = 4; Cfg.Seats.Add(Seat);
		}
		return Cfg;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS21AuraTest, "HeroKill.S21.Aura.DisableRemovesAndReenableRestoresOnce", HeroKillS21AdvTests::Flags)
bool FHeroKillS21AuraTest::RunTest(const FString& Parameters)
{
	// 1. 多令牌封锁与一次性恢复
	FHKSourceRegistry Reg; FString Err;
	FHKSourceRegistrationSpec Spec;
	Spec.OwnerSeat = 0; Spec.SkillId = TEXT("SK_AURA"); Spec.HandlerId = TEXT("EFF_AURA"); Spec.ListenMoment = EHKAtomicMoment::H08;
	uint64 SId = 0ULL; uint32 Gen = 0U;
	TestTrue(TEXT("注册光环来源"), Reg.TryRegisterSource(Spec, 1ULL, SId, Gen, Err));
	bool bCh = false, bRes = false;
	TestTrue(TEXT("添加禁用令牌 A"), Reg.TryAddDisableToken(SId, TEXT("TokA"), bCh, Err) && bCh);
	TestTrue(TEXT("重复禁用不新增记录"), Reg.TryAddDisableToken(SId, TEXT("TokA"), bCh, Err) && !bCh);
	TestTrue(TEXT("添加禁用令牌 B"), Reg.TryAddDisableToken(SId, TEXT("TokB"), bCh, Err) && !bCh);
	TestTrue(TEXT("移除 A 仍被 B 封锁"), Reg.TryRemoveDisableToken(SId, TEXT("TokA"), bRes, Err) && !bRes);
	TestTrue(TEXT("移除 B 一次性恢复生效"), Reg.TryRemoveDisableToken(SId, TEXT("TokB"), bRes, Err) && bRes);

	const auto& Life = Reg.GetLifecycleLog();
	if (!TestEqual(TEXT("注册、禁用、恢复各一次"), Life.Num(), 3)) return false;
	TestEqual(TEXT("来源生效"), Life[0].Moment, EHKAtomicMoment::S01);
	for (const auto& Record : Life)
	{
		TestTrue(TEXT("实例世代及持有者一致"), Record.SourceInstanceId == SId && Record.SourceGeneration == Gen && Record.OwnerSeat == 0);
	}
	TestTrue(TEXT("只记实际禁用与恢复"), Life[1].Moment == EHKAtomicMoment::S03 && Life[1].Detail == TEXT("Disabled:TokA")
		&& Life[2].Moment == EHKAtomicMoment::S03 && Life[2].Detail == TEXT("Restored:TokB"));

	// 2. 实局禁用令牌压制触发监听，移除后立即恢复触发（含装备攻防距离实时派生）
	FHKBattleFlowStartConfig Cfg = HeroKillS21AdvTests::MakeConfig(2101ULL);
	FHKFlowListenerSpec DrawL; DrawL.Registration.Category = EHKSourceCategory::Innate; DrawL.Registration.OwnerSeat = 0;
	DrawL.Registration.SkillId = TEXT("SK_AURA_RUN"); DrawL.Registration.HandlerId = TEXT("EFF_DRAW_CARDS");
	DrawL.Registration.SubscriptionRelation = EHKSubscriptionRelation::OriginalSource; DrawL.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
	DrawL.Registration.ListenMoment = EHKAtomicMoment::H08; DrawL.Registration.bMandatory = true;
	DrawL.Action = EHKFlowListenerAction::DrawCards; DrawL.IntParam = 1;
	Cfg.Listeners.Add(DrawL);
	FHKBattleFlowKernel K;
	if (!TestTrue(TEXT("实局开局"), K.TryStart(Cfg, Err))) return false;
	const uint64 RunId = K.GetRegistry().GetAllInstances()[0].SourceInstanceId;
	TestTrue(TEXT("施加禁用令牌"), K.TryDisableSourceByToken(RunId, TEXT("T_DIS"), Err));
	const int32 H0 = K.GetZones().GetHandCards(0).Num();
	FHKDamageInput Dmg; Dmg.SourceSeat = 0; Dmg.TargetSeat = 1; Dmg.BaseAmount = 1; Dmg.Category = EHKDamageCategory::Strike;
	uint64 Ev = 0ULL;
	TestTrue(TEXT("禁用期造成伤害不触发"), K.TryBeginDamage(Dmg, Ev, Err));
	TestEqual(TEXT("禁用期手牌不变"), K.GetZones().GetHandCards(0).Num(), H0);
	TestTrue(TEXT("移除禁用令牌恢复生效"), K.TryEnableSourceByToken(RunId, TEXT("T_DIS"), Err));
	TestTrue(TEXT("恢复后再造成伤害正常摸 1"), K.TryBeginDamage(Dmg, Ev, Err));
	TestEqual(TEXT("恢复后手牌 +1"), K.GetZones().GetHandCards(0).Num(), H0 + 1);

	// 3. 攻防光环、射程、次数与手牌上限对照（装备武器/防御马实时改变距离与射程，卸下即恢复）
	FHKBattleFlowStartConfig Cfg4 = HeroKillS21AdvTests::MakeConfig(21014ULL);
	for (int32 s = 2; s < 4; ++s)
	{
		FHKSeatStartConfig Seat; Seat.Seat = s; Seat.Faction = EHeroKillBattleFaction::Enemy;
		Seat.bIsHuman = false; Seat.MaxHp = 4; Seat.InitialHp = 4; Cfg4.Seats.Add(Seat);
	}
	FHKCardEquipRuleInfo& WepR = Cfg4.EquipRulesByCardId.FindOrAdd(TEXT("CARD_OTHER"));
	WepR.bIsEquipment = true; WepR.Slot = EHeroKillEquipmentSlot::Weapon; WepR.AttackRange = 2;
	Cfg4.Deck.Entries[0].CardId = TEXT("CARD_STRIKE");
	FHKBattleFlowKernel K4;
	if (!TestTrue(TEXT("4席光环开局"), K4.TryStart(Cfg4, Err))) return false;
	const int32 StrikeCard = K4.GetZones().GetHandCards(0)[0];
	const int32 WepCard = K4.GetZones().GetHandCards(0)[1];
	FHKStrikeActionInput FarStrike; FarStrike.AttackerSeat = 0; FarStrike.BackingCardIds = { StrikeCard }; FarStrike.TargetSeats = { 2 };
	TestFalse(TEXT("无射程光环时 4 席对角席 2 超距拒绝"), K4.PreviewStrikeEligibility(FarStrike, Err));
	TestTrue(TEXT("装备射程 2 武器光环生效"), K4.TryPlayEquipment(0, WepCard, Err));
	TestTrue(TEXT("装备射程光环后席 2 预检放行"), K4.PreviewStrikeEligibility(FarStrike, Err));
	TestTrue(TEXT("卸下武器光环即刻撤销"), K4.TestOnly_MoveCardDirect(WepCard, FHeroKillCardLocation::MakeDiscardPile(), Err));
	TestFalse(TEXT("卸下后席 2 恢复超距拒绝"), K4.PreviewStrikeEligibility(FarStrike, Err));
	auto AuraCfg = HeroKillS21AdvTests::MakeConfig(2101);
	AuraCfg.OpeningCardsPerSeat = 6;
	AuraCfg.Deck.Entries[0].CardId = AuraCfg.Deck.Entries[2].CardId = TEXT("CARD_STRIKE");
	for (int32 Seat = 0; Seat < 2; ++Seat)
	{
		const FString Key = Seat == 0 ? TEXT("SKILL_S21_AURA_ALL") : TEXT("SKILL_S21_AURA_DEF");
		auto& Hero = AuraCfg.SeatLoadouts.FindOrAdd(Seat).Hero;
		Hero.HeroId = Key;
		Hero.MaxHp = Hero.InitialHp = 4;
		Hero.InnateSkillIds.Add(Key);
		auto& Skill = AuraCfg.LoadoutCatalog.SkillsById.Add(Key);
		Skill.SkillId = Skill.Name = Key;
		Skill.bEnabled = true;
		Skill.TriggerMode = EHeroKillSkillTriggerMode::Passive;
		Skill.TargetRule = TEXT("Self");
		if (Seat == 0)
		{
			Skill.Effects = {
				HKLoadoutParity::MakeEffect(TEXT("EFF_AURA_ATTACK_RANGE"), TEXT("AttackRangeDelta"), 2),
				HKLoadoutParity::MakeEffect(TEXT("EFF_AURA_DISTANCE_OFFSET"), TEXT("OffensiveDelta"), -1),
				HKLoadoutParity::MakeEffect(TEXT("EFF_AURA_HAND_LIMIT"), TEXT("HandLimitDelta"), 2),
				HKLoadoutParity::MakeEffect(TEXT("EFF_AURA_STRIKE_LIMIT"), TEXT("StrikeLimitDelta"), 1),
				HKLoadoutParity::MakeEffect(TEXT("EFF_AURA_DAMAGE_MOD"), TEXT("DealDamageDelta"), 1)};
		}
		else
		{
			Skill.Effects = {
				HKLoadoutParity::MakeEffect(TEXT("EFF_AURA_DAMAGE_MOD"), TEXT("TakeDamageDelta"), -1),
				HKLoadoutParity::MakeEffect(TEXT("EFF_AURA_DISTANCE_OFFSET"), TEXT("DefensiveDelta"), 1)};
		}
	}
	FHKBattleFlowKernel B;
	if (!TestTrue(TEXT("攻防光环开局"), B.TryStart(AuraCfg, Err))) { AddError(Err); return false; }
	const auto* Attack = HKLoadoutParity::FindSource(B, 0, TEXT("SKILL_S21_AURA_ALL"));
	const auto* Defense = HKLoadoutParity::FindSource(B, 1, TEXT("SKILL_S21_AURA_DEF"));
	if (!TestTrue(TEXT("双方来源"), Attack && Defense)) return false;
	auto Check = [&](bool bOff, bool bDef)
	{
		const auto A = B.GetAura(0);
		TestEqual(TEXT("射程"), 1 + A.Range, bOff ? 3 : 1);
		TestEqual(TEXT("进攻修正"), A.Offensive, bOff ? -1 : 0);
		TestEqual(TEXT("防守修正"), B.GetAura(1).Defensive, bDef ? 1 : 0);
		TestEqual(TEXT("出杀上限"), 1 + A.Strikes, bOff ? 2 : 1);
		TestEqual(TEXT("手牌上限"), B.GetHandLimit(0), bOff ? 6 : 4);
	};
	Check(true, true);
	TestTrue(TEXT("禁用攻防"), B.TryDisableSourceByToken(Attack->SourceInstanceId, TEXT("A"), Err)
		&& B.TryDisableSourceByToken(Defense->SourceInstanceId, TEXT("B"), Err));
	Check(false, false);
	TestTrue(TEXT("恢复攻击"), B.TryEnableSourceByToken(Attack->SourceInstanceId, TEXT("A"), Err));
	const int32 BeforeRepeat = B.GetRegistry().GetLifecycleLog().Num();
	TestTrue(TEXT("重复恢复"), B.TryEnableSourceByToken(Attack->SourceInstanceId, TEXT("A"), Err));
	TestEqual(TEXT("重复恢复不发布"), B.GetRegistry().GetLifecycleLog().Num(), BeforeRepeat);
	Check(true, false);
	const auto Cards = B.GetZones().GetHandCards(0);
	FHKStrikeActionInput Strike;
	Strike.AttackerSeat = 0;
	Strike.TargetSeats = {1};
	Strike.BackingCardIds = {Cards[0]};
	if (!TestTrue(TEXT("首杀"), B.TryBeginStrike(Strike, Ev, Err) && HKLoadoutParity::DeclineAll(B, Err))) return false;
	TestEqual(TEXT("增伤后剩二血"), B.FindPlayer(1)->CurrentHp, 2);
	Strike.BackingCardIds = {Cards[1]};
	TestTrue(TEXT("再次禁用"), B.TryDisableSourceByToken(Attack->SourceInstanceId, TEXT("A"), Err));
	TestFalse(TEXT("禁用后第二杀拒绝"), B.TryBeginStrike(Strike, Ev, Err));
	TestEqual(TEXT("拒绝保留手牌"), B.GetZones().GetHandCards(0).Num(), 5);
	TestTrue(TEXT("重新恢复"), B.TryEnableSourceByToken(Attack->SourceInstanceId, TEXT("A"), Err));
	if (!TestTrue(TEXT("第二杀"), B.TryBeginStrike(Strike, Ev, Err))) return false;
	TestTrue(TEXT("防御前恢复减伤"), B.TryEnableSourceByToken(Defense->SourceInstanceId, TEXT("B"), Err));
	TestTrue(TEXT("放弃防御"), HKLoadoutParity::DeclineAll(B, Err));
	TestEqual(TEXT("增减抵消"), B.FindPlayer(1)->CurrentHp, 1);
	TestTrue(TEXT("无需弃牌"), B.TryEndPlay(0, Err) && B.TryAdvancePhase(Err));
	TestEqual(TEXT("结束阶段"), B.GetPhase(), EHeroKillTurnPhase::End);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS21BudgetRecursionTest, "HeroKill.S21.Budget.MutualRecursionHaltsWithFullDiagnostic", HeroKillS21AdvTests::Flags)
bool FHeroKillS21BudgetRecursionTest::RunTest(const FString& Parameters)
{
	FHKBattleFlowStartConfig Cfg = HeroKillS21AdvTests::MakeConfig(2105ULL, 12);
	Cfg.BattleSeed = 210501ULL;
	FHKFlowListenerSpec L;
	L.Registration.Category = EHKSourceCategory::Innate; L.Registration.OwnerSeat = 0; L.Registration.SkillId = TEXT("SK_REC_A");
	L.Registration.HandlerId = TEXT("EFF_DRAW_CARDS"); L.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
	L.Registration.EffectTargetRule = EHKEffectTargetRule::Self; L.Registration.ListenMoment = EHKAtomicMoment::D05;
	L.Registration.bMandatory = true; L.Action = EHKFlowListenerAction::DrawCards; L.IntParam = 1;
	Cfg.Listeners.Add(L);
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
	L.Registration.SkillId = TEXT("SK_REC_B"); L.Registration.ListenMoment = EHKAtomicMoment::H08;
	uint64 Sid = 0ULL; TestTrue(TEXT("挂启动"), K.TestOnly_AddListener(L, Sid, Err));
	FHKDamageInput Dmg; Dmg.SourceSeat = 0; Dmg.TargetSeat = 1; Dmg.BaseAmount = 1; Dmg.Category = EHKDamageCategory::Strike;
	uint64 Ev = 0ULL; K.TryBeginDamage(Dmg, Ev, Err);
	TestEqual(TEXT("互递归触发 BudgetExceeded"), K.GetDiagnostic().Code, EHKFaultCode::BudgetExceeded);
	TestEqual(TEXT("对局封口 Faulted"), K.GetOutcome(), EHKBattleOutcome::Faulted);
	TestTrue(TEXT("故障快照包含诊断原因"), !K.GetDiagnostic().Reason.IsEmpty());
	TestTrue(TEXT("故障快照记录最后触发来源或命令"), !K.GetDiagnostic().LastSource.IsEmpty() || !K.GetDiagnostic().RootCommand.IsEmpty());
	TestTrue(TEXT("故障快照记录已耗尽根预算"), K.GetBudget().UsedCount >= K.GetBudget().MaxBudget);
	const uint64 SeqFault = K.GetZones().GetLastMoveSeq();
	const auto Hand0 = K.GetZones().GetHandCards(0);
	const auto Hand1 = K.GetZones().GetHandCards(1);
	const auto Draw = K.GetZones().GetDrawPile();
	const auto Discard = K.GetZones().GetDiscardPile();
	const int32 Hp0 = K.FindPlayer(0)->CurrentHp;
	const int32 Hp1 = K.FindPlayer(1)->CurrentHp;
	const auto Diagnostic = K.GetDiagnostic();
	TestEqual(TEXT("故障局号"), Diagnostic.BattleId, 2105ULL);
	TestEqual(TEXT("故障种子"), Diagnostic.BattleSeed, 210501ULL);
	TestEqual(TEXT("预算链长度"), Diagnostic.ChargedEvents.Num(), 12);
	TestEqual(TEXT("父事件链长度"), Diagnostic.ParentEvents.Num(), 12);
	TestTrue(TEXT("触发来源链"), Diagnostic.TriggerTrace.Num() >= 10);
	TestEqual(TEXT("故障时两席体力"), Diagnostic.SeatHp, TArray<int32>({Hp0, Hp1}));
	TestEqual(TEXT("故障时手牌"), Diagnostic.HandCounts, TArray<int32>({Hand0.Num(), Hand1.Num()}));
	TestEqual(TEXT("故障时牌堆余量"), Diagnostic.DrawPileCount, Draw.Num());
	TestTrue(TEXT("有效根命令及输入"), Diagnostic.bValid && !Diagnostic.RootCommand.IsEmpty() && !Diagnostic.InputSequence.IsEmpty());
	TestFalse(TEXT("Faulted 后拒绝 TryAdvancePhase"), K.TryAdvancePhase(Err));
	TestFalse(TEXT("Faulted 后拒绝 TryEndPlay"), K.TryEndPlay(0, Err));
	TestEqual(TEXT("故障后血量冻结"), K.FindPlayer(0)->CurrentHp, Hp0);
	TestEqual(TEXT("故障后目标血量冻结"), K.FindPlayer(1)->CurrentHp, Hp1);
	TestEqual(TEXT("故障后手牌冻结"), K.GetZones().GetHandCards(0), Hand0);
	TestEqual(TEXT("目标手牌冻结"), K.GetZones().GetHandCards(1), Hand1);
	TestEqual(TEXT("摸牌堆冻结"), K.GetZones().GetDrawPile(), Draw);
	TestEqual(TEXT("弃牌堆冻结"), K.GetZones().GetDiscardPile(), Discard);
	TestEqual(TEXT("根输入序列冻结"), K.GetDiagnostic().InputSequence, Diagnostic.InputSequence);
	TestEqual(TEXT("Faulted 后拒绝操作零状态变化"), K.GetZones().GetLastMoveSeq(), SeqFault);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS21ChainDedupTest, "HeroKill.S21.Chain.ParentChildResumeAndDedupNoReentry", HeroKillS21AdvTests::Flags)
bool FHeroKillS21ChainDedupTest::RunTest(const FString& Parameters)
{
	FHKBattleFlowStartConfig Cfg = HeroKillS21AdvTests::MakeConfig(2103ULL);
	FHKFlowListenerSpec Child; Child.Registration.Category = EHKSourceCategory::Innate; Child.Registration.OwnerSeat = 0;
	Child.Registration.SkillId = TEXT("SK_CHILD_ONCE"); Child.Registration.HandlerId = TEXT("EFF_DRAW_CARDS");
	Child.Registration.SubscriptionRelation = EHKSubscriptionRelation::OriginalSource; Child.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
	Child.Registration.ListenMoment = EHKAtomicMoment::H08; Child.Registration.bMandatory = false; Child.bAskConfirm = true;
	Child.Action = EHKFlowListenerAction::DrawCards; Child.IntParam = 1;
	Cfg.Listeners.Add(Child);
	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
	FHKDamageInput Dmg; Dmg.SourceSeat = 0; Dmg.TargetSeat = 1; Dmg.BaseAmount = 1; Dmg.Category = EHKDamageCategory::Strike;
	uint64 Ev = 0ULL;
	TestTrue(TEXT("触发挂起"), K.TryBeginDamage(Dmg, Ev, Err));
	const int32 HandBefore = K.GetZones().GetHandCards(0).Num();
	TestTrue(TEXT("确认后单次执行不重入"), K.SubmitDecision(HKLoadoutParity::Reply(K, true), Err));
	TestEqual(TEXT("恰摸 1 张无重入"), K.GetZones().GetHandCards(0).Num(), HandBefore + 1);
	auto Parent = Child;
	Parent.Registration.SkillId = TEXT("SK_PARENT");
	Parent.Registration.Priority = 10;
	Parent.Registration.bMandatory = true;
	Parent.bAskConfirm = false;
	auto Tail = Parent;
	Tail.Registration.SkillId = TEXT("SK_TAIL");
	Tail.Registration.Priority = 1;
	Child.Registration.ListenMoment = EHKAtomicMoment::D05;
	Child.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
	Child.Registration.LimitPerTurn = 1;
	Cfg.Listeners = {Parent, Child, Tail};
	FHKBattleFlowKernel Nested;
	if (!TestTrue(TEXT("父尾项局"), Nested.TryStart(Cfg, Err) && Nested.TryBeginDamage(Dmg, Ev, Err))) return false;
	TestEqual(TEXT("子技先挂起"), Nested.GetOpenRequest().PromptKey, Child.Registration.SkillId);
	TestEqual(TEXT("尾项等待"), Nested.GetZones().GetHandCards(0).Num(), HandBefore + 1);
	const auto Accept = HKLoadoutParity::Reply(Nested, true);
	TestTrue(TEXT("确认子技后恢复尾项"), Nested.SubmitDecision(Accept, Err));
	TestFalse(TEXT("旧子技请求拒重交"), Nested.SubmitDecision(Accept, Err));
	TestEqual(TEXT("父子尾各摸一次"), Nested.GetZones().GetHandCards(0).Num(), HandBefore + 3);
	TestEqual(TEXT("恰三次摸牌"), Nested.CountFactsByMoment(EHKAtomicMoment::D05), 3);
	TestTrue(TEXT("无重复挂起"), !Nested.HasOpenRequest() && Nested.GetFrameStackDepth() == 0);
	const auto* Published = Nested.GetPublishedFacts().FindByPredicate([](const auto& F) { return F.Moment == EHKAtomicMoment::H08; });
	if (!TestNotNull(TEXT("真实父事实"), Published)) return false;
	const auto Replay = *Published;
	const auto Moves = Nested.GetZones().GetLastMoveSeq();
	const int32 Used = Nested.GetBudget().UsedCount;
	TestTrue(TEXT("原事实重复投递"), Nested.TestOnly_ReplayFact(Replay, Err));
	TestEqual(TEXT("去重不重复摸牌"), Nested.GetZones().GetLastMoveSeq(), Moves);
	TestEqual(TEXT("去重不耗预算"), Nested.GetBudget().UsedCount, Used);
	TestTrue(TEXT("同事实去重日志"), Nested.GetExecutionLog().Contains(FString::Printf(TEXT("FactReplaySkipped:Fact=%llu"), Replay.FactId)));
	auto Draw = HKLoadoutParity::MakeSkill(TEXT("SK_DRAW_ONCE"), EHeroKillSkillTriggerMode::OptionalTrigger,
		TEXT("OnDraw"), TEXT("Self"), 10000, HKLoadoutParity::MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
	Draw.ReentryPolicy = EHeroKillSkillReentryPolicy::Deny;
	auto Req = HeroKillS21TestInternal::MakeBaseRequest(21030, 21030, {Draw.SkillId}, {}, {{Draw.SkillId, Draw}});
	FHKBattleFlowKernel Live;
	if (!TestTrue(TEXT("禁重入开局"), Live.TryStart(HKLoadoutParity::MakeConfig(Req, false), Err)
		&& HKLoadoutParity::AdvanceToSkillAsk(Live, Err))) { AddError(Err); return false; }
	const auto Original = Live.GetZones().GetHandCards(0).Num();
	TestTrue(TEXT("摸牌触发再摸一张"), Live.SubmitDecision(HKLoadoutParity::Reply(Live, true), Err));
	TestEqual(TEXT("同实例结算内不递归摸牌"), Live.GetZones().GetHandCards(0).Num(), Original + 1);
	TestTrue(TEXT("新事实被禁重入且有独立日志"), Live.GetExecutionLog().ContainsByPredicate([](const auto& Line)
	{
		return Line.Contains(TEXT("SK_DRAW_ONCE")) && Line.Contains(TEXT("禁止重入"));
	}));
	TestFalse(TEXT("禁重入无重复窗口"), Live.HasOpenRequest());
	TestFalse(TEXT("全栈结清"), K.HasOpenRequest());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS21SameNameConflictTest, "HeroKill.S21.SameNameConflict.RejectMergeAndIndependent", HeroKillS21AdvTests::Flags)
bool FHeroKillS21SameNameConflictTest::RunTest(const FString& Parameters)
{
	// 4A 完整覆盖：Reject 拒重、Merge 同实例/撤一保留/临时状态 +2000bp（3000->5000->3000 保计次 1->2）/双主印等级覆盖、Independent 双触发各自计次、正式配装严守 B37~40。
	FHKSourceRegistry Reg; FString Err;
	auto MakeSpec = [](const TCHAR* Name, EHKSourceMergePolicy Policy, const TCHAR* Contrib)
	{
		FHKSourceRegistrationSpec S; S.OwnerSeat = 0; S.SkillId = Name; S.HandlerId = TEXT("EFF_X");
		S.ListenMoment = EHKAtomicMoment::H08; S.SameNamePolicy = Policy; S.ContributorId = Contrib;
		return S;
	};
	uint64 Id1 = 0ULL, Id2 = 0ULL; uint32 G1 = 0U, G2 = 0U;
	// 1. Reject
	TestTrue(TEXT("Reject 首次成功"), Reg.TryRegisterSource(MakeSpec(TEXT("SK_REJ"), EHKSourceMergePolicy::Reject, TEXT("C1")), 1ULL, Id1, G1, Err));
	const int32 NumBeforeReject = Reg.GetAllInstances().Num();
	TestFalse(TEXT("Reject 同名拒绝"), Reg.TryRegisterSource(MakeSpec(TEXT("SK_REJ"), EHKSourceMergePolicy::Reject, TEXT("C2")), 2ULL, Id2, G2, Err));
	TestEqual(TEXT("Reject 拒绝后实例数不变"), Reg.GetAllInstances().Num(), NumBeforeReject);
	// 2. Merge（注册表同实例 + 撤一保留）
	TestTrue(TEXT("Merge 首次成功"), Reg.TryRegisterSource(MakeSpec(TEXT("SK_MRG"), EHKSourceMergePolicy::Merge, TEXT("C1")), 3ULL, Id1, G1, Err));
	TestTrue(TEXT("Merge 同名合并同实例"), Reg.TryRegisterSource(MakeSpec(TEXT("SK_MRG"), EHKSourceMergePolicy::Merge, TEXT("C2")), 4ULL, Id2, G2, Err));
	TestEqual(TEXT("合并返回同一实例号"), Id1, Id2);
	bool bOff = false;
	TestTrue(TEXT("撤一贡献者不注销"), Reg.TryRemoveContributor(Id1, TEXT("C1"), 5ULL, bOff, Err) && !bOff);
	const auto* Merged = Reg.FindInstance(Id1);
	TestTrue(TEXT("原实例仅留第二贡献者"), Merged && Merged->Contributors == TArray<FString>({TEXT("C2")}));
	// 2B. 演示配装双主印 Merge 等级覆盖（5000 -> 撤二槽回落 3000，单次判定、计次 1 -> 2）与正式配装 B37~40 禁重对照
	{
		FHeroKillSkillDefinition MergeSk = HKLoadoutParity::MakeSkill(TEXT("SK_S21_MRG_LIVE"), EHeroKillSkillTriggerMode::OptionalTrigger,
			TEXT("OnPhaseStart"), TEXT("Self"), 3000, HKLoadoutParity::MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
		MergeSk.SourceCategory = EHeroKillSkillDefSource::MainSeal;
		MergeSk.LimitPerTurn = 2;
		FHeroKillMainSealDefinition MainSeal;
		MainSeal.SealId = TEXT("MAIN_S21_MRG"); MainSeal.Name = MainSeal.SealId; MainSeal.Star = 3; MainSeal.MaxLevel = 2;
		MainSeal.GrantedSkillIds = { MergeSk.SkillId };
		MainSeal.DuplicatePolicy = EHeroKillSameNameConflictPolicy::Merge;
		FHeroKillSealLevelDefinition& Lv1 = MainSeal.Levels.AddDefaulted_GetRef();
		Lv1.Level = 1; Lv1.Parameters.Add(TEXT("BaseProbBp"), FHeroKillEffectParamValue::MakeInt(3000));
		FHeroKillSealLevelDefinition& Lv2 = MainSeal.Levels.AddDefaulted_GetRef();
		Lv2.Level = 2; Lv2.Parameters.Add(TEXT("BaseProbBp"), FHeroKillEffectParamValue::MakeInt(5000));

		FHKLoadoutTestRequest ReqM = HeroKillS21TestInternal::MakeBaseRequest(21065ULL, 21065ULL, {}, {}, { { MergeSk.SkillId, MergeSk } });
		ReqM.DrawPerTurn = 0;
		ReqM.Seat0Hero.MainSealSlotCount = 2;
		ReqM.MainSealsById.Add(MainSeal.SealId, MainSeal);
		ReqM.Seat0Seals = { { EHeroKillSealCategory::Main, 0, MainSeal.SealId, 1 }, { EHeroKillSealCategory::Main, 1, MainSeal.SealId, 2 } };
		FHKBattleFlowKernel LiveM;
		if (!TestTrue(TEXT("演示双主印合并开局"), LiveM.TryStart(HKLoadoutParity::MakeConfig(ReqM, false), Err))) return false;
		const auto* SrcM = HKLoadoutParity::FindSource(LiveM, 0, MergeSk.SkillId, 0);
		if (!TestNotNull(TEXT("合并主印来源在位"), SrcM)) return false;
		const uint64 MergeInstId = SrcM->SourceInstanceId;
		TestTrue(TEXT("双贡献者合并为同一实例"), SrcM->Contributors.Num() == 2);
		for (int32 RoundIdx = 0; RoundIdx < 2; ++RoundIdx)
		{
			if (RoundIdx == 1)
			{
				TestTrue(TEXT("撤第二贡献槽保留首槽"), LiveM.TrySetSeatLoadoutSlot(0, { EHeroKillSealCategory::Main, 1, FString(), 1 }, Err));
			}
			const auto* Cur = LiveM.GetRegistry().FindInstance(MergeInstId);
			TestTrue(TEXT("同实例在位且保留既有计次"), Cur && Cur->bActive && Cur->Contributors.Num() == 2 - RoundIdx && Cur->UsedThisTurn == RoundIdx);
			if (!TestTrue(TEXT("推进至合并技确认"), HKLoadoutParity::AdvanceToSkillAsk(LiveM, Err))) return false;
			const int32 HandBeforeM = LiveM.GetZones().GetHandCards(0).Num();
			LiveM.TestOnly_ForceNextLoadoutRoll(EHeroKillPermyriadForce::Success);
			TestTrue(TEXT("确认合并技单次判定"), LiveM.SubmitDecision(HKLoadoutParity::Reply(LiveM, true), Err));
			TestEqual(TEXT("共享单次摸 1 张"), LiveM.GetZones().GetHandCards(0).Num(), HandBeforeM + 1);
			const auto& Recs = LiveM.GetProbabilityRuntime().GetRecords();
			TestEqual(TEXT("每次恰产生 1 条判定记录"), Recs.Num(), RoundIdx + 1);
			TestEqual(TEXT("两贡献者在位取 5000，撤除后回落 3000"), Recs.Last().FinalThreshold, RoundIdx == 0 ? 5000 : 3000);
			TestEqual(TEXT("保留历史计次并递增"), LiveM.GetRegistry().FindInstance(MergeInstId)->UsedThisTurn, RoundIdx + 1);
		}

		// 正式配装严守 B37~40：同席重复同名主印写前拒绝
		FHKBattleFlowStartConfig OfficialCfg = HKLoadoutParity::MakeConfig(ReqM, false);
		OfficialCfg.SeatLoadouts.FindChecked(0).Mode = EHeroKillLoadoutMode::Official;
		OfficialCfg.SeatLoadouts.FindChecked(0).HeroStar = 5;
		OfficialCfg.SeatLoadouts.FindChecked(0).HeroLevel = 30;
		OfficialCfg.SeatLoadouts.FindChecked(0).Slots = { { EHeroKillSealCategory::Main, 0, MainSeal.SealId, 1 }, { EHeroKillSealCategory::Main, 1, MainSeal.SealId, 1 } };
		FHKBattleFlowKernel OffK;
		TestFalse(TEXT("正式配装严守 B37~40 拒绝重复同名主印"), OffK.TryStart(OfficialCfg, Err));
	}
	// 2C. 4A 临时状态贡献者（演示模式）：自带 3000bp + 临时状态 +2000bp = 5000bp 单次判定保计次 1；撤销临时状态回落 3000bp 计次 1->2；同步核验 Reject/Independent 与正式模式 B37~40 拦截
	{
		FHeroKillSkillDefinition TempSk = HKLoadoutParity::MakeSkill(TEXT("SK_S21_TEMP_MRG"), EHeroKillSkillTriggerMode::OptionalTrigger,
			TEXT("OnPhaseStart"), TEXT("Self"), 3000, HKLoadoutParity::MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
		TempSk.LimitPerTurn = 2;
		TempSk.SameNamePolicy = EHeroKillSameNameConflictPolicy::Merge;
		FHeroKillSkillDefinition TempIndSk = HKLoadoutParity::MakeSkill(TEXT("SK_S21_TEMP_IND"), EHeroKillSkillTriggerMode::OptionalTrigger,
			TEXT("AfterDealDamage"), TEXT("Self"), 3000, HKLoadoutParity::MakeEffect(TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
		TempIndSk.LimitPerTurn = 2;
		TempIndSk.SameNamePolicy = EHeroKillSameNameConflictPolicy::Independent;

		FHKLoadoutTestRequest ReqT = HeroKillS21TestInternal::MakeBaseRequest(
			21066ULL, 21066ULL, { TempSk.SkillId, TempIndSk.SkillId }, {}, { { TempSk.SkillId, TempSk }, { TempIndSk.SkillId, TempIndSk } });
		ReqT.DrawPerTurn = 0;
		FHKBattleFlowKernel LiveT;
		if (!TestTrue(TEXT("4A 临时状态合并局开局"), LiveT.TryStart(HKLoadoutParity::MakeConfig(ReqT, false), Err))) return false;
		const auto* InnateSrc = HKLoadoutParity::FindSource(LiveT, 0, TempSk.SkillId);
		const auto* IndBaseSrc = HKLoadoutParity::FindSource(LiveT, 0, TempIndSk.SkillId);
		if (!TestTrue(TEXT("自带 3000bp 来源均在位"), InnateSrc && IndBaseSrc)) return false;
		const uint64 InnateId = InnateSrc->SourceInstanceId;
		const uint64 IndBaseId = IndBaseSrc->SourceInstanceId;

		uint64 MergedId = 0ULL;
		TestTrue(TEXT("挂载临时状态 +2000bp(Merge) 合并到原实例"),
			LiveT.TestOnly_AddTempStatusContributor(0, TempSk.SkillId, TEXT("ST_BP_2000"), EHeroKillSameNameConflictPolicy::Merge, 2000, MergedId, Err));
		TestEqual(TEXT("Merge 临时状态共享原实例号"), MergedId, InnateId);
		TestEqual(TEXT("合并后共有 2 个贡献者"), LiveT.GetRegistry().FindInstance(InnateId)->Contributors.Num(), 2);

		// 第 1 次触发：3000 + 2000 = 5000bp，仅 1 次判定，共享计次 0 -> 1
		if (!TestTrue(TEXT("推进至第 1 次合并触发"), HKLoadoutParity::AdvanceToSkillAsk(LiveT, Err))) return false;
		const int32 HandBefore1 = LiveT.GetZones().GetHandCards(0).Num();
		LiveT.TestOnly_ForceNextLoadoutRoll(EHeroKillPermyriadForce::Success);
		TestTrue(TEXT("确认合并态单次判定"), LiveT.SubmitDecision(HKLoadoutParity::Reply(LiveT, true), Err));
		TestEqual(TEXT("第 1 次触发摸 1 张"), LiveT.GetZones().GetHandCards(0).Num(), HandBefore1 + 1);
		TestEqual(TEXT("合并态仅 1 条判定记录"), LiveT.GetProbabilityRuntime().GetRecords().Num(), 1);
		TestEqual(TEXT("合并态有效概率 3000+2000=5000bp"), LiveT.GetProbabilityRuntime().GetRecords().Last().FinalThreshold, 5000);
		TestEqual(TEXT("共享计次落账为 1"), LiveT.GetRegistry().FindInstance(InnateId)->UsedThisTurn, 1);

		// 撤除临时状态贡献者：保留原实例与计次 1，有效概率重算回落 3000bp，第 2 次触发计次 1 -> 2
		TestTrue(TEXT("撤除临时状态贡献者"), LiveT.TestOnly_RemoveTempStatusContributor(0, TempSk.SkillId, TEXT("ST_BP_2000"), Err));
		TestTrue(TEXT("撤除后仅剩自带贡献者且保留计次 1"),
			LiveT.GetRegistry().FindInstance(InnateId)->bActive
			&& LiveT.GetRegistry().FindInstance(InnateId)->Contributors.Num() == 1
			&& LiveT.GetRegistry().FindInstance(InnateId)->UsedThisTurn == 1);
		if (!TestTrue(TEXT("推进至第 2 次触发"), HKLoadoutParity::AdvanceToSkillAsk(LiveT, Err))) return false;
		LiveT.TestOnly_ForceNextLoadoutRoll(EHeroKillPermyriadForce::Success);
		TestTrue(TEXT("确认撤除后单次判定"), LiveT.SubmitDecision(HKLoadoutParity::Reply(LiveT, true), Err));
		TestEqual(TEXT("共 2 条判定记录"), LiveT.GetProbabilityRuntime().GetRecords().Num(), 2);
		TestEqual(TEXT("撤除后有效概率重算回落 3000bp"), LiveT.GetProbabilityRuntime().GetRecords().Last().FinalThreshold, 3000);
		TestEqual(TEXT("保留原计次并递增 1 -> 2"), LiveT.GetRegistry().FindInstance(InnateId)->UsedThisTurn, 2);

		// Reject、跨策略冲突与 Independent 策略在临时状态入口的一致性核验
		uint64 RejId = 0ULL;
		TestFalse(TEXT("临时状态 Reject 策略同名拒绝"),
			LiveT.TestOnly_AddTempStatusContributor(0, TempSk.SkillId, TEXT("ST_REJ"), EHeroKillSameNameConflictPolicy::Reject, 1000, RejId, Err));
		uint64 ConflictId = 0ULL;
		TestFalse(TEXT("临时状态跨策略冲突（Merge vs Independent）拒绝"),
			LiveT.TestOnly_AddTempStatusContributor(0, TempSk.SkillId, TEXT("ST_CONF"), EHeroKillSameNameConflictPolicy::Independent, 1000, ConflictId, Err));
		uint64 IndId = 0ULL;
		TestTrue(TEXT("临时状态 Independent 策略创建独立新实例"),
			LiveT.TestOnly_AddTempStatusContributor(0, TempIndSk.SkillId, TEXT("ST_IND"), EHeroKillSameNameConflictPolicy::Independent, 1000, IndId, Err));
		TestTrue(TEXT("Independent 返回不同实例号"), IndId != 0ULL && IndId != IndBaseId);

		// 正式模式严守 B37~40：禁止挂载测试临时状态来源
		FHKBattleFlowStartConfig OffTempCfg = HKLoadoutParity::MakeConfig(ReqT, false);
		OffTempCfg.SeatLoadouts.FindChecked(0).Mode = EHeroKillLoadoutMode::Official;
		OffTempCfg.SeatLoadouts.FindChecked(0).HeroStar = 5;
		OffTempCfg.SeatLoadouts.FindChecked(0).HeroLevel = 30;
		FHKBattleFlowKernel OffTempK;
		if (!TestTrue(TEXT("正式模式单自带开局"), OffTempK.TryStart(OffTempCfg, Err))) return false;
		uint64 OffOut = 0ULL;
		TestFalse(TEXT("正式模式禁止临时状态挂载（严守 B37~40）"),
			OffTempK.TestOnly_AddTempStatusContributor(0, TempSk.SkillId, TEXT("ST_OFF_BLOCK"), EHeroKillSameNameConflictPolicy::Merge, 2000, OffOut, Err));
	}
	// 3. Independent
	TestTrue(TEXT("Independent 首次成功"), Reg.TryRegisterSource(MakeSpec(TEXT("SK_IND"), EHKSourceMergePolicy::Independent, TEXT("C1")), 5ULL, Id1, G1, Err));
	TestTrue(TEXT("Independent 同名独立新实例"), Reg.TryRegisterSource(MakeSpec(TEXT("SK_IND"), EHKSourceMergePolicy::Independent, TEXT("C2")), 6ULL, Id2, G2, Err));
	TestNotEqual(TEXT("独立返回不同实例号"), Id1, Id2);
	auto Cfg = HeroKillS21AdvTests::MakeConfig(2106ULL);
	for (const TCHAR* Key : {TEXT("C1"), TEXT("C2")})
	{
		FHKFlowListenerSpec L;
		L.Registration = MakeSpec(TEXT("SK_IND"), EHKSourceMergePolicy::Independent, Key);
		L.Registration.HandlerId = TEXT("EFF_DRAW_CARDS");
		L.Registration.SubscriptionRelation = EHKSubscriptionRelation::OriginalSource;
		L.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		L.Registration.bMandatory = true;
		L.Action = EHKFlowListenerAction::DrawCards;
		L.IntParam = 1;
		Cfg.Listeners.Add(L);
	}
	FHKBattleFlowKernel K;
	if (!TestTrue(TEXT("同名独立实局"), K.TryStart(Cfg, Err))) return false;
	const int32 Before = K.GetZones().GetHandCards(0).Num();
	FHKDamageInput Hit;
	Hit.SourceSeat = 0;
	Hit.TargetSeat = 1;
	Hit.BaseAmount = 1;
	Hit.Category = EHKDamageCategory::Strike;
	uint64 Ev = 0;
	TestTrue(TEXT("同次伤害触发两实例"), K.TryBeginDamage(Hit, Ev, Err));
	TestEqual(TEXT("两实例分别摸一张"), K.GetZones().GetHandCards(0).Num(), Before + 2);
	TestEqual(TEXT("两次独立摸牌提交"), K.CountFactsByMoment(EHKAtomicMoment::D05), 2);
	const auto& IndInsts = K.GetRegistry().GetAllInstances();
	TestTrue(TEXT("独立双实例号不同且各自计次为 1"), IndInsts.Num() == 2
		&& IndInsts[0].SourceInstanceId != IndInsts[1].SourceInstanceId
		&& IndInsts[0].UsedThisTurn == 1 && IndInsts[1].UsedThisTurn == 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS21VirtualConvertTest, "HeroKill.S21.VirtualConvert.ZeroOneMultiBaseAndIllegalRejected", HeroKillS21AdvTests::Flags)
bool FHeroKillS21VirtualConvertTest::RunTest(const FString& Parameters)
{
	// 1. 零底牌授权转化出杀
	{
		FHKBattleFlowStartConfig Cfg0 = HeroKillS21AdvTests::MakeConfig(21050ULL);
		FHKSourceRegistrationSpec ZeroCard;
		ZeroCard.OwnerSeat = 0; ZeroCard.SkillId = TEXT("CONV_ZERO_SLASH"); ZeroCard.HandlerId = TEXT("EFF_CONV0");
		ZeroCard.Channel = EHKSourceChannel::Active; ZeroCard.bAllowZeroBacking = true;
		ZeroCard.AllowedAuthPurposes = { EHKSourceAuthPurpose::StrikeActive }; ZeroCard.AllowedAuthRoles = { EHKCardRole::Strike };
		Cfg0.AuthSources.Add(ZeroCard);
		FHKBattleFlowKernel K0; FString Err0;
		if (!TestTrue(TEXT("零底牌局开局"), K0.TryStart(Cfg0, Err0))) return false;
		const auto& Inst0 = K0.GetRegistry().GetAllInstances()[0];
		FHKStrikeActionInput ZIn; ZIn.AttackerSeat = 0; ZIn.TargetSeats = { 1 }; ZIn.SourceKey = TEXT("CONV_ZERO_SLASH");
		ZIn.SourceInstanceId = Inst0.SourceInstanceId; ZIn.SourceGeneration = Inst0.SourceGeneration;
		uint64 Ev0 = 0ULL;
		TestTrue(TEXT("零底牌授权转化杀成功"), K0.TryBeginStrike(ZIn, Ev0, Err0));
		TestTrue(TEXT("结清"), HKLoadoutParity::DeclineAll(K0, Err0));
		TestEqual(TEXT("零底牌杀命中扣 1 血"), K0.FindPlayer(1)->CurrentHp, 3);
	}
	{
		FHeroKillSkillDefinition Zero;
		Zero.SkillId = TEXT("SKILL_S21_CONV_0");
		Zero.Name = TEXT("演武虚空取牌");
		Zero.SourceCategory = EHeroKillSkillDefSource::Innate;
		Zero.TriggerMode = EHeroKillSkillTriggerMode::Active;
		Zero.TargetRule = TEXT("Self");
		Zero.Cost.CardCount = 0;
		Zero.BaseProbBp = 10000;
		auto& Effect = Zero.Effects.AddDefaulted_GetRef();
		Effect.HandlerId = TEXT("EFF_VIRTUAL_CARD_CONVERT");
		Effect.Params.Add(TEXT("VirtualCardId"), FHeroKillEffectParamValue::MakeString(TEXT("CARD_DRAW")));
		auto Cfg = HKLoadoutParity::MakeConfig(HeroKillS21TestInternal::MakeBaseRequest(
			21052, 21052, {Zero.SkillId}, {}, {{Zero.SkillId, Zero}}), true);
		FHKBattleFlowKernel B;
		FString Err;
		if (!TestTrue(TEXT("零底牌取牌开局"), B.TryStart(Cfg, Err))) return false;
		const auto& Inst = B.GetRegistry().GetAllInstances()[0];
		FHKTrickActionInput In;
		In.ActorSeat = 0;
		In.Kind = EHKTrickKind::NormalDraw;
		In.EffectiveCardId = TEXT("CARD_DRAW");
		In.TargetSeats = {0};
		In.Amount = 1;
		In.SourceKey = Zero.SkillId;
		In.SourceInstanceId = Inst.SourceInstanceId;
		In.SourceGeneration = Inst.SourceGeneration;
		const int32 Hand = B.GetZones().GetHandCards(0).Num();
		const auto Discard = B.GetZones().GetDiscardPile();
		uint64 Ev = 0;
		if (!TestTrue(TEXT("零底牌取牌"), B.TryBeginTrick(In, Ev, Err) && HKLoadoutParity::DeclineAll(B, Err))) { AddError(Err); return false; }
		if (!TestTrue(TEXT("零底牌快照"), B.GetLastVirtualCard().IsSet())) return false;
		const auto& V = B.GetLastVirtualCard().GetValue();
		TestTrue(TEXT("无实体无点数"), !V.RequiresPhysicalMove() && V.GetDerivedRank().IsNoRank());
		TestEqual(TEXT("无花色"), V.GetDerivedSuit(), EHeroKillCardSuit::None);
		TestEqual(TEXT("无颜色"), V.GetDerivedColor(), EHeroKillCardColor::None);
		TestEqual(TEXT("取牌不移出底牌"), B.GetZones().GetDiscardPile(), Discard);
		TestEqual(TEXT("虚空取牌按定义摸一"), B.GetZones().GetHandCards(0).Num(), Hand + 1);
		TestEqual(TEXT("用牌事实一次"), B.CountFactsByMoment(EHKAtomicMoment::C03), 1);
	}
	// 2. 单底牌（含装备区牌）转化去向弃牌堆
	{
		FHKBattleFlowStartConfig Cfg1 = HeroKillS21AdvTests::MakeConfig(21051ULL);
		FHKSourceRegistrationSpec OneCard;
		OneCard.OwnerSeat = 0; OneCard.SkillId = TEXT("CONV_ONE_SLASH"); OneCard.HandlerId = TEXT("EFF_CONV1");
		OneCard.Channel = EHKSourceChannel::Active; OneCard.bAllowVirtualConvert = true;
		OneCard.MinBackingCards = 1; OneCard.MaxBackingCards = 1;
		OneCard.AllowedAuthPurposes = { EHKSourceAuthPurpose::StrikeActive }; OneCard.AllowedAuthRoles = { EHKCardRole::Strike };
		Cfg1.AuthSources.Add(OneCard);
		Cfg1.EquipRulesByCardId.Add(TEXT("CARD_OTHER")).bIsEquipment = true;
		FHKBattleFlowKernel K1; FString Err1;
		if (!TestTrue(TEXT("单底牌装备局开局"), K1.TryStart(Cfg1, Err1))) return false;
		const int32 EqCard = K1.GetZones().GetHandCards(0)[0];
		TestTrue(TEXT("移入装备槽"), K1.TryPlayEquipment(0, EqCard, Err1));
		const auto& Inst1 = K1.GetRegistry().GetAllInstances()[0];
		FHKStrikeActionInput EqIn; EqIn.AttackerSeat = 0; EqIn.TargetSeats = { 1 }; EqIn.BackingCardIds = { EqCard };
		EqIn.SourceKey = TEXT("CONV_ONE_SLASH"); EqIn.SourceInstanceId = Inst1.SourceInstanceId; EqIn.SourceGeneration = Inst1.SourceGeneration;
		uint64 Ev1 = 0ULL;
		TestTrue(TEXT("装备区单底牌转化杀成功"), K1.TryBeginStrike(EqIn, Ev1, Err1));
		if (!TestTrue(TEXT("单底牌快照"), K1.GetLastVirtualCard().IsSet())) return false;
		const auto& V = K1.GetLastVirtualCard().GetValue();
		TestEqual(TEXT("继承红桃"), V.GetDerivedSuit(), EHeroKillCardSuit::Heart);
		TestEqual(TEXT("继承红色"), V.GetDerivedColor(), EHeroKillCardColor::Red);
		TestTrue(TEXT("继承点数"), V.GetDerivedRank().EqualsPhysicalRank(7));
		FHKBattleFlowKernel Hand;
		if (!TestTrue(TEXT("单手牌局"), Hand.TryStart(Cfg1, Err1))) return false;
		const auto& Source = Hand.GetRegistry().GetAllInstances()[0];
		EqIn.SourceInstanceId = Source.SourceInstanceId;
		EqIn.SourceGeneration = Source.SourceGeneration;
		uint64 HandRoot = 0;
		if (!TestTrue(TEXT("手牌转杀"), Hand.TryBeginStrike(EqIn, HandRoot, Err1) && Hand.GetLastVirtualCard().IsSet())) return false;
		const auto& Single = Hand.GetLastVirtualCard().GetValue();
		TestEqual(TEXT("手牌继承花色"), Single.GetDerivedSuit(), EHeroKillCardSuit::Heart);
		TestEqual(TEXT("手牌继承颜色"), Single.GetDerivedColor(), EHeroKillCardColor::Red);
		TestTrue(TEXT("手牌继承点数"), Single.GetDerivedRank().EqualsPhysicalRank(7));
		TestTrue(TEXT("结清并交接"), HKLoadoutParity::DeclineAll(Hand, Err1) && Hand.TryEndPlay(0, Err1)
			&& Hand.TryAdvancePhase(Err1) && Hand.TryAdvancePhase(Err1));
		TestEqual(TEXT("次席行动"), Hand.GetTurnOwnerSeat(), 1);
		TestEqual(TEXT("绑定攻击事件"), V.GetBoundEventId(), Ev1);
		TestTrue(TEXT("结清"), HKLoadoutParity::DeclineAll(K1, Err1));
		TestTrue(TEXT("装备底牌结算后落入弃牌堆"), K1.GetZones().GetDiscardPile().Contains(EqCard));
	}
	// 3. 多底牌转化与非法单牌/重复底牌拒绝
	FHKBattleFlowStartConfig Cfg = HeroKillS21AdvTests::MakeConfig(2105ULL);
	FHKSourceRegistrationSpec TwoCard;
	TwoCard.OwnerSeat = 0; TwoCard.SkillId = TEXT("CONV_TWO_SLASH"); TwoCard.HandlerId = TEXT("EFF_CONV");
	TwoCard.Channel = EHKSourceChannel::Active; TwoCard.bAllowVirtualConvert = true;
	TwoCard.MinBackingCards = 2; TwoCard.MaxBackingCards = 2;
	TwoCard.AllowedAuthPurposes = { EHKSourceAuthPurpose::StrikeActive }; TwoCard.AllowedAuthRoles = { EHKCardRole::Strike };
	Cfg.AuthSources.Add(TwoCard);
	Cfg.Deck.Entries[2].CardId = TEXT("CARD_WEAPON");
	Cfg.Deck.Entries[2].Suit = EHeroKillCardSuit::Club;
	Cfg.EquipRulesByCardId.Add(TEXT("CARD_WEAPON")).bIsEquipment = true;

	FHKBattleFlowKernel K; FString Err;
	if (!TestTrue(TEXT("开局"), K.TryStart(Cfg, Err))) return false;
	const auto& Inst = K.GetRegistry().GetAllInstances()[0];
	const int32 C0 = K.GetZones().GetHandCards(0)[0];
	const int32 C1 = K.GetZones().GetHandCards(0)[1];

	// 1. 单底牌与重复底牌均拒绝
	FHKStrikeActionInput Bad1; Bad1.AttackerSeat = 0; Bad1.TargetSeats = { 1 }; Bad1.SourceKey = TEXT("CONV_TWO_SLASH");
	Bad1.SourceInstanceId = Inst.SourceInstanceId; Bad1.SourceGeneration = Inst.SourceGeneration;
	Bad1.BackingCardIds = { C0 };
	uint64 Ev = 0ULL;
	TestFalse(TEXT("不足 2 底牌拒绝"), K.TryBeginStrike(Bad1, Ev, Err));
	Bad1.BackingCardIds = { C0, C0 };
	TestFalse(TEXT("重复底牌拒绝"), K.TryBeginStrike(Bad1, Ev, Err));

	// 2. 两张合法不同底牌（含装备区牌）转杀成功，双底牌均落入弃牌堆
	TestTrue(TEXT("将 C1 放入装备槽构成手牌+装备双底牌"), K.TryPlayEquipment(0, C1, Err));
	Bad1.BackingCardIds = { C0, C1 };
	if (!TestTrue(TEXT("双底牌(含装备)合法转杀"), K.TryBeginStrike(Bad1, Ev, Err))) return false;
	if (!TestTrue(TEXT("双底牌快照"), K.GetLastVirtualCard().IsSet())) return false;
	const auto& V = K.GetLastVirtualCard().GetValue();
	TestEqual(TEXT("混色无花色"), V.GetDerivedSuit(), EHeroKillCardSuit::None);
	TestEqual(TEXT("混色无颜色"), V.GetDerivedColor(), EHeroKillCardColor::None);
	TestTrue(TEXT("双底牌无点数"), V.GetDerivedRank().IsNoRank());
	TestTrue(TEXT("放弃闪结清"), K.SubmitDecision(HKLoadoutParity::Reply(K, false), Err));
	TestEqual(TEXT("扣 1 血"), K.FindPlayer(1)->CurrentHp, 3);
	TestTrue(TEXT("手牌底牌 C0 结算后落入弃牌堆"), K.GetZones().GetDiscardPile().Contains(C0));
	TestTrue(TEXT("装备底牌 C1 结算后落入弃牌堆"), K.GetZones().GetDiscardPile().Contains(C1));
	TestEqual(TEXT("武器槽已清空"), K.GetZones().GetEquipmentCardInSlot(0, EHeroKillEquipmentSlot::Weapon), FHeroKillEntityCard::InvalidEntityCardId);
	TestTrue(TEXT("守恒"), K.GetZones().VerifyConservation(Err));

	// 4. 底牌颜色、花色与装备区来源约束拒绝校验（零移牌、零耗次，随后合法底牌重试成功）
	{
		FHKBattleFlowStartConfig CfgF = HeroKillS21AdvTests::MakeConfig(21055ULL);
		CfgF.Deck.Entries[0].Suit = EHeroKillCardSuit::Spade;    // 席 0 手牌 0：黑桃（颜色和花色均不符）
		CfgF.Deck.Entries[2].Suit = EHeroKillCardSuit::Diamond;  // 席 0 手牌 1：方块（红色但非红桃）
		CfgF.Deck.Entries[4].Suit = EHeroKillCardSuit::Heart;    // 席 0 手牌 2：红桃（完全合法）
		CfgF.EquipRulesByCardId.Add(TEXT("CARD_OTHER")).bIsEquipment = true;

		FHKSourceRegistrationSpec HeartHandOnly;
		HeartHandOnly.OwnerSeat = 0; HeartHandOnly.SkillId = TEXT("CONV_HEART_HAND"); HeartHandOnly.HandlerId = TEXT("EFF_CONV_F");
		HeartHandOnly.Channel = EHKSourceChannel::Active; HeartHandOnly.bAllowVirtualConvert = true;
		HeartHandOnly.MinBackingCards = 1; HeartHandOnly.MaxBackingCards = 1;
		HeartHandOnly.RequiredBackingColor = EHeroKillCardColor::Red;
		HeartHandOnly.RequiredBackingSuit = EHeroKillCardSuit::Heart;
		HeartHandOnly.bAllowBackingFromEquipment = false;
		HeartHandOnly.AllowedAuthPurposes = { EHKSourceAuthPurpose::StrikeActive };
		HeartHandOnly.AllowedAuthRoles = { EHKCardRole::Strike };
		CfgF.AuthSources.Add(HeartHandOnly);

		FHKBattleFlowKernel KF;
		if (!TestTrue(TEXT("底牌过滤局开局"), KF.TryStart(CfgF, Err))) return false;
		const auto& FInst = KF.GetRegistry().GetAllInstances()[0];
		const TArray<int32> FHand = KF.GetZones().GetHandCards(0);
		const int32 SpadeCard = FHand[0], DiamondCard = FHand[1], HeartCard = FHand[2];
		const uint64 MoveSeq = KF.GetZones().GetLastMoveSeq();

		FHKStrikeActionInput InF; InF.AttackerSeat = 0; InF.TargetSeats = { 1 };
		InF.SourceKey = HeartHandOnly.SkillId; InF.SourceInstanceId = FInst.SourceInstanceId; InF.SourceGeneration = FInst.SourceGeneration;
		InF.BackingCardIds = { SpadeCard };
		TestFalse(TEXT("黑桃违反红色要求被拒"), KF.TryBeginStrike(InF, Ev, Err));
		InF.BackingCardIds = { DiamondCard };
		TestFalse(TEXT("方块违反红桃花色要求被拒"), KF.TryBeginStrike(InF, Ev, Err));
		TestEqual(TEXT("两次过滤拒绝零移牌"), KF.GetZones().GetLastMoveSeq(), MoveSeq);
		TestEqual(TEXT("两次过滤拒绝零杀额"), KF.GetStrikesUsedThisTurn(), 0);
		// 将红桃牌装入装备区后，bAllowBackingFromEquipment=false 必须拒绝装备底牌
		TestTrue(TEXT("红桃装入装备区"), KF.TryPlayEquipment(0, HeartCard, Err));
		InF.BackingCardIds = { HeartCard };
		TestFalse(TEXT("禁止装备区底牌时装备红桃被拒"), KF.TryBeginStrike(InF, Ev, Err));
		// 退回手牌后合法转化成功
		TestTrue(TEXT("红桃退回手牌"), KF.TestOnly_MoveCardDirect(HeartCard, FHeroKillCardLocation::MakeHand(0), Err));
		TestTrue(TEXT("合法手牌红桃转化杀成功"), KF.TryBeginStrike(InF, Ev, Err) && HKLoadoutParity::DeclineAll(KF, Err));
		TestEqual(TEXT("合法转化杀命中扣 1 血"), KF.FindPlayer(1)->CurrentHp, 3);
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
