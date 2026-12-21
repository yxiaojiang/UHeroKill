// 版权与工程归属：HeroKill
// 职责：覆盖 Step 28A 栈顶 FrameKind+EventId+ResumeCursor 统一恢复、重叠两刀/反击/整笔转伤/借刀/决斗/多层无懈/五谷亮牌池、
//       B222/B273 转移重算、B76/B289 与终局优先、四步真实判定（取消/改判/有效花色/无牌不改判/防具禁重判）、
//       延时牌驻留结算区/救回取牌/防死循环/同名禁重及六阶段挂起恢复。
// 依赖：HeroKillCore、HeroKillBattleTestAccessor 与 UE AutomationTest。
// 生命周期边界：纯内存隔离夹具，绝不触碰数据库、真实存档或外部路径，禁止硬编码正式英雄 ID。

#include "CoreMinimal.h"
#include "Battle/HeroKillBattle.h"
#include "Battle/HeroKillBattleTestAccessor.h"
#include "Effects/HeroKillDamagePlay.h"
#include "Effects/HeroKillDelayedPlay.h"
#include "Effects/HeroKillEquipmentPlay.h"
#include "Effects/HeroKillJudgment.h"
#include "Effects/HeroKillTrickPlay.h"
#include "Misc/AutomationTest.h"

