// 版权与工程归属：HeroKill
// 职责：永久复现并验证 Step 28A 第 1 轮全部 7 项 P1 审核结论（S28A-R1-01～07）。
// 依赖：HeroKillCore、HeroKillBattleTestAccessor、HeroKillCardPlayDispatcher 与 UE AutomationTest。
// 生命周期边界：纯内存隔离夹具，零数据库/路径依赖，禁止硬编码正式英雄 ID。

#include "CoreMinimal.h"
#include "Battle/HeroKillBattle.h"
#include "Battle/HeroKillBattleTestAccessor.h"
#include "Effects/HeroKillCardPlayDispatcher.h"
#include "Effects/HeroKillDamagePlay.h"
#include "Effects/HeroKillDelayedPlay.h"
#include "Effects/HeroKillJudgment.h"
#include "Effects/HeroKillTrickPlay.h"
#include "Misc/AutomationTest.h"

namespace HeroKillS28AR2Internal
{
	FHeroKillHeroDefinition MakeHero(const FString& Id, int32 Hp = 4)
	{
		FHeroKillHeroDefinition Hero;
		Hero.HeroId = Id;
		Hero.Name = Id;
		Hero.Faction = TEXT("君");
		Hero.MaxHp = Hp;
		Hero.InitialHp = Hp;
		Hero.MainSealSlotCount = 2;
		Hero.SupportSealSlotCount = 2;
		Hero.bEnabled = true;
		return Hero;
	}

	FHeroKillCardDefinition MakeCard(
		const FString& CardId,
		EHeroKillCardCategory Category,
		const TCHAR* HandlerId,
		const TCHAR* ParamName = nullptr,
		int32 ParamValue = 0)
	{
		FHeroKillCardDefinition Def;
		Def.CardId = CardId;
		Def.Name = CardId;
		Def.Category = Category;
		Def.Timing = TEXT("PlayPhase");
		Def.bEnabled = true;
		FHeroKillEffectSpec Effect;
		Effect.HandlerId = HandlerId;
		if (ParamName != nullptr)
		{
			Effect.Params.Add(ParamName, FHeroKillEffectParamValue::MakeInt(ParamValue));
		}
		Def.Effects.Add(MoveTemp(Effect));
		return Def;
	}

