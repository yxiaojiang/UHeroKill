// 版权与工程归属：HeroKill
// 职责：固化 Step 28B 第 8 轮三个反例：零底牌防具前置模式校验、原生闪与决斗原生杀拒绝冲突技能来源并仅消费预检分类，同时验证拒绝零副作用、原请求合法重试以及真转化与双底牌响应保留。
// 依赖：HeroKillCore 与 UE AutomationTest。
// 生命周期边界：纯内存隔离夹具，禁止正式英雄 ID。

#include "CoreMinimal.h"
#include "Battle/HeroKillBattle.h"
#include "Battle/HeroKillBattleTestAccessor.h"
#include "Effects/HeroKillCardPlayDispatcher.h"
#include "Misc/AutomationTest.h"

namespace HeroKillS28BR8Internal
{
	FHeroKillHeroDefinition MakeHero(const FString& Id)
	{
		FHeroKillHeroDefinition Hero;
		Hero.HeroId = Id;
		Hero.Name = Id;
		Hero.Gender = EHeroKillGender::Male;
		Hero.MaxHp = 4;
		Hero.InitialHp = 4;
		Hero.MainSealSlotCount = 2;
		Hero.SupportSealSlotCount = 2;
		Hero.bEnabled = true;
		return Hero;
	}

	FHeroKillCardDefinition MakeCard(const FString& Id, EHeroKillCardCategory Cat, const TCHAR* Handler, const TCHAR* Key = nullptr, int32 Val = 0)
	{
		FHeroKillCardDefinition Def;
		Def.CardId = Id;
		Def.Name = Id;
		Def.Category = Cat;
		Def.Timing = TEXT("PlayPhaseOrDying");
		Def.MinTargets = 1;
		Def.MaxTargets = 1;
		Def.LimitPerTurn = (FCString::Strcmp(Handler, TEXT("EFF_DEAL_DAMAGE")) == 0) ? 1 : 0;
		Def.bEnabled = true;
		FHeroKillEffectSpec Spec;
		Spec.HandlerId = Handler;
		if (Key) Spec.Params.Add(Key, FHeroKillEffectParamValue::MakeInt(Val));
		Def.Effects.Add(Spec);
		return Def;
	}

	FHeroKillSkillDefinition MakeSkill(const FString& Id, EHeroKillSkillTriggerMode Mode, const TCHAR* Handler, EHeroKillSkillDefSource Source = EHeroKillSkillDefSource::Innate)
	{
		FHeroKillSkillDefinition Def;
		Def.SkillId = Id;
		Def.Name = Id;
		Def.TriggerMode = Mode;
		Def.SourceCategory = Source;
		Def.TargetRule = TEXT("Other");
		Def.bEnabled = true;
		FHeroKillEffectSpec Spec;
		Spec.HandlerId = Handler;
		Def.Effects.Add(Spec);
		Def.EffectHandlerIds.Add(Handler);
		return Def;
	}

