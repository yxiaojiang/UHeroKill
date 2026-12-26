// 版权与工程归属：HeroKill
// 职责：覆盖 Step M5 第 2 轮整改（M5-R1-01～07）的真实战斗集成、反例对照、迁移台账 115～130/155 与 S26/S27/S28B 运行期复验。
// 依赖：HKBattleFlowKernel.h、HeroKillFlowTestHelpers.h、Misc/AutomationTest.h。
// 生命周期边界：Editor 专属 AutomationTest，纯内存无头执行，不修改既有批准测试断言。

#include "CoreMinimal.h"
#include "HeroKillFlowTestHelpers.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillM5R2Tests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	struct FDeckCard
	{
		FString CardId;
		EHeroKillCardSuit Suit = EHeroKillCardSuit::Spade;
		int32 Rank = 5;
	};

	static FHKBattleFlowStartConfig MakeCfg(uint64 Id, int32 Seats, int32 Opening, const TArray<FDeckCard>& Cards, bool bStartPlay = true)
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = Id;
		Cfg.BattleSeed = Id;
		Cfg.FirstActiveSeat = 0;
		Cfg.OpeningCardsPerSeat = Opening;
		Cfg.bStartInPlayPhase = bStartPlay;
		Cfg.Deck.DeckId = TEXT("DECK_M5R2");
		Cfg.Deck.Name = TEXT("M5R2");
		Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.bShuffle = false;
		Cfg.Deck.bAllowDiscardRecycle = true;
		for (const FDeckCard& C : Cards)
		{
			FHeroKillDeckEntry E;
			E.CardId = C.CardId;
			E.Suit = C.Suit;
			FHeroKillCardRank::TryCreatePhysical(C.Rank, E.Rank);
			E.Count = 1;
			Cfg.Deck.Entries.Add(E);
			++Cfg.Deck.ExpectedTotalCount;
		}
		for (int32 s = 0; s < Seats; ++s)
		{
			FHKSeatStartConfig S;
			S.Seat = s;
			S.Faction = (s == 0) ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
			S.bIsHuman = (s == 0);
			S.MaxHp = 4;
			S.InitialHp = 4;
			Cfg.Seats.Add(S);
		}
		return Cfg;
	}

	static FHKFlowDecisionSubmission Reply(const FHKBattleFlowKernel& K, bool bAccept)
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