namespace HeroKillS28ATestInternal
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

	FHeroKillDeckDefinition MakeDeck(const TArray<TPair<FString, int32>>& Entries, bool bAllowRecycle = true)
	{
		FHeroKillDeckDefinition Deck;
		Deck.DeckId = TEXT("DECK_S28A");
		Deck.Name = TEXT("S28A 隔离夹具牌表");
		Deck.Version = TEXT("1.0");
		Deck.bShuffle = false;
		Deck.bAllowDiscardRecycle = bAllowRecycle;
		int32 Total = 0;
		int32 Rank = 1;
		for (const auto& Pair : Entries)
		{
			FHeroKillDeckEntry E;
			E.CardId = Pair.Key;
			E.Suit = EHeroKillCardSuit::Spade;
			FHeroKillCardRank::TryCreatePhysical(Rank, E.Rank);
			E.Count = Pair.Value;
			Total += Pair.Value;
			Deck.Entries.Add(E);
			Rank = (Rank % 13) + 1;
		}
		Deck.ExpectedTotalCount = Total;
		return Deck;
	}

	FHeroKillBattleStartRequest MakeThreeSeatRequest(uint64 BattleId, const TArray<TPair<FString, int32>>& DeckEntries, int32 FirstSeat = 0, bool bAllowRecycle = true)
	{
		FHeroKillBattleStartRequest Req;
		Req.BattleId = BattleId;
		Req.RuleSetId = TEXT("R1");
		Req.ContentVersion = TEXT("0.2.0");
		Req.BattleSeed = 28010ULL;
		Req.OpeningCardsPerSeat = 2;
		Req.DrawPerTurn = 2;
		Req.MaxRounds = 100;
		Req.EventStackBudget = 256;
		Req.HandLimitOverride = 10;
		Req.LoadoutMode = EHeroKillLoadoutMode::Official;
		Req.FirstActiveSeat = FirstSeat;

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
		Req.CardsById.Add(TEXT("CARD_BORROW"), MakeCard(TEXT("CARD_BORROW"), EHeroKillCardCategory::Trick, TEXT("EFF_NONE")));
		Req.CardsById.Add(TEXT("CARD_HARVEST"), MakeCard(TEXT("CARD_HARVEST"), EHeroKillCardCategory::Trick, TEXT("EFF_NONE")));
		Req.CardsById.Add(TEXT("CARD_DELAY"), MakeCard(TEXT("CARD_DELAY"), EHeroKillCardCategory::Trick, TEXT("EFF_NONE")));

		FHeroKillCardDefinition Armor = MakeCard(TEXT("CARD_ARMOR"), EHeroKillCardCategory::Equipment, TEXT("EFF_NONE"));
		Armor.SubCategory = TEXT("Armor");
		Req.CardsById.Add(Armor.CardId, Armor);

		FHeroKillCardDefinition Weapon = MakeCard(TEXT("CARD_WEAPON"), EHeroKillCardCategory::Equipment, TEXT("EFF_STAT_ATTACK_RANGE"), TEXT("AttackRange"), 3);
		Weapon.SubCategory = TEXT("Weapon");
		Req.CardsById.Add(Weapon.CardId, Weapon);

		Req.Deck = MakeDeck(DeckEntries, bAllowRecycle);

		auto AddSeat = [&Req](const FString& HeroId, EHeroKillBattleFaction Faction, bool bHuman)
		{
			FHeroKillBattleSeatConfig S;
			S.Hero = MakeHero(HeroId, 4);
			S.Faction = Faction;
			S.bIsHuman = bHuman;
			Req.Seats.Add(S);
		};
		AddSeat(TEXT("H_S28A_0"), EHeroKillBattleFaction::Ally, true);
		AddSeat(TEXT("H_S28A_1"), EHeroKillBattleFaction::Ally, false);
		AddSeat(TEXT("H_S28A_2"), EHeroKillBattleFaction::Enemy, false);
		return Req;
	}

	int32 FindCardInZone(const FHeroKillBattle& Battle, const TArray<int32>& ZoneCards, const FString& CardId)
	{
		for (const int32 Id : ZoneCards)
		{
			const FHeroKillEntityCard* Card = Battle.GetZones().FindEntityCard(Id);
			if (Card != nullptr && Card->CardId == CardId)
			{
				return Id;
			}
		}
		return 0;
	}

	bool MoveCardToHand(FHeroKillBattle& Battle, const FString& CardId, int32 Seat, int32& OutEntityId, FString& OutError)
	{
		OutEntityId = FindCardInZone(Battle, Battle.GetZones().GetDrawPile(), CardId);
		if (OutEntityId <= 0)
		{
			OutEntityId = FindCardInZone(Battle, Battle.GetZones().GetDiscardPile(), CardId);
			if (OutEntityId <= 0)
			{
				OutError = FString::Printf(TEXT("未在摸牌/弃牌堆找到测试牌 %s"), *CardId);
				return false;
			}
			return FHeroKillBattleTestAccessor::TryArrangeCards(Battle, { OutEntityId }, FHeroKillCardLocation::MakeDiscardPile(), FHeroKillCardLocation::MakeHand(Seat), OutError);
		}
		return FHeroKillBattleTestAccessor::TryArrangeCards(Battle, { OutEntityId }, FHeroKillCardLocation::MakeDrawPile(), FHeroKillCardLocation::MakeHand(Seat), OutError);
	}

	bool EnterPlayPhase(FHeroKillBattle& Battle, FString& OutError)
	{
		// 依次推进阶段：开始 -> 判定 -> 摸牌 -> 出牌（Start -> Judgment -> Draw -> Play）。
		return Battle.TryAdvancePhase(OutError)
			&& Battle.TryAdvancePhase(OutError)
			&& Battle.TryAdvancePhase(OutError);
	}

	FHeroKillResponse MakeResp(const FHeroKillBattle& Battle, const FString& Action, int32 EntityCardId = 0, int32 TargetSeat = -1)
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
		R.EntityCardId = EntityCardId;
		R.ChosenTargetSeat = TargetSeat;
		return R;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS28ACombatResumeTest,
	"HeroKill.S28A.Combat.NestedStrikeMarksTransferAndMultiTrick",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS28ACombatResumeTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS28ATestInternal;
	const TArray<TPair<FString, int32>> Entries = {
		{ TEXT("CARD_STRIKE"), 10 },
		{ TEXT("CARD_DODGE"), 6 },
		{ TEXT("CARD_NULLIFY"), 6 },
		{ TEXT("CARD_DRAW_TRICK"), 4 },
		{ TEXT("CARD_DUEL"), 2 },
		{ TEXT("CARD_BORROW"), 2 },
		{ TEXT("CARD_HARVEST"), 2 },
		{ TEXT("CARD_ARMOR"), 2 },
		{ TEXT("CARD_WEAPON"), 2 },
		{ TEXT("CARD_PEACH"), 4 }
	};

	// 1. 重叠两刀 + 反击嵌套恢复 + 旧 RequestSeq 拒绝 + B222/B273 转移重算标记。
	{
		FHeroKillBattle Battle;
		FString Err;
		TestTrue(TEXT("开局成功"), Battle.TryStart(MakeThreeSeatRequest(28101ULL, Entries), Err));
		TestTrue(TEXT("进入出牌阶段"), EnterPlayPhase(Battle, Err));

		int32 ArmorId = 0;
		TestTrue(TEXT("准备防具"), MoveCardToHand(Battle, TEXT("CARD_ARMOR"), 1, ArmorId, Err));
		TestTrue(TEXT("给座位 1 装防具"), FHeroKillBattleTestAccessor::TryArrangeCards(
			Battle, { ArmorId }, FHeroKillCardLocation::MakeHand(1),
			FHeroKillCardLocation::MakeEquipment(1, EHeroKillEquipmentSlot::Armor), Err));

		int32 StrikeId = 0;
		TestTrue(TEXT("准备杀牌"), MoveCardToHand(Battle, TEXT("CARD_STRIKE"), 0, StrikeId, Err));
		TestTrue(TEXT("座位 0 进攻座位 2（无防具）"), FHeroKillBattleTestAccessor::TryBeginStrikeForTest(
			Battle, StrikeId, 2, 1, { TEXT("CARD_DODGE") }, 1, Err));
		TestFalse(TEXT("目标 2 无防具不可判定"), Battle.GetActiveStrikeMarks().bArmorJudgeAvailable);
		const uint64 OldSeq = Battle.GetOpenRequest()->RequestSeq;

		// 转移/接管至有防具的座位 1：必须重新计算防具标记且旧 RequestSeq 失效。
		TestTrue(TEXT("转移进攻目标至座位 1"), FHeroKillBattleTestAccessor::TryTransferStrikeTargetForTest(Battle, 1, Err));
		TestEqual(TEXT("新目标为座位 1"), Battle.GetActiveStrikeDefenderSeat(), 1);
		TestTrue(TEXT("B222/B273 重算后新目标 1 具备防具判定"), Battle.GetActiveStrikeMarks().bArmorJudgeAvailable);
		TestTrue(TEXT("转移后重新签发 RequestSeq"), Battle.GetOpenRequest()->RequestSeq > OldSeq);

		FHeroKillResponse StaleResp = MakeResp(Battle, TEXT("Pass"));
		StaleResp.RequestSeq = OldSeq;
		TestFalse(TEXT("旧 RequestSeq 必须被拒且零变更"), Battle.TrySubmitResponse(StaleResp, Err));
		TestNotNull(TEXT("请求仍保持打开"), Battle.GetOpenRequest());

		// 重叠两刀：在座位 1 挂起期间压入反击/第二刀嵌套攻击（同样指向座位 1，绝不按座位去重）。
		TestTrue(TEXT("压入嵌套第二刀"), FHeroKillBattleTestAccessor::TryBeginNestedStrikeForTest(
			Battle, 2, 1, 1, { TEXT("CARD_DODGE") }, 0ULL, false, Err));
		TestEqual(TEXT("栈深增至 2"), Battle.GetEventStackDepth(), 2);
		TestTrue(TEXT("内层第二刀结算放弃扣 1 血"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		TestEqual(TEXT("内层扣血 1"), Battle.FindPlayer(1)->CurrentHp, 3);
		// 内层弹出后外层进攻应精确恢复，并重新挂起且签发全新 RequestSeq 指向座位 1。
		TestEqual(TEXT("栈深恢复至 1"), Battle.GetEventStackDepth(), 1);
		TestEqual(TEXT("外层进攻目标仍为 1"), Battle.GetActiveStrikeDefenderSeat(), 1);
		TestNotNull(TEXT("恢复外层进攻重新挂起"), Battle.GetOpenRequest());
		if (Battle.GetOpenRequest() != nullptr)
		{
			TestEqual(TEXT("恢复外层进攻响应方为 1"), Battle.GetOpenRequest()->ResponderSeat, 1);
			TestTrue(TEXT("恢复外层请求签发新序号"), Battle.GetOpenRequest()->RequestSeq > OldSeq);
			TestTrue(TEXT("完成外层进攻放弃扣血"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
			TestEqual(TEXT("外层进攻结算后座位 1 血量降至 2"), Battle.FindPlayer(1)->CurrentHp, 2);
		}
	}

	// 2. 实伤前整笔转伤（保持原 SourceSeat 不变）。
	{
		FHeroKillBattle Battle;
		FString Err;
		TestTrue(TEXT("转伤夹具开局"), Battle.TryStart(MakeThreeSeatRequest(28102ULL, Entries), Err));
		TestTrue(TEXT("进入出牌阶段"), EnterPlayPhase(Battle, Err));

		FHeroKillDamageRequest Dmg;
		Dmg.SourceSeat = 0;
		Dmg.TargetSeat = 1;
		Dmg.BaseDamage = 2;
		TestTrue(TEXT("发起带转伤窗口伤害"), FHeroKillBattleTestAccessor::TryApplyDamageWithTransferForTest(Battle, Dmg, true, false, Err));
		TestEqual(TEXT("转伤请求类型"), static_cast<uint8>(Battle.GetOpenRequest()->Kind), static_cast<uint8>(EHeroKillRequestKind::TransferDamageRespond));
		TestTrue(TEXT("整笔转移给座位 2"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Transfer"), 0, 2), Err));
		TestEqual(TEXT("原目标 1 未扣血"), Battle.FindPlayer(1)->CurrentHp, 4);
		TestEqual(TEXT("新目标 2 受到整笔 2 点伤害"), Battle.FindPlayer(2)->CurrentHp, 2);
		TestEqual(TEXT("事件栈已清空"), Battle.GetEventStackDepth(), 0);
	}

	// 3. 多层无懈（1 层抵消 → 2 层反抵消恢复生效）。
	{
		FHeroKillBattle Battle;
		FString Err;
		TestTrue(TEXT("多层无懈开局"), Battle.TryStart(MakeThreeSeatRequest(28103ULL, Entries), Err));
		TestTrue(TEXT("进入出牌阶段"), EnterPlayPhase(Battle, Err));

		int32 DrawTrickId = 0, Nullify1 = 0, Nullify2 = 0;
		TestTrue(TEXT("准备摸牌锦囊"), MoveCardToHand(Battle, TEXT("CARD_DRAW_TRICK"), 0, DrawTrickId, Err));
		TestTrue(TEXT("准备无懈 1"), MoveCardToHand(Battle, TEXT("CARD_NULLIFY"), 2, Nullify1, Err));
		TestTrue(TEXT("准备无懈 2"), MoveCardToHand(Battle, TEXT("CARD_NULLIFY"), 0, Nullify2, Err));
		const int32 HandBefore = Battle.GetZones().GetHandCards(2).Num();

		FHeroKillTrickTarget T;
		T.Seat = 2;
		T.EffectKind = 0;
		T.Amount = 1;
		TestTrue(TEXT("启动多层无懈锦囊"), FHeroKillBattleTestAccessor::TryBeginMultiLayerNullifyForTest(
			Battle, DrawTrickId, { T }, { TEXT("CARD_NULLIFY") }, Err));
		TestTrue(TEXT("第 1 层无懈抵消"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Nullify"), Nullify1), Err));
		TestEqual(TEXT("反无懈询问座位 0"), Battle.GetOpenRequest()->ResponderSeat, 0);
		TestTrue(TEXT("第 2 层反无懈"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Nullify"), Nullify2), Err));
		// 第 2 层出牌后重开整环（1 → 2 → 0），全部放弃后偶数层生效。
		for (int32 PassStep = 0; PassStep < 3; ++PassStep)
		{
			TestNotNull(TEXT("反制环仍等待放弃"), Battle.GetOpenRequest());
			TestTrue(TEXT("反制环席位放弃"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Resolve")), Err));
		}
		// 目标 2 打出 1 张无懈后又因 2 层抵消偶数生效摸 1 张，净变化 0。
		TestEqual(TEXT("偶数层无懈后目标 2 生效摸牌"), Battle.GetZones().GetHandCards(2).Num(), HandBefore);
	}

	// 4. 决斗轮询 + 借刀内嵌攻击 + 五谷亮牌池。
	{
		FHeroKillBattle Battle;
		FString Err;
		TestTrue(TEXT("扩展锦囊开局"), Battle.TryStart(MakeThreeSeatRequest(28104ULL, Entries), Err));
		TestTrue(TEXT("进入出牌阶段"), EnterPlayPhase(Battle, Err));

		// 决斗：座位 2 先出杀 → 座位 0 放弃受 1 伤。
		int32 DuelId = 0, Strike2 = 0;
		TestTrue(TEXT("准备决斗"), MoveCardToHand(Battle, TEXT("CARD_DUEL"), 0, DuelId, Err));
		TestTrue(TEXT("准备座位 2 杀"), MoveCardToHand(Battle, TEXT("CARD_STRIKE"), 2, Strike2, Err));
		TestTrue(TEXT("发起决斗"), FHeroKillBattleTestAccessor::TryBeginDuelForTest(Battle, DuelId, 2, { TEXT("CARD_STRIKE") }, 1, 1, Err));
		TestTrue(TEXT("座位 2 出杀响应"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("PlayStrike"), Strike2), Err));
		TestEqual(TEXT("轮换至座位 0"), Battle.GetOpenRequest()->ResponderSeat, 0);
		TestTrue(TEXT("座位 0 放弃受 1 伤"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		TestEqual(TEXT("决斗座位 0 扣 1 血"), Battle.FindPlayer(0)->CurrentHp, 3);

		// 借刀：座位 1 持武器，选 Attack 发起内嵌攻击打座位 2。
		int32 BorrowId = 0, WeaponId = 0, Strike1 = 0;
		TestTrue(TEXT("准备借刀"), MoveCardToHand(Battle, TEXT("CARD_BORROW"), 0, BorrowId, Err));
		TestTrue(TEXT("准备武器"), MoveCardToHand(Battle, TEXT("CARD_WEAPON"), 1, WeaponId, Err));
		TestTrue(TEXT("装武器给 1"), FHeroKillBattleTestAccessor::TryArrangeCards(
			Battle, { WeaponId }, FHeroKillCardLocation::MakeHand(1),
			FHeroKillCardLocation::MakeEquipment(1, EHeroKillEquipmentSlot::Weapon), Err));
		TestTrue(TEXT("准备座位 1 杀"), MoveCardToHand(Battle, TEXT("CARD_STRIKE"), 1, Strike1, Err));
		TestTrue(TEXT("发起借刀"), FHeroKillBattleTestAccessor::TryBeginBorrowKnifeForTest(Battle, BorrowId, 1, 2, { TEXT("CARD_STRIKE") }, Err));
		TestTrue(TEXT("座位 1 选择出杀内嵌攻击"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Attack"), Strike1), Err));
		TestEqual(TEXT("内嵌攻击目标为 2"), Battle.GetOpenRequest()->ResponderSeat, 2);
		TestTrue(TEXT("座位 2 放弃防御扣 1 血"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		TestEqual(TEXT("座位 2 扣 1 血"), Battle.FindPlayer(2)->CurrentHp, 3);
		TestEqual(TEXT("借刀与内嵌攻击后栈清空"), Battle.GetEventStackDepth(), 0);
		TestEqual(TEXT("座位 1 保留武器"), Battle.GetZones().GetEquipmentCardInSlot(1, EHeroKillEquipmentSlot::Weapon), WeaponId);

		// 五谷亮牌池：翻 3 张，2 名目标各取 1 张，剩余 1 张收尾弃置。
		int32 HarvestId = 0;
		TestTrue(TEXT("准备五谷"), MoveCardToHand(Battle, TEXT("CARD_HARVEST"), 0, HarvestId, Err));
		const int32 DiscardBefore = Battle.GetZones().GetDiscardPile().Num();
		TestTrue(TEXT("发起五谷亮 3 牌"), FHeroKillBattleTestAccessor::TryBeginHarvestPoolForTest(Battle, HarvestId, { 0, 2 }, 3, Err));
		const int32 Pick0 = Battle.GetOpenRequest()->PoolCardIds[0];
		TestTrue(TEXT("座位 0 选第一张"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pick"), Pick0), Err));
		const int32 Pick2 = Battle.GetOpenRequest()->PoolCardIds[0];
		TestTrue(TEXT("座位 2 选下一张"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pick"), Pick2), Err));
		TestEqual(TEXT("五谷收尾弃置底牌和未选池牌共 2 张"), Battle.GetZones().GetDiscardPile().Num(), DiscardBefore + 2);
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS28AJudgmentAndDelayedTest,
	"HeroKill.S28A.Judgment.FourStepCancelModifyArmorAndDelayed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS28AJudgmentAndDelayedTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS28ATestInternal;
	const TArray<TPair<FString, int32>> Entries = {
		{ TEXT("CARD_STRIKE"), 10 },
		{ TEXT("CARD_DODGE"), 6 },
		{ TEXT("CARD_PEACH"), 4 },
		{ TEXT("CARD_DELAY"), 4 },
		{ TEXT("CARD_ARMOR"), 2 },
		{ TEXT("CARD_WEAPON"), 2 }
	};

	// 1. 翻前取消：Skill 封锁至回合末、Armor 仅本次禁重判。
	{
		FHeroKillBattle Battle;
		FString Err;
		TestTrue(TEXT("取消语义夹具开局"), Battle.TryStart(MakeThreeSeatRequest(28201ULL, Entries), Err));
		TestTrue(TEXT("进入出牌阶段"), EnterPlayPhase(Battle, Err));

		FHeroKillJudgmentPredicate Pred;
		Pred.bMatchSuit = true;
		Pred.Suit = EHeroKillCardSuit::Heart;
		TestTrue(TEXT("启动技能来源判定"), FHeroKillBattleTestAccessor::TryBeginInteractiveJudgmentForTest(
			Battle, 0, EHeroKillJudgmentSourceKind::Skill, TEXT("SK_JUDGE_TEST"), Pred, { 2 }, {}, EHeroKillCardSuit::None, false, Err));
		TestTrue(TEXT("翻前取消技能判定"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Cancel")), Err));
		TestTrue(TEXT("技能来源本回合已封锁"), Battle.IsJudgmentSourceDisabledThisTurn(0, TEXT("SK_JUDGE_TEST")));
		TestEqual(TEXT("取消不计入判定失败"), Battle.GetJudgmentFailureCount(), 0);

		// 防具判定翻前取消：同一攻击机会禁重判，结束本攻击后下次机会恢复。
		int32 StrikeId = 0;
		TestTrue(TEXT("准备杀牌"), MoveCardToHand(Battle, TEXT("CARD_STRIKE"), 0, StrikeId, Err));
		TestTrue(TEXT("发起进攻"), FHeroKillBattleTestAccessor::TryBeginStrikeForTest(Battle, StrikeId, 2, 1, { TEXT("CARD_DODGE") }, 1, Err));
		TestTrue(TEXT("防御中挂起防具判定"), FHeroKillBattleTestAccessor::TryBeginInteractiveJudgmentForTest(
			Battle, 2, EHeroKillJudgmentSourceKind::Armor, TEXT("ARMOR_BAGUA"), Pred, { 0 }, {}, EHeroKillCardSuit::None, false, Err));
		TestTrue(TEXT("翻前取消防具判定"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Cancel")), Err));
		TestEqual(TEXT("防具取消计数加 1"), Battle.GetArmorJudgeCancelCount(), 1);
		TestTrue(TEXT("本次机会已禁重判"), Battle.GetActiveStrikeMarks().bArmorJudgeConsumedThisOpportunity);
		TestFalse(TEXT("同一防御机会拒绝重判"), FHeroKillBattleTestAccessor::TryBeginInteractiveJudgmentForTest(
			Battle, 2, EHeroKillJudgmentSourceKind::Armor, TEXT("ARMOR_BAGUA"), Pred, { 0 }, {}, EHeroKillCardSuit::None, false, Err));
		// 仍可继续交闪或放弃。
		TestTrue(TEXT("防具取消后仍可放弃承受伤害"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));

		// 下一次独立进攻机会必须允许防具重新判定（B192）。
		int32 StrikeId2 = 0;
		TestTrue(TEXT("准备第二张杀牌"), MoveCardToHand(Battle, TEXT("CARD_STRIKE"), 0, StrikeId2, Err));
		TestTrue(TEXT("发起第二次独立进攻（不限次夹具）"), FHeroKillBattleTestAccessor::TryBeginStrikeForTest(Battle, StrikeId2, 2, 1, { TEXT("CARD_DODGE") }, 0, Err));
		TestFalse(TEXT("新机会已重置防具禁重判标记"), Battle.GetActiveStrikeMarks().bArmorJudgeConsumedThisOpportunity);
		TestTrue(TEXT("新机会允许防具重新判定"), FHeroKillBattleTestAccessor::TryBeginInteractiveJudgmentForTest(
			Battle, 2, EHeroKillJudgmentSourceKind::Armor, TEXT("ARMOR_BAGUA"), Pred, {}, {}, EHeroKillCardSuit::None, false, Err));
		TestTrue(TEXT("结束第二次独立进攻"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
	}

	// 2. 翻后逐人改判（每来源至多一次）+ 有效花色覆盖（不改实体牌面）+ 无牌可判禁改判。
	{
		FHeroKillBattle Battle;
		FString Err;
		TestTrue(TEXT("改判夹具开局"), Battle.TryStart(MakeThreeSeatRequest(28202ULL, Entries), Err));
		TestTrue(TEXT("进入出牌阶段"), EnterPlayPhase(Battle, Err));

		int32 ModCard = 0;
		TestTrue(TEXT("准备改判手牌"), MoveCardToHand(Battle, TEXT("CARD_PEACH"), 1, ModCard, Err));
		FHeroKillJudgmentPredicate Pred;
		Pred.bMatchSuit = true;
		Pred.Suit = EHeroKillCardSuit::Heart;
		TestTrue(TEXT("启动可改判判定"), FHeroKillBattleTestAccessor::TryBeginInteractiveJudgmentForTest(
			Battle, 0, EHeroKillJudgmentSourceKind::Skill, TEXT("SK_MOD"), Pred, {}, { 1, 2 }, EHeroKillCardSuit::Heart, true, Err));
		const int32 OrigFlip = Battle.GetOpenRequest()->JudgmentEntityCardId;
		TestTrue(TEXT("座位 1 执行改判"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Modify"), ModCard), Err));
		TestTrue(TEXT("旧翻牌已立即弃置"), Battle.GetZones().GetDiscardPile().Contains(OrigFlip));
		TestEqual(TEXT("座位 2 看到最新改判牌"), Battle.GetOpenRequest()->JudgmentEntityCardId, ModCard);
		TestTrue(TEXT("座位 2 放弃改判"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		// 有效花色覆盖为 Heart 后命中成功，并直接收入座位 0 手牌（跳过默认弃置）。
		TestEqual(TEXT("有效花色命中成功"), Battle.GetLastJudgmentStatus(), static_cast<uint8>(EHeroKillJudgmentStatus::Success));
		TestTrue(TEXT("最终牌已收入座位 0 手牌"), Battle.GetZones().GetHandCards(0).Contains(ModCard));
		TestEqual(TEXT("实体原始花色未被改写"), static_cast<uint8>(Battle.GetZones().FindEntityCard(ModCard)->Suit), static_cast<uint8>(EHeroKillCardSuit::Spade));
	}

	// 3. 无牌可判：不改判、不计失败。
	{
		FHeroKillBattle Battle;
		FString Err;
		TestTrue(TEXT("双空夹具开局"), Battle.TryStart(MakeThreeSeatRequest(28203ULL, Entries, 0, false), Err));
		TestTrue(TEXT("进入出牌阶段"), EnterPlayPhase(Battle, Err));
		const TArray<int32> DrawCopy = Battle.GetZones().GetDrawPile();
		TestTrue(TEXT("清空摸牌堆至移出区"), FHeroKillBattleTestAccessor::TryArrangeCards(Battle, DrawCopy, FHeroKillCardLocation::MakeDrawPile(), FHeroKillCardLocation::MakeRemoved(), Err));
		FHeroKillJudgmentPredicate Pred;
		Pred.bMatchSuit = true;
		Pred.Suit = EHeroKillCardSuit::Heart;
		TestTrue(TEXT("启动无牌判定"), FHeroKillBattleTestAccessor::TryBeginInteractiveJudgmentForTest(
			Battle, 0, EHeroKillJudgmentSourceKind::Delayed, TEXT("LIGHTNING"), Pred, {}, { 1 }, EHeroKillCardSuit::None, false, Err));
		TestNull(TEXT("无牌可判不开改判窗口"), Battle.GetOpenRequest());
		TestEqual(TEXT("返回 NoJudgmentCard"), Battle.GetLastJudgmentStatus(), static_cast<uint8>(EHeroKillJudgmentStatus::NoJudgmentCard));
		TestEqual(TEXT("无牌不计失败"), Battle.GetJudgmentFailureCount(), 0);
	}

	// 4. 同名延时牌统一禁重 + 雷伤救回后取得致伤牌 + 无合法接收者停手防死循环。
	{
		FHeroKillBattle Battle;
		FString Err;
		TestTrue(TEXT("延时夹具开局"), Battle.TryStart(MakeThreeSeatRequest(28204ULL, Entries), Err));
		TestTrue(TEXT("进入出牌阶段"), EnterPlayPhase(Battle, Err));

		int32 D1 = 0, D2 = 0, PeachId = 0;
		TestTrue(TEXT("准备雷 1"), MoveCardToHand(Battle, TEXT("CARD_DELAY"), 0, D1, Err));
		TestTrue(TEXT("准备雷 2"), MoveCardToHand(Battle, TEXT("CARD_DELAY"), 0, D2, Err));
		TestTrue(TEXT("准备桃"), MoveCardToHand(Battle, TEXT("CARD_PEACH"), 1, PeachId, Err));

		FHeroKillDelayedBinding B1;
		B1.EntityCardId = D1;
		B1.CardName = TEXT("LIGHTNING");
		B1.Predicate.bMatchSuit = true;
		B1.Predicate.Suit = EHeroKillCardSuit::Spade;
		B1.bTransferOnFailOrNoCard = true;
		B1.OriginSeat = 0;
		B1.bDamageDelayed = true;
		B1.DamageAmount = 4;
		B1.bAllowTakeAfterRescue = true;
		TestTrue(TEXT("放置雷 1"), FHeroKillBattleTestAccessor::TryPlaceDelayedForTest(Battle, B1, 1, Err));

		FHeroKillDelayedBinding B2 = B1;
		B2.EntityCardId = D2;
		TestFalse(TEXT("同名延时牌禁重"), FHeroKillBattleTestAccessor::TryPlaceDelayedForTest(Battle, B2, 1, Err));

		// 结束座位 0 回合进入座位 1 判定阶段（交互式）。
		TestTrue(TEXT("结束 0 出牌"), Battle.TryEndPlay(0, Err));
		TestTrue(TEXT("0 进结束"), Battle.TryAdvancePhase(Err));
		TestTrue(TEXT("0 交接给 1"), Battle.TryAdvancePhase(Err));
		FHeroKillPhaseHookConfig& Hook = FHeroKillBattleTestAccessor::GetPhaseHookConfigMutableForTest(Battle);
		Hook.bEnableInteractiveJudgment = true;
		TestTrue(TEXT("座位 1 启动雷击判定（黑桃必中 4 伤濒死）"), Battle.TryAdvancePhase(Err));
		TestNotNull(TEXT("已打开濒死求救请求"), Battle.GetOpenRequest());
		if (Battle.GetOpenRequest() != nullptr)
		{
			TestEqual(TEXT("触发濒死求救"), static_cast<uint8>(Battle.GetOpenRequest()->Kind), static_cast<uint8>(EHeroKillRequestKind::DyingRescue));
			TestTrue(TEXT("座位 1 给自己桃救回"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Rescue"), PeachId), Err));
		}
		TestNotNull(TEXT("救回后已打开取致伤牌窗口"), Battle.GetOpenRequest());
		if (Battle.GetOpenRequest() != nullptr)
		{
			TestEqual(TEXT("救回后开放取致伤牌窗口"), static_cast<uint8>(Battle.GetOpenRequest()->Kind), static_cast<uint8>(EHeroKillRequestKind::TakeSettlementCard));
			TestTrue(TEXT("取得致伤雷牌入手"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("TakeCard"), D1), Err));
		}
		TestTrue(TEXT("雷牌已在座位 1 手牌且未被误弃"), Battle.GetZones().GetHandCards(1).Contains(D1));
		TestEqual(TEXT("雷击取牌后进入 Judgment 阶段"), static_cast<uint8>(Battle.GetPhase()), static_cast<uint8>(EHeroKillTurnPhase::Judgment));
	}

	// 5. 传递型延时牌绕场无合法接收者：留回原主并停止本阶段防死循环。
	{
		FHeroKillBattle Battle;
		FString Err;
		TestTrue(TEXT("传递防死循环夹具开局"), Battle.TryStart(MakeThreeSeatRequest(28205ULL, Entries), Err));
		TestTrue(TEXT("进入出牌阶段"), EnterPlayPhase(Battle, Err));

		int32 L0 = 0, L1 = 0, L2 = 0;
		TestTrue(TEXT("准备雷 0"), MoveCardToHand(Battle, TEXT("CARD_DELAY"), 0, L0, Err));
		TestTrue(TEXT("准备雷 1"), MoveCardToHand(Battle, TEXT("CARD_DELAY"), 0, L1, Err));
		TestTrue(TEXT("准备雷 2"), MoveCardToHand(Battle, TEXT("CARD_DELAY"), 0, L2, Err));
		auto MakeLightning = [](int32 Id, int32 Origin)
		{
			FHeroKillDelayedBinding B;
			B.EntityCardId = Id;
			B.CardName = TEXT("LIGHTNING");
			B.Predicate.bMatchSuit = true;
			B.Predicate.Suit = EHeroKillCardSuit::Heart; // 牌堆全黑桃，必判定失败触发传递。
			B.bTransferOnFailOrNoCard = true;
			B.OriginSeat = Origin;
			return B;
		};
		TestTrue(TEXT("放雷到 0"), FHeroKillBattleTestAccessor::TryPlaceDelayedForTest(Battle, MakeLightning(L0, 0), 0, Err));
		TestTrue(TEXT("放雷到 1"), FHeroKillBattleTestAccessor::TryPlaceDelayedForTest(Battle, MakeLightning(L1, 1), 1, Err));
		TestTrue(TEXT("放雷到 2"), FHeroKillBattleTestAccessor::TryPlaceDelayedForTest(Battle, MakeLightning(L2, 2), 2, Err));
		TestTrue(TEXT("结束 0 出牌"), Battle.TryEndPlay(0, Err));
		TestTrue(TEXT("0 进结束"), Battle.TryAdvancePhase(Err));
		TestTrue(TEXT("0 交接给 1"), Battle.TryAdvancePhase(Err));
		FHeroKillBattleTestAccessor::GetPhaseHookConfigMutableForTest(Battle).bEnableInteractiveJudgment = true;
		TestTrue(TEXT("座位 1 判定雷失败且无合法接收者"), Battle.TryAdvancePhase(Err));
		TestTrue(TEXT("雷 1 留回原主座位 1 判定区"), Battle.GetZones().GetJudgmentCards(1).Contains(L1));
		TestEqual(TEXT("停手后正常进入 Judgment 阶段"), static_cast<uint8>(Battle.GetPhase()), static_cast<uint8>(EHeroKillTurnPhase::Judgment));
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS28ASixPhaseSuspendTest,
	"HeroKill.S28A.Phases.SixPhaseSuspendAndResume",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS28ASixPhaseSuspendTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS28ATestInternal;
	const TArray<TPair<FString, int32>> Entries = {
		{ TEXT("CARD_STRIKE"), 10 },
		{ TEXT("CARD_DODGE"), 6 },
		{ TEXT("CARD_PEACH"), 4 }
	};

	// 摸牌替代不补常规摸牌、弃牌后挂起换牌、结束阶段选人跳整回合仍推进到期时钟。
	FHeroKillBattle Battle;
	FString Err;
	TestTrue(TEXT("六阶段夹具开局"), Battle.TryStart(MakeThreeSeatRequest(28301ULL, Entries), Err));

	FHeroKillPhaseHookConfig& Hook = FHeroKillBattleTestAccessor::GetPhaseHookConfigMutableForTest(Battle);
	Hook.bEnableDrawWindow = true;
	Hook.bEnablePostDiscardWindow = true;
	Hook.bEnableEndWindow = true;

	TestTrue(TEXT("Start -> Judgment"), Battle.TryAdvancePhase(Err));
	const int32 HandBeforeDraw = Battle.GetZones().GetHandCards(0).Num();
	TestTrue(TEXT("Judgment 挂起摸牌替代窗口"), Battle.TryAdvancePhase(Err));
	TestEqual(TEXT("挂起类型为 PhaseChoice"), static_cast<uint8>(Battle.GetOpenRequest()->Kind), static_cast<uint8>(EHeroKillRequestKind::PhaseChoice));
	TestTrue(TEXT("选择 DrawReplace 替代摸牌"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("DrawReplace")), Err));
	TestEqual(TEXT("替代摸牌后不再补常规摸牌"), Battle.GetZones().GetHandCards(0).Num(), HandBeforeDraw);
	TestEqual(TEXT("已切入 Draw 阶段"), static_cast<uint8>(Battle.GetPhase()), static_cast<uint8>(EHeroKillTurnPhase::Draw));

	TestTrue(TEXT("Draw -> Play"), Battle.TryAdvancePhase(Err));
	TestTrue(TEXT("Play -> Discard"), Battle.TryEndPlay(0, Err));
	TestTrue(TEXT("Discard 挂起换牌窗口"), Battle.TryAdvancePhase(Err));
	TestTrue(TEXT("选择 Swap 摸 1 换牌"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Swap")), Err));
	TestEqual(TEXT("换牌后手牌 +1"), Battle.GetZones().GetHandCards(0).Num(), HandBeforeDraw + 1);
	TestEqual(TEXT("已切入 End 阶段"), static_cast<uint8>(Battle.GetPhase()), static_cast<uint8>(EHeroKillTurnPhase::End));

	// 给座位 1 添加回合末到期状态，然后由座位 0 在结束阶段选座位 1 跳整回合。
	TestTrue(TEXT("给座位 1 加到期状态"), FHeroKillBattleTestAccessor::TryAddSeatStatus(Battle, 1, TEXT("ST_TEMP_28A"), 1, true, Err));
	TestTrue(TEXT("End 挂起选人窗口"), Battle.TryAdvancePhase(Err));
	TestTrue(TEXT("选择 EndSelect 跳过座位 1 整回合"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("EndSelect"), 0, 1), Err));
	TestEqual(TEXT("跳整回合后行动席顺延至 2"), Battle.GetActiveSeat(), 2);
	TestEqual(TEXT("跳过座位 1 仍结算到期状态清空"), Battle.FindPlayer(1)->OngoingStatuses.Num(), 0);
	return true;
}