	FHeroKillBattleStartRequest MakeReq(uint64 BattleId)
	{
		FHeroKillBattleStartRequest Req;
		Req.BattleId = BattleId;
		Req.RuleSetId = TEXT("R1");
		Req.ContentVersion = TEXT("0.2.0");
		Req.BattleSeed = 28020ULL;
		Req.OpeningCardsPerSeat = 2;
		Req.DrawPerTurn = 1;
		Req.MaxRounds = 100;
		Req.EventStackBudget = 256;
		Req.HandLimitOverride = 12;
		Req.LoadoutMode = EHeroKillLoadoutMode::Official;

		FHeroKillCardDefinition Strike = MakeCard(TEXT("CARD_STRIKE"), EHeroKillCardCategory::Basic, TEXT("EFF_DEAL_DAMAGE"), TEXT("Damage"), 1);
		Strike.ResponseCardIds = { TEXT("CARD_DODGE") };
		Req.CardsById.Add(Strike.CardId, Strike);
		Req.CardsById.Add(TEXT("CARD_DODGE"), MakeCard(TEXT("CARD_DODGE"), EHeroKillCardCategory::Basic, TEXT("EFF_NONE")));

		FHeroKillCardDefinition Peach = MakeCard(TEXT("CARD_PEACH"), EHeroKillCardCategory::Basic, TEXT("EFF_HEAL_HP"), TEXT("Heal"), 1);
		Peach.Timing = TEXT("PlayPhase,Dying");
		Req.CardsById.Add(Peach.CardId, Peach);

		Req.CardsById.Add(TEXT("CARD_NULLIFY"), MakeCard(TEXT("CARD_NULLIFY"), EHeroKillCardCategory::Trick, TEXT("EFF_NONE")));
		Req.CardsById.Add(TEXT("CARD_DRAW_TRICK"), MakeCard(TEXT("CARD_DRAW_TRICK"), EHeroKillCardCategory::Trick, TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
		Req.CardsById.Add(TEXT("CARD_DUEL"), MakeCard(TEXT("CARD_DUEL"), EHeroKillCardCategory::Trick, TEXT("EFF_NONE")));
		Req.CardsById.Add(TEXT("CARD_DELAY"), MakeCard(TEXT("CARD_DELAY"), EHeroKillCardCategory::Trick, TEXT("EFF_NONE")));

		FHeroKillCardDefinition SkipDelay = MakeCard(TEXT("CARD_SKIP_DELAY"), EHeroKillCardCategory::Trick, TEXT("EFF_DELAY_JUDGMENT_SKIP_PLAY"));
		SkipDelay.MinTargets = 1;
		SkipDelay.MaxTargets = 1;
		SkipDelay.Effects[0].Params.Add(TEXT("SafeSuit"), FHeroKillEffectParamValue::MakeString(TEXT("Heart")));
		Req.CardsById.Add(SkipDelay.CardId, SkipDelay);

		FHeroKillCardDefinition Armor = MakeCard(TEXT("CARD_ARMOR"), EHeroKillCardCategory::Equipment, TEXT("EFF_NONE"));
		Armor.SubCategory = TEXT("Armor");
		Req.CardsById.Add(Armor.CardId, Armor);

		FHeroKillDeckDefinition Deck;
		Deck.DeckId = TEXT("DECK_S28A_R2");
		Deck.Name = TEXT("S28A R2 回归牌表");
		Deck.Version = TEXT("1.0");
		Deck.bShuffle = false;
		Deck.bAllowDiscardRecycle = true;
		const TArray<TPair<FString, int32>> Entries = {
			{ TEXT("CARD_STRIKE"), 12 },
			{ TEXT("CARD_DODGE"), 6 },
			{ TEXT("CARD_PEACH"), 6 },
			{ TEXT("CARD_NULLIFY"), 6 },
			{ TEXT("CARD_DRAW_TRICK"), 4 },
			{ TEXT("CARD_DUEL"), 2 },
			{ TEXT("CARD_DELAY"), 6 },
			{ TEXT("CARD_SKIP_DELAY"), 3 },
			{ TEXT("CARD_ARMOR"), 3 }
		};
		int32 Total = 0;
		int32 Rank = 1;
		for (const auto& P : Entries)
		{
			FHeroKillDeckEntry E;
			E.CardId = P.Key;
			E.Suit = EHeroKillCardSuit::Spade;
			FHeroKillCardRank::TryCreatePhysical(Rank, E.Rank);
			E.Count = P.Value;
			Total += P.Value;
			Deck.Entries.Add(E);
			Rank = (Rank % 13) + 1;
		}
		Deck.ExpectedTotalCount = Total;
		Req.Deck = Deck;

		auto AddSeat = [&Req](const FString& Id, EHeroKillBattleFaction Faction, bool bHuman)
		{
			FHeroKillBattleSeatConfig S;
			S.Hero = MakeHero(Id, 4);
			S.Faction = Faction;
			S.bIsHuman = bHuman;
			Req.Seats.Add(S);
		};
		AddSeat(TEXT("H_R2_0"), EHeroKillBattleFaction::Ally, true);
		AddSeat(TEXT("H_R2_1"), EHeroKillBattleFaction::Ally, false);
		AddSeat(TEXT("H_R2_2"), EHeroKillBattleFaction::Enemy, false);
		return Req;
	}

	int32 MoveToHand(FHeroKillBattle& Battle, const FString& CardId, int32 Seat, FString& OutErr)
	{
		for (const int32 Id : Battle.GetZones().GetDrawPile())
		{
			const FHeroKillEntityCard* C = Battle.GetZones().FindEntityCard(Id);
			if (C != nullptr && C->CardId == CardId)
			{
				if (FHeroKillBattleTestAccessor::TryArrangeCards(Battle, { Id }, FHeroKillCardLocation::MakeDrawPile(), FHeroKillCardLocation::MakeHand(Seat), OutErr))
				{
					return Id;
				}
				return 0;
			}
		}
		return 0;
	}

	bool EnterPlay(FHeroKillBattle& Battle, FString& OutErr)
	{
		// 依次推进阶段：开始 -> 判定 -> 摸牌 -> 出牌（Start -> Judgment -> Draw -> Play）。
		return Battle.TryAdvancePhase(OutErr) && Battle.TryAdvancePhase(OutErr) && Battle.TryAdvancePhase(OutErr);
	}

	FHeroKillResponse MakeResp(const FHeroKillBattle& Battle, const FString& Action, int32 CardId = 0, int32 TargetSeat = -1, const FString& Branch = FString())
	{
		const FHeroKillDecisionRequest* Req = Battle.GetOpenRequest();
		FHeroKillResponse R;
		if (Req != nullptr)
		{
			R.BattleId = Req->BattleId;
			R.RequestSeq = Req->RequestSeq;
			R.ResponderSeat = Req->ResponderSeat;
			R.Kind = Req->Kind;
		}
		R.ChosenAction = Action;
		R.EntityCardId = CardId;
		R.ChosenTargetSeat = TargetSeat;
		R.ChosenBranch = Branch;
		return R;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS28AR1To4RegressionTest,
	"HeroKill.S28A.ReviewR1.ParentResumeTransferMarksAndDuel",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS28AR1To4RegressionTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS28AR2Internal;

	// S28A-R1-01：决斗等待出杀时压入嵌套攻击，返回后原决斗请求重签新序号恢复，旧序号与子序号重放拒绝。
	{
		FHeroKillBattle Battle;
		FString Err;
		TestTrue(TEXT("R1-01 开局"), Battle.TryStart(MakeReq(28401ULL), Err));
		TestTrue(TEXT("进入出牌阶段"), EnterPlay(Battle, Err));

		const int32 DuelId = MoveToHand(Battle, TEXT("CARD_DUEL"), 0, Err);
		TestTrue(TEXT("发起决斗 0→2"), FHeroKillBattleTestAccessor::TryBeginDuelForTest(Battle, DuelId, 2, { TEXT("CARD_STRIKE") }, 1, 1, Err));
		const uint64 DuelOldSeq = Battle.GetOpenRequest()->RequestSeq;

		TestTrue(TEXT("压入嵌套攻击 2→0"), FHeroKillBattleTestAccessor::TryBeginNestedStrikeForTest(Battle, 2, 0, 1, { TEXT("CARD_DODGE") }, 0ULL, false, Err));
		const uint64 NestedSeq = Battle.GetOpenRequest()->RequestSeq;
		TestTrue(TEXT("座位 0 放弃嵌套攻击防御"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		TestEqual(TEXT("座位 0 扣 1 血"), Battle.FindPlayer(0)->CurrentHp, 3);

		TestNotNull(TEXT("原决斗请求必须恢复"), Battle.GetOpenRequest());
		if (Battle.GetOpenRequest() != nullptr)
		{
			TestEqual(TEXT("恢复类型为 DuelRespond"), static_cast<uint8>(Battle.GetOpenRequest()->Kind), static_cast<uint8>(EHeroKillRequestKind::DuelRespond));
			TestEqual(TEXT("响应方仍为 2"), Battle.GetOpenRequest()->ResponderSeat, 2);
			TestTrue(TEXT("重签全新序号"), Battle.GetOpenRequest()->RequestSeq > NestedSeq);

			FHeroKillResponse ReplayOld = MakeResp(Battle, TEXT("Pass"));
			ReplayOld.RequestSeq = DuelOldSeq;
			TestFalse(TEXT("旧决斗序号重放必拒"), Battle.TrySubmitResponse(ReplayOld, Err));

			FHeroKillResponse ReplayChild = MakeResp(Battle, TEXT("Pass"));
			ReplayChild.RequestSeq = NestedSeq;
			TestFalse(TEXT("子请求序号重放必拒"), Battle.TrySubmitResponse(ReplayChild, Err));

			TestTrue(TEXT("新序号提交放弃结束决斗"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
			TestEqual(TEXT("栈已清空"), Battle.GetEventStackDepth(), 0);
		}
	}

	// S28A-R1-02：整笔转伤濒死救回后栈深归 0、无残栈且可继续行动。
	{
		FHeroKillBattle Battle;
		FString Err;
		TestTrue(TEXT("R1-02 开局"), Battle.TryStart(MakeReq(28402ULL), Err));
		TestTrue(TEXT("进入出牌阶段"), EnterPlay(Battle, Err));

		const int32 Peach1 = MoveToHand(Battle, TEXT("CARD_PEACH"), 1, Err);
		FHeroKillDamageRequest Dmg;
		Dmg.SourceSeat = 0;
		Dmg.TargetSeat = 2;
		Dmg.BaseDamage = 4;
		TestTrue(TEXT("0 对 2 发起可转伤 4 点伤害"), FHeroKillBattleTestAccessor::TryApplyDamageWithTransferForTest(Battle, Dmg, true, false, Err));
		TestTrue(TEXT("整笔转移至 1"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Transfer"), 0, 1), Err));
		TestEqual(TEXT("进入濒死求救且先问 0"), Battle.GetOpenRequest()->ResponderSeat, 0);
		TestTrue(TEXT("座位 0 让过"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		TestTrue(TEXT("座位 1 给桃救回"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Rescue"), Peach1), Err));
		TestEqual(TEXT("救回后座位 1 为 1 血"), Battle.FindPlayer(1)->CurrentHp, 1);
		TestEqual(TEXT("救回后事件栈必须清空（无残栈）"), Battle.GetEventStackDepth(), 0);
		TestNull(TEXT("无残留请求"), Battle.GetOpenRequest());
		TestTrue(TEXT("可正常结束出牌阶段"), Battle.TryEndPlay(0, Err));
	}

	// S28A-R1-03：拒绝回传 2→1→2 且零变更；B222/B273 两方向相反标记独立重算。
	{
		FHeroKillBattle Battle;
		FString Err;
		TestTrue(TEXT("R1-03 开局"), Battle.TryStart(MakeReq(28403ULL), Err));
		TestTrue(TEXT("进入出牌阶段"), EnterPlay(Battle, Err));

		const int32 Armor1 = MoveToHand(Battle, TEXT("CARD_ARMOR"), 1, Err);
		const int32 Armor2 = MoveToHand(Battle, TEXT("CARD_ARMOR"), 2, Err);
		TestTrue(TEXT("1 装防具"), FHeroKillBattleTestAccessor::TryArrangeCards(Battle, { Armor1 }, FHeroKillCardLocation::MakeHand(1), FHeroKillCardLocation::MakeEquipment(1, EHeroKillEquipmentSlot::Armor), Err));
		TestTrue(TEXT("2 装防具"), FHeroKillBattleTestAccessor::TryArrangeCards(Battle, { Armor2 }, FHeroKillCardLocation::MakeHand(2), FHeroKillCardLocation::MakeEquipment(2, EHeroKillEquipmentSlot::Armor), Err));
		TestTrue(TEXT("0 配强命+精准"), FHeroKillBattleTestAccessor::TryAddSeatStatus(Battle, 0, TEXT("ST_STRONG_HIT_SOURCE"), 1, false, Err)
			&& FHeroKillBattleTestAccessor::TryAddSeatStatus(Battle, 0, TEXT("ST_PRECISE_SOURCE"), 1, false, Err));
		TestTrue(TEXT("2 配锁结果条件"), FHeroKillBattleTestAccessor::TryAddSeatStatus(Battle, 2, TEXT("ST_LOCK_RESULT_TARGET"), 1, false, Err));
		TestTrue(TEXT("1 配精准免疫"), FHeroKillBattleTestAccessor::TryAddSeatStatus(Battle, 1, TEXT("ST_PRECISE_IMMUNE_TARGET"), 1, false, Err));

		const int32 StrikeId = MoveToHand(Battle, TEXT("CARD_STRIKE"), 0, Err);
		TestTrue(TEXT("0 打 2"), FHeroKillBattleTestAccessor::TryBeginStrikeForTest(Battle, StrikeId, 2, 1, { TEXT("CARD_DODGE") }, 1, Err));
		TestTrue(TEXT("目标 2 命中锁结果"), Battle.GetActiveStrikeMarks().bStrongHitLocked);
		TestFalse(TEXT("锁结果时跳过防具判定"), Battle.GetActiveStrikeMarks().bArmorJudgeAvailable);

		TestTrue(TEXT("转移 2→1"), FHeroKillBattleTestAccessor::TryTransferStrikeTargetForTest(Battle, 1, Err));
		TestFalse(TEXT("新目标 1 不继承锁结果"), Battle.GetActiveStrikeMarks().bStrongHitLocked);
		TestFalse(TEXT("新目标 1 精准免疫生效"), Battle.GetActiveStrikeMarks().bPreciseActive);
		TestTrue(TEXT("新目标 1 重新启用防具判定"), Battle.GetActiveStrikeMarks().bArmorJudgeAvailable);

		const uint64 SeqAt1 = Battle.GetOpenRequest()->RequestSeq;
		TestFalse(TEXT("拒绝回传 1→2"), FHeroKillBattleTestAccessor::TryTransferStrikeTargetForTest(Battle, 2, Err));
		TestEqual(TEXT("拒绝后目标仍为 1"), Battle.GetActiveStrikeDefenderSeat(), 1);
		TestEqual(TEXT("拒绝后序号不变"), Battle.GetOpenRequest()->RequestSeq, SeqAt1);
	}

	// S28A-R1-04：决斗发起方需 1、目标需 2，多轮（2、2、0、2、2、0）第二轮目标仍需 2 张杀。
	{
		FHeroKillBattle Battle;
		FString Err;
		TestTrue(TEXT("R1-04 开局"), Battle.TryStart(MakeReq(28404ULL), Err));
		TestTrue(TEXT("进入出牌阶段"), EnterPlay(Battle, Err));

		const int32 DuelId = MoveToHand(Battle, TEXT("CARD_DUEL"), 0, Err);
		const int32 S2A = MoveToHand(Battle, TEXT("CARD_STRIKE"), 2, Err);
		const int32 S2B = MoveToHand(Battle, TEXT("CARD_STRIKE"), 2, Err);
		const int32 S2C = MoveToHand(Battle, TEXT("CARD_STRIKE"), 2, Err);
		const int32 S2D = MoveToHand(Battle, TEXT("CARD_STRIKE"), 2, Err);
		const int32 S0A = MoveToHand(Battle, TEXT("CARD_STRIKE"), 0, Err);

		TestTrue(TEXT("发起 1 对 2 决斗"), FHeroKillBattleTestAccessor::TryBeginDuelForTest(Battle, DuelId, 2, { TEXT("CARD_STRIKE") }, 1, 2, Err));
		TestTrue(TEXT("第 1 轮 2 出第 1 杀"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("PlayStrike"), S2A), Err));
		TestEqual(TEXT("仍轮到 2 补第 2 杀"), Battle.GetOpenRequest()->ResponderSeat, 2);
		TestTrue(TEXT("第 1 轮 2 出第 2 杀"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("PlayStrike"), S2B), Err));
		TestEqual(TEXT("轮到 0 出 1 杀"), Battle.GetOpenRequest()->ResponderSeat, 0);
		TestTrue(TEXT("第 1 轮 0 出 1 杀"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("PlayStrike"), S0A), Err));
		TestEqual(TEXT("第 2 轮轮到 2"), Battle.GetOpenRequest()->ResponderSeat, 2);
		TestTrue(TEXT("第 2 轮 2 出第 1 杀"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("PlayStrike"), S2C), Err));
		TestEqual(TEXT("第 2 轮仍须由 2 补第 2 杀（不得重置为 1）"), Battle.GetOpenRequest()->ResponderSeat, 2);
		TestTrue(TEXT("第 2 轮 2 出第 2 杀"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("PlayStrike"), S2D), Err));
		TestEqual(TEXT("再次轮到 0"), Battle.GetOpenRequest()->ResponderSeat, 0);
		TestTrue(TEXT("0 放弃受 1 伤结束"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		TestEqual(TEXT("座位 0 扣 1 血"), Battle.FindPlayer(0)->CurrentHp, 3);
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS28AR5To7RegressionTest,
	"HeroKill.S28A.ReviewR1.NullifyRingJudgeLockAndDelayed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS28AR5To7RegressionTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS28AR2Internal;

	// S28A-R1-05：三席多层无懈第三席反制 + 延时无懈拒错牌与前席反制机会。
	{
		FHeroKillBattle Battle;
		FString Err;
		TestTrue(TEXT("R1-05 开局"), Battle.TryStart(MakeReq(28501ULL), Err));
		TestTrue(TEXT("进入出牌阶段"), EnterPlay(Battle, Err));

		const int32 DrawId = MoveToHand(Battle, TEXT("CARD_DRAW_TRICK"), 0, Err);
		const int32 N2 = MoveToHand(Battle, TEXT("CARD_NULLIFY"), 2, Err);
		const int32 N1 = MoveToHand(Battle, TEXT("CARD_NULLIFY"), 1, Err);
		const int32 Hand2Before = Battle.GetZones().GetHandCards(2).Num();

		FHeroKillTrickTarget T;
		T.Seat = 2;
		T.EffectKind = 0;
		T.Amount = 1;
		TestTrue(TEXT("发起多层无懈锦囊"), FHeroKillBattleTestAccessor::TryBeginMultiLayerNullifyForTest(Battle, DrawId, { T }, { TEXT("CARD_NULLIFY") }, Err));
		TestTrue(TEXT("2 出第 1 层无懈"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Nullify"), N2), Err));
		TestEqual(TEXT("重开反制环先问 0"), Battle.GetOpenRequest()->ResponderSeat, 0);
		TestTrue(TEXT("0 放弃"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Resolve")), Err));
		TestEqual(TEXT("第三席 1 获得反制机会"), Battle.GetOpenRequest()->ResponderSeat, 1);
		TestTrue(TEXT("第三席 1 出第 2 层反无懈"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Nullify"), N1), Err));
		// 整环放弃（2 → 0 → 1）。
		for (int32 i = 0; i < 3; ++i)
		{
			TestTrue(TEXT("反制环放弃"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Resolve")), Err));
		}
		TestEqual(TEXT("偶数层生效摸 1 张"), Battle.GetZones().GetHandCards(2).Num(), Hand2Before);
	}

	// S28A-R1-06：翻前取消封锁同回合禁重判（回合末解除）+ 嵌套改判候选不串席 + 独立来源键。
	{
		FHeroKillBattle Battle;
		FString Err;
		TestTrue(TEXT("R1-06 开局"), Battle.TryStart(MakeReq(28502ULL), Err));
		TestTrue(TEXT("进入出牌阶段"), EnterPlay(Battle, Err));

		FHeroKillJudgmentPredicate Pred;
		Pred.bMatchSuit = true;
		Pred.Suit = EHeroKillCardSuit::Heart;
		TestTrue(TEXT("启动技能 S 判定"), FHeroKillBattleTestAccessor::TryBeginInteractiveJudgmentForTest(
			Battle, 0, EHeroKillJudgmentSourceKind::Skill, TEXT("SK_LOCK"), Pred, { 2 }, { 1 }, EHeroKillCardSuit::None, false, Err));
		TestTrue(TEXT("翻前取消 SK_LOCK"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Cancel")), Err));
		TestFalse(TEXT("同回合内必须拒绝再次启动 SK_LOCK"), FHeroKillBattleTestAccessor::TryBeginInteractiveJudgmentForTest(
			Battle, 0, EHeroKillJudgmentSourceKind::Skill, TEXT("SK_LOCK"), Pred, {}, { 1 }, EHeroKillCardSuit::None, false, Err));

		// 嵌套改判候选独立保存不串席 + 同席不同独立来源键各可改判一次。
		const int32 ModA = MoveToHand(Battle, TEXT("CARD_PEACH"), 1, Err);
		const int32 ModB = MoveToHand(Battle, TEXT("CARD_PEACH"), 1, Err);
		TestTrue(TEXT("启动外层判定（改判候选仅 {1}）"), FHeroKillBattleTestAccessor::TryBeginInteractiveJudgmentForTest(
			Battle, 0, EHeroKillJudgmentSourceKind::Skill, TEXT("SK_OUTER"), Pred, {}, { 1 }, EHeroKillCardSuit::None, false, Err));
		TestEqual(TEXT("外层改判询问 1"), Battle.GetOpenRequest()->ResponderSeat, 1);
		TestTrue(TEXT("嵌套启动内层判定（改判候选仅 {2}）"), FHeroKillBattleTestAccessor::TryBeginInteractiveJudgmentForTest(
			Battle, 0, EHeroKillJudgmentSourceKind::Skill, TEXT("SK_INNER"), Pred, {}, { 2 }, EHeroKillCardSuit::None, false, Err));
		TestEqual(TEXT("内层改判询问 2（不串席）"), Battle.GetOpenRequest()->ResponderSeat, 2);
		TestTrue(TEXT("内层 2 放弃"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		TestEqual(TEXT("弹出后恢复外层仍问 1"), Battle.GetOpenRequest()->ResponderSeat, 1);
		TestTrue(TEXT("外层 1 用来源 SRC_A 改判"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Modify"), ModA, -1, TEXT("SRC_A")), Err));
		(void)ModB;
	}

	// S28A-R1-07：雷无合法接收者留回当前持有者 1 且继续结算 OTHER；正式入口自动填 CardName 禁重。
	{
		FHeroKillBattle Battle;
		FString Err;
		TestTrue(TEXT("R1-07 开局"), Battle.TryStart(MakeReq(28503ULL), Err));
		TestTrue(TEXT("进入出牌阶段"), EnterPlay(Battle, Err));

		const int32 DelaySkip1 = MoveToHand(Battle, TEXT("CARD_SKIP_DELAY"), 0, Err);
		const int32 DelaySkip2 = MoveToHand(Battle, TEXT("CARD_SKIP_DELAY"), 0, Err);
		TestTrue(TEXT("正式入口放乐思 1"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, DelaySkip1, { 2 }, Err));
		TestFalse(TEXT("正式入口重复放同名乐思必拒"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, DelaySkip2, { 2 }, Err));

		const int32 Other1 = MoveToHand(Battle, TEXT("CARD_DELAY"), 0, Err);
		const int32 L0 = MoveToHand(Battle, TEXT("CARD_DELAY"), 0, Err);
		const int32 L1 = MoveToHand(Battle, TEXT("CARD_DELAY"), 0, Err);
		const int32 L2 = MoveToHand(Battle, TEXT("CARD_DELAY"), 0, Err);

		FHeroKillDelayedBinding BOther;
		BOther.EntityCardId = Other1;
		BOther.CardName = TEXT("OTHER");
		BOther.Predicate.bMatchSuit = true;
		BOther.Predicate.Suit = EHeroKillCardSuit::Spade;
		BOther.DrawOnSuccess = 1;
		TestTrue(TEXT("先在 1 放 OTHER"), FHeroKillBattleTestAccessor::TryPlaceDelayedForTest(Battle, BOther, 1, Err));

		auto MakeLight = [](int32 Id, int32 Origin)
		{
			FHeroKillDelayedBinding B;
			B.EntityCardId = Id;
			B.CardName = TEXT("LIGHTNING");
			B.Predicate.bMatchSuit = true;
			B.Predicate.Suit = EHeroKillCardSuit::Heart; // 必失败触发传递。
			B.bTransferOnFailOrNoCard = true;
			B.OriginSeat = Origin;
			return B;
		};
		TestTrue(TEXT("放雷到 0"), FHeroKillBattleTestAccessor::TryPlaceDelayedForTest(Battle, MakeLight(L0, 0), 0, Err));
		TestTrue(TEXT("放雷到 1（Origin=0）"), FHeroKillBattleTestAccessor::TryPlaceDelayedForTest(Battle, MakeLight(L1, 0), 1, Err));
		TestTrue(TEXT("放雷到 2"), FHeroKillBattleTestAccessor::TryPlaceDelayedForTest(Battle, MakeLight(L2, 0), 2, Err));

		// 结束 0 回合进入 1 判定阶段：雷 1 无接收者应留回持有者 1（不是 0！），且 OTHER 继续结算摸 1 张。
		TestTrue(TEXT("0 结束出牌"), Battle.TryEndPlay(0, Err));
		TestTrue(TEXT("0 进结束"), Battle.TryAdvancePhase(Err));
		TestTrue(TEXT("0 交接给 1"), Battle.TryAdvancePhase(Err));
		const int32 Hand1Before = Battle.GetZones().GetHandCards(1).Num();
		FHeroKillBattleTestAccessor::GetPhaseHookConfigMutableForTest(Battle).bEnableInteractiveJudgment = true;
		TestTrue(TEXT("1 判定多延时牌"), Battle.TryAdvancePhase(Err));
		TestTrue(TEXT("雷 1 必须留回当前持有者 1"), Battle.GetZones().GetJudgmentCards(1).Contains(L1));
		TestEqual(TEXT("座位 0 仍只有原 1 颗雷"), Battle.GetZones().GetJudgmentCards(0).Num(), 1);
		TestEqual(TEXT("OTHER 未被截断且正常结算摸 1 张"), Battle.GetZones().GetHandCards(1).Num(), Hand1Before + 1);
		TestFalse(TEXT("OTHER 已弃置离区"), Battle.GetZones().GetJudgmentCards(1).Contains(Other1));
	}

	return true;
}

namespace HeroKillS28AR3Internal
{
	using namespace HeroKillS28AR2Internal;

	FHeroKillBattleStartRequest MakeReqWithHumanSeat(uint64 BattleId, int32 HumanSeat, int32 Budget = 256)
	{
		FHeroKillBattleStartRequest Req = MakeReq(BattleId);
		Req.EventStackBudget = Budget;
		for (int32 i = 0; i < Req.Seats.Num(); ++i)
		{
			Req.Seats[i].bIsHuman = (i == HumanSeat);
		}
		return Req;
	}

	bool AdvanceToNextTurnStart(FHeroKillBattle& Battle, FString& OutErr)
	{
		// 假设当前处于 Play/Start/Judgment/Draw/Discard/End，安全推进直至 ActiveSeat 变化且 Phase == Start。
		const int32 StartSeat = Battle.GetActiveSeat();
		for (int32 Guard = 0; Guard < 12 && Battle.GetActiveSeat() == StartSeat; ++Guard)
		{
			if (Battle.GetPhase() == EHeroKillTurnPhase::Play)
			{
				if (!Battle.TryEndPlay(StartSeat, OutErr)) return false;
			}
			else
			{
				if (!Battle.TryAdvancePhase(OutErr)) return false;
			}
		}
		return Battle.GetActiveSeat() != StartSeat && Battle.GetPhase() == EHeroKillTurnPhase::Start;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS28AR2DeathBudgetOverlapTest,
	"HeroKill.S28A.ReviewR2.DeathBudgetOverlapB76B289",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS28AR2DeathBudgetOverlapTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS28AR3Internal;

	// 1. S28A-R1-01：决斗中目标阵亡（非终局）须结清底牌弹栈，禁止向死人重开出杀请求。
	{
		FHeroKillBattle Battle;
		FString Err;
		TestTrue(TEXT("R2-01A 开局"), Battle.TryStart(MakeReqWithHumanSeat(28601ULL, 0), Err));
		TestTrue(TEXT("进入出牌阶段"), EnterPlay(Battle, Err));

		const int32 DuelId = MoveToHand(Battle, TEXT("CARD_DUEL"), 0, Err);
		const int32 DiscardBefore = Battle.GetZones().GetDiscardPile().Num();
		TestTrue(TEXT("0 对 1 发起决斗"), FHeroKillBattleTestAccessor::TryBeginDuelForTest(Battle, DuelId, 1, { TEXT("CARD_STRIKE") }, 1, 1, Err));
		TestTrue(TEXT("嵌套攻击 2→1 造成 4 伤"), FHeroKillBattleTestAccessor::TryBeginNestedStrikeForTest(Battle, 2, 1, 4, { TEXT("CARD_DODGE") }, 0ULL, false, Err));
		TestTrue(TEXT("1 放弃防御进入濒死"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		TestTrue(TEXT("救援席 0 让过"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		TestTrue(TEXT("救援席 1 让过"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));

		TestFalse(TEXT("座位 1 已确认阵亡"), Battle.FindPlayer(1)->bAlive);
		TestEqual(TEXT("非终局仍继续"), static_cast<uint8>(Battle.GetMatchOutcome()), static_cast<uint8>(EHeroKillMatchOutcome::None));
		TestNull(TEXT("失效决斗绝不重开请求"), Battle.GetOpenRequest());
		TestEqual(TEXT("事件栈彻底清空"), Battle.GetEventStackDepth(), 0);
		TestTrue(TEXT("决斗底牌已弃置离结算区"), Battle.GetZones().GetDiscardPile().Contains(DuelId));
		TestTrue(TEXT("弃牌堆已增加"), Battle.GetZones().GetDiscardPile().Num() > DiscardBefore);
	}

	// 2. S28A-R1-01：预算=1 时根杀后压嵌套攻击触发 BudgetExceeded，禁止回滚重开 OpenRequest。
	{
		FHeroKillBattle Battle;
		FString Err;
		TestTrue(TEXT("R2-01B 开局（预算=1）"), Battle.TryStart(MakeReqWithHumanSeat(28602ULL, 0, 1), Err));
		TestTrue(TEXT("进入出牌阶段"), EnterPlay(Battle, Err));

		const int32 StrikeId = MoveToHand(Battle, TEXT("CARD_STRIKE"), 0, Err);
		TestTrue(TEXT("根杀消耗预算 1"), FHeroKillBattleTestAccessor::TryBeginStrikeForTest(Battle, StrikeId, 2, 1, { TEXT("CARD_DODGE") }, 1, Err));
		TestFalse(TEXT("压子攻击必触发超限失败"), FHeroKillBattleTestAccessor::TryBeginNestedStrikeForTest(Battle, 2, 0, 1, { TEXT("CARD_DODGE") }, 0ULL, false, Err));
		TestEqual(TEXT("结局为 BudgetExceeded"), static_cast<uint8>(Battle.GetMatchOutcome()), static_cast<uint8>(EHeroKillMatchOutcome::BudgetExceeded));
		TestNull(TEXT("超限后 GetOpenRequest 必为空"), Battle.GetOpenRequest());
	}

	// 3. S28A-R1-01：真实反击回原伤害窗口再补刀 + 求药前打断恢复重签。
	{
		FHeroKillBattle Battle;
		FString Err;
		TestTrue(TEXT("R2-01C 开局"), Battle.TryStart(MakeReqWithHumanSeat(28603ULL, 0), Err));
		TestTrue(TEXT("进入出牌阶段"), EnterPlay(Battle, Err));

		const int32 StrikeId = MoveToHand(Battle, TEXT("CARD_STRIKE"), 0, Err);
		TestTrue(TEXT("发起外层攻击 0→2"), FHeroKillBattleTestAccessor::TryBeginStrikeForTest(Battle, StrikeId, 2, 1, { TEXT("CARD_DODGE") }, 1, Err));
		// 模拟防御期间登记补刀并插入反击子攻击。
		FHeroKillBattleTestAccessor::ScheduleStrikeFollowupForTest(Battle, TEXT("CARD_STRIKE"));
		TestTrue(TEXT("反击嵌套 2→0"), FHeroKillBattleTestAccessor::TryBeginNestedStrikeForTest(Battle, 2, 0, 1, { TEXT("CARD_DODGE") }, 0ULL, false, Err));
		TestTrue(TEXT("0 放弃反击扣 1 血"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		TestEqual(TEXT("0 血量降为 3"), Battle.FindPlayer(0)->CurrentHp, 3);
		TestNotNull(TEXT("外层防御恢复"), Battle.GetOpenRequest());
		TestTrue(TEXT("2 放弃外层防御扣 1 血并触发补刀"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		TestEqual(TEXT("2 血量降为 3"), Battle.FindPlayer(2)->CurrentHp, 3);
		TestNotNull(TEXT("补刀防御请求打开"), Battle.GetOpenRequest());
		TestEqual(TEXT("补刀目标仍为 2"), Battle.GetOpenRequest()->ResponderSeat, 2);
		TestTrue(TEXT("2 放弃补刀再扣 1 血"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		TestEqual(TEXT("2 血量降为 2"), Battle.FindPlayer(2)->CurrentHp, 2);
		TestEqual(TEXT("补刀后栈清空"), Battle.GetEventStackDepth(), 0);

		// 求药前打断：2 濒死求药挂起期间被嵌套攻击 1→0 打断，返回后重签新序号恢复求药。
		FHeroKillDamageRequest Lethal;
		Lethal.SourceSeat = 0;
		Lethal.TargetSeat = 2;
		Lethal.BaseDamage = 2;
		TestTrue(TEXT("2 受到致命 2 伤进入求药"), FHeroKillBattleTestAccessor::ApplyDamageForTest(Battle, Lethal, Err));
		TestEqual(TEXT("求药挂起于座位 2"), static_cast<uint8>(Battle.GetOpenRequest()->Kind), static_cast<uint8>(EHeroKillRequestKind::DyingRescue));
		const uint64 OldDyingSeq = Battle.GetOpenRequest()->RequestSeq;
		TestTrue(TEXT("求药期间压入打断攻击 1→0"), FHeroKillBattleTestAccessor::TryBeginNestedStrikeForTest(Battle, 1, 0, 1, { TEXT("CARD_DODGE") }, 0ULL, false, Err));
		const uint64 ChildSeq = Battle.GetOpenRequest()->RequestSeq;
		TestTrue(TEXT("0 放弃打断攻击"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		TestNotNull(TEXT("求药窗口恢复"), Battle.GetOpenRequest());
		if (Battle.GetOpenRequest() != nullptr)
		{
			TestEqual(TEXT("恢复类型为 DyingRescue"), static_cast<uint8>(Battle.GetOpenRequest()->Kind), static_cast<uint8>(EHeroKillRequestKind::DyingRescue));
			TestTrue(TEXT("求药重签新序号"), Battle.GetOpenRequest()->RequestSeq > ChildSeq);
			FHeroKillResponse ReplayDying = MakeResp(Battle, TEXT("Pass"));
			ReplayDying.RequestSeq = OldDyingSeq;
			TestFalse(TEXT("旧求药序号重放必拒"), Battle.TrySubmitResponse(ReplayDying, Err));
			TestTrue(TEXT("2 放弃求药阵亡判 AllyWin"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		}
		TestEqual(TEXT("敌方全灭 AllyWin"), static_cast<uint8>(Battle.GetMatchOutcome()), static_cast<uint8>(EHeroKillMatchOutcome::AllyWin));
		TestEqual(TEXT("终局后栈清空"), Battle.GetEventStackDepth(), 0);
	}

	// 4. S28A-R1-03 (B274)：同源重叠两刀 {1,1} 单底牌一次结算 + 每项独立转移链 + 独立标记重算。
	{
		FHeroKillBattle Battle;
		FString Err;
		TestTrue(TEXT("R2-03A 开局"), Battle.TryStart(MakeReqWithHumanSeat(28604ULL, 0), Err));
		TestTrue(TEXT("进入出牌阶段"), EnterPlay(Battle, Err));

		const int32 Armor1 = MoveToHand(Battle, TEXT("CARD_ARMOR"), 1, Err);
		TestTrue(TEXT("1 装防具"), FHeroKillBattleTestAccessor::TryArrangeCards(
			Battle, { Armor1 }, FHeroKillCardLocation::MakeHand(1),
			FHeroKillCardLocation::MakeEquipment(1, EHeroKillEquipmentSlot::Armor), Err));
		const int32 StrikeId = MoveToHand(Battle, TEXT("CARD_STRIKE"), 0, Err);
		const int32 DiscardBefore = Battle.GetZones().GetDiscardPile().Num();

		TestTrue(TEXT("单张杀发起重叠两刀 {1,1}"), FHeroKillBattleTestAccessor::TryBeginMultiTargetStrikeForTest(
			Battle, StrikeId, { 1, 1 }, 1, { TEXT("CARD_DODGE") }, 1, false, Err));
		TestTrue(TEXT("第 1 刀目标 1 具备防具判定"), Battle.GetActiveStrikeMarks().bArmorJudgeAvailable);
		TestTrue(TEXT("第 1 刀转移 1→2"), FHeroKillBattleTestAccessor::TryTransferStrikeTargetForTest(Battle, 2, Err));
		TestFalse(TEXT("第 1 刀新目标 2 无防具"), Battle.GetActiveStrikeMarks().bArmorJudgeAvailable);
		TestFalse(TEXT("第 1 刀禁回传 2→1"), FHeroKillBattleTestAccessor::TryTransferStrikeTargetForTest(Battle, 1, Err));
		TestTrue(TEXT("第 1 刀 2 放弃受 1 伤"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		TestEqual(TEXT("第 1 刀后 2 血量为 3"), Battle.FindPlayer(2)->CurrentHp, 3);
		// 底牌必须仍留在结算区等待第 2 刀完成，绝不提前弃置。
		TestFalse(TEXT("第 1 刀后底牌未提前弃置"), Battle.GetZones().GetDiscardPile().Contains(StrikeId));

		TestNotNull(TEXT("第 2 刀自动开启"), Battle.GetOpenRequest());
		TestEqual(TEXT("第 2 刀仍指向座位 1"), Battle.GetOpenRequest()->ResponderSeat, 1);
		TestTrue(TEXT("第 2 刀重新计算目标 1 防具"), Battle.GetActiveStrikeMarks().bArmorJudgeAvailable);
		TestTrue(TEXT("第 2 刀独立转移链允许再次 1→2"), FHeroKillBattleTestAccessor::TryTransferStrikeTargetForTest(Battle, 2, Err));
		TestTrue(TEXT("第 2 刀 2 放弃再受 1 伤"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		TestEqual(TEXT("第 2 刀后 2 血量为 2"), Battle.FindPlayer(2)->CurrentHp, 2);
		TestEqual(TEXT("单张底牌仅弃置一次"), Battle.GetZones().GetDiscardPile().Num(), DiscardBefore + 1);
		TestTrue(TEXT("底牌已入弃牌堆"), Battle.GetZones().GetDiscardPile().Contains(StrikeId));
		TestEqual(TEXT("栈已清空"), Battle.GetEventStackDepth(), 0);
	}

	// 5. S28A-R1-03 (B76)：首刀反击杀死非真人发起者（非终局）后立即中止第 2 刀；B289 豁免仅在非终局继续。
	{
		FHeroKillBattle Battle;
		FString Err;
		// 座位 2 为真人友方，座位 0 为 AI 友方发起者，座位 1 为敌方。
		FHeroKillBattleStartRequest Req = MakeReqWithHumanSeat(28605ULL, 2);
		Req.Seats[2].Faction = EHeroKillBattleFaction::Ally;
		Req.Seats[1].Faction = EHeroKillBattleFaction::Enemy;
		TestTrue(TEXT("R2-03B 开局"), Battle.TryStart(Req, Err));
		TestTrue(TEXT("进入出牌阶段"), EnterPlay(Battle, Err));

		const int32 StrikeId = MoveToHand(Battle, TEXT("CARD_STRIKE"), 0, Err);
		TestTrue(TEXT("0 发起重叠两刀 {1,1}"), FHeroKillBattleTestAccessor::TryBeginMultiTargetStrikeForTest(
			Battle, StrikeId, { 1, 1 }, 1, { TEXT("CARD_DODGE") }, 1, false, Err));
		TestTrue(TEXT("首刀反击 1→0 致命 4 伤"), FHeroKillBattleTestAccessor::TryBeginNestedStrikeForTest(Battle, 1, 0, 4, { TEXT("CARD_DODGE") }, 0ULL, false, Err));
		TestTrue(TEXT("0 放弃防御进濒死"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		TestTrue(TEXT("友方 0 让过"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		TestTrue(TEXT("真人友方 2 让过"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		TestFalse(TEXT("发起者 0 已阵亡"), Battle.FindPlayer(0)->bAlive);
		TestEqual(TEXT("非终局继续"), static_cast<uint8>(Battle.GetMatchOutcome()), static_cast<uint8>(EHeroKillMatchOutcome::None));
		TestTrue(TEXT("首刀继续收尾"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		TestEqual(TEXT("首刀已落地，座位 1 血量 3"), Battle.FindPlayer(1)->CurrentHp, 3);
		TestNull(TEXT("B76 中止第 2 刀，无残留请求"), Battle.GetOpenRequest());
		TestEqual(TEXT("B76 后事件栈清空"), Battle.GetEventStackDepth(), 0);
	}
	{
		// B289 非终局例外：发起者死亡后第 2 刀仍继续结算；若改为真人死触发终局则立即中止。
		FHeroKillBattle Battle;
		FString Err;
		FHeroKillBattleStartRequest Req = MakeReqWithHumanSeat(28606ULL, 2);
		Req.Seats[2].Faction = EHeroKillBattleFaction::Ally;
		Req.Seats[1].Faction = EHeroKillBattleFaction::Enemy;
		TestTrue(TEXT("R2-03C 开局（B289）"), Battle.TryStart(Req, Err));
		TestTrue(TEXT("进入出牌阶段"), EnterPlay(Battle, Err));

		const int32 StrikeId = MoveToHand(Battle, TEXT("CARD_STRIKE"), 0, Err);
		TestTrue(TEXT("0 发起 B289 豁免两刀 {1,1}"), FHeroKillBattleTestAccessor::TryBeginMultiTargetStrikeForTest(
			Battle, StrikeId, { 1, 1 }, 1, { TEXT("CARD_DODGE") }, 1, true, Err));
		TestTrue(TEXT("反击杀死非真人发起者 0"), FHeroKillBattleTestAccessor::TryBeginNestedStrikeForTest(Battle, 1, 0, 4, { TEXT("CARD_DODGE") }, 0ULL, false, Err));
		TestTrue(TEXT("0 放弃防御"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		TestTrue(TEXT("0 让过"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		TestTrue(TEXT("2 让过"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		TestTrue(TEXT("首刀落地"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		TestNotNull(TEXT("B289 非终局例外：第 2 刀继续询问"), Battle.GetOpenRequest());
		TestTrue(TEXT("第 2 刀落地"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		TestEqual(TEXT("座位 1 累计承受两刀降至 2 血"), Battle.FindPlayer(1)->CurrentHp, 2);
		TestEqual(TEXT("栈清空"), Battle.GetEventStackDepth(), 0);
	}
	{
		// 终局始终优先于 B289：真人发起者阵亡判 EnemyWin，第 2 刀绝不继续。
		FHeroKillBattle Battle;
		FString Err;
		TestTrue(TEXT("R2-03D 开局（终局优先）"), Battle.TryStart(MakeReqWithHumanSeat(28607ULL, 0), Err));
		TestTrue(TEXT("进入出牌阶段"), EnterPlay(Battle, Err));

		const int32 StrikeId = MoveToHand(Battle, TEXT("CARD_STRIKE"), 0, Err);
		TestTrue(TEXT("真人 0 发起 B289 豁免两刀 {2,2}"), FHeroKillBattleTestAccessor::TryBeginMultiTargetStrikeForTest(
			Battle, StrikeId, { 2, 2 }, 1, { TEXT("CARD_DODGE") }, 1, true, Err));
		TestTrue(TEXT("反击致命真人 0"), FHeroKillBattleTestAccessor::TryBeginNestedStrikeForTest(Battle, 2, 0, 4, { TEXT("CARD_DODGE") }, 0ULL, false, Err));
		TestTrue(TEXT("0 放弃防御"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		TestTrue(TEXT("0 让过"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		TestTrue(TEXT("1 让过"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		TestEqual(TEXT("真人死亡立即判 EnemyWin"), static_cast<uint8>(Battle.GetMatchOutcome()), static_cast<uint8>(EHeroKillMatchOutcome::EnemyWin));
		TestNull(TEXT("终局优先于 B289，无任何请求"), Battle.GetOpenRequest());
		TestEqual(TEXT("终局后事件栈清空"), Battle.GetEventStackDepth(), 0);
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS28AR2JudgeSourcesOrderB132Test,
	"HeroKill.S28A.ReviewR2.JudgeSourcesCancelOrderAndB132",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS28AR2JudgeSourcesOrderB132Test::RunTest(const FString& Parameters)
{
	using namespace HeroKillS28AR3Internal;

	// 1. S28A-R1-06：同席双来源、异席同名来源、同一实例拒重与回合末解除封锁。
	{
		FHeroKillBattle Battle;
		FString Err;
		TestTrue(TEXT("R2-06 开局"), Battle.TryStart(MakeReqWithHumanSeat(28608ULL, 0), Err));
		TestTrue(TEXT("进入出牌阶段"), EnterPlay(Battle, Err));

		FHeroKillJudgmentPredicate Pred;
		Pred.bMatchSuit = true;
		Pred.Suit = EHeroKillCardSuit::Heart;

		// 回合末解除封锁。
		TestTrue(TEXT("启动 SK_LOCK"), FHeroKillBattleTestAccessor::TryBeginInteractiveJudgmentForTest(
			Battle, 0, EHeroKillJudgmentSourceKind::Skill, TEXT("SK_LOCK"), Pred, { 2 }, {}, EHeroKillCardSuit::None, false, Err));
		TestTrue(TEXT("取消 SK_LOCK"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Cancel")), Err));
		TestTrue(TEXT("同回合已封锁"), Battle.IsJudgmentSourceDisabledThisTurn(0, TEXT("SK_LOCK")));
		TestTrue(TEXT("推进至下一回合"), AdvanceToNextTurnStart(Battle, Err));
		TestFalse(TEXT("回合末已解除 SK_LOCK 封锁"), Battle.IsJudgmentSourceDisabledThisTurn(0, TEXT("SK_LOCK")));
		TestTrue(TEXT("新回合可重新启动 SK_LOCK"), FHeroKillBattleTestAccessor::TryBeginInteractiveJudgmentForTest(
			Battle, 0, EHeroKillJudgmentSourceKind::Skill, TEXT("SK_LOCK"), Pred, {}, {}, EHeroKillCardSuit::None, false, Err));

		// 同席双来源 {1, SRC_A}, {1, SRC_B} + 异席同名 {2, SRC_A} + 同一实例拒重。
		const int32 Mod1A = MoveToHand(Battle, TEXT("CARD_PEACH"), 1, Err);
		const int32 Mod1B = MoveToHand(Battle, TEXT("CARD_PEACH"), 1, Err);
		const int32 Mod2A = MoveToHand(Battle, TEXT("CARD_PEACH"), 2, Err);
		const TArray<FHeroKillJudgmentModifySource> Sources = {
			{ 1, TEXT("SRC_A") },
			{ 1, TEXT("SRC_B") },
			{ 2, TEXT("SRC_A") }
		};
		TestTrue(TEXT("启动显式独立来源判定"), FHeroKillBattleTestAccessor::TryBeginInteractiveJudgmentWithSourcesForTest(
			Battle, 0, EHeroKillJudgmentSourceKind::Skill, TEXT("SK_MULTI"), Pred, {}, Sources, EHeroKillCardSuit::None, false, Err));
		TestEqual(TEXT("先问 1 的 SRC_A"), Battle.GetOpenRequest()->ResponderSeat, 1);
		TestEqual(TEXT("来源标识 SRC_A"), Battle.GetOpenRequest()->JudgmentModifySourceId, FString(TEXT("SRC_A")));
		TestTrue(TEXT("1 用 SRC_A 改判"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Modify"), Mod1A, -1, TEXT("SRC_A")), Err));

		TestEqual(TEXT("次问 1 的 SRC_B"), Battle.GetOpenRequest()->ResponderSeat, 1);
		TestEqual(TEXT("来源标识 SRC_B"), Battle.GetOpenRequest()->JudgmentModifySourceId, FString(TEXT("SRC_B")));
		const uint64 SeqBeforeDup = Battle.GetOpenRequest()->RequestSeq;
		TestFalse(TEXT("同一实例 SRC_A 重复改判必拒"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Modify"), Mod1B, -1, TEXT("SRC_A")), Err));
		TestEqual(TEXT("拒重后序号不变"), Battle.GetOpenRequest()->RequestSeq, SeqBeforeDup);
		TestTrue(TEXT("拒重后 Mod1B 仍在手牌"), Battle.GetZones().GetHandCards(1).Contains(Mod1B));
		TestTrue(TEXT("1 用独立来源 SRC_B 改判成功"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Modify"), Mod1B, -1, TEXT("SRC_B")), Err));

		TestEqual(TEXT("再问 2 的 SRC_A（异席同名）"), Battle.GetOpenRequest()->ResponderSeat, 2);
		TestTrue(TEXT("2 用同名 SRC_A 改判不被误拒"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Modify"), Mod2A, -1, TEXT("SRC_A")), Err));
		TestEqual(TEXT("改判收尾栈清空"), Battle.GetEventStackDepth(), 0);
	}

	// 2. S28A-R1-07：1 先放 A 再放 B，按 B、A 依次翻前取消后仍保留 [A, B] 顺序，下轮仍先判 B 再判 A。
	{
		FHeroKillBattle Battle;
		FString Err;
		TestTrue(TEXT("R2-07 开局"), Battle.TryStart(MakeReqWithHumanSeat(28609ULL, 0), Err));
		TestTrue(TEXT("进入出牌阶段"), EnterPlay(Battle, Err));

		const int32 CardA = MoveToHand(Battle, TEXT("CARD_DELAY"), 0, Err);
		const int32 CardB = MoveToHand(Battle, TEXT("CARD_DELAY"), 0, Err);
		FHeroKillDelayedBinding BA;
		BA.EntityCardId = CardA;
		BA.CardName = TEXT("DELAY_A");
		BA.Predicate.bMatchSuit = true;
		BA.Predicate.Suit = EHeroKillCardSuit::Spade;
		FHeroKillDelayedBinding BB = BA;
		BB.EntityCardId = CardB;
		BB.CardName = TEXT("DELAY_B");

		TestTrue(TEXT("先放 A 到座位 1"), FHeroKillBattleTestAccessor::TryPlaceDelayedForTest(Battle, BA, 1, Err));
		TestTrue(TEXT("再放 B 到座位 1"), FHeroKillBattleTestAccessor::TryPlaceDelayedForTest(Battle, BB, 1, Err));

		TestTrue(TEXT("推进至座位 1 Start"), AdvanceToNextTurnStart(Battle, Err));
		TestEqual(TEXT("当前行动席为 1"), Battle.GetActiveSeat(), 1);
		FHeroKillPhaseHookConfig& Hook = FHeroKillBattleTestAccessor::GetPhaseHookConfigMutableForTest(Battle);
		Hook.bEnableInteractiveJudgment = true;
		Hook.JudgmentCancelEligibleSeats = { 0 };
		TestTrue(TEXT("启动座位 1 判定阶段"), Battle.TryAdvancePhase(Err));
		TestEqual(TEXT("本轮先判 B"), Battle.GetOpenRequest()->JudgmentSourceId, FString(TEXT("DELAY_B")));
		TestTrue(TEXT("取消 B"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Cancel")), Err));
		TestEqual(TEXT("再判 A"), Battle.GetOpenRequest()->JudgmentSourceId, FString(TEXT("DELAY_A")));
		TestTrue(TEXT("取消 A"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Cancel")), Err));

		const TArray<int32> ZoneAfter = Battle.GetZones().GetJudgmentCards(1);
		TestEqual(TEXT("双取消后仍有 2 张"), ZoneAfter.Num(), 2);
		if (ZoneAfter.Num() == 2)
		{
			TestEqual(TEXT("原位顺序第 0 张仍为 A"), ZoneAfter[0], CardA);
			TestEqual(TEXT("原位顺序第 1 张仍为 B"), ZoneAfter[1], CardB);
		}

		// 跨回合再进座位 1 判定阶段：仍须先判 B 再判 A。
		TestTrue(TEXT("推进至座位 2"), AdvanceToNextTurnStart(Battle, Err));
		TestTrue(TEXT("推进至座位 0"), AdvanceToNextTurnStart(Battle, Err));
		TestTrue(TEXT("再回到座位 1"), AdvanceToNextTurnStart(Battle, Err));
		TestEqual(TEXT("回到座位 1"), Battle.GetActiveSeat(), 1);
		TestTrue(TEXT("次轮启动座位 1 判定阶段"), Battle.TryAdvancePhase(Err));
		TestEqual(TEXT("次轮仍先判 B"), Battle.GetOpenRequest()->JudgmentSourceId, FString(TEXT("DELAY_B")));
		TestTrue(TEXT("次轮取消 B"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Cancel")), Err));
		TestEqual(TEXT("次轮再判 A"), Battle.GetOpenRequest()->JudgmentSourceId, FString(TEXT("DELAY_A")));
		TestTrue(TEXT("次轮取消 A"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Cancel")), Err));
	}

	// 3. S28A-R2-01 (B132)：雷击致回合归属者非终局阵亡后自动移交一次至下一活席 Start（无普通末奖、无残栈）。
	{
		FHeroKillBattle Battle;
		FString Err;
		TestTrue(TEXT("R2-B132 非终局开局"), Battle.TryStart(MakeReqWithHumanSeat(28610ULL, 0), Err));
		TestTrue(TEXT("进入出牌阶段"), EnterPlay(Battle, Err));

		const int32 LightId = MoveToHand(Battle, TEXT("CARD_DELAY"), 0, Err);
		FHeroKillDelayedBinding BL;
		BL.EntityCardId = LightId;
		BL.CardName = TEXT("LIGHTNING");
		BL.Predicate.bMatchSuit = true;
		BL.Predicate.Suit = EHeroKillCardSuit::Spade; // 牌堆全黑桃必中 4 伤。
		BL.bTransferOnFailOrNoCard = true;
		BL.OriginSeat = 0;
		BL.bDamageDelayed = true;
		BL.DamageAmount = 4;
		TestTrue(TEXT("在座位 1 放置必中雷"), FHeroKillBattleTestAccessor::TryPlaceDelayedForTest(Battle, BL, 1, Err));
		TestTrue(TEXT("给座位 1 加回合末到期状态"), FHeroKillBattleTestAccessor::TryAddSeatStatus(Battle, 1, TEXT("ST_EXPIRES"), 1, true, Err));

		TestTrue(TEXT("推进至座位 1 Start"), AdvanceToNextTurnStart(Battle, Err));
		const int32 Hand2Before = Battle.GetZones().GetHandCards(2).Num();
		const int32 RoundBefore = Battle.GetRoundCount();
		FHeroKillBattleTestAccessor::GetPhaseHookConfigMutableForTest(Battle).bEnableInteractiveJudgment = true;
		FHeroKillBattleTestAccessor::GetPhaseHookConfigMutableForTest(Battle).bEnableEndWindow = true;
		TestTrue(TEXT("座位 1 判定黑桃雷击 4 伤濒死"), Battle.TryAdvancePhase(Err));
		TestEqual(TEXT("进入濒死求救"), static_cast<uint8>(Battle.GetOpenRequest()->Kind), static_cast<uint8>(EHeroKillRequestKind::DyingRescue));
		TestTrue(TEXT("友方 0 让过"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		TestTrue(TEXT("友方 1 让过"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));

		TestFalse(TEXT("座位 1 已确认阵亡"), Battle.FindPlayer(1)->bAlive);
		TestEqual(TEXT("非终局未结束"), static_cast<uint8>(Battle.GetMatchOutcome()), static_cast<uint8>(EHeroKillMatchOutcome::None));
		TestEqual(TEXT("B132 自动移交至下一活席 2"), Battle.GetActiveSeat(), 2);
		TestEqual(TEXT("新席 2 处于 Start 阶段"), static_cast<uint8>(Battle.GetPhase()), static_cast<uint8>(EHeroKillTurnPhase::Start));
		TestEqual(TEXT("仅移交一次"), Battle.GetRoundCount(), RoundBefore + 1);
		TestEqual(TEXT("到期状态已清理"), Battle.FindPlayer(1)->OngoingStatuses.Num(), 0);
		TestEqual(TEXT("无普通末奖摸牌"), Battle.GetZones().GetHandCards(2).Num(), Hand2Before);
		TestEqual(TEXT("事件栈彻底清空"), Battle.GetEventStackDepth(), 0);
		TestNull(TEXT("无残留挂起请求"), Battle.GetOpenRequest());
	}

	// 4. S28A-R2-01 (B83 终局优先)：雷击致真人阵亡判 EnemyWin，不移交、保留牌区。
	{
		FHeroKillBattle Battle;
		FString Err;
		TestTrue(TEXT("R2-B132 终局开局"), Battle.TryStart(MakeReqWithHumanSeat(28611ULL, 0), Err));
		TestTrue(TEXT("进入座位 1 出牌"), AdvanceToNextTurnStart(Battle, Err));
		TestTrue(TEXT("进入座位 1 Play"), EnterPlay(Battle, Err));

		const int32 LightId = MoveToHand(Battle, TEXT("CARD_DELAY"), 1, Err);
		FHeroKillDelayedBinding BL;
		BL.EntityCardId = LightId;
		BL.CardName = TEXT("LIGHTNING");
		BL.Predicate.bMatchSuit = true;
		BL.Predicate.Suit = EHeroKillCardSuit::Spade;
		BL.bDamageDelayed = true;
		BL.DamageAmount = 4;
		TestTrue(TEXT("在真人座位 0 放置必中雷"), FHeroKillBattleTestAccessor::TryPlaceDelayedForTest(Battle, BL, 0, Err));
		TestTrue(TEXT("推进至座位 2 Start"), AdvanceToNextTurnStart(Battle, Err));
		TestTrue(TEXT("推进至真人座位 0 Start"), AdvanceToNextTurnStart(Battle, Err));
		const int32 Hand0Before = Battle.GetZones().GetHandCards(0).Num();
		FHeroKillBattleTestAccessor::GetPhaseHookConfigMutableForTest(Battle).bEnableInteractiveJudgment = true;
		TestTrue(TEXT("真人 0 判定黑桃雷击"), Battle.TryAdvancePhase(Err));
		TestTrue(TEXT("0 让过"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		TestTrue(TEXT("1 让过"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		TestEqual(TEXT("真人阵亡判 EnemyWin"), static_cast<uint8>(Battle.GetMatchOutcome()), static_cast<uint8>(EHeroKillMatchOutcome::EnemyWin));
		TestEqual(TEXT("终局不移交，ActiveSeat 仍为 0"), Battle.GetActiveSeat(), 0);
		TestEqual(TEXT("B83 终局保牌不清空手牌"), Battle.GetZones().GetHandCards(0).Num(), Hand0Before);
		TestEqual(TEXT("事件栈清空"), Battle.GetEventStackDepth(), 0);
		TestNull(TEXT("无残留请求"), Battle.GetOpenRequest());
	}

	return true;
}