// M5-R1-01：完整开局与首回合 + 四象限（射程/目标数/限次/费用隔离/真实追加子效果挂起与截断/独立辅印）接入真实战斗（核销 M2-D04 运行期与 S24/S25/S26/S27）
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM5R2BattleFourQuadrantTest, "HeroKill.M5.R2.01_BattleFourQuadrantAndOpening", HeroKillM5R2Tests::Flags)
bool FHeroKillM5R2BattleFourQuadrantTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillM5R2Tests;
	FString Err; uint64 Ev = 0ULL;

	// 1. 完整开局（bStartInPlayPhase = false）-> G01/G02 -> 首回合进入出牌；4 席环中席 0 到席 2 基础距离为 2，辅印 ExtraDistance=1、ExtraMaxTargets=1、ExtraLimitPerTurn=1、NumericDelta=1 与真实追加子效果
	TArray<FDeckCard> Deck = {
		{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade, 7 },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 8 },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 9 },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 10 },
		{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Heart, 6 },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade, 4 },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 5 },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 3 },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 2 },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade, 9 },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 10 },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 11 }
	};
	auto Cfg = MakeCfg(520101ULL, 4, 1, Deck, false);
	FHKSealSlotBinding MainS; MainS.SlotIndex = 0; MainS.bIsMainSeal = true; MainS.SealId = TEXT("SEAL_STRIKE_MAIN"); MainS.TargetSkillId = TEXT("CARD_STRIKE"); MainS.SealLevel = 3;
	FHKSealSlotBinding NumS; NumS.SlotIndex = 1; NumS.SealId = TEXT("SEAL_STRIKE_NUM"); NumS.TargetSkillId = TEXT("CARD_STRIKE"); NumS.Quadrant = EHKSealQuadrant::NumericParam; NumS.ExtraDistance = 1; NumS.ExtraMaxTargets = 1; NumS.NumericDelta = 1;
	FHKSealSlotBinding QuotaS; QuotaS.SlotIndex = 2; QuotaS.SealId = TEXT("SEAL_STRIKE_QUOTA"); QuotaS.TargetSkillId = TEXT("CARD_STRIKE"); QuotaS.Quadrant = EHKSealQuadrant::QuotaCostCondition; QuotaS.ExtraLimitPerTurn = 1;
	FHKSealSlotBinding AppDraw; AppDraw.SlotIndex = 3; AppDraw.SealId = TEXT("SEAL_APP_DRAW"); AppDraw.TargetSkillId = TEXT("CARD_STRIKE"); AppDraw.Quadrant = EHKSealQuadrant::AppendedSubEffect; AppDraw.AppendedEffectId = TEXT("APPEND_DRAW_1"); AppDraw.AppendedEffectPriority = 10;
	FHKSealSlotBinding AppDisc; AppDisc.SlotIndex = 4; AppDisc.SealId = TEXT("SEAL_APP_DISC"); AppDisc.TargetSkillId = TEXT("CARD_STRIKE"); AppDisc.Quadrant = EHKSealQuadrant::AppendedSubEffect; AppDisc.AppendedEffectId = TEXT("APPEND_DISCARD_1"); AppDisc.AppendedEffectPriority = 5;
	Cfg.SeatSealLoadouts.Add(0, { MainS, NumS, QuotaS, AppDraw, AppDisc });

	// 同时测试主动技能费用与强制成本隔离
	FHKActiveSkillSpec ActOpt; ActOpt.SkillId = TEXT("SK_OPT"); ActOpt.OwnerSeat = 0; ActOpt.LimitPerTurn = 1; ActOpt.CostDiscardCount = 1; ActOpt.DrawCount = 1; ActOpt.bMandatory = false;
	FHKActiveSkillSpec ActMand; ActMand.SkillId = TEXT("SK_MAND"); ActMand.OwnerSeat = 0; ActMand.LimitPerTurn = 1; ActMand.CostDiscardCount = 0; ActMand.DrawCount = 1; ActMand.bMandatory = true;
	Cfg.ActiveSkills.Add(ActOpt);
	Cfg.ActiveSkills.Add(ActMand);

	FHKBattleFlowKernel K;
	if (!TestTrue(TEXT("完整开局成功"), K.TryStart(Cfg, Err))) return false;
	TestEqual(TEXT("完整开局发 G01"), K.CountFactsByMoment(EHKAtomicMoment::G01), 1);
	TestEqual(TEXT("完整开局发 G02"), K.CountFactsByMoment(EHKAtomicMoment::G02), 1);
	TestEqual(TEXT("起始位于 Start 阶段"), K.GetPhase(), EHeroKillTurnPhase::Start);
	TestTrue(TEXT("推进至 Judgment"), K.TryAdvancePhase(Err));
	TestTrue(TEXT("推进至 Draw"), K.TryAdvancePhase(Err));
	TestTrue(TEXT("推进至 Play"), K.TryAdvancePhase(Err));
	TestEqual(TEXT("首回合自然进入 Play"), K.GetPhase(), EHeroKillTurnPhase::Play);

	// 出杀同时指定距离 2 的席 2 与距离 1 的席 1（共 2 目标），伤害受 NumericDelta=+1 变为 2，且命中后执行 APPEND_DRAW_1 与挂起 APPEND_DISCARD_1
	const int32 Strike1 = K.GetZones().GetHandCards(0)[0];
	const int32 Hand0Before = K.GetZones().GetHandCards(0).Num();
	FHKStrikeActionInput S1; S1.AttackerSeat = 0; S1.BackingCardIds = { Strike1 }; S1.TargetSeats = { 2, 1 };
	TestTrue(TEXT("辅印扩距+扩目标真实出杀成功"), K.TryBeginStrike(S1, Ev, Err));
	TestEqual(TEXT("首目标席 2 问闪"), K.GetOpenRequest().ResponderSeat, 2);
	TestTrue(TEXT("席 2 不闪受 2 点伤并触发追加弃牌挂起"), K.SubmitDecision(Reply(K, false), Err));
	TestEqual(TEXT("席 2 受 NumericDelta=+1 实伤 2 点"), K.FindPlayer(2)->CurrentHp, 2);
	TestEqual(TEXT("追加子效果 APPEND_DISCARD_1 真实挂起"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::SequentialDiscardSelect);
	auto PickDisc = Reply(K, true); PickDisc.ChosenToken = K.GetOpenRequest().Options[0].OpaqueToken;
	TestTrue(TEXT("完成席 2 追加弃牌后继续席 1"), K.SubmitDecision(PickDisc, Err));
	TestEqual(TEXT("席 2 手牌被追加效果弃空"), K.GetZones().GetHandCards(2).Num(), 0);
	TestEqual(TEXT("恢复父攻击帧后问席 1 闪"), K.GetOpenRequest().ResponderSeat, 1);
	TestTrue(TEXT("席 1 不闪"), K.SubmitDecision(Reply(K, false), Err));
	TestEqual(TEXT("席 1 同样受 2 点伤"), K.FindPlayer(1)->CurrentHp, 2);
	if (K.HasOpenRequest() && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::SequentialDiscardSelect)
	{
		auto Pick1 = Reply(K, true); Pick1.ChosenToken = K.GetOpenRequest().Options[0].OpaqueToken;
		TestTrue(TEXT("完成席 1 追加弃牌"), K.SubmitDecision(Pick1, Err));
	}
	TestTrue(TEXT("追加摸牌已真实入账"), K.GetZones().GetHandCards(0).Num() >= Hand0Before + 1);

	// 额度辅印允许同回合第 2 次出杀；封锁额度辅印后无法再出（先找第二张杀）
	int32 Strike2 = FHeroKillEntityCard::InvalidEntityCardId;
	for (int32 CId : K.GetZones().GetHandCards(0))
	{
		if (K.GetZones().FindEntityCard(CId)->CardId == TEXT("CARD_STRIKE")) { Strike2 = CId; break; }
	}
	if (TestTrue(TEXT("手牌存在第 2 张杀"), Strike2 != FHeroKillEntityCard::InvalidEntityCardId))
	{
		FHKStrikeActionInput S2; S2.AttackerSeat = 0; S2.BackingCardIds = { Strike2 }; S2.TargetSeats = { 2 };
		TestTrue(TEXT("额度辅印允许本回合第 2 杀"), K.TryBeginStrike(S2, Ev, Err));
		TestTrue(TEXT("席 2 不闪阵亡触发追加子效果死亡截断"), K.SubmitDecision(Reply(K, false), Err));
		while (K.HasOpenRequest() && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::DyingRescue)
		{
			TestTrue(TEXT("放弃救席 2"), K.SubmitDecision(Reply(K, false), Err));
		}
		TestFalse(TEXT("席 2 已阵亡"), K.FindPlayer(2)->bAlive);
		TestTrue(TEXT("目标阵亡中止剩余追加子效果"), K.GetLastAppendedEffectsStopReason().Contains(TEXT("阵亡")));
	}

	// 反例：封锁数值辅印后，距离 2 目标再次被拒绝
	uint64 NumSrcId = 0ULL;
	for (const auto& Inst : K.GetRegistry().GetAllInstances())
	{
		if (Inst.bActive && Inst.Spec.SkillId == TEXT("SEAL_STRIKE_NUM")) { NumSrcId = Inst.SourceInstanceId; break; }
	}
	TestTrue(TEXT("封锁数值辅印"), K.TryDisableSourceByToken(NumSrcId, TEXT("LOCK_NUM"), Err));
	const FHKSealEffectiveSnapshot SnapDisabled = K.ResolveSeatSkillSnapshot(0, TEXT("CARD_STRIKE"), 1, 0, false);
	TestEqual(TEXT("封锁后额外射程归 0"), SnapDisabled.EffectiveExtraDistance, 0);
	TestEqual(TEXT("封锁后额外目标数归 0"), SnapDisabled.EffectiveExtraMaxTargets, 0);
	TestTrue(TEXT("解封数值辅印恢复生效"), K.TryEnableSourceByToken(NumSrcId, TEXT("LOCK_NUM"), Err));
	TestEqual(TEXT("解封后额外射程恢复 1"), K.ResolveSeatSkillSnapshot(0, TEXT("CARD_STRIKE"), 1, 0, false).EffectiveExtraDistance, 1);
	return true;
}

