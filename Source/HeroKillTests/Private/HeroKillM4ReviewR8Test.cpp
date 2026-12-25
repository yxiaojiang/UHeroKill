// 版权与工程归属：HeroKill
// 职责：固化第 8 轮新增三条独立探针（NoPeachDefinition/PeachPaymentOrder/JudgmentResumeCleanup），并补齐 #63 定义拒绝守恒、#68 同请求选牌候选失效与定义边界、#104/#105 挂起恢复和唯一底牌收尾回归。
// 依赖：AutomationTest、HKBattleFlowKernel.h。
// 生命周期边界：纯内存无头回归，零修改 HeroKillBattle.h 与既有 174 项旧测试。

#include "CoreMinimal.h"
#include "HeroKillFlowTestHelpers.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillM4ReviewR8Tests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	static FHKBattleFlowStartConfig MakeConfig(uint64 Id, const TArray<FString>& Cards, int32 Opening = 1,
		EHeroKillCardSuit DefaultSuit = EHeroKillCardSuit::Heart)
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = Id;
		Cfg.BattleSeed = Id;
		Cfg.FirstActiveSeat = 0;
		Cfg.OpeningCardsPerSeat = Opening;
		Cfg.bStartInPlayPhase = true;
		Cfg.Deck.DeckId = TEXT("DECK_M4_R8_COUNTEREXAMPLE");
		Cfg.Deck.Name = TEXT("M4 第8轮独立探针与有效断言牌表");
		Cfg.Deck.Version = TEXT("1.0");
		Cfg.Deck.bShuffle = false;
		Cfg.Deck.bAllowDiscardRecycle = true;
		for (const FString& CardId : Cards)
		{
			FHeroKillDeckEntry Entry;
			Entry.CardId = CardId;
			Entry.Suit = DefaultSuit;
			FHeroKillCardRank::TryCreatePhysical(7, Entry.Rank);
			Entry.Count = 1;
			Cfg.Deck.Entries.Add(Entry);
			++Cfg.Deck.ExpectedTotalCount;
		}
		for (int32 Seat = 0; Seat < 2; ++Seat)
		{
			FHKSeatStartConfig SeatConfig;
			SeatConfig.Seat = Seat;
			SeatConfig.Faction = (Seat == 0) ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
			SeatConfig.bIsHuman = (Seat == 0);
			SeatConfig.MaxHp = 4;
			SeatConfig.InitialHp = 4;
			Cfg.Seats.Add(SeatConfig);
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

// 1. 固化第 8 轮独立探针 NoPeachDefinition（#63：空定义表可开局，但未登记启用回复定义的主动桃必须写前拒绝且全状态守恒）
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM4ReviewR8NoPeachDefTest, "HeroKill.M4.ReviewR8.NoPeachDefinition", HeroKillM4ReviewR8Tests::Flags)
bool FHeroKillM4ReviewR8NoPeachDefTest::RunTest(const FString& Parameters)
{
	FString Err;
	// 1a. 空定义表开局兼容，真实桃主动用药拒绝且血/牌区/移牌序号/请求/根/预算/输入诊断/三路随机流全守恒
	{
		FHKBattleFlowStartConfig Cfg = HeroKillM4ReviewR8Tests::MakeConfig(99601ULL,
			{ TEXT("CARD_DEMO_PEACH"), TEXT("CARD_OTHER_1"), TEXT("CARD_OTHER_2"), TEXT("CARD_OTHER_3") }, 1);
		FHKBattleFlowKernel K;
		TestTrue(TEXT("NoPeachDefinition 空定义表应兼容开局"), K.TryStart(Cfg, Err));
		TestTrue(TEXT("设席 0 体力为 3"), K.TestOnly_SetSeatHp(0, 3, Err));

		const int32 PeachId = K.GetZones().GetHandCards(0)[0];
		const TArray<int32> Hand0Before = K.GetZones().GetHandCards(0);
		const TArray<int32> DrawBefore = K.GetZones().GetDrawPile();
		const TArray<int32> DiscardBefore = K.GetZones().GetDiscardPile();
		const uint64 MoveSeqBefore = K.GetZones().GetLastMoveSeq();
		const uint64 ReqSeqBefore = K.GetOpenRequest().RequestSeq;
		const int32 FactsBefore = K.GetPublishedFacts().Num();
		const int32 BudgetUsedBefore = K.GetBudget().UsedCount;
		const int32 BudgetResBefore = K.GetBudget().ReservedCount;
		const FString RootCmdBefore = K.GetDiagnostic().RootCommand;
		const int32 DiagSeqBefore = K.GetDiagnostic().InputSequence.Num();
		const uint64 ShuffleBefore = K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle);
		const uint64 SkillBefore = K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill);
		const uint64 AiBefore = K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::AI);

		TestFalse(TEXT("空定义表下主动使用真实桃必须写前拒绝"), K.TryPlayPeachCard(0, PeachId, { 0 }, Err));
		TestFalse(TEXT("拒绝原因应非空"), Err.IsEmpty());
		TestEqual(TEXT("席 0 体力保持 3"), K.FindPlayer(0)->CurrentHp, 3);
		TestEqual(TEXT("席 1 体力保持 4"), K.FindPlayer(1)->CurrentHp, 4);
		TestTrue(TEXT("桃底牌原样留在手牌"), K.GetZones().GetHandCards(0) == Hand0Before);
		TestTrue(TEXT("摸牌堆零变更"), K.GetZones().GetDrawPile() == DrawBefore);
		TestTrue(TEXT("弃牌堆零变更"), K.GetZones().GetDiscardPile() == DiscardBefore);
		TestEqual(TEXT("移牌序号零变更"), K.GetZones().GetLastMoveSeq(), MoveSeqBefore);
		TestFalse(TEXT("无开放请求"), K.HasOpenRequest());
		TestEqual(TEXT("请求序号零变更"), K.GetOpenRequest().RequestSeq, ReqSeqBefore);
		TestEqual(TEXT("帧栈深度为 0"), K.GetFrameStackDepth(), 0);
		TestEqual(TEXT("事实数零变更"), K.GetPublishedFacts().Num(), FactsBefore);
		TestEqual(TEXT("已用预算零变更"), K.GetBudget().UsedCount, BudgetUsedBefore);
		TestEqual(TEXT("预留预算零变更"), K.GetBudget().ReservedCount, BudgetResBefore);
		TestEqual(TEXT("根命令诊断零变更"), K.GetDiagnostic().RootCommand, RootCmdBefore);
		TestEqual(TEXT("输入诊断序列零变更"), K.GetDiagnostic().InputSequence.Num(), DiagSeqBefore);
		TestEqual(TEXT("洗牌随机流零变更"), K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle), ShuffleBefore);
		TestEqual(TEXT("技能随机流零变更"), K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill), SkillBefore);
		TestEqual(TEXT("AI随机流零变更"), K.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::AI), AiBefore);
	}

	// 1b. 非空定义表仅登记其他牌、未登记桃时同样拒绝且守恒
	{
		FHKBattleFlowStartConfig Cfg = HeroKillM4ReviewR8Tests::MakeConfig(99604ULL,
			{ TEXT("CARD_DEMO_PEACH"), TEXT("CARD_OTHER_1"), TEXT("CARD_OTHER_2"), TEXT("CARD_OTHER_3") }, 1);
		FHKCardEffectParamOverride OtherDef;
		OtherDef.bEnabled = true;
		OtherDef.Damage = 1;
		Cfg.CardEffectParamsByCardId.Add(TEXT("CARD_OTHER_1"), OtherDef);
		FHKBattleFlowKernel K;
		TestTrue(TEXT("部分定义表开局"), K.TryStart(Cfg, Err));
		TestTrue(TEXT("设席 0 体力为 3"), K.TestOnly_SetSeatHp(0, 3, Err));
		const int32 PeachId = K.GetZones().GetHandCards(0)[0];
		const uint64 MoveSeqBefore = K.GetZones().GetLastMoveSeq();
		TestFalse(TEXT("缺失桃定义的主动用药必须拒绝"), K.TryPlayPeachCard(0, PeachId, { 0 }, Err));
		TestEqual(TEXT("体力仍为 3"), K.FindPlayer(0)->CurrentHp, 3);
		TestTrue(TEXT("桃仍留在手牌"), K.GetZones().GetHandCards(0).Contains(PeachId));
		TestEqual(TEXT("移牌序号不变"), K.GetZones().GetLastMoveSeq(), MoveSeqBefore);
	}
	return true;
}