	FHeroKillBattleStartRequest MakeReq(uint64 Id)
	{
		FHeroKillBattleStartRequest Req;
		Req.BattleId = Id;
		Req.RuleSetId = TEXT("R1");
		Req.ContentVersion = TEXT("0.2.0");
		Req.BattleSeed = 28028ULL;
		Req.OpeningCardsPerSeat = 3;
		Req.DrawPerTurn = 2;
		Req.HandLimitOverride = 12;
		Req.LoadoutMode = EHeroKillLoadoutMode::Official;

		FHeroKillCardDefinition Strike = MakeCard(TEXT("CARD_STRIKE"), EHeroKillCardCategory::Basic, TEXT("EFF_DEAL_DAMAGE"), TEXT("Damage"), 1);
		Strike.ResponseCardIds = { TEXT("CARD_DODGE") };
		Req.CardsById.Add(Strike.CardId, Strike);

		FHeroKillCardDefinition Dodge = MakeCard(TEXT("CARD_DODGE"), EHeroKillCardCategory::Basic, TEXT("EFF_NONE"));
		Dodge.Timing = TEXT("Response");
		Req.CardsById.Add(Dodge.CardId, Dodge);

		Req.CardsById.Add(TEXT("CARD_PEACH"), MakeCard(TEXT("CARD_PEACH"), EHeroKillCardCategory::Basic, TEXT("EFF_HEAL_HP"), TEXT("Heal"), 1));
		Req.CardsById.Add(TEXT("CARD_DRAW"), MakeCard(TEXT("CARD_DRAW"), EHeroKillCardCategory::Trick, TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1));
		Req.CardsById.Add(TEXT("CARD_DUEL"), MakeCard(TEXT("CARD_DUEL"), EHeroKillCardCategory::Trick, TEXT("EFF_NONE")));

		FHeroKillCardDefinition Armor = MakeCard(TEXT("CARD_ARMOR"), EHeroKillCardCategory::Equipment, TEXT("EFF_NONE"));
		Armor.SubCategory = TEXT("Armor");
		Armor.GrantedSkillId = TEXT("SKILL_R8_ARMOR");
		Req.CardsById.Add(Armor.CardId, Armor);

		Req.SkillsById.Add(TEXT("SKILL_R8_ARMOR"), MakeSkill(TEXT("SKILL_R8_ARMOR"), EHeroKillSkillTriggerMode::Passive, TEXT("EFF_ARMOR_JUDGE"), EHeroKillSkillDefSource::Equipment));

		FHeroKillSkillDefinition DodgeConv = MakeSkill(TEXT("SKILL_R8_DODGECONV"), EHeroKillSkillTriggerMode::Active, TEXT("EFF_VIRTUAL_CARD_CONVERT"));
		DodgeConv.Cost.CardCount = 1;
		DodgeConv.Effects[0].Params.Add(TEXT("VirtualCardId"), FHeroKillEffectParamValue::MakeString(TEXT("CARD_DODGE")));
		Req.SkillsById.Add(DodgeConv.SkillId, DodgeConv);

		FHeroKillSkillDefinition DrawConv = MakeSkill(TEXT("SKILL_R8_DRAWCONV"), EHeroKillSkillTriggerMode::Active, TEXT("EFF_VIRTUAL_CARD_CONVERT"));
		DrawConv.Cost.CardCount = 1;
		DrawConv.Effects[0].Params.Add(TEXT("VirtualCardId"), FHeroKillEffectParamValue::MakeString(TEXT("CARD_DRAW")));
		Req.SkillsById.Add(DrawConv.SkillId, DrawConv);

		FHeroKillSkillDefinition Spear = MakeSkill(TEXT("SKILL_R8_SPEAR"), EHeroKillSkillTriggerMode::Active, TEXT("EFF_VIRTUAL_CARD_CONVERT"));
		Spear.Cost.CardCount = 2;
		Spear.Effects[0].Params.Add(TEXT("VirtualCardId"), FHeroKillEffectParamValue::MakeString(TEXT("CARD_STRIKE")));
		Req.SkillsById.Add(Spear.SkillId, Spear);

		FHeroKillDeckDefinition Deck;
		Deck.DeckId = TEXT("DECK_R8");
		Deck.Name = TEXT("S28B 第8轮夹具牌表");
		Deck.Version = TEXT("1.0");
		Deck.bShuffle = false;
		Deck.bAllowDiscardRecycle = true;
		auto Add = [&Deck](const TCHAR* CardId, int32 Count)
		{
			FHeroKillDeckEntry E;
			E.CardId = CardId;
			E.Suit = EHeroKillCardSuit::Heart;
			FHeroKillCardRank::TryCreatePhysical(5, E.Rank);
			E.Count = Count;
			Deck.Entries.Add(E);
			Deck.ExpectedTotalCount += Count;
		};
		Add(TEXT("CARD_STRIKE"), 16);
		Add(TEXT("CARD_DODGE"), 12);
		Add(TEXT("CARD_PEACH"), 10);
		Add(TEXT("CARD_DRAW"), 10);
		Add(TEXT("CARD_DUEL"), 4);
		Add(TEXT("CARD_ARMOR"), 2);
		Req.Deck = Deck;

		for (int32 Seat = 0; Seat < 2; ++Seat)
		{
			FHeroKillBattleSeatConfig S;
			S.Hero = MakeHero(FString::Printf(TEXT("H_R8_%d"), Seat));
			S.Faction = (Seat == 0) ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
			S.bIsHuman = (Seat == 0);
			if (Seat == 1)
			{
				S.Hero.InnateSkillIds = { TEXT("SKILL_R8_DODGECONV"), TEXT("SKILL_R8_DRAWCONV"), TEXT("SKILL_R8_SPEAR") };
			}
			Req.Seats.Add(S);
		}
		return Req;
	}