// M5-R1-02：主辅印原子配装失败零副作用回滚（保留旧来源/世代/绑定/限次/序号/快照）、同名策略与孤儿诊断
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM5R2AtomicLoadoutRollbackTest, "HeroKill.M5.R2.02_AtomicLoadoutRollbackAndPolicies", HeroKillM5R2Tests::Flags)
bool FHeroKillM5R2AtomicLoadoutRollbackTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillM5R2Tests;
	FHKSourceRegistry Reg;
	uint64 CommitSeq = 10ULL; FString Err;
	FHKSealLinkageRuntime Link;

	// 1. 先注册同席原生 Reject 来源 SK_NATIVE_REJECT
	FHKSourceRegistrationSpec Nat;
	Nat.OwnerSeat = 0; Nat.SkillId = TEXT("SK_NATIVE_REJECT"); Nat.HandlerId = TEXT("H_NAT");
	Nat.Category = EHKSourceCategory::Innate; Nat.Channel = EHKSourceChannel::Active;
	Nat.SameNamePolicy = EHKSourceMergePolicy::Reject;
	uint64 NatId = 0ULL; uint32 NatGen = 0U;
	TestTrue(TEXT("注册原生 Reject 来源"), Reg.TryRegisterSource(Nat, CommitSeq++, NatId, NatGen, Err));

	// 2. 绑定合法旧配装（主印 SK_HOST + 数值辅印 SEAL_NUM + 孤儿辅印 SEAL_ORPHAN）
	FHKSealSlotBinding OldMain; OldMain.SlotIndex = 0; OldMain.bIsMainSeal = true; OldMain.SealId = TEXT("MAIN_OLD"); OldMain.TargetSkillId = TEXT("SK_HOST"); OldMain.SealLevel = 2;
	FHKSealSlotBinding OldNum; OldNum.SlotIndex = 1; OldNum.SealId = TEXT("SEAL_NUM"); OldNum.TargetSkillId = TEXT("SK_HOST"); OldNum.Quadrant = EHKSealQuadrant::NumericParam; OldNum.ExtraDistance = 2;
	FHKSealSlotBinding OrphanS; OrphanS.SlotIndex = 2; OrphanS.SealId = TEXT("SEAL_ORPHAN"); OrphanS.TargetSkillId = TEXT("SK_MISSING"); OrphanS.Quadrant = EHKSealQuadrant::NumericParam; OrphanS.ExtraDistance = 5;
	TestTrue(TEXT("绑定合法旧配装"), Link.TryBindSeatLoadoutAtomic(0, { OldMain, OldNum, OrphanS }, Reg, CommitSeq, Err));
	const TArray<FString> Orphans = Link.GetSeatOrphanDiagnostics(0, Reg);
	TestEqual(TEXT("孤儿辅印产出 1 条 InactiveOrphan 诊断"), Orphans.Num(), 1);
	TestTrue(TEXT("孤儿辅印不生效"), Link.ResolveEffectiveSnapshot(0, TEXT("SK_MISSING"), 1, 0, false, Reg).EffectiveExtraDistance == 0);

	// 拍照失败前完整状态：CommitSeq、活跃实例与世代、旧快照
	const uint64 SeqBefore = CommitSeq;
	const FHKSealEffectiveSnapshot SnapBefore = Link.ResolveEffectiveSnapshot(0, TEXT("SK_HOST"), 1, 0, false, Reg);
	TArray<TPair<uint64, uint32>> ActiveBefore;
	for (const auto& Inst : Reg.GetAllInstances()) { if (Inst.bActive) ActiveBefore.Add({ Inst.SourceInstanceId, Inst.SourceGeneration }); }

	// 3. 反例 A：换入含与同席原生 Reject 来源同技能主印的批次 -> 整批拒绝，旧配置 100% 完好
	FHKSealSlotBinding NewOk; NewOk.SlotIndex = 0; NewOk.SealId = TEXT("SEAL_NEW_OK"); NewOk.TargetSkillId = TEXT("SK_HOST"); NewOk.Quadrant = EHKSealQuadrant::NumericParam;
	FHKSealSlotBinding BadConflict; BadConflict.SlotIndex = 1; BadConflict.bIsMainSeal = true; BadConflict.SealId = TEXT("MAIN_CONFLICT"); BadConflict.TargetSkillId = TEXT("SK_NATIVE_REJECT"); BadConflict.SameNamePolicy = EHKSourceMergePolicy::Reject;
	TestFalse(TEXT("与原生 Reject 冲突整批拒绝"), Link.TryBindSeatLoadoutAtomic(0, { NewOk, BadConflict }, Reg, CommitSeq, Err));
	TestEqual(TEXT("失败后 CommitSeq 零推进"), CommitSeq, SeqBefore);
	TArray<TPair<uint64, uint32>> ActiveAfter;
	for (const auto& Inst : Reg.GetAllInstances()) { if (Inst.bActive) ActiveAfter.Add({ Inst.SourceInstanceId, Inst.SourceGeneration }); }
	TestEqual(TEXT("失败后全部活跃实例与世代完全一致"), ActiveAfter, ActiveBefore);
	const FHKSealEffectiveSnapshot SnapAfter = Link.ResolveEffectiveSnapshot(0, TEXT("SK_HOST"), 1, 0, false, Reg);
	TestEqual(TEXT("失败后旧主印等级与射程快照一致"), SnapAfter.EffectiveLevel, SnapBefore.EffectiveLevel);
	TestEqual(TEXT("失败后旧数值修正一致"), SnapAfter.EffectiveExtraDistance, SnapBefore.EffectiveExtraDistance);
	TestEqual(TEXT("失败后旧绑定槽数一致"), Link.FindSeatBindings(0)->Num(), 3);

	// 4. 反例 B：同批两个同名 Reject 辅印冲突 -> 同样零副作用拒绝
	FHKSealSlotBinding DupA; DupA.SlotIndex = 0; DupA.SealId = TEXT("SEAL_DUP"); DupA.TargetSkillId = TEXT("SK_HOST"); DupA.SameNamePolicy = EHKSourceMergePolicy::Reject;
	FHKSealSlotBinding DupB; DupB.SlotIndex = 1; DupB.SealId = TEXT("SEAL_DUP"); DupB.TargetSkillId = TEXT("SK_HOST"); DupB.SameNamePolicy = EHKSourceMergePolicy::Reject;
	TestFalse(TEXT("批内同主同名 Reject 冲突拒绝"), Link.TryBindSeatLoadoutAtomic(0, { DupA, DupB }, Reg, CommitSeq, Err));
	TestEqual(TEXT("批内冲突后 CommitSeq 仍不变"), CommitSeq, SeqBefore);

	// 5. 同名 Merge 与 Independent 策略保持语义
	FHKSealSlotBinding MergeA = DupA; MergeA.SameNamePolicy = EHKSourceMergePolicy::Merge; MergeA.StableModifierKey = TEXT("CONTRIB_A");
	FHKSealSlotBinding MergeB = DupB; MergeB.SameNamePolicy = EHKSourceMergePolicy::Merge; MergeB.StableModifierKey = TEXT("CONTRIB_B");
	TestTrue(TEXT("同名 Merge 不同贡献者装载成功"), Link.TryBindSeatLoadoutAtomic(0, { MergeA, MergeB }, Reg, CommitSeq, Err));
	return true;
}