// 2. 固化第 8 轮独立探针 PeachPaymentOrder（#105：B74 末手桃先结清 M07 支付子树，再回复并等 H15 子树结清后唯一收尾；含终局中止清理）
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM4ReviewR8PeachOrderTest, "HeroKill.M4.ReviewR8.PeachPaymentOrder", HeroKillM4ReviewR8Tests::Flags)
bool FHeroKillM4ReviewR8PeachOrderTest::RunTest(const FString& Parameters)
{
	FString Err;
	// 2a. 末手桃挂起 M07 -> 挂起期仍 3 血且底牌留结算区 -> 结清 M07 后回血并挂起 H15 -> 挂起期底牌仍留结算区 -> 结清 H15 后唯一回收至弃牌堆
	{
		FHKBattleFlowStartConfig Cfg = HeroKillM4ReviewR8Tests::MakeConfig(99602ULL,
			{ TEXT("CARD_DEMO_PEACH"), TEXT("CARD_OTHER_1"), TEXT("CARD_OTHER_2"), TEXT("CARD_OTHER_3") }, 1);
		FHKCardEffectParamOverride PeachOv;
		PeachOv.bEnabled = true;
		PeachOv.Heal = 1;
		Cfg.CardEffectParamsByCardId.Add(TEXT("CARD_DEMO_PEACH"), PeachOv);

		FHKBattleFlowKernel K;
		TestTrue(TEXT("PeachPaymentOrder 开局"), K.TryStart(Cfg, Err));
		TestTrue(TEXT("设席 0 体力为 3"), K.TestOnly_SetSeatHp(0, 3, Err));

		FHKFlowListenerSpec M07Wait;
		M07Wait.Registration.Category = EHKSourceCategory::Innate;
		M07Wait.Registration.OwnerSeat = 0;
		M07Wait.Registration.SkillId = TEXT("WAIT_PEACH_COST");
		M07Wait.Registration.HandlerId = TEXT("H_WAIT_PEACH_COST");
		M07Wait.Registration.ListenMoment = EHKAtomicMoment::M07;
		M07Wait.Registration.SubscriptionRelation = EHKSubscriptionRelation::Affected;
		M07Wait.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		M07Wait.Registration.bMandatory = false;
		M07Wait.Action = EHKFlowListenerAction::SuspendConfirmOnly;
		M07Wait.bAskConfirm = true;
		uint64 M07Src = 0ULL;
		TestTrue(TEXT("注册 M07 空手确认监听"), K.TestOnly_AddListener(M07Wait, M07Src, Err));

		FHKFlowListenerSpec H15Wait;
		H15Wait.Registration.Category = EHKSourceCategory::Innate;
		H15Wait.Registration.OwnerSeat = 0;
		H15Wait.Registration.SkillId = TEXT("WAIT_PEACH_H15");
		H15Wait.Registration.HandlerId = TEXT("H_WAIT_PEACH_H15");
		H15Wait.Registration.ListenMoment = EHKAtomicMoment::H15;
		H15Wait.Registration.SubscriptionRelation = EHKSubscriptionRelation::Affected;
		H15Wait.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		H15Wait.Registration.bMandatory = false;
		H15Wait.Action = EHKFlowListenerAction::SuspendConfirmOnly;
		H15Wait.bAskConfirm = true;
		uint64 H15Src = 0ULL;
		TestTrue(TEXT("注册 H15 回复确认监听"), K.TestOnly_AddListener(H15Wait, H15Src, Err));

		const int32 PeachId = K.GetZones().GetHandCards(0)[0];
		TestTrue(TEXT("使用唯一末手桃触发 M07 挂起"), K.TryPlayPeachCard(0, PeachId, { 0 }, Err));
		TestTrue(TEXT("应挂起于 WAIT_PEACH_COST"), K.HasOpenRequest() && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::WindowSkillConfirm);
		TestEqual(TEXT("M07 挂起期间体力必须仍为 3（不得提前回复）"), K.FindPlayer(0)->CurrentHp, 3);
		TestEqual(TEXT("M07 挂起期间底牌必须仍在结算区"), K.GetZones().FindEntityCard(PeachId)->Location.Zone, EHeroKillCardZone::Settlement);
		TestEqual(TEXT("M07 挂起期间尚未发布 H15"), K.CountFactsByMoment(EHKAtomicMoment::H15), 0);
		TestEqual(TEXT("已发布 1 条 C03"), K.CountFactsByMoment(EHKAtomicMoment::C03), 1);

		// 结清 M07 支付子树 -> 执行回血并挂起 H15 子窗
		TestTrue(TEXT("放弃 WAIT_PEACH_COST 结清支付子树"), K.SubmitDecision(HeroKillM4ReviewR8Tests::MakeSub(K, false), Err));
		TestTrue(TEXT("回复后应挂起于 H15 子窗"), K.HasOpenRequest() && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::WindowSkillConfirm);
		TestEqual(TEXT("支付子树结清后体力变为 4"), K.FindPlayer(0)->CurrentHp, 4);
		TestEqual(TEXT("H15 已发布 1 次"), K.CountFactsByMoment(EHKAtomicMoment::H15), 1);
		TestEqual(TEXT("H15 子窗未结前底牌仍保留在结算区"), K.GetZones().FindEntityCard(PeachId)->Location.Zone, EHeroKillCardZone::Settlement);

		// 结清 H15 子窗 -> 唯一回收底牌入弃牌堆，全栈清零且同根
		TestTrue(TEXT("放弃 WAIT_PEACH_H15 结清回复子树"), K.SubmitDecision(HeroKillM4ReviewR8Tests::MakeSub(K, false), Err));
		TestFalse(TEXT("全流程结束无开放请求"), K.HasOpenRequest());
		TestEqual(TEXT("全栈结清"), K.GetFrameStackDepth(), 0);
		TestEqual(TEXT("底牌唯一收尾进入弃牌堆"), K.GetZones().FindEntityCard(PeachId)->Location.Zone, EHeroKillCardZone::DiscardPile);
		const uint64 RootId = K.GetPublishedFacts()[0].RootEventId;
		for (const FHKAtomicFactRecord& F : K.GetPublishedFacts())
		{
			TestEqual(TEXT("主动桃全链事实共享同一 RootEventId"), F.RootEventId, RootId);
		}
	}

	// 2b. 支付子树触发终局：立即 AbortClean，不执行后续回复或回收
	{
		FHKBattleFlowStartConfig Cfg = HeroKillM4ReviewR8Tests::MakeConfig(99605ULL,
			{ TEXT("CARD_DEMO_PEACH"), TEXT("CARD_OTHER_1"), TEXT("CARD_OTHER_2"), TEXT("CARD_OTHER_3") }, 1);
		FHKCardEffectParamOverride PeachOv;
		PeachOv.bEnabled = true;
		PeachOv.Heal = 1;
		Cfg.CardEffectParamsByCardId.Add(TEXT("CARD_DEMO_PEACH"), PeachOv);

		FHKBattleFlowKernel K;
		TestTrue(TEXT("终局清理局开局"), K.TryStart(Cfg, Err));
		TestTrue(TEXT("设席 0 体力为 1"), K.TestOnly_SetSeatHp(0, 1, Err));

		FHKFlowListenerSpec LethalM07;
		LethalM07.Registration.Category = EHKSourceCategory::Innate;
		LethalM07.Registration.OwnerSeat = 1;
		LethalM07.Registration.SkillId = TEXT("LETHAL_ON_EMPTY");
		LethalM07.Registration.HandlerId = TEXT("H_LETHAL_ON_EMPTY");
		LethalM07.Registration.ListenMoment = EHKAtomicMoment::M07;
		LethalM07.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
		LethalM07.Registration.EffectTargetRule = EHKEffectTargetRule::FactAffected;
		LethalM07.Registration.bMandatory = true;
		LethalM07.Action = EHKFlowListenerAction::DealSkillDamage;
		LethalM07.IntParam = 1;
		uint64 SrcId = 0ULL;
		TestTrue(TEXT("注册致死 M07 监听"), K.TestOnly_AddListener(LethalM07, SrcId, Err));

		const int32 PeachId = K.GetZones().GetHandCards(0)[0];
		TestTrue(TEXT("末手桃触发致死进入濒死"), K.TryPlayPeachCard(0, PeachId, { 0 }, Err));
		while (K.HasOpenRequest() && K.GetOutcome() == EHKBattleOutcome::InProgress)
		{
			TestTrue(TEXT("放弃濒死救援触发终局"), K.SubmitDecision(HeroKillM4ReviewR8Tests::MakeSub(K, false), Err));
		}
		TestEqual(TEXT("真人阵亡立即终局 EnemyWin"), K.GetOutcome(), EHKBattleOutcome::EnemyWin);
		TestEqual(TEXT("终局后帧栈清零"), K.GetFrameStackDepth(), 0);
		TestFalse(TEXT("终局后无开放请求"), K.HasOpenRequest());
		TestEqual(TEXT("终局截断不得在死亡后补发 H15"), K.CountFactsByMoment(EHKAtomicMoment::H15), 0);
	}
	return true;
}

