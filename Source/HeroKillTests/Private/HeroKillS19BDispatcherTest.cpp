// 版权与工程归属：HeroKill
// 职责：覆盖 Step 19B 统一数据驱动出牌派发（10 种演示牌、脱敏选牌、统一救援、抵消测试定义）与参数真实消费回归。
// 依赖：HeroKillCore、HeroKillData 与 UE 自动化测试框架。
// 生命周期边界：仅在 Editor 测试模块运行，构造纯内存对局，不修改磁盘资产。

#include "Battle/HeroKillBattle.h"
#include "Battle/HeroKillBattleTestAccessor.h"
#include "Effects/HeroKillCardPlayDispatcher.h"
#include "Effects/HeroKillEquipmentPlay.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "Rules/HeroKillCombatRules.h"
#include "StaticData/HeroKillGameDataLoader.h"

namespace HeroKillS19BDispTestInternal
{
	/** 加载工程默认演示静态数据快照。 */
	static bool LoadDemoSnapshot(TSharedPtr<const FHeroKillGameDataSnapshot>& OutSnapshot)
	{
		const FString Root = FPaths::Combine(FPaths::ProjectContentDir(), TEXT("GameData"));
		const FHeroKillDataLoadResult Res = FHeroKillGameDataLoader::LoadAndValidateBatch(Root, FHeroKillDataBatchRequest());
		if (!Res.bSuccess || !Res.Snapshot.IsValid())
		{
			return false;
		}
		OutSnapshot = Res.Snapshot;
		return true;
	}

	/** 向牌表追加指定张数的牌。 */
	static void AddCard(FHeroKillDeckDefinition& Deck, const TCHAR* CardId, EHeroKillCardSuit Suit, int32 RankNum, int32 Count = 1)
	{
		FHeroKillDeckEntry Entry;
		Entry.CardId = CardId;
		Entry.Suit = Suit;
		FHeroKillCardRank::TryCreatePhysical(RankNum, Entry.Rank);
		Entry.Count = Count;
		Deck.Entries.Add(Entry);
		Deck.ExpectedTotalCount += Count;
	}

	/** 构造测试英雄。 */
	static FHeroKillHeroDefinition MakeHero(const TCHAR* Id, int32 MaxHp, int32 InitHp)
	{
		FHeroKillHeroDefinition Hero;
		Hero.HeroId = Id;
		Hero.Name = Id;
		Hero.MaxHp = MaxHp;
		Hero.InitialHp = InitHp;
		return Hero;
	}

	/** 推进至当前行动方出牌阶段。 */
	static bool AdvanceToPlay(FHeroKillBattle& Battle, FString& Error)
	{
		return Battle.TryAdvancePhase(Error) && Battle.TryAdvancePhase(Error) && Battle.TryAdvancePhase(Error);
	}

	/** 构造针对当前挂起请求的响应模板。 */
	static FHeroKillResponse MakeResp(const FHeroKillBattle& Battle, const TCHAR* Action, int32 CardId = 0)
	{
		FHeroKillResponse Resp;
		if (const FHeroKillDecisionRequest* Open = Battle.GetOpenRequest())
		{
			Resp.BattleId = Open->BattleId;
			Resp.RequestSeq = Open->RequestSeq;
			Resp.ResponderSeat = Open->ResponderSeat;
			Resp.Kind = Open->Kind;
		}
		Resp.ChosenAction = Action;
		Resp.EntityCardId = CardId;
		return Resp;
	}