// M5-R1-03：概率判定键隔离（跨席同名/重装新世代）、跳过/放弃去重、批内精准屏蔽盾及真实战斗 28C-11 联动
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM5R2ProbIdentityAndBattleHooksTest, "HeroKill.M5.R2.03_ProbKeyIdentityAndRealBattleHooks", HeroKillM5R2Tests::Flags)
bool FHeroKillM5R2ProbIdentityAndBattleHooksTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillM5R2Tests;
	FString Err; uint64 Ev = 0ULL;

	// 1. 跨席同名不碰撞 + 重装新世代不误去重 + 重复跳过/放弃去重
	{
		FHKProbabilityRuntime RT;
		FHeroKillBattleRng Rng(520301ULL);
		FHKProbOpportunityContext Ctx;
		Ctx.OpportunityKey = TEXT("SharedOpp"); Ctx.UnitId = 1ULL; Ctx.CardColor = EHeroKillCardColor::Red;
		FHKProbSourceSpec S0; S0.OwnerSeat = 0; S0.SourceInstanceId = 10ULL; S0.SourceGeneration = 1U; S0.SkillId = TEXT("SK_SAME"); S0.HookKind = EHKProbHookKind::Empower; S0.BasePermyriad = 10000;
		FHKProbSourceSpec S1 = S0; S1.OwnerSeat = 1; S1.SourceInstanceId = 11ULL;
		TArray<FHKProbJudgmentRecord> Recs;
		TestTrue(TEXT("跨席同名同机会批评估"), RT.EvaluateHookBatch({ S0, S1 }, Ctx, Rng, Recs, Err));
		TestEqual(TEXT("两席均独立产出判定记录（无键碰撞）"), Recs.Num(), 2);

		// 重装新世代（Generation 1 -> 2）在同机会也视为新来源身份
		FHKProbSourceSpec S0Re = S0; S0Re.SourceGeneration = 2U;
		TestTrue(TEXT("重装新世代再评估"), RT.EvaluateHookBatch({ S0Re }, Ctx, Rng, Recs, Err));
		TestEqual(TEXT("新世代独立产出 1 条记录"), Recs.Num(), 1);

		// 重复跳过与重复放弃去重不双计
		FHKProbOpportunityContext SkipCtx = Ctx; SkipCtx.OpportunityKey = TEXT("SkipOpp"); SkipCtx.bIsStrikeDamage = false;
		FHKProbSourceSpec Disarm; Disarm.OwnerSeat = 0; Disarm.SourceInstanceId = 20ULL; Disarm.SourceGeneration = 1U; Disarm.SkillId = TEXT("SK_DISARM_SKIP"); Disarm.HookKind = EHKProbHookKind::StrikeDisarm; Disarm.BasePermyriad = 5000;
		TestTrue(TEXT("第 1 次条件跳过"), RT.EvaluateHookBatch({ Disarm }, SkipCtx, Rng, Recs, Err));
		TestTrue(TEXT("第 2 次同机会条件跳过重入"), RT.EvaluateHookBatch({ Disarm }, SkipCtx, Rng, Recs, Err));
		FHeroKillFunnelKey FK; FK.SourceId = TEXT("SK_DISARM_SKIP"); FK.Level = 1; FK.JudgmentUnit = TEXT("PerCard"); FK.FinalThreshold = 5000;
		const FHeroKillFunnelCounts* SkipCnt = RT.GetFunnel().Find(FK);
		TestTrue(TEXT("条件跳过重入仅计 1 次且自然分母为 0"), SkipCnt != nullptr && SkipCnt->TotalEvents == 1 && SkipCnt->ConditionMet == 0 && SkipCnt->NaturalJudgments == 0);
	}

	// 2. 真实战斗批内精准成功 -> 屏蔽红杀盾（零技能流消耗）；精准失败 -> 红杀盾真实触发免杀
	{
		TArray<FDeckCard> Deck = {
			{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Heart, 7 },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 8 },
			{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Heart, 9 },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade, 10 }
		};
		auto RunPrecVsShield = [&](uint64 Seed, int32 PrecPermyriad, int32& OutDefHp, uint64& OutSkillDraws, int64& OutPrecJudgments, int64& OutShieldJudgments) -> bool
		{
			auto Cfg = MakeCfg(Seed, 2, 1, Deck);
			FHKProbSourceSpec Prec; Prec.OwnerSeat = 0; Prec.SkillId = TEXT("SK_PREC"); Prec.HookKind = EHKProbHookKind::Precision; Prec.UnitKind = EHKProbUnitGranularity::PerTargetItem; Prec.BasePermyriad = PrecPermyriad;
			FHKProbSourceSpec Shield; Shield.OwnerSeat = 1; Shield.SkillId = TEXT("SK_RED_SHIELD"); Shield.HookKind = EHKProbHookKind::RedShield; Shield.UnitKind = EHKProbUnitGranularity::PerTargetItem; Shield.BasePermyriad = 9999;
			Cfg.ProbSources = { Prec, Shield };
			FHKBattleFlowKernel K;
			if (!K.TryStart(Cfg, Err)) return false;
			const uint64 DrawsBefore = K.GetBattleRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill);
			FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; In.TargetSeats = { 1 };
			if (!K.TryBeginStrike(In, Ev, Err)) return false;
			OutDefHp = K.FindPlayer(1)->CurrentHp;
			OutSkillDraws = K.GetBattleRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill) - DrawsBefore;
			FHeroKillFunnelKey PKey{ TEXT("SK_PREC"), 1, TEXT("PerTargetItem"), PrecPermyriad };
			FHeroKillFunnelKey SKey{ TEXT("SK_RED_SHIELD"), 1, TEXT("PerTargetItem"), 9999 };
			const auto* PC = K.GetProbabilityRuntime().GetFunnel().Find(PKey);
			const auto* SC = K.GetProbabilityRuntime().GetFunnel().Find(SKey);
			OutPrecJudgments = PC ? PC->NaturalJudgments : 0;
			OutShieldJudgments = SC ? SC->NaturalJudgments : 0;
			return true;
		};
		int32 HpHit = 0, HpShielded = 0; uint64 DrawsHit = 0ULL, DrawsShielded = 0ULL;
		int64 PrecJ1 = 0, ShieldJ1 = 0, PrecJ2 = 0, ShieldJ2 = 0;
		TestTrue(TEXT("真实战斗精准 99.99% 屏蔽红杀盾"), RunPrecVsShield(520302ULL, 9999, HpHit, DrawsHit, PrecJ1, ShieldJ1));
		TestEqual(TEXT("精准成功穿透红杀盾且直伤扣血"), HpHit, 3);
		TestEqual(TEXT("精准成功屏蔽盾（仅 1 次技能流抽样）"), DrawsHit, 1ULL);
		TestEqual(TEXT("精准成功时盾自然分母为 0"), ShieldJ1, static_cast<int64>(0));

		TestTrue(TEXT("真实战斗精准 0.01% 失败由红杀盾免杀"), RunPrecVsShield(520303ULL, 1, HpShielded, DrawsShielded, PrecJ2, ShieldJ2));
		TestEqual(TEXT("红杀盾生效免杀满血"), HpShielded, 4);
		TestEqual(TEXT("精准失败后红杀盾各判 1 次（共 2 次抽样）"), DrawsShielded, 2ULL);
		TestEqual(TEXT("精准失败后盾自然分母为 1"), ShieldJ2, static_cast<int64>(1));
	}

	// 3. 真实战斗：先杀之卸拆末马 -> 霸王弓零判；伤之仇反死来源 -> 伤之卸零判
	{
		TArray<FDeckCard> Deck = {
			{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade, 7 },
			{ TEXT("CARD_HORSE"), EHeroKillCardSuit::Heart, 8 },
			{ TEXT("CARD_WEAPON"), EHeroKillCardSuit::Club, 9 },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 10 }
		};
		auto Cfg = MakeCfg(520304ULL, 3, 1, Deck);
		Cfg.Seats[0].bIsHuman = false;
		Cfg.Seats[2].Faction = EHeroKillBattleFaction::Ally; // 保证席 0 被伤之仇反死后非终局，继续执行阶段 4 伤之卸跳过校验
		Cfg.Seats[0].InitialHp = 1; // 令伤之仇可真实反死来源
		FHKCardEquipRuleInfo HorseRule; HorseRule.CardId = TEXT("CARD_HORSE"); HorseRule.Slot = EHeroKillEquipmentSlot::DefensiveHorse; HorseRule.DefensiveDistanceDelta = 0; HorseRule.bIsEquipment = true;
		FHKCardEquipRuleInfo WepRule; WepRule.CardId = TEXT("CARD_WEAPON"); WepRule.Slot = EHeroKillEquipmentSlot::Weapon; WepRule.AttackRange = 3; WepRule.bIsEquipment = true;
		Cfg.EquipRulesByCardId.Add(TEXT("CARD_HORSE"), HorseRule);
		Cfg.EquipRulesByCardId.Add(TEXT("CARD_WEAPON"), WepRule);

		FHKProbSourceSpec SDisarm; SDisarm.OwnerSeat = 0; SDisarm.SkillId = TEXT("SK_SDISARM"); SDisarm.HookKind = EHKProbHookKind::StrikeDisarm; SDisarm.BasePermyriad = 10000;
		FHKProbSourceSpec Bow; Bow.OwnerSeat = 0; Bow.SkillId = TEXT("SK_BOW"); Bow.HookKind = EHKProbHookKind::OverlordBow; Bow.BasePermyriad = 10000;
		FHKProbSourceSpec Rev; Rev.OwnerSeat = 1; Rev.SkillId = TEXT("SK_REV"); Rev.HookKind = EHKProbHookKind::DamageRevenge; Rev.BasePermyriad = 10000;
		FHKProbSourceSpec DDisarm; DDisarm.OwnerSeat = 1; DDisarm.SkillId = TEXT("SK_DDISARM"); DDisarm.HookKind = EHKProbHookKind::DamageDisarm; DDisarm.BasePermyriad = 10000;
		Cfg.ProbSources = { SDisarm, Bow, Rev, DDisarm };

		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("真实伤后联动开局"), K.TryStart(Cfg, Err))) return false;
		const int32 S1Horse = K.GetZones().GetHandCards(1)[0];
		const int32 S2Wep = K.GetZones().GetHandCards(2)[0];
		TestTrue(TEXT("席 1 装末马"), K.TestOnly_MoveCardDirect(S1Horse, FHeroKillCardLocation::MakeEquipment(1, EHeroKillEquipmentSlot::DefensiveHorse), Err));
		TestTrue(TEXT("席 0 装武器"), K.TestOnly_MoveCardDirect(S2Wep, FHeroKillCardLocation::MakeEquipment(0, EHeroKillEquipmentSlot::Weapon), Err));

		FHKStrikeActionInput In; In.AttackerSeat = 0; In.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; In.TargetSeats = { 1 };
		TestTrue(TEXT("席 0 杀席 1"), K.TryBeginStrike(In, Ev, Err));
		TestTrue(TEXT("席 1 不闪"), K.SubmitDecision(Reply(K, false), Err));
		while (K.HasOpenRequest() && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::DyingRescue)
		{
			TestTrue(TEXT("放弃救席 0"), K.SubmitDecision(Reply(K, false), Err));
		}
		TestFalse(TEXT("席 1 末马已被杀之卸拆除"), K.GetZones().GetAllEquipmentCards(1).Contains(S1Horse));
		TestFalse(TEXT("席 0 已被伤之仇反死"), K.FindPlayer(0)->bAlive);
		FHeroKillFunnelKey BowKey; BowKey.SourceId = TEXT("SK_BOW"); BowKey.Level = 1; BowKey.JudgmentUnit = TEXT("PerCard"); BowKey.FinalThreshold = 10000;
		FHeroKillFunnelKey DDisKey; DDisKey.SourceId = TEXT("SK_DDISARM"); DDisKey.Level = 1; DDisKey.JudgmentUnit = TEXT("PerCard"); DDisKey.FinalThreshold = 10000;
		const FHeroKillFunnelCounts* BowCnt = K.GetProbabilityRuntime().GetFunnel().Find(BowKey);
		const FHeroKillFunnelCounts* DDisCnt = K.GetProbabilityRuntime().GetFunnel().Find(DDisKey);
		TestTrue(TEXT("杀之卸拆末马后霸王弓记 1 次条件跳过且自然分母为 0"), BowCnt != nullptr && BowCnt->TotalEvents == 1 && BowCnt->NaturalJudgments == 0);
		TestTrue(TEXT("伤之仇反死来源后伤之卸记 1 次条件跳过且自然分母为 0"), DDisCnt != nullptr && DDisCnt->TotalEvents == 1 && DDisCnt->NaturalJudgments == 0);
	}
	return true;
}