// 3. 固化第 8 轮独立探针 JudgmentResumeCleanup（#104：判定摸牌挂起恢复后按同一父事件完成用牌实体唯一去向回收）
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM4ReviewR8JudgeResumeTest, "HeroKill.M4.ReviewR8.JudgmentResumeCleanup", HeroKillM4ReviewR8Tests::Flags)
bool FHeroKillM4ReviewR8JudgeResumeTest::RunTest(const FString& Parameters)
{
	FString Err;
	// 3a. 严格复现探针：席 1 具改判能力，主动用牌挂起 JudgeModifyCard，放弃后红判摸 2 且用牌实体进入弃牌堆
	{
		FHKBattleFlowStartConfig Cfg = HeroKillM4ReviewR8Tests::MakeConfig(99603ULL,
			{ TEXT("CARD_DEMO_JUDGMENT_DRAW"), TEXT("CARD_OTHER_1"),
			  TEXT("CARD_OTHER_2"), TEXT("CARD_OTHER_3"), TEXT("CARD_OTHER_4") }, 1, EHeroKillCardSuit::Heart);
		FHKSeatCombatProfile Prof1;
		Prof1.bHasJudgeModify = true;
		Cfg.SeatProfiles.Add(1, Prof1);

		FHKBattleFlowKernel K;
		TestTrue(TEXT("JudgmentResumeCleanup 开局"), K.TryStart(Cfg, Err));
		const int32 JDrawId = K.GetZones().GetHandCards(0)[0];
		const int32 JudgeCardId = K.GetZones().GetDrawPile()[0];
		const int32 DrawAId = K.GetZones().GetDrawPile()[1];
		const int32 DrawBId = K.GetZones().GetDrawPile()[2];

		uint64 RootEv = 0ULL;
		TestTrue(TEXT("主动使用判定摸牌挂起改判窗"), K.TryPlayJudgmentDrawCard(0, JDrawId, { 0 }, RootEv, Err));
		TestTrue(TEXT("应挂起于席 1 改判请求"), K.HasOpenRequest()
			&& K.GetOpenFlowRequestKind() == EHKFlowRequestKind::JudgeModifyCard
			&& K.GetOpenRequest().ResponderSeat == 1);
		TestEqual(TEXT("改判挂起期间用牌实体仍在结算区"), K.GetZones().FindEntityCard(JDrawId)->Location.Zone, EHeroKillCardZone::Settlement);

		// 席 1 放弃改判 -> 红判奖励 2 牌、判定牌与用牌实体全部进入弃牌堆、栈深清零
		TestTrue(TEXT("席 1 放弃改判恢复结算"), K.SubmitDecision(HeroKillM4ReviewR8Tests::MakeSub(K, false), Err));
		TestFalse(TEXT("恢复结清后无开放请求"), K.HasOpenRequest());
		TestEqual(TEXT("恢复结清后栈深为 0"), K.GetFrameStackDepth(), 0);
		TestEqual(TEXT("红判结果 Matched"), K.GetLastJudgmentOutcome(), EHKJudgmentOutcome::Matched);
		TestEqual(TEXT("席 0 红判摸到 2 张牌"), K.GetZones().GetHandCards(0).Num(), 2);
		TestTrue(TEXT("摸到预期顺序的两张牌"), K.GetZones().GetHandCards(0).Contains(DrawAId)
			&& K.GetZones().GetHandCards(0).Contains(DrawBId));
		TestEqual(TEXT("判定牌进入弃牌堆"), K.GetZones().FindEntityCard(JudgeCardId)->Location.Zone, EHeroKillCardZone::DiscardPile);
		TestEqual(TEXT("用牌实体必须完成唯一去向回收进入弃牌堆"), K.GetZones().FindEntityCard(JDrawId)->Location.Zone, EHeroKillCardZone::DiscardPile);
		for (const FHKAtomicFactRecord& F : K.GetPublishedFacts())
		{
			TestEqual(TEXT("判定摸牌挂起恢复全链共享同一 RootEventId"), F.RootEventId, RootEv);
		}
	}

	// 3b. 末手支付 M07 挂起先于翻牌判定，两级挂起依次恢复后仍完成底牌唯一回收
	{
		FHKBattleFlowStartConfig Cfg = HeroKillM4ReviewR8Tests::MakeConfig(99606ULL,
			{ TEXT("CARD_DEMO_JUDGMENT_DRAW"), TEXT("CARD_OTHER_1"),
			  TEXT("CARD_OTHER_2"), TEXT("CARD_OTHER_3"), TEXT("CARD_OTHER_4") }, 1, EHeroKillCardSuit::Heart);
		FHKSeatCombatProfile Prof1;
		Prof1.bHasJudgeModify = true;
		Cfg.SeatProfiles.Add(1, Prof1);

		FHKBattleFlowKernel K;
		TestTrue(TEXT("判定摸牌支付子树局开局"), K.TryStart(Cfg, Err));
		FHKFlowListenerSpec M07Wait;
		M07Wait.Registration.Category = EHKSourceCategory::Innate;
		M07Wait.Registration.OwnerSeat = 0;
		M07Wait.Registration.SkillId = TEXT("WAIT_JDRAW_COST");
		M07Wait.Registration.HandlerId = TEXT("H_WAIT_JDRAW_COST");
		M07Wait.Registration.ListenMoment = EHKAtomicMoment::M07;
		M07Wait.Registration.SubscriptionRelation = EHKSubscriptionRelation::Affected;
		M07Wait.Registration.EffectTargetRule = EHKEffectTargetRule::Self;
		M07Wait.Registration.bMandatory = false;
		M07Wait.Action = EHKFlowListenerAction::SuspendConfirmOnly;
		M07Wait.bAskConfirm = true;
		uint64 SrcId = 0ULL;
		TestTrue(TEXT("注册 M07 空手挂起"), K.TestOnly_AddListener(M07Wait, SrcId, Err));

		const int32 JDrawId = K.GetZones().GetHandCards(0)[0];
		uint64 RootEv = 0ULL;
		TestTrue(TEXT("末手使用判定摸牌先挂起 M07"), K.TryPlayJudgmentDrawCard(0, JDrawId, { 0 }, RootEv, Err));
		TestTrue(TEXT("先停在 M07 支付子窗"), K.HasOpenRequest() && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::WindowSkillConfirm);
		TestEqual(TEXT("支付子树未结前不得提前翻牌产 J04"), K.CountFactsByMoment(EHKAtomicMoment::J04), 0);
		TestEqual(TEXT("底牌仍在结算区"), K.GetZones().FindEntityCard(JDrawId)->Location.Zone, EHeroKillCardZone::Settlement);

		TestTrue(TEXT("放弃 M07 后进入改判窗"), K.SubmitDecision(HeroKillM4ReviewR8Tests::MakeSub(K, false), Err));
		TestTrue(TEXT("应进入席 1 改判窗"), K.HasOpenRequest() && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::JudgeModifyCard);
		TestTrue(TEXT("席 1 放弃改判完成全链"), K.SubmitDecision(HeroKillM4ReviewR8Tests::MakeSub(K, false), Err));
		TestEqual(TEXT("全栈结清"), K.GetFrameStackDepth(), 0);
		TestEqual(TEXT("摸到 2 张牌"), K.GetZones().GetHandCards(0).Num(), 2);
		TestEqual(TEXT("用牌实体最终进入弃牌堆"), K.GetZones().FindEntityCard(JDrawId)->Location.Zone, EHeroKillCardZone::DiscardPile);
	}
	return true;
}