	/** 构造测试用防御坐骑定义（用于跨命中边界的距离测试）。 */
	static FHeroKillCardDefinition MakeDefensiveHorseDef()
	{
		FHeroKillCardDefinition Def;
		Def.CardId = TEXT("CARD_TEST_DEF_MOUNT");
		Def.Name = TEXT("测试防御马");
		Def.Category = EHeroKillCardCategory::Equipment;
		Def.SubCategory = TEXT("DefensiveMount");
		Def.Timing = TEXT("PlayPhase");
		Def.bEnabled = true;
		FHeroKillEffectSpec Eff;
		Eff.HandlerId = TEXT("EFF_STAT_DISTANCE_OFFSET");
		Eff.Params.Add(TEXT("DistanceDelta"), FHeroKillEffectParamValue::MakeInt(1));
		Def.Effects.Add(Eff);
		return Def;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS19BAllTenCardsTest,
	"HeroKill.S19B.Dispatcher.AllTenDemoCardsAndNullify",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 验证 10 种既有演示牌经 FHeroKillCardPlayDispatcher::TryPlayCard 与 TryCommitPlayIntent 统一派发，
 * 覆盖脱敏选牌（暗手牌盲选令牌不泄露牌面、失效候选零变更拒绝）、统一救援与测试态无懈抵消。
 */
bool FHeroKillS19BAllTenCardsTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS19BDispTestInternal;

	TSharedPtr<const FHeroKillGameDataSnapshot> Snapshot;
	if (!TestTrue(TEXT("应成功加载默认演示数据快照"), LoadDemoSnapshot(Snapshot)))
	{
		return false;
	}

	// 1. 杀 + 闪 + 桃（含濒死救援与主动打闪被拒）。
	{
		FHeroKillBattleStartRequest Req;
		Req.BattleId = 19201ULL;
		Req.BattleSeed = 19201ULL;
		Req.RuleSetId = Snapshot->RuleSetId;
		Req.ContentVersion = Snapshot->ContentVersion;
		Req.CardsById = Snapshot->CardsById;
		Req.Deck.DeckId = TEXT("DECK_19B_BASIC");
		Req.Deck.Name = TEXT("基础攻防回血测试牌表");
		Req.Deck.Version = TEXT("0.1.0-test");
		Req.Deck.bShuffle = false;
		// 实体 1,3 发给座位 0（杀、桃）；实体 2,4 发给座位 1（闪、桃）；实体 5 留摸牌堆（座位 0 摸牌阶段摸入）。
		AddCard(Req.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Spade, 7, 1);
		AddCard(Req.Deck, TEXT("CARD_DEMO_DODGE"), EHeroKillCardSuit::Diamond, 2, 1);
		AddCard(Req.Deck, TEXT("CARD_DEMO_PEACH"), EHeroKillCardSuit::Heart, 6, 1);
		AddCard(Req.Deck, TEXT("CARD_DEMO_PEACH"), EHeroKillCardSuit::Heart, 7, 1);
		AddCard(Req.Deck, TEXT("CARD_DEMO_DODGE"), EHeroKillCardSuit::Diamond, 3, 1);
		AddCard(Req.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Club, 8, 2);
		Req.Seat0Hero = MakeHero(TEXT("HERO_A"), 4, 3);
		Req.Seat1Hero = MakeHero(TEXT("HERO_B"), 4, 1);
		Req.OpeningCardsPerSeat = 2;
		Req.DrawPerTurn = 1;

		FHeroKillBattle Battle;
		FString Error;
		TestTrue(TEXT("开局并进入出牌阶段"), Battle.TryStart(Req, Error) && AdvanceToPlay(Battle, Error));

		// 主动打出闪（实体 5）必须被拒绝。
		TestFalse(TEXT("出牌阶段主动打出闪应拒绝"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, 5, {}, Error));

		// 满血前打出桃（实体 3）自回血 3 -> 4。
		TestTrue(TEXT("经意图提交桃回血应成功"), Battle.TrySetPlayIntent(0, 3, 0, Error) && Battle.TryCommitPlayIntent(0, Error));
		TestEqual(TEXT("座位 0 体力应回到 4"), Battle.FindPlayer(0)->CurrentHp, 4);

		// 杀（实体 1）打向 1 血的座位 1，座位 1 放弃闪进入濒死，经统一救援集合交桃（实体 4）救回。
		TestTrue(TEXT("统一派发打出杀应挂起防御请求"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, 1, { 1 }, Error));
		TestEqual(TEXT("挂起请求应为 StrikeDefend"), Battle.GetOpenRequest()->Kind, EHeroKillRequestKind::StrikeDefend);
		TestTrue(TEXT("目标放弃防御触发濒死求救"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass"), 0), Error));
		TestTrue(TEXT("应进入濒死求救"), Battle.IsDying());
		// 座位 0 先被问，放弃后问座位 1，座位 1 交桃（实体 4）救回。
		TestTrue(TEXT("座位 0 放弃救援"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass"), 0), Error));
		TestTrue(TEXT("座位 1 交桃救回"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Rescue"), 4), Error));
		TestFalse(TEXT("救回后濒死结束"), Battle.IsDying());
		TestEqual(TEXT("座位 1 救回后体力为 1"), Battle.FindPlayer(1)->CurrentHp, 1);
		TestEqual(TEXT("根事件栈应已清空"), Battle.GetEventCount(), 0);
	}

	// 2. 无中、过拆（脱敏选牌）、顺牵（距离校验 + 转移保 ID）、乐思、观星判、进攻马、连锋刃。
	{
		FHeroKillBattleStartRequest Req;
		Req.BattleId = 19202ULL;
		Req.BattleSeed = 19202ULL;
		Req.RuleSetId = Snapshot->RuleSetId;
		Req.ContentVersion = Snapshot->ContentVersion;
		Req.CardsById = Snapshot->CardsById;
		Req.SkillsById = Snapshot->SkillsById;
		Req.CardsById.Add(TEXT("CARD_TEST_DEF_MOUNT"), MakeDefensiveHorseDef());
		Req.Deck.DeckId = TEXT("DECK_19B_TRICKS_EQUIP");
		Req.Deck.Name = TEXT("锦囊与装备测试牌表");
		Req.Deck.Version = TEXT("0.1.0-test");
		Req.Deck.bShuffle = false;
		// 开局各发 4 张（实体 1,3,5,7 给座位 0；实体 2,4,6,8 给座位 1）；摸牌阶段座位 0 摸 2 张（实体 9,10）。
		AddCard(Req.Deck, TEXT("CARD_DEMO_DRAW_TWO"), EHeroKillCardSuit::Heart, 7, 1);            // 实体 1 发给座位 0
		AddCard(Req.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Club, 4, 1);              // 实体 2 发给座位 1 手牌
		AddCard(Req.Deck, TEXT("CARD_DEMO_DISCARD_ONE"), EHeroKillCardSuit::Spade, 3, 1);        // 实体 3 发给座位 0
		AddCard(Req.Deck, TEXT("CARD_DEMO_DODGE"), EHeroKillCardSuit::Diamond, 4, 1);            // 实体 4 发给座位 1 手牌
		AddCard(Req.Deck, TEXT("CARD_DEMO_STEAL_ONE"), EHeroKillCardSuit::Diamond, 5, 1);        // 实体 5 发给座位 0
		AddCard(Req.Deck, TEXT("CARD_DEMO_PEACH"), EHeroKillCardSuit::Heart, 8, 1);              // 实体 6 发给座位 1 手牌
		AddCard(Req.Deck, TEXT("CARD_DEMO_DELAY_SKIP"), EHeroKillCardSuit::Club, 6, 1);          // 实体 7 发给座位 0
		AddCard(Req.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Spade, 9, 1);             // 实体 8 发给座位 1 手牌
		AddCard(Req.Deck, TEXT("CARD_DEMO_JUDGMENT_DRAW"), EHeroKillCardSuit::Heart, 9, 1);      // 实体 9 由座位 0 摸入
		AddCard(Req.Deck, TEXT("CARD_DEMO_EQUIP_MOUNT_MINUS"), EHeroKillCardSuit::Spade, 5, 1);  // 实体 10 由座位 0 摸入
		AddCard(Req.Deck, TEXT("CARD_DEMO_EQUIP_WEAPON_TRIGGER"), EHeroKillCardSuit::Club, 1, 1);// 实体 11 由无中生有摸入
		AddCard(Req.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Heart, 10, 1);            // 实体 12 由无中生有摸入
		AddCard(Req.Deck, TEXT("CARD_DEMO_PEACH"), EHeroKillCardSuit::Heart, 2, 1);              // 实体 13 观星判翻红牌成功
		AddCard(Req.Deck, TEXT("CARD_DEMO_DODGE"), EHeroKillCardSuit::Diamond, 10, 2);           // 实体 14、15 观星判摸 2 张
		AddCard(Req.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Spade, 11, 2);            // 实体 16、17 乐思翻黑桃失效
		Req.Seat0Hero = MakeHero(TEXT("HERO_A"), 4, 4);
		Req.Seat1Hero = MakeHero(TEXT("HERO_B"), 4, 4);
		Req.OpeningCardsPerSeat = 4;
		Req.DrawPerTurn = 2;

		FHeroKillBattle Battle;
		FString Error;
		TestTrue(TEXT("锦囊装备局开局进入出牌阶段"), Battle.TryStart(Req, Error) && AdvanceToPlay(Battle, Error));

		// 无中生有（实体 1）：摸 2 张（实体 11、12）。
		const int32 HandBeforeDraw = Battle.GetZones().GetHandCards(0).Num();
		TestTrue(TEXT("打出无中生有应成功"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, 1, {}, Error));
		TestEqual(TEXT("无中生有后手牌应净增 1 张（出 1 摸 2）"), Battle.GetZones().GetHandCards(0).Num(), HandBeforeDraw + 1);

		// 过拆（实体 3）：挂起脱敏 SelectTargetCard，验证暗手牌不泄露实体 ID，且错目标/非法区/越界令牌零变更拒绝。
		TestTrue(TEXT("打出过拆应挂起 SelectTargetCard"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, 3, { 1 }, Error));
		const FHeroKillDecisionRequest* Open = Battle.GetOpenRequest();
		TestNotNull(TEXT("应存在挂起选牌请求"), Open);
		TestEqual(TEXT("请求类型应为 SelectTargetCard"), Open->Kind, EHeroKillRequestKind::SelectTargetCard);
		TestEqual(TEXT("目标座位应为 1"), Open->TargetSeat, 1);
		TestEqual(TEXT("座位 1 应有 4 个暗手牌候选"), Open->SelectCandidates.Num(), 4);
		for (const FHeroKillSelectCandidate& Cand : Open->SelectCandidates)
		{
			TestEqual(TEXT("暗手牌候选区域为 Hand"), Cand.Zone, EHeroKillCardZone::Hand);
			TestEqual(TEXT("暗手牌严禁公开真实实体 ID"), Cand.PublicEntityCardId, 0);
			TestTrue(TEXT("暗手牌应分配正整数不透明令牌"), Cand.HandOpaqueToken > 0);
		}
		// 非法区域与越界令牌预检拒绝且零变更。
		FHeroKillResponse BadResp = MakeResp(Battle, TEXT("SelectCard"), 0);
		BadResp.TargetZone = EHeroKillCardZone::DrawPile;
		BadResp.TargetSlotOrEntityId = 1;
		TestFalse(TEXT("非法区域选牌应拒绝"), Battle.TrySubmitResponse(BadResp, Error));
		BadResp.TargetZone = EHeroKillCardZone::Hand;
		BadResp.TargetSlotOrEntityId = 999;
		TestFalse(TEXT("越界盲选令牌应拒绝"), Battle.TrySubmitResponse(BadResp, Error));
		TestEqual(TEXT("预检拒绝后座位 1 手牌数零变更"), Battle.GetZones().GetHandCards(1).Num(), 4);

		// 合法提交盲选令牌 1（对应实体 2）弃置之。
		FHeroKillResponse GoodSelect = MakeResp(Battle, TEXT("SelectCard"), 0);
		GoodSelect.TargetZone = EHeroKillCardZone::Hand;
		GoodSelect.TargetSlotOrEntityId = Open->SelectCandidates[0].HandOpaqueToken;
		TestTrue(TEXT("提交合法暗手牌盲选令牌应成功弃置"), Battle.TrySubmitResponse(GoodSelect, Error));
		TestEqual(TEXT("过拆后座位 1 手牌数应为 3"), Battle.GetZones().GetHandCards(1).Num(), 3);
		TestEqual(TEXT("被弃实体 2 应进入弃牌堆"), Battle.GetZones().FindEntityCard(2)->Location.Zone, EHeroKillCardZone::DiscardPile);

		// 顺牵（实体 5）：从座位 1 转移暗手牌令牌 1（实体 4）至座位 0 手牌，保持实体 ID 不变。
		TestTrue(TEXT("打出顺牵应挂起 SelectTargetCard"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, 5, { 1 }, Error));
		FHeroKillResponse StealResp = MakeResp(Battle, TEXT("SelectCard"), 0);
		StealResp.TargetZone = EHeroKillCardZone::Hand;
		StealResp.TargetSlotOrEntityId = Battle.GetOpenRequest()->SelectCandidates[0].HandOpaqueToken;
		TestTrue(TEXT("提交顺牵盲选令牌应成功转移"), Battle.TrySubmitResponse(StealResp, Error));
		TestEqual(TEXT("顺牵实体 4 应转入座位 0 手牌且 ID 不变"), Battle.GetZones().FindEntityCard(4)->Location, FHeroKillCardLocation::MakeHand(0));

		// 观星判（实体 9）：翻开红桃（实体 13）命中 Red，摸 2 张（实体 14、15）。
		const int32 HandBeforeJudge = Battle.GetZones().GetHandCards(0).Num();
		TestTrue(TEXT("打出观星判应成功"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, 9, {}, Error));
		TestEqual(TEXT("观星判命中后手牌应净增 1 张（出 1 摸 2）"), Battle.GetZones().GetHandCards(0).Num(), HandBeforeJudge + 1);

		// 装备进攻马（实体 10）与连锋刃（实体 11）：验证实时距离与攻击范围更新。
		TestTrue(TEXT("装备进攻马应成功"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, 10, {}, Error));
		TestTrue(TEXT("装备连锋刃应成功"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, 11, {}, Error));
		const FHeroKillDistanceInput DistAfterEquip = FHeroKillEquipmentPlay::GetDistance(Battle, 0, 1);
		TestEqual(TEXT("进攻马应产生 -1 进攻距离修正"), DistAfterEquip.OffensiveModifier, -1);
		TestEqual(TEXT("连锋刃应提供 2 点攻击范围"), DistAfterEquip.AttackRange, 2);

		// 乐思（实体 7）贴给座位 1：轮到座位 1 判定阶段翻黑桃失效，跳过出牌阶段。
		TestTrue(TEXT("打出乐思贴给座位 1 应成功"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, 7, { 1 }, Error));
		TestEqual(TEXT("实体 7 应进入座位 1 判定区"), Battle.GetZones().FindEntityCard(7)->Location, FHeroKillCardLocation::MakeJudgment(1));
	}

	// 3. 测试定义无懈可击（Nullify）：验证统一 TrySubmitResponse(Nullify) 抵消摸牌锦囊。
	{
		FHeroKillBattleStartRequest Req;
		Req.BattleId = 19203ULL;
		Req.BattleSeed = 19203ULL;
		Req.RuleSetId = Snapshot->RuleSetId;
		Req.ContentVersion = Snapshot->ContentVersion;
		Req.CardsById = Snapshot->CardsById;
		// 为无中生有测试副本挂上测试抵消牌 CARD_TEST_NULLIFY。
		FHeroKillCardDefinition NullifyDef;
		NullifyDef.CardId = TEXT("CARD_TEST_NULLIFY");
		NullifyDef.Name = TEXT("测试无懈");
		NullifyDef.Category = EHeroKillCardCategory::Trick;
		NullifyDef.SubCategory = TEXT("Immediate");
		NullifyDef.Timing = TEXT("ResponseToTrick");
		NullifyDef.bEnabled = true;
		FHeroKillEffectSpec NullEff;
		NullEff.HandlerId = TEXT("EFF_NEGATE_ATTACK");
		NullifyDef.Effects.Add(NullEff);
		Req.CardsById.Add(NullifyDef.CardId, NullifyDef);
		Req.CardsById[TEXT("CARD_DEMO_DRAW_TWO")].ResponseCardIds = { TEXT("CARD_TEST_NULLIFY") };

		Req.Deck.DeckId = TEXT("DECK_19B_NULLIFY");
		Req.Deck.Name = TEXT("抵消测试牌表");
		Req.Deck.Version = TEXT("0.1.0-test");
		Req.Deck.bShuffle = false;
		AddCard(Req.Deck, TEXT("CARD_DEMO_DRAW_TWO"), EHeroKillCardSuit::Heart, 7, 1); // 实体 1 发给座位 0
		AddCard(Req.Deck, TEXT("CARD_TEST_NULLIFY"), EHeroKillCardSuit::Spade, 11, 1); // 实体 2 发给座位 1
		AddCard(Req.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Club, 5, 4);
		Req.Seat0Hero = MakeHero(TEXT("HERO_A"), 4, 4);
		Req.Seat1Hero = MakeHero(TEXT("HERO_B"), 4, 4);
		Req.OpeningCardsPerSeat = 1;
		Req.DrawPerTurn = 1;

		FHeroKillBattle Battle;
		FString Error;
		TestTrue(TEXT("抵消局开局进入出牌"), Battle.TryStart(Req, Error) && AdvanceToPlay(Battle, Error));
		const int32 HandBefore = Battle.GetZones().GetHandCards(0).Num();
		TestTrue(TEXT("带抵消名单的无中应挂起 TrickNullify"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, 1, {}, Error));
		TestEqual(TEXT("请求类型应为 TrickNullify"), Battle.GetOpenRequest()->Kind, EHeroKillRequestKind::TrickNullify);
		TestTrue(TEXT("目标交无懈抵消应成功"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Nullify"), 2), Error));
		TestEqual(TEXT("被抵消后行动方摸 0 张（仅消费底牌，手牌减 1）"), Battle.GetZones().GetHandCards(0).Num(), HandBefore - 1);
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS19BParamConsumptionTest,
	"HeroKill.S19B.Dispatcher.DataDrivenParamConsumption",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 证明统一派发真正消费局内 CardsById 参数而非硬编码：
 * 分别修改 Damage(1->2)、DrawCount(2->3) 与跨命中边界的 AttackRange(1->2，配合防守方防御马使距离升为 2)，断言结果同步变化。
 */
bool FHeroKillS19BParamConsumptionTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS19BDispTestInternal;

	TSharedPtr<const FHeroKillGameDataSnapshot> Snapshot;
	if (!TestTrue(TEXT("应成功加载默认演示数据快照"), LoadDemoSnapshot(Snapshot)))
	{
		return false;
	}

	// 1. Damage: 1 -> 2
	auto RunStrikeWithDamage = [&](int32 DamageValue) -> int32
	{
		FHeroKillBattleStartRequest Req;
		Req.BattleId = 19210ULL + DamageValue;
		Req.BattleSeed = 19210ULL;
		Req.RuleSetId = Snapshot->RuleSetId;
		Req.ContentVersion = Snapshot->ContentVersion;
		Req.CardsById = Snapshot->CardsById;
		Req.CardsById[TEXT("CARD_DEMO_STRIKE")].Effects[0].Params.Add(TEXT("Damage"), FHeroKillEffectParamValue::MakeInt(DamageValue));
		Req.Deck.DeckId = TEXT("DECK_PARAM_DMG");
		Req.Deck.Name = TEXT("伤害参数牌表");
		Req.Deck.Version = TEXT("0.1.0-test");
		Req.Deck.bShuffle = false;
		AddCard(Req.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Spade, 7, 1);
		AddCard(Req.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Club, 7, 4);
		Req.Seat0Hero = MakeHero(TEXT("HERO_A"), 4, 4);
		Req.Seat1Hero = MakeHero(TEXT("HERO_B"), 4, 4);
		Req.OpeningCardsPerSeat = 1;
		Req.DrawPerTurn = 1;

		FHeroKillBattle Battle;
		FString Error;
		if (!Battle.TryStart(Req, Error) || !AdvanceToPlay(Battle, Error)) { return -1; }
		if (!FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, 1, { 1 }, Error)) { return -1; }
		if (!Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass"), 0), Error)) { return -1; }
		return Battle.FindPlayer(1)->CurrentHp;
	};
	TestEqual(TEXT("Damage=1 时目标体力 4 -> 3"), RunStrikeWithDamage(1), 3);
	TestEqual(TEXT("Damage=2 时目标体力 4 -> 2"), RunStrikeWithDamage(2), 2);

	// 2. DrawCount: 2 -> 3
	auto RunDrawWithCount = [&](int32 DrawCountValue) -> int32
	{
		FHeroKillBattleStartRequest Req;
		Req.BattleId = 19220ULL + DrawCountValue;
		Req.BattleSeed = 19220ULL;
		Req.RuleSetId = Snapshot->RuleSetId;
		Req.ContentVersion = Snapshot->ContentVersion;
		Req.CardsById = Snapshot->CardsById;
		Req.CardsById[TEXT("CARD_DEMO_DRAW_TWO")].Effects[0].Params.Add(TEXT("DrawCount"), FHeroKillEffectParamValue::MakeInt(DrawCountValue));
		Req.Deck.DeckId = TEXT("DECK_PARAM_DRAW");
		Req.Deck.Name = TEXT("摸牌参数牌表");
		Req.Deck.Version = TEXT("0.1.0-test");
		Req.Deck.bShuffle = false;
		AddCard(Req.Deck, TEXT("CARD_DEMO_DRAW_TWO"), EHeroKillCardSuit::Heart, 7, 1);
		AddCard(Req.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Club, 7, 6);
		Req.Seat0Hero = MakeHero(TEXT("HERO_A"), 4, 4);
		Req.Seat1Hero = MakeHero(TEXT("HERO_B"), 4, 4);
		Req.OpeningCardsPerSeat = 1;
		Req.DrawPerTurn = 1;

		FHeroKillBattle Battle;
		FString Error;
		if (!Battle.TryStart(Req, Error) || !AdvanceToPlay(Battle, Error)) { return -1; }
		const int32 Before = Battle.GetZones().GetHandCards(0).Num();
		if (!FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, 1, {}, Error)) { return -1; }
		return Battle.GetZones().GetHandCards(0).Num() - (Before - 1);
	};
	TestEqual(TEXT("DrawCount=2 时实际摸 2 张"), RunDrawWithCount(2), 2);
	TestEqual(TEXT("DrawCount=3 时实际摸 3 张"), RunDrawWithCount(3), 3);

	// 3. AttackRange: 1 -> 2（防守方装备防御马使距离升至 2，跨越命中边界）
	auto CanStrikeWithWeaponRange = [&](int32 WeaponRange) -> bool
	{
		FHeroKillBattleStartRequest Req;
		Req.BattleId = 19230ULL + WeaponRange;
		Req.BattleSeed = 19230ULL;
		Req.RuleSetId = Snapshot->RuleSetId;
		Req.ContentVersion = Snapshot->ContentVersion;
		Req.CardsById = Snapshot->CardsById;
		Req.SkillsById = Snapshot->SkillsById;
		Req.CardsById.Add(TEXT("CARD_TEST_DEF_MOUNT"), MakeDefensiveHorseDef());
		Req.CardsById[TEXT("CARD_DEMO_EQUIP_WEAPON_TRIGGER")].Effects[0].Params.Add(
			TEXT("AttackRange"), FHeroKillEffectParamValue::MakeInt(WeaponRange));
		Req.Deck.DeckId = TEXT("DECK_PARAM_RANGE");
		Req.Deck.Name = TEXT("攻击范围边界牌表");
		Req.Deck.Version = TEXT("0.1.0-test");
		Req.Deck.bShuffle = false;
		// 实体 1,3 给座位 0（武器、杀）；实体 2,4 给座位 1（防御马、闪）。
		AddCard(Req.Deck, TEXT("CARD_DEMO_EQUIP_WEAPON_TRIGGER"), EHeroKillCardSuit::Club, 1, 1);
		AddCard(Req.Deck, TEXT("CARD_TEST_DEF_MOUNT"), EHeroKillCardSuit::Spade, 5, 1);
		AddCard(Req.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Spade, 7, 1);
		AddCard(Req.Deck, TEXT("CARD_DEMO_DODGE"), EHeroKillCardSuit::Diamond, 2, 1);
		AddCard(Req.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Heart, 5, 4);
		Req.Seat0Hero = MakeHero(TEXT("HERO_A"), 4, 4);
		Req.Seat1Hero = MakeHero(TEXT("HERO_B"), 4, 4);
		Req.OpeningCardsPerSeat = 2;
		Req.DrawPerTurn = 1;

		FHeroKillBattle Battle;
		FString Error;
		if (!Battle.TryStart(Req, Error) || !AdvanceToPlay(Battle, Error)) { return false; }
		// 先让座位 0 装备武器（实体 1），过回合让座位 1 装备防御马（实体 2），再回到座位 0 出牌阶段尝试出杀（实体 3）。
		if (!FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, 1, {}, Error)) { return false; }
		if (!Battle.TryEndPlay(0, Error) || !Battle.TryAdvancePhase(Error) || !Battle.TryAdvancePhase(Error)) { return false; }
		if (!AdvanceToPlay(Battle, Error)) { return false; }
		if (!FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 1, 2, {}, Error)) { return false; }
		if (!Battle.TryEndPlay(1, Error) || !Battle.TryAdvancePhase(Error) || !Battle.TryAdvancePhase(Error)) { return false; }
		if (!AdvanceToPlay(Battle, Error)) { return false; }
		return FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, 3, { 1 }, Error);
	};
	TestFalse(TEXT("防守方有防御马（距离=2）且武器 AttackRange=1 时出杀应被距离拒绝"), CanStrikeWithWeaponRange(1));
	TestTrue(TEXT("防守方有防御马（距离=2）且武器 AttackRange=2 时出杀应命中"), CanStrikeWithWeaponRange(2));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS19BRescueHealAndSelectEdgeTest,
	"HeroKill.S19B.Dispatcher.RescueHealAndSelectEdgeCases",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 覆盖 Step 19B 第 2 轮定向回归（S19B-R1-01 / S19B-R1-02 / S19B-R1-05）：
 * 1. 闪仅能响应不可主动打出（含 TryPlayCard 与 TryCommitPlayIntent），禁用或缺失定义零变更拒绝；
 * 2. 濒死救援消费局内 Heal 参数（Heal=2 回 2、Heal=5 封顶、非法 Heal 预检零变更拒绝、多次救援后父事件恰好恢复一次）；
 * 3. 脱敏选牌真实失效令牌（移走首张手牌后次牌顶位，旧令牌被拒且手牌/弃牌/请求零变更，另一令牌可继续）、
 *    错误响应座位、公开装备候选离区失效、以及 Count != 1 拒绝。
 */
bool FHeroKillS19BRescueHealAndSelectEdgeTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS19BDispTestInternal;

	TSharedPtr<const FHeroKillGameDataSnapshot> Snapshot;
	if (!TestTrue(TEXT("应成功加载默认演示数据快照"), LoadDemoSnapshot(Snapshot)))
	{
		return false;
	}

	// 1. S19B-R1-01：闪仅能响应、禁用或缺失定义零变更拒绝。
	{
		FHeroKillBattleStartRequest Req;
		Req.BattleId = 19240ULL;
		Req.BattleSeed = 19240ULL;
		Req.RuleSetId = Snapshot->RuleSetId;
		Req.ContentVersion = Snapshot->ContentVersion;
		Req.CardsById = Snapshot->CardsById;
		Req.CardsById[TEXT("CARD_DEMO_DRAW_TWO")].bEnabled = false;
		Req.CardsById.Remove(TEXT("CARD_DEMO_EQUIP_MOUNT_MINUS"));

		Req.Deck.DeckId = TEXT("DECK_19B_GUARD_DISPATCH");
		Req.Deck.Name = TEXT("派发守门牌表");
		Req.Deck.Version = TEXT("0.1.0-test");
		Req.Deck.bShuffle = false;
		AddCard(Req.Deck, TEXT("CARD_DEMO_DODGE"), EHeroKillCardSuit::Diamond, 2, 1);           // 实体 1 发给座位 0
		AddCard(Req.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Spade, 7, 1);            // 实体 2 发给座位 1
		AddCard(Req.Deck, TEXT("CARD_DEMO_DRAW_TWO"), EHeroKillCardSuit::Heart, 7, 1);          // 实体 3 发给座位 0（已禁用）
		AddCard(Req.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Club, 7, 1);             // 实体 4 发给座位 1
		AddCard(Req.Deck, TEXT("CARD_DEMO_EQUIP_MOUNT_MINUS"), EHeroKillCardSuit::Spade, 5, 1); // 实体 5 由座位 0 摸入（缺失定义）
		AddCard(Req.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Heart, 8, 2);
		Req.Seat0Hero = MakeHero(TEXT("HERO_A"), 4, 4);
		Req.Seat1Hero = MakeHero(TEXT("HERO_B"), 4, 4);
		Req.OpeningCardsPerSeat = 2;
		Req.DrawPerTurn = 1;

		FHeroKillBattle Battle;
		FString Error;
		TestTrue(TEXT("守门局开局进入出牌"), Battle.TryStart(Req, Error) && AdvanceToPlay(Battle, Error));
		const TArray<int32> HandBefore = Battle.GetZones().GetHandCards(0);
		TestFalse(TEXT("统一派发必须拒绝主动打出闪"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, 1, { 1 }, Error));
		TestTrue(TEXT("闪可设为待确认意图但提交必须拒绝"), Battle.TrySetPlayIntent(0, 1, 1, Error));
		TestFalse(TEXT("TryCommitPlayIntent 也必须拒绝主动打出闪"), Battle.TryCommitPlayIntent(0, Error));
		TestTrue(TEXT("取消闪意图"), Battle.TryCancelPlayIntent(0, Error));
		TestFalse(TEXT("禁用定义必须拒绝"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, 3, {}, Error));
		TestFalse(TEXT("缺失定义必须拒绝"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, 5, {}, Error));
		TestEqual(TEXT("全部拒绝后座位 0 手牌零变更"), Battle.GetZones().GetHandCards(0), HandBefore);
		TestNull(TEXT("全部拒绝后无挂起请求"), Battle.GetOpenRequest());
	}

	// 2. S19B-R1-02：濒死救援消费局内 Heal（Heal=2、Heal=5 封顶、非法 Heal 零变更拒绝、多次救援与父事件恢复一次）。
	{
		// 2a. Heal=2 救 0 体力目标 -> 体力变为 2；非法 Heal=0 预检零变更拒绝。
		FHeroKillBattleStartRequest Req;
		Req.BattleId = 19241ULL;
		Req.BattleSeed = 19241ULL;
		Req.RuleSetId = Snapshot->RuleSetId;
		Req.ContentVersion = Snapshot->ContentVersion;
		Req.CardsById = Snapshot->CardsById;
		Req.CardsById[TEXT("CARD_DEMO_PEACH")].Effects[0].Params.Add(TEXT("Heal"), FHeroKillEffectParamValue::MakeInt(2));
		// 添加一张非法 Heal=0 的救援牌定义，用于核验提交前零变更拒绝。
		FHeroKillCardDefinition BadPeach = Req.CardsById[TEXT("CARD_DEMO_PEACH")];
		BadPeach.CardId = TEXT("CARD_TEST_BAD_PEACH");
		BadPeach.Effects[0].Params.Add(TEXT("Heal"), FHeroKillEffectParamValue::MakeInt(0));
		Req.CardsById.Add(BadPeach.CardId, BadPeach);

		Req.Deck.DeckId = TEXT("DECK_19B_HEAL2");
		Req.Deck.Name = TEXT("救援Heal2牌表");
		Req.Deck.Version = TEXT("0.1.0-test");
		Req.Deck.bShuffle = false;
		AddCard(Req.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Spade, 7, 1);      // 实体 1 座位 0 杀
		AddCard(Req.Deck, TEXT("CARD_TEST_BAD_PEACH"), EHeroKillCardSuit::Heart, 3, 1);   // 实体 2 座位 1 非法桃
		AddCard(Req.Deck, TEXT("CARD_DEMO_PEACH"), EHeroKillCardSuit::Heart, 6, 1);       // 实体 3 座位 0 Heal=2 桃
		AddCard(Req.Deck, TEXT("CARD_DEMO_PEACH"), EHeroKillCardSuit::Heart, 7, 1);       // 实体 4 座位 1 Heal=2 桃
		AddCard(Req.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Club, 8, 4);
		Req.Seat0Hero = MakeHero(TEXT("HERO_A"), 4, 4);
		Req.Seat1Hero = MakeHero(TEXT("HERO_B"), 4, 1);
		Req.OpeningCardsPerSeat = 2;
		Req.DrawPerTurn = 1;

		FHeroKillBattle Battle;
		FString Error;
		TestTrue(TEXT("Heal=2 救援局开局"), Battle.TryStart(Req, Error) && AdvanceToPlay(Battle, Error));
		TestTrue(TEXT("打出杀挂起防御"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, 1, { 1 }, Error));
		TestTrue(TEXT("座位 1 放弃防御触发濒死"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass"), 0), Error));
		TestEqual(TEXT("濒死时体力应为 0"), Battle.FindPlayer(1)->CurrentHp, 0);
		// 先由座位 0 Pass，轮到座位 1；座位 1 先交非法 Heal=0 桃，应预检零变更拒绝。
		TestTrue(TEXT("座位 0 放弃救援轮到座位 1"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass"), 0), Error));
		const uint64 SeqBeforeBad = Battle.GetOpenRequest()->RequestSeq;
		const TArray<int32> Seat1HandBeforeBad = Battle.GetZones().GetHandCards(1);
		TestFalse(TEXT("非法 Heal=0 救援牌应被预检拒绝"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Rescue"), 2), Error));
		TestNotNull(TEXT("预检拒绝后求救请求保持打开"), Battle.GetOpenRequest());
		TestEqual(TEXT("预检拒绝后请求序号不变"), Battle.GetOpenRequest()->RequestSeq, SeqBeforeBad);
		TestEqual(TEXT("预检拒绝后座位 1 手牌零变更"), Battle.GetZones().GetHandCards(1), Seat1HandBeforeBad);
		TestEqual(TEXT("预检拒绝后体力仍为 0"), Battle.FindPlayer(1)->CurrentHp, 0);
		// 改交合法 Heal=2 桃（实体 4）：目标体力从 0 变为 2，父事件恰好恢复一次。
		TestTrue(TEXT("交合法 Heal=2 桃救援应成功"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Rescue"), 4), Error));
		TestEqual(TEXT("Heal=2 救援后体力应为 2"), Battle.FindPlayer(1)->CurrentHp, 2);
		TestFalse(TEXT("救回后应退出濒死"), Battle.IsDying());
		TestEqual(TEXT("父事件应恰好派发一次伤害后事件"), Battle.GetPostDamageDispatchCount(), 1);
	}

	{
		// 2b. 多次救援与封顶：目标 1 血受 2 伤降至 -1；第一张 Heal=1 桃回至 0（仍濒死），第二张 Heal=5 桃回至 MaxHp=3（封顶且父事件仅恢复一次）。
		FHeroKillBattleStartRequest Req;
		Req.BattleId = 19242ULL;
		Req.BattleSeed = 19242ULL;
		Req.RuleSetId = Snapshot->RuleSetId;
		Req.ContentVersion = Snapshot->ContentVersion;
		Req.CardsById = Snapshot->CardsById;
		Req.CardsById[TEXT("CARD_DEMO_STRIKE")].Effects[0].Params.Add(TEXT("Damage"), FHeroKillEffectParamValue::MakeInt(2));
		FHeroKillCardDefinition BigPeach = Req.CardsById[TEXT("CARD_DEMO_PEACH")];
		BigPeach.CardId = TEXT("CARD_TEST_BIG_PEACH");
		BigPeach.Effects[0].Params.Add(TEXT("Heal"), FHeroKillEffectParamValue::MakeInt(5));
		Req.CardsById.Add(BigPeach.CardId, BigPeach);

		Req.Deck.DeckId = TEXT("DECK_19B_MULTI_RESCUE");
		Req.Deck.Name = TEXT("多次救援与封顶牌表");
		Req.Deck.Version = TEXT("0.1.0-test");
		Req.Deck.bShuffle = false;
		AddCard(Req.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Spade, 7, 1);    // 实体 1 座位 0 2伤杀
		AddCard(Req.Deck, TEXT("CARD_DEMO_PEACH"), EHeroKillCardSuit::Heart, 6, 1);     // 实体 2 座位 1 Heal=1 桃
		AddCard(Req.Deck, TEXT("CARD_TEST_BIG_PEACH"), EHeroKillCardSuit::Heart, 9, 1); // 实体 3 座位 0 Heal=5 桃
		AddCard(Req.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Club, 8, 4);
		Req.Seat0Hero = MakeHero(TEXT("HERO_A"), 3, 3);
		Req.Seat1Hero = MakeHero(TEXT("HERO_B"), 3, 1);
		Req.OpeningCardsPerSeat = 2;
		Req.DrawPerTurn = 1;

		FHeroKillBattle Battle;
		FString Error;
		TestTrue(TEXT("多次救援局开局"), Battle.TryStart(Req, Error) && AdvanceToPlay(Battle, Error));
		TestTrue(TEXT("打出 2 伤杀"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, 1, { 1 }, Error));
		TestTrue(TEXT("放弃防御降至 -1 血濒死"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass"), 0), Error));
		TestEqual(TEXT("濒死初始体力应为 -1"), Battle.FindPlayer(1)->CurrentHp, -1);
		// 座位 0 先 Pass，座位 1 交 Heal=1 桃 -> 体力 -1 -> 0，仍在濒死，父事件未恢复。
		TestTrue(TEXT("座位 0 先放弃救援"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass"), 0), Error));
		TestTrue(TEXT("座位 1 交 Heal=1 桃"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Rescue"), 2), Error));
		TestEqual(TEXT("第一次救援后体力应为 0"), Battle.FindPlayer(1)->CurrentHp, 0);
		TestTrue(TEXT("体力仍 <= 0 应继续濒死"), Battle.IsDying());
		TestEqual(TEXT("尚未救回时伤害后事件应为 0"), Battle.GetPostDamageDispatchCount(), 0);
		// 轮回座位 0 交 Heal=5 桃（实体 3）-> 体力封顶至 MaxHp=3，退出濒死，父事件恢复一次。
		TestTrue(TEXT("座位 0 交 Heal=5 桃封顶救回"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Rescue"), 3), Error));
		TestEqual(TEXT("Heal=5 应封顶至 MaxHp=3"), Battle.FindPlayer(1)->CurrentHp, 3);
		TestFalse(TEXT("救回后应退出濒死"), Battle.IsDying());
		TestEqual(TEXT("多次救援后父事件应恰好恢复一次"), Battle.GetPostDamageDispatchCount(), 1);
	}

	// 3. S19B-R1-05：脱敏选牌真实失效令牌、错响应座位、公开候选离区失效与 Count != 1 拒绝。
	{
		FHeroKillBattleStartRequest Req;
		Req.BattleId = 19243ULL;
		Req.BattleSeed = 19243ULL;
		Req.RuleSetId = Snapshot->RuleSetId;
		Req.ContentVersion = Snapshot->ContentVersion;
		Req.CardsById = Snapshot->CardsById;
		// 添加一张非法 Count=2 的过拆测试定义。
		FHeroKillCardDefinition BadCountDef = Req.CardsById[TEXT("CARD_DEMO_DISCARD_ONE")];
		BadCountDef.CardId = TEXT("CARD_TEST_DISCARD_TWO");
		BadCountDef.Effects[0].Params.Add(TEXT("Count"), FHeroKillEffectParamValue::MakeInt(2));
		Req.CardsById.Add(BadCountDef.CardId, BadCountDef);

		Req.Deck.DeckId = TEXT("DECK_19B_SELECT_EDGE");
		Req.Deck.Name = TEXT("脱敏选牌失效回归牌表");
		Req.Deck.Version = TEXT("0.1.0-test");
		Req.Deck.bShuffle = false;
		AddCard(Req.Deck, TEXT("CARD_DEMO_DISCARD_ONE"), EHeroKillCardSuit::Spade, 3, 1);        // 实体 1 座位 0 过拆
		AddCard(Req.Deck, TEXT("CARD_DEMO_EQUIP_MOUNT_MINUS"), EHeroKillCardSuit::Spade, 5, 1);  // 实体 2 座位 1 进攻马（将摆入装备区）
		AddCard(Req.Deck, TEXT("CARD_TEST_DISCARD_TWO"), EHeroKillCardSuit::Club, 4, 1);         // 实体 3 座位 0 Count=2 非法过拆
		AddCard(Req.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Heart, 6, 1);             // 实体 4 座位 1 手牌 #1
		AddCard(Req.Deck, TEXT("CARD_DEMO_DODGE"), EHeroKillCardSuit::Diamond, 2, 1);            // 实体 5 座位 0 摸入
		AddCard(Req.Deck, TEXT("CARD_DEMO_PEACH"), EHeroKillCardSuit::Heart, 7, 1);              // 实体 6 摆入座位 1 手牌 #2
		AddCard(Req.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Club, 9, 2);
		Req.Seat0Hero = MakeHero(TEXT("HERO_A"), 4, 4);
		Req.Seat1Hero = MakeHero(TEXT("HERO_B"), 4, 4);
		Req.OpeningCardsPerSeat = 2;
		Req.DrawPerTurn = 1;

		FHeroKillBattle Battle;
		FString Error;
		TestTrue(TEXT("脱敏选牌失效局开局"), Battle.TryStart(Req, Error) && AdvanceToPlay(Battle, Error));
		// 将实体 2 摆入座位 1 装备区（进攻马），并将实体 6 从摸牌堆摆入座位 1 手牌，使座位 1 持有 2 张暗手牌（实体 4、6）和 1 件公开装备（实体 2）。
		TestTrue(TEXT("摆入座位 1 装备"), FHeroKillBattleTestAccessor::TryArrangeCards(
			Battle, { 2 }, FHeroKillCardLocation::MakeHand(1), FHeroKillCardLocation::MakeEquipment(1, EHeroKillEquipmentSlot::OffensiveHorse), Error));
		TestTrue(TEXT("摆入座位 1 第二张手牌"), FHeroKillBattleTestAccessor::TryArrangeCards(
			Battle, { 6 }, FHeroKillCardLocation::MakeDrawPile(), FHeroKillCardLocation::MakeHand(1), Error));

		// Count != 1 拒绝且零变更。
		const TArray<int32> Seat0HandBeforeCount = Battle.GetZones().GetHandCards(0);
		TestFalse(TEXT("Count=2 的弃置牌必须拒绝"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, 3, { 1 }, Error));
		TestEqual(TEXT("Count!=1 拒绝后手牌零变更"), Battle.GetZones().GetHandCards(0), Seat0HandBeforeCount);

		// 打出合法过拆（实体 1），打开 SelectTargetCard 请求。
		TestTrue(TEXT("打出过拆挂起 SelectTargetCard"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, 1, { 1 }, Error));
		const FHeroKillDecisionRequest* Open = Battle.GetOpenRequest();
		TestNotNull(TEXT("应存在挂起选牌请求"), Open);
		TArray<int32> HandTokens;
		int32 PublicEquipEntityId = 0;
		for (const FHeroKillSelectCandidate& Cand : Open->SelectCandidates)
		{
			if (Cand.Zone == EHeroKillCardZone::Hand)
			{
				TestEqual(TEXT("暗手牌严禁公开实体 ID"), Cand.PublicEntityCardId, 0);
				HandTokens.Add(Cand.HandOpaqueToken);
			}
			else if (Cand.Zone == EHeroKillCardZone::Equipment)
			{
				PublicEquipEntityId = Cand.PublicEntityCardId;
			}
		}
		TestEqual(TEXT("应有 2 枚暗手牌令牌"), HandTokens.Num(), 2);
		TestEqual(TEXT("公开装备候选实体 ID 应为 2"), PublicEquipEntityId, 2);

		// (a) 错误响应座位拒绝且零变更。
		{
			FHeroKillResponse WrongSeat = MakeResp(Battle, TEXT("SelectCard"), 0);
			WrongSeat.ResponderSeat = 1;
			WrongSeat.TargetZone = EHeroKillCardZone::Hand;
			WrongSeat.TargetSlotOrEntityId = HandTokens[0];
			const TArray<int32> Hand1Before = Battle.GetZones().GetHandCards(1);
			TestFalse(TEXT("错误响应座位提交选牌应拒绝"), Battle.TrySubmitResponse(WrongSeat, Error));
			TestEqual(TEXT("错座位拒绝后手牌零变更"), Battle.GetZones().GetHandCards(1), Hand1Before);
		}

		// (b) 公开装备候选离区后，提交该公开实体 ID 应拒绝且零变更。
		TestTrue(TEXT("测试夹具将座位 1 公开装备实体 2 移至弃牌堆"), FHeroKillBattleTestAccessor::TryArrangeCards(
			Battle, { 2 }, FHeroKillCardLocation::MakeEquipment(1, EHeroKillEquipmentSlot::OffensiveHorse), FHeroKillCardLocation::MakeDiscardPile(), Error));
		{
			FHeroKillResponse StaleEquip = MakeResp(Battle, TEXT("SelectCard"), 0);
			StaleEquip.TargetZone = EHeroKillCardZone::Equipment;
			StaleEquip.TargetSlotOrEntityId = PublicEquipEntityId;
			const TArray<int32> DiscardBefore = Battle.GetZones().GetDiscardPile();
			TestFalse(TEXT("已离区的公开装备候选应被拒绝"), Battle.TrySubmitResponse(StaleEquip, Error));
			TestEqual(TEXT("公开候选失效拒绝后弃牌堆零变更"), Battle.GetZones().GetDiscardPile(), DiscardBefore);
		}

		// (c) 真实失效暗手牌令牌：移走首张手牌（实体 4），让第二张手牌（实体 6）顶上第一槽；提交旧令牌 HandTokens[0] 必须拒绝且零变更，再提交 HandTokens[1] 仍可继续。
		TestTrue(TEXT("测试夹具将实体 4 移出座位 1 手牌，使实体 6 占据首槽"), FHeroKillBattleTestAccessor::TryArrangeCards(
			Battle, { 4 }, FHeroKillCardLocation::MakeHand(1), FHeroKillCardLocation::MakeDiscardPile(), Error));
		const TArray<int32> Hand1BeforeStale = Battle.GetZones().GetHandCards(1);
		const TArray<int32> DiscardBeforeStale = Battle.GetZones().GetDiscardPile();
		const uint64 SeqBeforeStale = Battle.GetOpenRequest()->RequestSeq;
		const int32 InputCountBeforeStale = Battle.GetInputHistory().Num();
		{
			FHeroKillResponse StaleToken = MakeResp(Battle, TEXT("SelectCard"), 0);
			StaleToken.TargetZone = EHeroKillCardZone::Hand;
			StaleToken.TargetSlotOrEntityId = HandTokens[0];
			TestFalse(TEXT("绑定实体已离手的旧盲选令牌必须拒绝，绝不能误选顶位的第二张牌"), Battle.TrySubmitResponse(StaleToken, Error));
		}
		TestNotNull(TEXT("旧令牌被拒后请求仍保持打开"), Battle.GetOpenRequest());
		TestEqual(TEXT("旧令牌被拒后请求序号不变"), Battle.GetOpenRequest()->RequestSeq, SeqBeforeStale);
		TestEqual(TEXT("旧令牌被拒后座位 1 手牌零变更"), Battle.GetZones().GetHandCards(1), Hand1BeforeStale);
		TestEqual(TEXT("旧令牌被拒后弃牌堆零变更"), Battle.GetZones().GetDiscardPile(), DiscardBeforeStale);
		TestEqual(TEXT("旧令牌被拒后输入历史零变更"), Battle.GetInputHistory().Num(), InputCountBeforeStale);

		// 提交另一枚仍有效的盲选令牌 HandTokens[1]（对应实体 6），应成功弃置并收尾。
		{
			FHeroKillResponse ValidToken = MakeResp(Battle, TEXT("SelectCard"), 0);
			ValidToken.TargetZone = EHeroKillCardZone::Hand;
			ValidToken.TargetSlotOrEntityId = HandTokens[1];
			TestTrue(TEXT("另一枚有效盲选令牌应可继续完成选牌"), Battle.TrySubmitResponse(ValidToken, Error));
		}
		TestNull(TEXT("选牌完成后挂起请求应关闭"), Battle.GetOpenRequest());
		TestEqual(TEXT("座位 1 剩余手牌应为 0"), Battle.GetZones().GetHandCards(1).Num(), 0);
		TestEqual(TEXT("实体 6 应进入弃牌堆"), Battle.GetZones().FindEntityCard(6)->Location.Zone, EHeroKillCardZone::DiscardPile);
	}

	return true;
}