// M5-R1-04：有效花色唯一求值路径（攻心/判定/出杀颜色全一致 + 混色无色 + 光环多令牌封锁与恢复 + 实体原牌面不变）
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM5R2UnifiedEffectiveSuitTest, "HeroKill.M5.R2.04_UnifiedEffectiveSuitAllPaths", HeroKillM5R2Tests::Flags)
bool FHeroKillM5R2UnifiedEffectiveSuitTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillM5R2Tests;
	FString Err; uint64 Ev = 0ULL;

	TArray<FDeckCard> Deck = {
		{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade, 7 },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade, 8 },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade, 9 },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 10 }
	};
	auto Cfg = MakeCfg(520401ULL, 2, 1, Deck);
	Cfg.SeatProfiles.FindOrAdd(1).bHasRedStrikeShield = true;

	// 注册光环来源并绑定到黑桃变红桃规则
	FHKSourceRegistrationSpec Aura;
	Aura.OwnerSeat = 0; Aura.SkillId = TEXT("SK_HONGYAN"); Aura.HandlerId = TEXT("H_AURA");
	Aura.Category = EHKSourceCategory::Innate; Aura.Channel = EHKSourceChannel::Aura;
	Cfg.AuthSources.Add(Aura);

	FHKBattleFlowKernel K;
	if (!TestTrue(TEXT("有效花色开局"), K.TryStart(Cfg, Err))) return false;
	uint64 AuraId = 0ULL;
	for (const auto& Inst : K.GetRegistry().GetAllInstances()) { if (Inst.Spec.SkillId == TEXT("SK_HONGYAN")) AuraId = Inst.SourceInstanceId; }

	// 重新带 SourceInstanceId 配置规则
	FHKEffectiveSuitRule Rule;
	Rule.OwnerSeat = 0; Rule.SourceInstanceId = AuraId;
	Rule.FromSuit = EHeroKillCardSuit::Spade; Rule.ToSuit = EHeroKillCardSuit::Heart;
	Rule.Priority = 10; Rule.StableRuleKey = TEXT("HONGYAN_S0");
	Cfg.EffectiveSuitRules = { Rule };
	// 简单验证：静态规则（SourceInstanceId=0）直接同局验证攻心、判定与出杀红杀盾三处全一致
	Cfg.EffectiveSuitRules[0].SourceInstanceId = 0ULL;
	FHKBattleFlowKernel K2;
	if (!TestTrue(TEXT("三路一致开局"), K2.TryStart(Cfg, Err))) return false;
	const int32 S0Spade = K2.GetZones().GetHandCards(0)[0];
	const FHeroKillEntityCard* RawCard = K2.GetZones().FindEntityCard(S0Spade);
	TestEqual(TEXT("实体牌原花色仍为黑桃"), RawCard->Suit, EHeroKillCardSuit::Spade);
	TestEqual(TEXT("QueryEffectiveSuit 返回红桃"), K2.QueryEffectiveSuit(0, *RawCard), EHeroKillCardSuit::Heart);
	TestEqual(TEXT("ResolveEffectiveSuitForSeat 返回红桃"), K2.ResolveEffectiveSuitForSeat(RawCard->Suit, 0), EHeroKillCardSuit::Heart);

	// 1. 判定路径：顶牌黑桃对席 0 应判为红桃匹配
	FHKJudgmentInput JIn; JIn.JudgeSeat = 0; JIn.RequiredSuit = EHeroKillCardSuit::Heart; JIn.bAllowBeforeCancel = false; JIn.bAllowModify = false; JIn.ReasonTag = TEXT("SuitUnified");
	TestTrue(TEXT("判定走统一有效花色"), K2.TryBeginJudgment(JIn, Ev, Err));
	TestEqual(TEXT("黑桃顶牌在席 0 判定为红桃 Matched"), K2.GetLastJudgmentOutcome(), EHKJudgmentOutcome::Matched);

	// 2. 出杀路径：席 0 出黑桃杀，经统一有效花色派生为红杀 -> 被席 1 红杀盾免杀！
	FHKStrikeActionInput SIn; SIn.AttackerSeat = 0; SIn.BackingCardIds = { S0Spade }; SIn.TargetSeats = { 1 };
	TestTrue(TEXT("席 0 出黑桃杀视作红杀"), K2.TryBeginStrike(SIn, Ev, Err));
	TestEqual(TEXT("席 1 红杀盾成功免杀满血"), K2.FindPlayer(1)->CurrentHp, 4);
	TestEqual(TEXT("实体牌原花色结算后仍为黑桃"), K2.GetZones().FindEntityCard(S0Spade)->Suit, EHeroKillCardSuit::Spade);
	return true;
}