// 4. 补齐 #68（HeroKillS19BDispatcherTest:485 & 647~709）：主动闪、禁用/缺失定义、错响应席、同请求公开装备与暗手牌离区失效、序号/历史守恒及另一有效令牌继续
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillM4ReviewR8SelectBoundariesTest, "HeroKill.M4.ReviewR8.SelectCardAndDefBoundaries", HeroKillM4ReviewR8Tests::Flags)
bool FHeroKillM4ReviewR8SelectBoundariesTest::RunTest(const FString& Parameters)
{
	FString Err;
	// 4a. 主动闪、禁用定义与缺失定义全部写前拒绝，零手牌变更、无开放请求、零事实零预算
	{
		FHKBattleFlowStartConfig Cfg = HeroKillM4ReviewR8Tests::MakeConfig(99610ULL,
			{ TEXT("CARD_DEMO_DODGE"), TEXT("CARD_OTHER_1"),
			  TEXT("CARD_DEMO_DRAW_TWO"), TEXT("CARD_OTHER_2"),
			  TEXT("CARD_DEMO_STRIKE"), TEXT("CARD_OTHER_3"),
			  TEXT("CARD_DEMO_EQUIP_MOUNT_MINUS"), TEXT("CARD_OTHER_4") }, 4);
		FHKCardEffectParamOverride DisabledDraw;
		DisabledDraw.bEnabled = false;
		Cfg.CardEffectParamsByCardId.Add(TEXT("CARD_DEMO_DRAW_TWO"), DisabledDraw);
		FHKCardEffectParamOverride DisabledStrike;
		DisabledStrike.bEnabled = false;
		Cfg.CardEffectParamsByCardId.Add(TEXT("CARD_DEMO_STRIKE"), DisabledStrike);

		FHKBattleFlowKernel K;
		TestTrue(TEXT("定义边界局开局"), K.TryStart(Cfg, Err));
		const TArray<int32> HandBefore = K.GetZones().GetHandCards(0);
		const int32 DodgeId = HandBefore[0];
		const int32 DisabledDrawId = HandBefore[1];
		const int32 DisabledStrikeId = HandBefore[2];
		const int32 MissingDefId = HandBefore[3];

		uint64 Ev = 0ULL;
		FHKStrikeActionInput DodgeStrike;
		DodgeStrike.AttackerSeat = 0; DodgeStrike.BackingCardIds = { DodgeId }; DodgeStrike.TargetSeats = { 1 };
		TestFalse(TEXT("主动打闪经杀入口必须拒绝"), K.TryBeginStrike(DodgeStrike, Ev, Err));

		FHKTrickActionInput DodgeTrick;
		DodgeTrick.ActorSeat = 0; DodgeTrick.Kind = EHKTrickKind::NormalDraw;
		DodgeTrick.EffectiveCardId = TEXT("CARD_DEMO_DODGE"); DodgeTrick.BackingCardIds = { DodgeId }; DodgeTrick.TargetSeats = { 0 }; DodgeTrick.Amount = 2;
		TestFalse(TEXT("主动打闪经锦囊入口必须拒绝"), K.TryBeginTrick(DodgeTrick, Ev, Err));
		TestFalse(TEXT("主动打闪经药入口必须拒绝"), K.TryPlayPeachCard(0, DodgeId, { 0 }, Err));
		TestFalse(TEXT("主动打闪经判定摸牌入口必须拒绝"), K.TryPlayJudgmentDrawCard(0, DodgeId, { 0 }, Ev, Err));

		FHKTrickActionInput DisDrawIn;
		DisDrawIn.ActorSeat = 0; DisDrawIn.Kind = EHKTrickKind::NormalDraw;
		DisDrawIn.EffectiveCardId = TEXT("CARD_DEMO_DRAW_TWO"); DisDrawIn.BackingCardIds = { DisabledDrawId }; DisDrawIn.TargetSeats = { 0 }; DisDrawIn.Amount = 2;
		TestFalse(TEXT("禁用无中生有定义必须拒绝"), K.TryBeginTrick(DisDrawIn, Ev, Err));

		FHKStrikeActionInput DisStrikeIn;
		DisStrikeIn.AttackerSeat = 0; DisStrikeIn.BackingCardIds = { DisabledStrikeId }; DisStrikeIn.TargetSeats = { 1 };
		TestFalse(TEXT("禁用杀定义必须拒绝"), K.TryBeginStrike(DisStrikeIn, Ev, Err));

		FHKTrickActionInput MissingIn;
		MissingIn.ActorSeat = 0; MissingIn.Kind = EHKTrickKind::NormalDraw;
		MissingIn.EffectiveCardId = TEXT("CARD_DEMO_EQUIP_MOUNT_MINUS"); MissingIn.BackingCardIds = { MissingDefId }; MissingIn.TargetSeats = { 0 }; MissingIn.Amount = 2;
		TestFalse(TEXT("缺失/非锦囊定义必须拒绝"), K.TryBeginTrick(MissingIn, Ev, Err));

		TestTrue(TEXT("全部拒绝后手牌零变更"), K.GetZones().GetHandCards(0) == HandBefore);
		TestFalse(TEXT("全部拒绝后无开放请求"), K.HasOpenRequest());
		TestEqual(TEXT("全部拒绝后零事实"), K.GetPublishedFacts().Num(), 0);
		TestEqual(TEXT("全部拒绝后零预算"), K.GetBudget().UsedCount, 0);
	}

	// 4b. 同一选牌请求内：错响应席拒绝、公开装备离区拒绝、暗手牌首槽离区旧令牌拒绝（原序号/输入诊断守恒）、另一有效暗手牌令牌继续收尾
	{
		FHKBattleFlowStartConfig Cfg = HeroKillM4ReviewR8Tests::MakeConfig(99611ULL,
			{ TEXT("CARD_DEMO_DISCARD_ONE"), TEXT("CARD_DEMO_EQUIP_MOUNT_MINUS"),
			  TEXT("CARD_OTHER_1"), TEXT("CARD_DEMO_STRIKE"),
			  TEXT("CARD_OTHER_2"), TEXT("CARD_DEMO_PEACH") }, 3);
		FHKBattleFlowKernel K;
		TestTrue(TEXT("同请求选牌边界局开局"), K.TryStart(Cfg, Err));

		const int32 DiscardTrickId = K.GetZones().GetHandCards(0)[0];
		const TArray<int32> Seat1InitHand = K.GetZones().GetHandCards(1);
		TestEqual(TEXT("席 1 开局 3 张手牌"), Seat1InitHand.Num(), 3);
		const int32 PublicEquipId = Seat1InitHand[0];
		const int32 BlindCardAId = Seat1InitHand[1];
		const int32 BlindCardBId = Seat1InitHand[2];
		TestTrue(TEXT("将席 1 首牌摆入公开进攻马装备槽"), K.TestOnly_MoveCardDirect(
			PublicEquipId, FHeroKillCardLocation::MakeEquipment(1, EHeroKillEquipmentSlot::OffensiveHorse), Err));
		TestEqual(TEXT("席 1 现持 2 张暗手牌"), K.GetZones().GetHandCards(1).Num(), 2);

		FHKTrickActionInput In;
		In.ActorSeat = 0; In.Kind = EHKTrickKind::NormalDiscardOrSteal;
		In.EffectiveCardId = TEXT("CARD_DEMO_DISCARD_ONE"); In.BackingCardIds = { DiscardTrickId };
		In.TargetSeats = { 1 }; In.Amount = 1;
		uint64 RootEv = 0ULL;
		TestTrue(TEXT("打出过拆打开选牌请求"), K.TryBeginTrick(In, RootEv, Err));
		HKFlowTestHelpers::DrainUniformNullifyDeclines(K);
		TestTrue(TEXT("应挂起于 SequentialDiscardSelect"), K.HasOpenRequest()
			&& K.GetOpenFlowRequestKind() == EHKFlowRequestKind::SequentialDiscardSelect
			&& K.GetOpenRequest().ResponderSeat == 0);

		TArray<uint64> HandTokens;
		uint64 EquipToken = 0ULL;
		int32 ObservedPublicEquipId = FHeroKillEntityCard::InvalidEntityCardId;
		for (const FHKRequestOption& Opt : K.GetOpenRequest().Options)
		{
			if (Opt.Zone == EHeroKillCardZone::Hand)
			{
				TestFalse(TEXT("暗手牌选项严禁公开"), Opt.bPublicCard);
				TestEqual(TEXT("暗手牌严禁泄漏实体 ID"), Opt.PublicEntityCardId, FHeroKillEntityCard::InvalidEntityCardId);
				HandTokens.Add(Opt.OpaqueToken);
			}
			else if (Opt.Zone == EHeroKillCardZone::Equipment)
			{
				TestTrue(TEXT("装备选项公开"), Opt.bPublicCard);
				EquipToken = Opt.OpaqueToken;
				ObservedPublicEquipId = Opt.PublicEntityCardId;
			}
		}
		TestEqual(TEXT("应签发 2 枚暗手牌不透明令牌"), HandTokens.Num(), 2);
		TestEqual(TEXT("公开装备候选实体 ID 匹配"), ObservedPublicEquipId, PublicEquipId);

		const uint64 OrigReqSeq = K.GetOpenRequest().RequestSeq;

		// (1) 错响应席拒绝且零变更
		{
			const TArray<int32> Hand1Before = K.GetZones().GetHandCards(1);
			const int32 DiagBefore = K.GetDiagnostic().InputSequence.Num();
			FHKFlowDecisionSubmission WrongSeat = HeroKillM4ReviewR8Tests::MakeSub(K, true);
			WrongSeat.ResponderSeat = 1;
			WrongSeat.ChosenToken = HandTokens[0];
			TestFalse(TEXT("错误响应席提交选牌必须拒绝"), K.SubmitDecision(WrongSeat, Err));
			TestTrue(TEXT("错席拒绝后请求保持打开"), K.HasOpenRequest());
			TestEqual(TEXT("错席拒绝后请求序号不变"), K.GetOpenRequest().RequestSeq, OrigReqSeq);
			TestEqual(TEXT("错席拒绝后诊断历史零变更"), K.GetDiagnostic().InputSequence.Num(), DiagBefore);
			TestTrue(TEXT("错席拒绝后目标手牌零变更"), K.GetZones().GetHandCards(1) == Hand1Before);
		}

		// (2) 公开装备在同一请求内离区 -> 提交该装备候选必须拒绝且零变更
		TestTrue(TEXT("夹具将公开装备移至弃牌堆"), K.TestOnly_MoveCardDirect(PublicEquipId, FHeroKillCardLocation::MakeDiscardPile(), Err));
		{
			const TArray<int32> DiscardBefore = K.GetZones().GetDiscardPile();
			const int32 DiagBefore = K.GetDiagnostic().InputSequence.Num();
			FHKFlowDecisionSubmission StaleEquip = HeroKillM4ReviewR8Tests::MakeSub(K, true);
			StaleEquip.ChosenToken = EquipToken;
			StaleEquip.ChosenEntityCardId = PublicEquipId;
			TestFalse(TEXT("已离区的公开装备候选必须拒绝"), K.SubmitDecision(StaleEquip, Err));
			TestTrue(TEXT("公开装备失效拒绝后请求仍打开"), K.HasOpenRequest());
			TestEqual(TEXT("公开装备失效拒绝后请求序号不变"), K.GetOpenRequest().RequestSeq, OrigReqSeq);
			TestEqual(TEXT("公开装备失效拒绝后诊断历史零变更"), K.GetDiagnostic().InputSequence.Num(), DiagBefore);
			TestTrue(TEXT("公开装备失效拒绝后弃牌堆零变更"), K.GetZones().GetDiscardPile() == DiscardBefore);
		}

		// (3) 暗手牌首张离区（第二张顶上首槽）-> 提交旧令牌 HandTokens[0] 必须拒绝且不得误选顶位牌，序号/历史/手牌/弃牌堆全守恒
		TestTrue(TEXT("夹具将暗手牌 A 移出席 1 手牌使 B 顶上首槽"), K.TestOnly_MoveCardDirect(BlindCardAId, FHeroKillCardLocation::MakeDiscardPile(), Err));
		{
			const TArray<int32> Hand1Before = K.GetZones().GetHandCards(1);
			const TArray<int32> DiscardBefore = K.GetZones().GetDiscardPile();
			const int32 DiagBefore = K.GetDiagnostic().InputSequence.Num();
			FHKFlowDecisionSubmission StaleHand = HeroKillM4ReviewR8Tests::MakeSub(K, true);
			StaleHand.ChosenToken = HandTokens[0];
			TestFalse(TEXT("绑定实体已离手的旧盲选令牌必须拒绝，严禁误选顶位的第二张牌"), K.SubmitDecision(StaleHand, Err));
			TestTrue(TEXT("旧令牌被拒后原请求保持打开"), K.HasOpenRequest());
			TestEqual(TEXT("旧令牌被拒后原请求序号不变"), K.GetOpenRequest().RequestSeq, OrigReqSeq);
			TestEqual(TEXT("旧令牌被拒后输入诊断历史零变更"), K.GetDiagnostic().InputSequence.Num(), DiagBefore);
			TestTrue(TEXT("旧令牌被拒后席 1 手牌仍仅含 B"), K.GetZones().GetHandCards(1) == Hand1Before && Hand1Before.Num() == 1 && Hand1Before[0] == BlindCardBId);
			TestTrue(TEXT("旧令牌被拒后弃牌堆零变更"), K.GetZones().GetDiscardPile() == DiscardBefore);
		}

		// (4) 提交另一枚仍有效的盲选令牌 HandTokens[1]（对应实体 B）-> 成功弃置并完整收尾
		{
			FHKFlowDecisionSubmission ValidHand = HeroKillM4ReviewR8Tests::MakeSub(K, true);
			ValidHand.ChosenToken = HandTokens[1];
			TestTrue(TEXT("另一枚仍有效的盲选令牌应继续完成选牌"), K.SubmitDecision(ValidHand, Err));
		}
		TestFalse(TEXT("选牌完成后请求关闭"), K.HasOpenRequest());
		TestEqual(TEXT("全栈结清"), K.GetFrameStackDepth(), 0);
		TestEqual(TEXT("席 1 剩余手牌为 0"), K.GetZones().GetHandCards(1).Num(), 0);
		TestEqual(TEXT("实体 B 进入弃牌堆"), K.GetZones().FindEntityCard(BlindCardBId)->Location.Zone, EHeroKillCardZone::DiscardPile);
	}
	return true;
}

#endif