	bool EnterPlay(FHeroKillBattle& Battle, FString& Err)
	{
		return Battle.TryAdvancePhase(Err) && Battle.TryAdvancePhase(Err) && Battle.TryAdvancePhase(Err);
	}

	int32 FindIn(const FHeroKillBattle& Battle, const TArray<int32>& Zone, const FString& CardId)
	{
		for (const int32 Id : Zone)
		{
			const FHeroKillEntityCard* Card = Battle.GetZones().FindEntityCard(Id);
			if (Card && Card->CardId == CardId) return Id;
		}
		return 0;
	}

	bool MoveToHand(FHeroKillBattle& Battle, const FString& CardId, int32 Seat, int32& OutId, FString& Err)
	{
		OutId = FindIn(Battle, Battle.GetZones().GetDrawPile(), CardId);
		FHeroKillCardLocation From = FHeroKillCardLocation::MakeDrawPile();
		if (OutId <= 0)
		{
			OutId = FindIn(Battle, Battle.GetZones().GetDiscardPile(), CardId);
			From = FHeroKillCardLocation::MakeDiscardPile();
		}
		if (OutId <= 0)
		{
			for (int32 Other = 0; Other < Battle.GetSeatCount(); ++Other)
			{
				OutId = FindIn(Battle, Battle.GetZones().GetHandCards(Other), CardId);
				if (OutId > 0) { From = FHeroKillCardLocation::MakeHand(Other); break; }
			}
		}
		return OutId > 0 && FHeroKillBattleTestAccessor::TryArrangeCards(Battle, { OutId }, From, FHeroKillCardLocation::MakeHand(Seat), Err);
	}

	FHeroKillResponse MakeResp(const FHeroKillBattle& Battle, const TCHAR* Action, int32 Card = 0)
	{
		FHeroKillResponse R;
		if (const FHeroKillDecisionRequest* Open = Battle.GetOpenRequest())
		{
			R.BattleId = Open->BattleId;
			R.RequestSeq = Open->RequestSeq;
			R.ResponderSeat = Open->ResponderSeat;
			R.Kind = Open->Kind;
		}
		R.ChosenAction = Action;
		R.EntityCardId = Card;
		return R;
	}