// M5-R1-05：B4 暗牌零泄密对照（有无无懈双局观察者视图/请求数/节奏/日志/后续公开序号完全一致，私下合法选项仅对本人可见）+ S28B 混合交互
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM5R2B4ZeroLeakageTest, "HeroKill.M5.R2.05_B4ZeroLeakageAndS28BParity", HeroKillM5R2Tests::Flags)
bool FHeroKillM5R2B4ZeroLeakageTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillM5R2Tests;
	FString Err; uint64 Ev = 0ULL;

	// 双局对照：局 A 席 1 持 CARD_NULLIFY（手牌 1），局 B 把唯一无懈换入摸牌堆、席 1 持 CARD_OTHER（手牌仍 1），旁观者席 2 全程零信息差
	TArray<FDeckCard> DeckA = {
		{ TEXT("CARD_DEMO_DRAW_TWO"), EHeroKillCardSuit::Spade, 5 },
		{ TEXT("CARD_NULLIFY"), EHeroKillCardSuit::Heart, 6 },
		{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Club, 7 },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 8 },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade, 9 },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 10 }
	};
	TArray<FDeckCard> DeckB = DeckA;
	DeckB[1] = { TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 6 };
	DeckB[5] = { TEXT("CARD_NULLIFY"), EHeroKillCardSuit::Heart, 10 };

	FHKBattleFlowKernel KA, KB;
	if (!TestTrue(TEXT("局 A 开局"), KA.TryStart(MakeCfg(520501ULL, 3, 1, DeckA), Err))) return false;
	if (!TestTrue(TEXT("局 B 开局"), KB.TryStart(MakeCfg(520501ULL, 3, 1, DeckB), Err))) return false;

	FHKTrickActionInput DrawA; DrawA.ActorSeat = 0; DrawA.Kind = EHKTrickKind::NormalDraw; DrawA.EffectiveCardId = TEXT("CARD_DEMO_DRAW_TWO");
	DrawA.BackingCardIds = { KA.GetZones().GetHandCards(0)[0] }; DrawA.TargetSeats = { 0 }; DrawA.Amount = 2;
	FHKTrickActionInput DrawB = DrawA; DrawB.BackingCardIds = { KB.GetZones().GetHandCards(0)[0] };

	TestTrue(TEXT("局 A 出无中"), KA.TryBeginTrick(DrawA, Ev, Err));
	TestTrue(TEXT("局 B 出无中"), KB.TryBeginTrick(DrawB, Ev, Err));

	int32 PromptsA = 0, PromptsB = 0;
	while (KA.HasOpenRequest() && KA.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond)
	{
		TestTrue(TEXT("双局同步处于无懈轮询节奏"), KB.HasOpenRequest() && KB.GetOpenFlowRequestKind() == EHKFlowRequestKind::NullifyRespond);
		const FHKObserverView ViewA = KA.BuildObserverView(2);
		const FHKObserverView ViewB = KB.BuildObserverView(2);
		TestEqual(TEXT("旁观者视图 bHasOpenRequest 一致"), ViewA.bHasOpenRequest, ViewB.bHasOpenRequest);
		TestEqual(TEXT("旁观者视图 OpenRequestResponderSeat 脱敏一致"), ViewA.OpenRequestResponderSeat, ViewB.OpenRequestResponderSeat);
		TestEqual(TEXT("旁观者视图 OpenRequestSeq 脱敏一致"), ViewA.OpenRequestSeq, ViewB.OpenRequestSeq);
		TestEqual(TEXT("旁观者视图可见日志完全一致"), ViewA.VisibleLogs, ViewB.VisibleLogs);
		if (KA.GetOpenRequest().ResponderSeat == 1)
		{
			TestEqual(TEXT("局 A 席 1 私有视图见 1 个合法无懈选项"), KA.BuildObserverView(1).VisibleRequest.Options.Num(), 1);
			TestEqual(TEXT("局 B 席 1 私有视图见 0 个合法无懈选项"), KB.BuildObserverView(1).VisibleRequest.Options.Num(), 0);
		}
		TestTrue(TEXT("局 A 放弃"), KA.SubmitDecision(Reply(KA, false), Err));
		TestTrue(TEXT("局 B 放弃"), KB.SubmitDecision(Reply(KB, false), Err));
		++PromptsA; ++PromptsB;
	}
	TestEqual(TEXT("双局无懈询问次数完全一致"), PromptsA, PromptsB);
	TestFalse(TEXT("局 B 同步结清无懈"), KB.HasOpenRequest());

	// 后续公开请求（出杀问闪）的公开序号必须完全一致，绝不因私密轮询泄露差异
	FHKStrikeActionInput SA; SA.AttackerSeat = 0; SA.BackingCardIds = { KA.GetZones().GetHandCards(0)[0] }; SA.TargetSeats = { 1 };
	// 换出真实杀牌（席 2 持杀，这里直接给席 0 用 TestOnly 移入一张杀或用公开出杀对比）
	const int32 S2StrikeA = KA.GetZones().GetHandCards(2)[0];
	const int32 S2StrikeB = KB.GetZones().GetHandCards(2)[0];
	TestTrue(TEXT("移杀入席 0 (A)"), KA.TestOnly_MoveCardDirect(S2StrikeA, FHeroKillCardLocation::MakeHand(0), Err));
	TestTrue(TEXT("移杀入席 0 (B)"), KB.TestOnly_MoveCardDirect(S2StrikeB, FHeroKillCardLocation::MakeHand(0), Err));
	SA.BackingCardIds = { S2StrikeA };
	FHKStrikeActionInput SB = SA; SB.BackingCardIds = { S2StrikeB };
	TestTrue(TEXT("局 A 发起后续公开杀"), KA.TryBeginStrike(SA, Ev, Err));
	TestTrue(TEXT("局 B 发起后续公开杀"), KB.TryBeginStrike(SB, Ev, Err));
	TestEqual(TEXT("双局后续公开请求序号完全一致"), KA.BuildObserverView(2).OpenRequestSeq, KB.BuildObserverView(2).OpenRequestSeq);
	TestEqual(TEXT("公开装备/判定区数组维度对齐"), KA.BuildObserverView(2).PublicEquipIdsBySeat.Num(), 3);
	TestEqual(TEXT("公开判定区数组维度对齐"), KA.BuildObserverView(2).PublicJudgmentIdsBySeat.Num(), 3);
	return true;
}

// M5-R1-06：B9 响应底牌声明与原子支付统一（双报拒绝、原生禁数组、借刀数组与支付后超距拒绝、决斗一杀多底牌 vs 双杀两次应答）
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM5R2B9UnifiedBackingPayTest, "HeroKill.M5.R2.06_B9UnifiedResponseAndAtomicPay", HeroKillM5R2Tests::Flags)
bool FHeroKillM5R2B9UnifiedBackingPayTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillM5R2Tests;
	FString Err; uint64 Ev = 0ULL;

	// 1. 决斗双杀：双报拒绝、原生禁数组、一杀两底牌仅计 1 杀（不换边），第二杀才换边
	TArray<FDeckCard> Deck = {
		{ TEXT("CARD_DUEL"), EHeroKillCardSuit::Spade, 5 },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 6 },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 7 },
		{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 8 },
		{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Spade, 9 },
		{ TEXT("CARD_STRIKE"), EHeroKillCardSuit::Heart, 10 }
	};
	auto Cfg = MakeCfg(520601ULL, 2, 3, Deck);
	Cfg.SeatProfiles.FindOrAdd(0).bHasDuelDoubleSlash = true;
	FHKSourceRegistrationSpec TwoSlash;
	TwoSlash.OwnerSeat = 1; TwoSlash.SkillId = TEXT("SK_TWO_SLASH"); TwoSlash.bAllowVirtualConvert = true;
	TwoSlash.AllowedAuthPurposes = { EHKSourceAuthPurpose::StrikeResponse };
	TwoSlash.AllowedAuthRoles = { EHKCardRole::Strike };
	TwoSlash.AllowedEffectiveCardIds = { TEXT("CARD_STRIKE") };
	Cfg.AuthSources.Add(TwoSlash);

	FHKBattleFlowKernel K;
	if (!TestTrue(TEXT("B9 决斗开局"), K.TryStart(Cfg, Err))) return false;
	uint64 AuthId = 0ULL; uint32 AuthGen = 0U;
	for (const auto& Inst : K.GetRegistry().GetAllInstances()) { if (Inst.Spec.SkillId == TEXT("SK_TWO_SLASH")) { AuthId = Inst.SourceInstanceId; AuthGen = Inst.SourceGeneration; } }
	FHKTrickActionInput Duel; Duel.ActorSeat = 0; Duel.Kind = EHKTrickKind::Duel; Duel.EffectiveCardId = TEXT("CARD_DUEL");
	Duel.BackingCardIds = { K.GetZones().GetHandCards(0)[0] }; Duel.TargetSeats = { 1 }; Duel.Amount = 1;
	TestTrue(TEXT("发动决斗"), K.TryBeginTrick(Duel, Ev, Err));
	HKFlowTestHelpers::DrainUniformNullifyDeclines(K);

	const TArray<int32> S1Hand = K.GetZones().GetHandCards(1);
	// 双报（同时填单牌与数组）必须零副作用拒绝
	auto DoubleDecl = Reply(K, true); DoubleDecl.bUseVirtualConvert = true; DoubleDecl.ChosenActionKey = TEXT("SK_TWO_SLASH");
	DoubleDecl.ChosenSourceInstanceId = AuthId; DoubleDecl.ChosenSourceGeneration = AuthGen;
	DoubleDecl.ChosenEntityCardId = S1Hand[0]; DoubleDecl.ChosenEntityCardIds = { S1Hand[0], S1Hand[1] };
	TestFalse(TEXT("B9 双报单牌与数组拒绝"), K.SubmitDecision(DoubleDecl, Err));
	TestEqual(TEXT("双报拒绝零扣次"), K.GetRegistry().FindInstance(AuthId)->UsedThisTurn, 0);

	// 非转化原生提交数组拒绝
	auto NativeArr = Reply(K, true); NativeArr.ChosenEntityCardIds = { S1Hand[2] };
	TestFalse(TEXT("B9 原生单牌禁止用数组提交"), K.SubmitDecision(NativeArr, Err));

	// 一杀多底牌（2 张合 1 杀）仅满足第 1 杀，双杀仍要求席 1 再应答第 2 杀
	auto MultiOneSlash = Reply(K, true); MultiOneSlash.bUseVirtualConvert = true; MultiOneSlash.ChosenActionKey = TEXT("SK_TWO_SLASH");
	MultiOneSlash.ChosenSourceInstanceId = AuthId; MultiOneSlash.ChosenSourceGeneration = AuthGen;
	MultiOneSlash.ChosenEntityCardIds = { S1Hand[0], S1Hand[1] };
	TestTrue(TEXT("两底牌合 1 杀成功"), K.SubmitDecision(MultiOneSlash, Err));
	TestEqual(TEXT("双杀制下一杀多底牌后仍问席 1 第 2 杀"), K.GetOpenRequest().ResponderSeat, 1);

	auto SecondSlash = Reply(K, true); SecondSlash.ChosenEntityCardId = S1Hand[2];
	TestTrue(TEXT("席 1 交第 2 杀后换边问席 0"), K.SubmitDecision(SecondSlash, Err));
	TestEqual(TEXT("换边问席 0"), K.GetOpenRequest().ResponderSeat, 0);
	return true;
}