	uint64 FindInst(const FHeroKillBattle& Battle, int32 Seat, const FString& DefId)
	{
		for (const FHeroKillSkillInstance& Inst : Battle.GetSkillRegistry().GetAllInstances())
		{
			if (Inst.OwnerSeat == Seat && Inst.DefId == DefId) return Inst.StableInstanceId;
		}
		return 0ULL;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28BR8ArmorModeAndNativeSourceTest,
	"HeroKill.S28B.ReviewR8.ArmorModeGuardAndNativeSourceClassification",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS28BR8ArmorModeAndNativeSourceTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS28BR8Internal;
	FString Err;

	// 反例 1：零底牌防具前置模式检查（Cost / Imitate / Convert 全部拒绝，零副作用，原序号合法重试成功）
	{
		FHeroKillBattle ArmorBattle;
		if (!TestTrue(TEXT("反例1开局"), ArmorBattle.TryStart(MakeReq(28981ULL), Err))) { AddError(Err); return false; }
		if (!TestTrue(TEXT("反例1进入出牌"), EnterPlay(ArmorBattle, Err))) { AddError(Err); return false; }
		int32 ArmorId = 0, StrikeId = 0;
		TestTrue(TEXT("反例1防具入手"), MoveToHand(ArmorBattle, TEXT("CARD_ARMOR"), 1, ArmorId, Err));
		TestTrue(TEXT("反例1装备防具"), FHeroKillBattleTestAccessor::TryArrangeCards(
			ArmorBattle, { ArmorId }, FHeroKillCardLocation::MakeHand(1),
			FHeroKillCardLocation::MakeEquipment(1, EHeroKillEquipmentSlot::Armor), Err));
		TestTrue(TEXT("反例1准备杀"), MoveToHand(ArmorBattle, TEXT("CARD_STRIKE"), 0, StrikeId, Err));
		TestTrue(TEXT("反例1出杀"), FHeroKillCardPlayDispatcher::TryPlayCard(ArmorBattle, 0, StrikeId, { 1 }, Err));

		const FHeroKillDecisionRequest* OpenBefore = ArmorBattle.GetOpenRequest();
		if (!TestNotNull(TEXT("反例1存在防御窗口"), OpenBefore)) { return false; }
		const uint64 OrigSeq = OpenBefore->RequestSeq;
		const TArray<int32> HandBefore = ArmorBattle.GetZones().GetHandCards(1);
		const TArray<int32> DiscardBefore = ArmorBattle.GetZones().GetDiscardPile();
		const EHeroKillUsageMode ModeBefore = ArmorBattle.GetS28BState().LastUsageMode;
		const FString RoleBefore = ArmorBattle.GetS28BState().LastStrikeRole;
		const uint64 ArmorInstId = FindInst(ArmorBattle, 1, TEXT("SKILL_R8_ARMOR"));
		TestTrue(TEXT("反例1已绑定防具实例"), ArmorInstId != 0ULL);

		const EHeroKillUsageMode IllegalModes[] = {
			EHeroKillUsageMode::Cost,
			EHeroKillUsageMode::Imitate,
			EHeroKillUsageMode::Convert
		};
		for (const EHeroKillUsageMode BadMode : IllegalModes)
		{
			FHeroKillResponse BadArmor = MakeResp(ArmorBattle, TEXT("Defend"));
			BadArmor.SourceInstanceId = ArmorInstId;
			BadArmor.UsageMode = BadMode;
			TestFalse(TEXT("反例1零底牌防具拒绝非法模式"), ArmorBattle.TrySubmitResponse(BadArmor, Err));

			const FHeroKillDecisionRequest* OpenAfter = ArmorBattle.GetOpenRequest();
			TestTrue(TEXT("反例1拒绝后原请求保持打开且序号不变"),
				OpenAfter != nullptr && OpenAfter->bOpen && OpenAfter->RequestSeq == OrigSeq && OpenAfter->Kind == EHeroKillRequestKind::StrikeDefend);
			TestEqual(TEXT("反例1拒绝后手牌不变"), ArmorBattle.GetZones().GetHandCards(1), HandBefore);
			TestEqual(TEXT("反例1拒绝后弃牌堆不变"), ArmorBattle.GetZones().GetDiscardPile(), DiscardBefore);
			TestEqual(TEXT("反例1拒绝后防具仍在装备区"),
				ArmorBattle.GetZones().GetEquipmentCardInSlot(1, EHeroKillEquipmentSlot::Armor), ArmorId);
			TestEqual(TEXT("反例1拒绝后观察态使用模式不变"), ArmorBattle.GetS28BState().LastUsageMode, ModeBefore);
			TestEqual(TEXT("反例1拒绝后观察态杀角色不变"), ArmorBattle.GetS28BState().LastStrikeRole, RoleBefore);
			TestTrue(TEXT("反例1拒绝后牌区守恒"), ArmorBattle.GetZones().VerifyConservation(Err));
		}

		// 原序号下合法防具零底牌重试必须成功，验证防具机会未被非法提交消耗。
		FHeroKillResponse ValidArmor = MakeResp(ArmorBattle, TEXT("Defend"));
		ValidArmor.RequestSeq = OrigSeq;
		ValidArmor.SourceInstanceId = ArmorInstId;
		ValidArmor.UsageMode = EHeroKillUsageMode::Native;
		TestTrue(TEXT("反例1原序号合法防具零底牌重试成功"), ArmorBattle.TrySubmitResponse(ValidArmor, Err));
		TestEqual(TEXT("反例1防具响应分类为 Respond"), ArmorBattle.GetS28BState().LastUsageMode, EHeroKillUsageMode::Respond);
		TestEqual(TEXT("反例1防具响应角色为 Response"), ArmorBattle.GetS28BState().LastStrikeRole, FString(TEXT("Response")));
		TestTrue(TEXT("反例1重试后牌区守恒"), ArmorBattle.GetZones().VerifyConservation(Err));
	}

	// 反例 2：原生闪携带冲突技能来源拒绝（零副作用 + 原序号合法重试 + 保留真转化防御）
	{
		FHeroKillBattle NativeDodgeBattle;
		if (!TestTrue(TEXT("反例2开局"), NativeDodgeBattle.TryStart(MakeReq(28982ULL), Err))) { AddError(Err); return false; }
		if (!TestTrue(TEXT("反例2进入出牌"), EnterPlay(NativeDodgeBattle, Err))) { AddError(Err); return false; }
		int32 StrikeId = 0, DodgeId = 0;
		TestTrue(TEXT("反例2准备杀"), MoveToHand(NativeDodgeBattle, TEXT("CARD_STRIKE"), 0, StrikeId, Err));
		TestTrue(TEXT("反例2准备闪"), MoveToHand(NativeDodgeBattle, TEXT("CARD_DODGE"), 1, DodgeId, Err));
		TestTrue(TEXT("反例2出杀"), FHeroKillCardPlayDispatcher::TryPlayCard(NativeDodgeBattle, 0, StrikeId, { 1 }, Err));

		const FHeroKillDecisionRequest* OpenBefore = NativeDodgeBattle.GetOpenRequest();
		if (!TestNotNull(TEXT("反例2存在防御窗口"), OpenBefore)) { return false; }
		const uint64 OrigSeq = OpenBefore->RequestSeq;
		const TArray<int32> HandBefore = NativeDodgeBattle.GetZones().GetHandCards(1);
		const TArray<int32> DiscardBefore = NativeDodgeBattle.GetZones().GetDiscardPile();
		const EHeroKillUsageMode ModeBefore = NativeDodgeBattle.GetS28BState().LastUsageMode;
		const FString RoleBefore = NativeDodgeBattle.GetS28BState().LastStrikeRole;
		const uint64 ConflictInstId = FindInst(NativeDodgeBattle, 1, TEXT("SKILL_R8_DRAWCONV"));
		TestTrue(TEXT("反例2存在冲突转化实例"), ConflictInstId != 0ULL);

		FHeroKillResponse ForgedDodge = MakeResp(NativeDodgeBattle, TEXT("Defend"), DodgeId);
		ForgedDodge.UsageMode = EHeroKillUsageMode::Native;
		ForgedDodge.SourceInstanceId = ConflictInstId;
		TestFalse(TEXT("反例2原生闪拒绝冲突技能来源"), NativeDodgeBattle.TrySubmitResponse(ForgedDodge, Err));

		const FHeroKillDecisionRequest* OpenAfter = NativeDodgeBattle.GetOpenRequest();
		TestTrue(TEXT("反例2拒绝后原请求序号不变"),
			OpenAfter != nullptr && OpenAfter->bOpen && OpenAfter->RequestSeq == OrigSeq && OpenAfter->Kind == EHeroKillRequestKind::StrikeDefend);
		TestEqual(TEXT("反例2拒绝后手牌不变"), NativeDodgeBattle.GetZones().GetHandCards(1), HandBefore);
		TestEqual(TEXT("反例2拒绝后弃牌堆不变"), NativeDodgeBattle.GetZones().GetDiscardPile(), DiscardBefore);
		TestEqual(TEXT("反例2拒绝后观察态使用模式不变"), NativeDodgeBattle.GetS28BState().LastUsageMode, ModeBefore);
		TestEqual(TEXT("反例2拒绝后观察态杀角色不变"), NativeDodgeBattle.GetS28BState().LastStrikeRole, RoleBefore);
		TestTrue(TEXT("反例2拒绝后牌区守恒"), NativeDodgeBattle.GetZones().VerifyConservation(Err));

		FHeroKillResponse ValidDodge = MakeResp(NativeDodgeBattle, TEXT("Defend"), DodgeId);
		ValidDodge.RequestSeq = OrigSeq;
		ValidDodge.UsageMode = EHeroKillUsageMode::Native;
		ValidDodge.SourceInstanceId = 0ULL;
		TestTrue(TEXT("反例2原序号合法原生闪重试成功"), NativeDodgeBattle.TrySubmitResponse(ValidDodge, Err));
		TestEqual(TEXT("反例2原生闪分类为 Respond"), NativeDodgeBattle.GetS28BState().LastUsageMode, EHeroKillUsageMode::Respond);
		TestEqual(TEXT("反例2原生闪角色为 Response"), NativeDodgeBattle.GetS28BState().LastStrikeRole, FString(TEXT("Response")));
		TestFalse(TEXT("反例2原生闪已离手"), NativeDodgeBattle.GetZones().GetHandCards(1).Contains(DodgeId));
		TestTrue(TEXT("反例2重试后牌区守恒"), NativeDodgeBattle.GetZones().VerifyConservation(Err));

		// 保留真转化防御
		FHeroKillBattle RealConvBattle;
		if (!TestTrue(TEXT("反例2真转化开局"), RealConvBattle.TryStart(MakeReq(28983ULL), Err))) { AddError(Err); return false; }
		if (!TestTrue(TEXT("反例2真转化进入出牌"), EnterPlay(RealConvBattle, Err))) { AddError(Err); return false; }
		int32 Strike2 = 0, BaseCard = 0;
		TestTrue(TEXT("反例2真转化准备杀"), MoveToHand(RealConvBattle, TEXT("CARD_STRIKE"), 0, Strike2, Err));
		TestTrue(TEXT("反例2真转化准备底牌"), MoveToHand(RealConvBattle, TEXT("CARD_STRIKE"), 1, BaseCard, Err));
		TestTrue(TEXT("反例2真转化出杀"), FHeroKillCardPlayDispatcher::TryPlayCard(RealConvBattle, 0, Strike2, { 1 }, Err));
		FHeroKillResponse RealConv = MakeResp(RealConvBattle, TEXT("Defend"), BaseCard);
		RealConv.UsageMode = EHeroKillUsageMode::Convert;
		RealConv.SourceInstanceId = FindInst(RealConvBattle, 1, TEXT("SKILL_R8_DODGECONV"));
		TestTrue(TEXT("反例2真转化防御继续成功"), RealConvBattle.TrySubmitResponse(RealConv, Err));
		TestEqual(TEXT("反例2真转化防御分类为 Convert"), RealConvBattle.GetS28BState().LastUsageMode, EHeroKillUsageMode::Convert);
		TestEqual(TEXT("反例2真转化防御角色为 Response"), RealConvBattle.GetS28BState().LastStrikeRole, FString(TEXT("Response")));
		TestTrue(TEXT("反例2真转化牌区守恒"), RealConvBattle.GetZones().VerifyConservation(Err));
	}

	// 反例 3：决斗原生杀携带冲突技能来源拒绝（零副作用 + 原序号合法重试 + 保留双底牌转化响应）
	{
		FHeroKillBattle DuelBattle;
		if (!TestTrue(TEXT("反例3开局"), DuelBattle.TryStart(MakeReq(28984ULL), Err))) { AddError(Err); return false; }
		if (!TestTrue(TEXT("反例3进入出牌"), EnterPlay(DuelBattle, Err))) { AddError(Err); return false; }
		int32 DuelCard = 0, DuelStrike = 0;
		TestTrue(TEXT("反例3决斗入手"), MoveToHand(DuelBattle, TEXT("CARD_DUEL"), 0, DuelCard, Err));
		TestTrue(TEXT("反例3启动决斗"), FHeroKillBattleTestAccessor::TryBeginDuelForTest(
			DuelBattle, DuelCard, 1, { TEXT("CARD_STRIKE") }, 1, 1, Err));
		TestTrue(TEXT("反例3准备决斗杀"), MoveToHand(DuelBattle, TEXT("CARD_STRIKE"), 1, DuelStrike, Err));

		const FHeroKillDecisionRequest* OpenBefore = DuelBattle.GetOpenRequest();
		if (!TestNotNull(TEXT("反例3存在决斗响应窗口"), OpenBefore)) { return false; }
		const uint64 OrigSeq = OpenBefore->RequestSeq;
		const TArray<int32> HandBefore = DuelBattle.GetZones().GetHandCards(1);
		const TArray<int32> DiscardBefore = DuelBattle.GetZones().GetDiscardPile();
		const EHeroKillUsageMode ModeBefore = DuelBattle.GetS28BState().LastUsageMode;
		const FString RoleBefore = DuelBattle.GetS28BState().LastStrikeRole;
		const uint64 DrawConvInstId = FindInst(DuelBattle, 1, TEXT("SKILL_R8_DRAWCONV"));
		TestTrue(TEXT("反例3存在摸牌转化实例"), DrawConvInstId != 0ULL);

		FHeroKillResponse BadConvDuel = MakeResp(DuelBattle, TEXT("PlayStrike"), DuelStrike);
		BadConvDuel.UsageMode = EHeroKillUsageMode::Convert;
		BadConvDuel.SourceInstanceId = DrawConvInstId;
		TestFalse(TEXT("反例3决斗拒绝摸牌转化"), DuelBattle.TrySubmitResponse(BadConvDuel, Err));

		FHeroKillResponse ForgedNativeDuel = MakeResp(DuelBattle, TEXT("PlayStrike"), DuelStrike);
		ForgedNativeDuel.UsageMode = EHeroKillUsageMode::Native;
		ForgedNativeDuel.SourceInstanceId = DrawConvInstId;
		TestFalse(TEXT("反例3决斗原生杀拒绝冲突技能来源"), DuelBattle.TrySubmitResponse(ForgedNativeDuel, Err));

		const FHeroKillDecisionRequest* OpenAfter = DuelBattle.GetOpenRequest();
		TestTrue(TEXT("反例3拒绝后原请求序号不变"),
			OpenAfter != nullptr && OpenAfter->bOpen && OpenAfter->RequestSeq == OrigSeq && OpenAfter->Kind == EHeroKillRequestKind::DuelRespond);
		TestEqual(TEXT("反例3拒绝后手牌不变"), DuelBattle.GetZones().GetHandCards(1), HandBefore);
		TestEqual(TEXT("反例3拒绝后弃牌堆不变"), DuelBattle.GetZones().GetDiscardPile(), DiscardBefore);
		TestEqual(TEXT("反例3拒绝后观察态使用模式不变"), DuelBattle.GetS28BState().LastUsageMode, ModeBefore);
		TestEqual(TEXT("反例3拒绝后观察态杀角色不变"), DuelBattle.GetS28BState().LastStrikeRole, RoleBefore);
		TestTrue(TEXT("反例3拒绝后牌区守恒"), DuelBattle.GetZones().VerifyConservation(Err));

		FHeroKillResponse ValidDuelStrike = MakeResp(DuelBattle, TEXT("PlayStrike"), DuelStrike);
		ValidDuelStrike.RequestSeq = OrigSeq;
		ValidDuelStrike.UsageMode = EHeroKillUsageMode::Native;
		ValidDuelStrike.SourceInstanceId = 0ULL;
		TestTrue(TEXT("反例3原序号合法决斗原生杀重试成功"), DuelBattle.TrySubmitResponse(ValidDuelStrike, Err));
		TestEqual(TEXT("反例3决斗原生杀分类为 Respond"), DuelBattle.GetS28BState().LastUsageMode, EHeroKillUsageMode::Respond);
		TestEqual(TEXT("反例3决斗原生杀角色为 Response"), DuelBattle.GetS28BState().LastStrikeRole, FString(TEXT("Response")));
		TestFalse(TEXT("反例3决斗原生杀已离手"), DuelBattle.GetZones().GetHandCards(1).Contains(DuelStrike));
		TestTrue(TEXT("反例3轮转至0号继续决斗"),
			DuelBattle.GetOpenRequest() != nullptr && DuelBattle.GetOpenRequest()->ResponderSeat == 0);
		TestTrue(TEXT("反例3重试后牌区守恒"), DuelBattle.GetZones().VerifyConservation(Err));

		// 保留双底牌转化响应
		FHeroKillBattle SpearDuelBattle;
		if (!TestTrue(TEXT("反例3双底牌开局"), SpearDuelBattle.TryStart(MakeReq(28985ULL), Err))) { AddError(Err); return false; }
		if (!TestTrue(TEXT("反例3双底牌进入出牌"), EnterPlay(SpearDuelBattle, Err))) { AddError(Err); return false; }
		int32 DuelCard2 = 0, SpearA = 0, SpearB = 0;
		TestTrue(TEXT("反例3双底牌决斗入手"), MoveToHand(SpearDuelBattle, TEXT("CARD_DUEL"), 0, DuelCard2, Err));
		TestTrue(TEXT("反例3双底牌启动决斗"), FHeroKillBattleTestAccessor::TryBeginDuelForTest(
			SpearDuelBattle, DuelCard2, 1, { TEXT("CARD_STRIKE") }, 1, 1, Err));
		TestTrue(TEXT("反例3双底牌A"), MoveToHand(SpearDuelBattle, TEXT("CARD_PEACH"), 1, SpearA, Err));
		TestTrue(TEXT("反例3双底牌B"), MoveToHand(SpearDuelBattle, TEXT("CARD_DRAW"), 1, SpearB, Err));
		FHeroKillResponse SpearResp = MakeResp(SpearDuelBattle, TEXT("PlayStrike"));
		SpearResp.EntityCardId = 0;
		SpearResp.BaseEntityCardIds = { SpearA, SpearB };
		SpearResp.UsageMode = EHeroKillUsageMode::Convert;
		SpearResp.SourceInstanceId = FindInst(SpearDuelBattle, 1, TEXT("SKILL_R8_SPEAR"));
		TestTrue(TEXT("反例3双底牌转化决斗出杀继续成功"), SpearDuelBattle.TrySubmitResponse(SpearResp, Err));
		TestEqual(TEXT("反例3双底牌转化分类为 Convert"), SpearDuelBattle.GetS28BState().LastUsageMode, EHeroKillUsageMode::Convert);
		TestEqual(TEXT("反例3双底牌转化角色为 Response"), SpearDuelBattle.GetS28BState().LastStrikeRole, FString(TEXT("Response")));
		TestFalse(TEXT("反例3双底牌A已离手"), SpearDuelBattle.GetZones().GetHandCards(1).Contains(SpearA));
		TestFalse(TEXT("反例3双底牌B已离手"), SpearDuelBattle.GetZones().GetHandCards(1).Contains(SpearB));
		TestTrue(TEXT("反例3双底牌牌区守恒"), SpearDuelBattle.GetZones().VerifyConservation(Err));
	}

	return true;
}