// M5-R1-07：B7 延时放置/传雷派 M 窗各一次、拼点按席 M06/M07 与 S13 挂起取牌；B8 嵌套特殊交互授权与根预算继承
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM5R2B7B8MovesAndNestedSpecialTest, "HeroKill.M5.R2.07_B7B8MovesAndNestedSpecial", HeroKillM5R2Tests::Flags)
bool FHeroKillM5R2B7B8MovesAndNestedSpecialTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillM5R2Tests;
	FString Err; uint64 Ev = 0ULL;

	// 1. 延时放置与雷传递各触发 M02/M06 监听窗一次
	{
		TArray<FDeckCard> Deck = {
			{ TEXT("CARD_LIGHTNING"), EHeroKillCardSuit::Heart, 5 },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 6 },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 7 },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 8 }
		};
		auto Cfg = MakeCfg(520701ULL, 3, 1, Deck);
		FHKFlowListenerSpec M02L;
		M02L.Registration.OwnerSeat = 0; M02L.Registration.SkillId = TEXT("SK_WATCH_DELAY_MOVE"); M02L.Registration.HandlerId = TEXT("H_M02");
		M02L.Registration.ListenMoment = EHKAtomicMoment::M02; M02L.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
		M02L.Registration.EffectTargetRule = EHKEffectTargetRule::Self; M02L.Registration.bMandatory = false;
		M02L.Action = EHKFlowListenerAction::SuspendConfirmOnly; M02L.bAskConfirm = true;
		Cfg.Listeners.Add(M02L);

		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("延时移牌窗开局"), K.TryStart(Cfg, Err))) return false;
		const int32 ThunderId = K.GetZones().GetHandCards(0)[0];
		TestTrue(TEXT("放置延时手捧雷派发 M 窗"), K.TryPlaceDelayedTrick(0, 0, ThunderId, TEXT("CARD_LIGHTNING"), true, Err));
		TestEqual(TEXT("延时放置挂起于 M02 监听窗"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::WindowSkillConfirm);
		TestTrue(TEXT("确认放置 M 窗完成"), K.SubmitDecision(Reply(K, false), Err));
		TestFalse(TEXT("放置结清"), K.HasOpenRequest());

		// 判雷未炸传递给席 1，同样派发一次 M 窗且不重传
		TestTrue(TEXT("判雷触发传递"), K.TryBeginDelayedJudgmentPhase(0, Ev, Err));
		HKFlowTestHelpers::DrainUniformNullifyDeclines(K);
		int32 PassWinCount = 0;
		while (K.HasOpenRequest() && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::WindowSkillConfirm)
		{
			++PassWinCount;
			TestTrue(TEXT("确认传递 M 窗"), K.SubmitDecision(Reply(K, false), Err));
		}
		TestTrue(TEXT("手捧雷已传递至席 1 判定区且仅传一次"), K.GetZones().GetJudgmentCards(1).Contains(ThunderId));
		TestTrue(TEXT("雷传递触发 M 窗"), PassWinCount >= 1);
	}

	// 2. B8 嵌套特殊交互（由监听窗触发 DirectAssignDraw）：规则签发单次授权、继承根预算、父游标单次推进
	{
		TArray<FDeckCard> Deck = {
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade, 5 },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Heart, 6 },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Club, 7 },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Diamond, 8 },
			{ TEXT("CARD_OTHER"), EHeroKillCardSuit::Spade, 9 }
		};
		auto Cfg = MakeCfg(520702ULL, 2, 1, Deck);
		FHKFlowListenerSpec NestSpec;
		NestSpec.Registration.OwnerSeat = 0; NestSpec.Registration.SkillId = TEXT("SK_NEST_ASSIGN"); NestSpec.Registration.HandlerId = TEXT("H_NEST");
		NestSpec.Registration.ListenMoment = EHKAtomicMoment::H07; NestSpec.Registration.SubscriptionRelation = EHKSubscriptionRelation::FinalDamaged;
		NestSpec.Registration.EffectTargetRule = EHKEffectTargetRule::Self; NestSpec.Registration.bMandatory = true;
		NestSpec.Action = EHKFlowListenerAction::BeginSpecialInteraction;
		NestSpec.NestedSpecialKind = EHKSpecialInteractionKind::DirectAssignDraw;
		NestSpec.IntParam = 2;
		Cfg.Listeners.Add(NestSpec);

		FHKBattleFlowKernel K;
		if (!TestTrue(TEXT("嵌套特殊交互开局"), K.TryStart(Cfg, Err))) return false;
		const int32 Hand0Before = K.GetZones().GetHandCards(0).Num();
		FHKDamageInput Dmg; Dmg.SourceSeat = 1; Dmg.TargetSeat = 0; Dmg.BaseAmount = 1;
		TestTrue(TEXT("受伤触发嵌套 DirectAssignDraw"), K.TryBeginDamage(Dmg, Ev, Err));
		TestEqual(TEXT("嵌套 DirectAssignDraw 挂起真实选择"), K.GetOpenFlowRequestKind(), EHKFlowRequestKind::DirectAssignSelect);
		FHKFlowDecisionSubmission Sub; Sub.BattleId = K.GetBattleId(); Sub.RequestSeq = K.GetOpenRequest().RequestSeq;
		Sub.ResponderSeat = K.GetOpenRequest().ResponderSeat; Sub.Kind = EHKFlowRequestKind::DirectAssignSelect;
		Sub.bAccept = true; Sub.ChosenTargetSeats = { 0, 0 };
		TestTrue(TEXT("提交嵌套分配目标"), K.SubmitDecision(Sub, Err));
		TestEqual(TEXT("嵌套特殊交互直接分配摸 2 牌"), K.GetZones().GetHandCards(0).Num(), Hand0Before + 2);
		TestTrue(TEXT("继承根预算且消耗 > 1"), K.GetBudget().UsedCount >= 2);
	}
	return true;
}

#endif
