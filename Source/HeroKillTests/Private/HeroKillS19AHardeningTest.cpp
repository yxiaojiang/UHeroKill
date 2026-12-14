// 版权与工程归属：HeroKill
// 职责：实现 Step 19A 无头用例 HeroKill.S19A.*，逐项核验统一行动闸门、防重入响应与空白名单语义、
//       锦囊致濒死共用救援名单救回与死亡单次终局、三条部分提交异常封口、跨挂起事件预算、
//       装备实时派生、判定原牌顶优先与空堆回收五区隔离、延时牌离区清绑定、死人回复拦截及开局洗牌开关。
// 依赖：HeroKillCore 对局、事件、效果与仅测试夹具访问器。
// 生命周期边界：Editor 无头测试运行期执行，纯内存确定性测试，零 UObject 热路径分配。

#include "CoreMinimal.h"
#include "Battle/HeroKillBattle.h"
#include "Battle/HeroKillBattleTestAccessor.h"
#include "Effects/HeroKillDamagePlay.h"
#include "Effects/HeroKillDelayedPlay.h"
#include "Effects/HeroKillEquipmentPlay.h"
#include "Effects/HeroKillJudgment.h"
#include "Effects/HeroKillStrikePlay.h"
#include "Effects/HeroKillTrickPlay.h"
#include "Effects/HeroKillVitality.h"
#include "Effects/HeroKillZoneEffects.h"
#include "Misc/AutomationTest.h"

namespace HeroKillS19ATestInternal
{
	FHeroKillHeroDefinition MakeHero(const TCHAR* HeroId, int32 Hp)
	{
		FHeroKillHeroDefinition Hero;
		Hero.HeroId = HeroId;
		Hero.Name = HeroId;
		Hero.MaxHp = Hp;
		Hero.InitialHp = Hp;
		Hero.InnateSkillIds.Add(TEXT("SKILL_DEMO_ONCE_DRAW"));
		return Hero;
	}

	void AddDeckEntry(FHeroKillDeckDefinition& Deck, const TCHAR* CardId, EHeroKillCardSuit Suit, int32 RankValue, int32 Count)
	{
		FHeroKillDeckEntry Entry;
		Entry.CardId = CardId;
		Entry.Suit = Suit;
		FHeroKillCardRank::TryCreatePhysical(RankValue, Entry.Rank);
		Entry.Count = Count;
		Deck.ExpectedTotalCount += Count;
		Deck.Entries.Add(MoveTemp(Entry));
	}

	TMap<FString, FHeroKillCardDefinition> BuildStandardCardsById()
	{
		TMap<FString, FHeroKillCardDefinition> Cards;

		auto AddCard = [&Cards](FHeroKillCardDefinition Def)
		{
			Cards.Add(Def.CardId, MoveTemp(Def));
		};

		{
			FHeroKillCardDefinition Peach;
			Peach.CardId = TEXT("CARD_DEMO_PEACH");
			Peach.Name = TEXT("演武桃");
			Peach.Category = EHeroKillCardCategory::Basic;
			Peach.SubCategory = TEXT("Heal");
			Peach.Timing = TEXT("PlayPhaseOrDying");
			FHeroKillEffectSpec Eff;
			Eff.HandlerId = TEXT("EFF_HEAL_HP");
			Eff.Params.Add(TEXT("Heal"), FHeroKillEffectParamValue::MakeInt(1));
			Peach.Effects.Add(MoveTemp(Eff));
			AddCard(MoveTemp(Peach));
		}
		{
			FHeroKillCardDefinition DisabledPeach;
			DisabledPeach.CardId = TEXT("CARD_TEST_DISABLED_PEACH");
			DisabledPeach.Name = TEXT("禁用桃");
			DisabledPeach.Category = EHeroKillCardCategory::Basic;
			DisabledPeach.SubCategory = TEXT("Heal");
			DisabledPeach.Timing = TEXT("PlayPhaseOrDying");
			DisabledPeach.bEnabled = false;
			FHeroKillEffectSpec Eff;
			Eff.HandlerId = TEXT("EFF_HEAL_HP");
			Eff.Params.Add(TEXT("Heal"), FHeroKillEffectParamValue::MakeInt(1));
			DisabledPeach.Effects.Add(MoveTemp(Eff));
			AddCard(MoveTemp(DisabledPeach));
		}
		{
			FHeroKillCardDefinition OffHorse;
			OffHorse.CardId = TEXT("CARD_DEMO_EQUIP_MOUNT_MINUS");
			OffHorse.Name = TEXT("演武疾风马");
			OffHorse.Category = EHeroKillCardCategory::Equipment;
			OffHorse.SubCategory = TEXT("OffensiveMount");
			OffHorse.Timing = TEXT("PlayPhase");
			FHeroKillEffectSpec Eff;
			Eff.HandlerId = TEXT("EFF_STAT_DISTANCE_OFFSET");
			Eff.Params.Add(TEXT("DistanceDelta"), FHeroKillEffectParamValue::MakeInt(-1));
			OffHorse.Effects.Add(MoveTemp(Eff));
			AddCard(MoveTemp(OffHorse));
		}
		{
			FHeroKillCardDefinition DefHorse;
			DefHorse.CardId = TEXT("CARD_TEST_DEF_HORSE");
			DefHorse.Name = TEXT("测试防御马");
			DefHorse.Category = EHeroKillCardCategory::Equipment;
			DefHorse.SubCategory = TEXT("DefensiveMount");
			DefHorse.Timing = TEXT("PlayPhase");
			FHeroKillEffectSpec Eff;
			Eff.HandlerId = TEXT("EFF_STAT_DISTANCE_OFFSET");
			Eff.Params.Add(TEXT("DistanceDelta"), FHeroKillEffectParamValue::MakeInt(1));
			DefHorse.Effects.Add(MoveTemp(Eff));
			AddCard(MoveTemp(DefHorse));
		}
		{
			FHeroKillCardDefinition Weapon2;
			Weapon2.CardId = TEXT("CARD_TEST_WEAPON_R2");
			Weapon2.Name = TEXT("测试二格刀");
			Weapon2.Category = EHeroKillCardCategory::Equipment;
			Weapon2.SubCategory = TEXT("Weapon");
			Weapon2.Timing = TEXT("PlayPhase");
			FHeroKillEffectSpec Eff;
			Eff.HandlerId = TEXT("EFF_STAT_ATTACK_RANGE");
			Eff.Params.Add(TEXT("AttackRange"), FHeroKillEffectParamValue::MakeInt(2));
			Weapon2.Effects.Add(MoveTemp(Eff));
			AddCard(MoveTemp(Weapon2));
		}
		{
			FHeroKillCardDefinition Weapon3;
			Weapon3.CardId = TEXT("CARD_TEST_WEAPON_R3");
			Weapon3.Name = TEXT("测试三格枪");
			Weapon3.Category = EHeroKillCardCategory::Equipment;
			Weapon3.SubCategory = TEXT("Weapon");
			Weapon3.Timing = TEXT("PlayPhase");
			FHeroKillEffectSpec Eff;
			Eff.HandlerId = TEXT("EFF_STAT_ATTACK_RANGE");
			Eff.Params.Add(TEXT("AttackRange"), FHeroKillEffectParamValue::MakeInt(3));
			Weapon3.Effects.Add(MoveTemp(Eff));
			AddCard(MoveTemp(Weapon3));
		}
		return Cards;
	}

	FHeroKillResponse MakeOpenResponse(const FHeroKillBattle& Battle, const TCHAR* Action, int32 CardId = 0)
	{
		FHeroKillResponse Response;
		if (const FHeroKillDecisionRequest* Open = Battle.GetOpenRequest())
		{
			Response.BattleId = Open->BattleId;
			Response.RequestSeq = Open->RequestSeq;
			Response.ResponderSeat = Open->ResponderSeat;
			Response.Kind = Open->Kind;
		}
		Response.ChosenAction = Action;
		Response.EntityCardId = CardId;
		return Response;
	}

	bool AdvanceToPlay(FHeroKillBattle& Battle, FString& Error)
	{
		return Battle.TryAdvancePhase(Error) && Battle.TryAdvancePhase(Error) && Battle.TryAdvancePhase(Error);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS19AGateAndReentryTest,
	"HeroKill.S19A.Gate.StartClosureAndReentryGuards",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 验证新局开局与失败零污染、正式出牌收尾清栈后可继续下一命令、挂起与终局拒绝插入、
 * 旧局/旧序号/错座位/错类型/重复提交拒绝，以及空白名单拒交牌但放行 Pass/Resolve。
 */
bool FHeroKillS19AGateAndReentryTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS19ATestInternal;

	FHeroKillBattleStartRequest Request;
	Request.BattleId = 19001ULL;
	Request.RuleSetId = TEXT("RULE_V1_DEMO");
	Request.ContentVersion = TEXT("0.1.0-demo");
	Request.Deck.DeckId = TEXT("DECK_S19A_GATE");
	Request.Deck.Name = TEXT("19A闸门牌表");
	Request.Deck.Version = TEXT("0.1.0-test");
	Request.Deck.bShuffle = false;
	Request.Deck.bAllowDiscardRecycle = false;
	AddDeckEntry(Request.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Spade, 7, 1);
	AddDeckEntry(Request.Deck, TEXT("CARD_DEMO_DODGE"), EHeroKillCardSuit::Heart, 2, 1);
	AddDeckEntry(Request.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Club, 8, 2);
	Request.CardsById = BuildStandardCardsById();
	Request.Seat0Hero = MakeHero(TEXT("HERO_DEMO_VANGUARD"), 4);
	Request.Seat1Hero = MakeHero(TEXT("HERO_DEMO_STRATEGIST"), 4);
	Request.OpeningCardsPerSeat = 1;
	Request.DrawPerTurn = 1;

	FHeroKillBattle Battle;
	FString Error;
	// 1. 新构造对象（ActiveSeat == -1, Phase == None）应可正常开局；失败请求不替换已有对局。
	TestTrue(TEXT("新局应独立通过 TryStart"), Battle.TryStart(Request, Error));
	FHeroKillBattleStartRequest BadRequest = Request;
	BadRequest.BattleId = 0ULL;
	TestFalse(TEXT("非法 TryStart 应拒绝"), Battle.TryStart(BadRequest, Error));
	TestEqual(TEXT("失败 TryStart 不得覆盖原对局 ID"), Battle.GetBattleId(), 19001ULL);

	TestTrue(TEXT("推进至出牌阶段"), AdvanceToPlay(Battle, Error));
	// 2. 空白名单杀牌：拒绝交闪（Defend），仍允许 Pass。
	TestTrue(TEXT("空白名单进攻应挂起"), FHeroKillBattleTestAccessor::TryBeginStrikeForTest(Battle, 1, 1, 1, {}, 0, Error));
	const FHeroKillDecisionRequest* Open = Battle.GetOpenRequest();
	if (!TestNotNull(TEXT("应存在挂起防御请求"), Open))
	{
		return false;
	}
	TestEqual(TEXT("挂起请求类型应为 StrikeDefend"), Open->Kind, EHeroKillRequestKind::StrikeDefend);

	// 挂起期间拒绝顶层命令插入。
	TestFalse(TEXT("挂起期间拒绝推进阶段"), Battle.TryAdvancePhase(Error));
	TestFalse(TEXT("挂起期间拒绝结束出牌"), Battle.TryEndPlay(0, Error));
	TestFalse(TEXT("挂起期间拒绝选择出牌意图"), Battle.TrySetPlayIntent(0, 3, 1, Error));

	// 旧局、旧序号、错座位、错类型、空白名单交牌均拒绝且不改请求状态。
	const uint64 SavedSeq = Open->RequestSeq;
	FHeroKillResponse WrongBattle = MakeOpenResponse(Battle, TEXT("Pass"));
	WrongBattle.BattleId = 99999ULL;
	TestFalse(TEXT("旧局回调应拒绝"), Battle.TrySubmitResponse(WrongBattle, Error));

	FHeroKillResponse WrongSeq = MakeOpenResponse(Battle, TEXT("Pass"));
	WrongSeq.RequestSeq = SavedSeq + 1ULL;
	TestFalse(TEXT("错误序号应拒绝"), Battle.TrySubmitResponse(WrongSeq, Error));

	FHeroKillResponse WrongSeat = MakeOpenResponse(Battle, TEXT("Pass"));
	WrongSeat.ResponderSeat = 0;
	TestFalse(TEXT("错误响应座位应拒绝"), Battle.TrySubmitResponse(WrongSeat, Error));

	FHeroKillResponse WrongKind = MakeOpenResponse(Battle, TEXT("Pass"));
	WrongKind.Kind = EHeroKillRequestKind::DyingRescue;
	TestFalse(TEXT("错误请求类型应拒绝"), Battle.TrySubmitResponse(WrongKind, Error));

	TestFalse(TEXT("空白名单必须拒绝交防御牌"), Battle.TrySubmitResponse(MakeOpenResponse(Battle, TEXT("Defend"), 2), Error));
	TestTrue(TEXT("预检拒绝后原请求仍保持打开"), Battle.GetOpenRequest() != nullptr && Battle.GetOpenRequest()->RequestSeq == SavedSeq);

	// 空白名单下 Pass 合法，且完成后关闭请求、清根栈、结算牌入弃牌堆，下一合法命令可继续。
	const FHeroKillResponse ValidPass = MakeOpenResponse(Battle, TEXT("Pass"));
	TestTrue(TEXT("空白名单仍应放行 Pass"), Battle.TrySubmitResponse(ValidPass, Error));
	TestNull(TEXT("收尾后无挂起请求"), Battle.GetOpenRequest());
	TestEqual(TEXT("收尾后事件栈为空"), Battle.GetEventCount(), 0);
	TestEqual(TEXT("收尾后结算区为空"), Battle.GetZones().GetSettlementPile().Num(), 0);
	TestTrue(TEXT("杀牌已进入弃牌堆"), Battle.GetZones().GetDiscardPile().Contains(1));
	TestFalse(TEXT("同一响应重复提交应拒绝"), Battle.TrySubmitResponse(ValidPass, Error));
	TestTrue(TEXT("收尾后下一合法命令（结束出牌）可正常执行"), Battle.TryEndPlay(0, Error));

	// 3. 终局后插入命令一律拒绝。
	TestTrue(TEXT("将座位 1 置死以便验证终局拦截"), FHeroKillBattleTestAccessor::TrySetSeatHp(Battle, 1, 0, Error));
	TestTrue(TEXT("未超限进入结束阶段"), Battle.TryAdvancePhase(Error));
	TestTrue(TEXT("结束回合触发死亡终局"), Battle.TryAdvancePhase(Error));
	TestEqual(TEXT("终局应为座位 0 获胜"), Battle.GetMatchOutcome(), EHeroKillMatchOutcome::Seat0Win);
	TestFalse(TEXT("终局后拒绝推进阶段"), Battle.TryAdvancePhase(Error));
	TestFalse(TEXT("终局后拒绝提交响应"), Battle.TrySubmitResponse(ValidPass, Error));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS19ADyingTrickRescueTest,
	"HeroKill.S19A.Dying.TrickRescueRestoresParentAndDeathOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 重点验证锦囊致濒死后：
 * 1) 经正式响应入口交共用救援名单内的药牌，能救回并恰好恢复父锦囊事件一次，继续后序目标；
 * 2) 无人救回时先清区判死亡并只写入一次终局，停止后续询问。
 */
bool FHeroKillS19ADyingTrickRescueTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS19ATestInternal;

	auto BuildTrickBattle = [](FHeroKillBattle& OutBattle, FString& Error) -> bool
	{
		FHeroKillBattleStartRequest Request;
		Request.BattleId = 19002ULL;
		Request.RuleSetId = TEXT("RULE_V1_DEMO");
		Request.ContentVersion = TEXT("0.1.0-demo");
		Request.Deck.DeckId = TEXT("DECK_S19A_TRICK");
		Request.Deck.Name = TEXT("19A锦囊濒死牌表");
		Request.Deck.Version = TEXT("0.1.0-test");
		Request.Deck.bShuffle = false;
		Request.Deck.bAllowDiscardRecycle = false;
		AddDeckEntry(Request.Deck, TEXT("CARD_DEMO_TRICK"), EHeroKillCardSuit::Spade, 7, 1);  // 实体 1 发给座位 0
		AddDeckEntry(Request.Deck, TEXT("CARD_DEMO_PEACH"), EHeroKillCardSuit::Heart, 2, 1);  // 实体 2 发给座位 1
		AddDeckEntry(Request.Deck, TEXT("CARD_TEST_DISABLED_PEACH"), EHeroKillCardSuit::Heart, 3, 1); // 实体 3 归座位 0 摸牌
		AddDeckEntry(Request.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Club, 4, 2);  // 实体 4、5 留摸牌堆
		Request.CardsById = BuildStandardCardsById();
		Request.Seat0Hero = MakeHero(TEXT("HERO_DEMO_VANGUARD"), 4);
		Request.Seat1Hero = MakeHero(TEXT("HERO_DEMO_STRATEGIST"), 1);
		Request.OpeningCardsPerSeat = 1;
		Request.DrawPerTurn = 1;
		return OutBattle.TryStart(Request, Error) && AdvanceToPlay(OutBattle, Error);
	};

	// 场景 A：锦囊致濒死 -> 禁用桃被共用名单拒绝 -> 合法桃救回 -> 恢复父锦囊事件继续第二个目标。
	{
		FHeroKillBattle Battle;
		FString Error;
		TestTrue(TEXT("救回场景应进入出牌"), BuildTrickBattle(Battle, Error));
		const TArray<FString> SharedRescue = Battle.GetSharedRescueCardIds();
		TestEqual(TEXT("共用救援名单应仅含已启用的演武桃"), SharedRescue.Num(), 1);
		TestTrue(TEXT("共用救援名单应命中 CARD_DEMO_PEACH"), SharedRescue.Contains(TEXT("CARD_DEMO_PEACH")));

		FHeroKillTrickTarget DamageTarget;
		DamageTarget.Seat = 0;
		DamageTarget.EffectKind = 1; // 伤害
		DamageTarget.Amount = 1;
		DamageTarget.EffectSeat = 1;

		FHeroKillTrickTarget FollowupDraw;
		FollowupDraw.Seat = 1;
		FollowupDraw.EffectKind = 0; // 摸牌
		FollowupDraw.Amount = 1;

		TestTrue(TEXT("两目标锦囊开打"), FHeroKillBattleTestAccessor::TryBeginTrickForTest(Battle, 1, { DamageTarget, FollowupDraw }, {}, Error));
		// 空白抵消名单拒交 Nullify，放行 Resolve。
		TestFalse(TEXT("空白抵消名单应拒交 Nullify"), Battle.TrySubmitResponse(MakeOpenResponse(Battle, TEXT("Nullify"), 3), Error));
		TestTrue(TEXT("放行第一个伤害目标"), Battle.TrySubmitResponse(MakeOpenResponse(Battle, TEXT("Resolve")), Error));

		TestTrue(TEXT("锦囊伤害后应进入濒死"), Battle.IsDying());
		TestEqual(TEXT("事件栈应保存父锦囊与子濒死两帧"), Battle.GetEventCount(), 2);
		TestEqual(TEXT("父锦囊帧应保存恢复游标 1"), Battle.GetEventFrame(0)->ResumeCursor, 1);
		TestEqual(TEXT("当前挂起请求应为 DyingRescue"), Battle.GetOpenRequest()->Kind, EHeroKillRequestKind::DyingRescue);

		// 禁用桃不在共用名单内，预检拒绝且不改状态。
		TestFalse(TEXT("禁用桃不能用于救援"), Battle.TrySubmitResponse(MakeOpenResponse(Battle, TEXT("Rescue"), 3), Error));
		TestTrue(TEXT("座位 0 放弃救援"), Battle.TrySubmitResponse(MakeOpenResponse(Battle, TEXT("Pass")), Error));
		TestEqual(TEXT("轮到座位 1 自救"), Battle.GetOpenRequest()->ResponderSeat, 1);

		TestTrue(TEXT("座位 1 经正式入口交合法桃救回"), Battle.TrySubmitResponse(MakeOpenResponse(Battle, TEXT("Rescue"), 2), Error));
		TestFalse(TEXT("救回后结束濒死"), Battle.IsDying());
		TestEqual(TEXT("座位 1 体力回到 1"), Battle.FindPlayer(1)->CurrentHp, 1);
		TestEqual(TEXT("父事件恢复后派发一次伤害后事件"), Battle.GetPostDamageDispatchCount(), 1);
		// 父锦囊恰好恢复一次并推进到第二个目标（座位 1 询问抵消）。
		TestEqual(TEXT("事件栈应只剩父锦囊帧"), Battle.GetEventCount(), 1);
		TestNotNull(TEXT("父锦囊应继续向第二目标发出抵消询问"), Battle.GetOpenRequest());
		TestEqual(TEXT("第二目标请求类型应为 TrickNullify"), Battle.GetOpenRequest()->Kind, EHeroKillRequestKind::TrickNullify);
		TestEqual(TEXT("第二目标应为座位 1"), Battle.GetOpenRequest()->ResponderSeat, 1);

		const int32 Seat1HandBefore = Battle.GetZones().GetHandCards(1).Num();
		TestTrue(TEXT("第二目标放行摸牌并收尾锦囊"), Battle.TrySubmitResponse(MakeOpenResponse(Battle, TEXT("Resolve")), Error));
		TestEqual(TEXT("第二目标摸到 1 张牌"), Battle.GetZones().GetHandCards(1).Num(), Seat1HandBefore + 1);
		TestEqual(TEXT("锦囊收尾后栈空"), Battle.GetEventCount(), 0);
		TestNull(TEXT("锦囊收尾后无挂起请求"), Battle.GetOpenRequest());
		TestTrue(TEXT("锦囊与桃均进入弃牌堆"), Battle.GetZones().GetDiscardPile().Contains(1) && Battle.GetZones().GetDiscardPile().Contains(2));
	}

	// 场景 B：无人救回 -> 先清区判死亡写一次终局 -> 停止后续目标询问。
	{
		FHeroKillBattle Battle;
		FString Error;
		TestTrue(TEXT("死亡场景应进入出牌"), BuildTrickBattle(Battle, Error));

		FHeroKillTrickTarget DamageTarget;
		DamageTarget.Seat = 0;
		DamageTarget.EffectKind = 1;
		DamageTarget.Amount = 2;
		DamageTarget.EffectSeat = 1;

		FHeroKillTrickTarget FollowupAliveTarget;
		FollowupAliveTarget.Seat = 0;
		FollowupAliveTarget.EffectKind = 0;
		FollowupAliveTarget.Amount = 1;

		TestTrue(TEXT("两目标锦囊开打"), FHeroKillBattleTestAccessor::TryBeginTrickForTest(Battle, 1, { DamageTarget, FollowupAliveTarget }, {}, Error));
		TestTrue(TEXT("放行致命伤害"), Battle.TrySubmitResponse(MakeOpenResponse(Battle, TEXT("Resolve")), Error));
		TestTrue(TEXT("进入濒死"), Battle.IsDying());
		TestTrue(TEXT("座位 0 放弃"), Battle.TrySubmitResponse(MakeOpenResponse(Battle, TEXT("Pass")), Error));
		TestTrue(TEXT("座位 1 放弃导致死亡"), Battle.TrySubmitResponse(MakeOpenResponse(Battle, TEXT("Pass")), Error));

		TestFalse(TEXT("座位 1 已死亡"), Battle.FindPlayer(1)->bAlive);
		TestEqual(TEXT("座位 1 手牌已清区"), Battle.GetZones().GetHandCards(1).Num(), 0);
		TestEqual(TEXT("终局为座位 0 获胜"), Battle.GetMatchOutcome(), EHeroKillMatchOutcome::Seat0Win);
		TestEqual(TEXT("死亡终局只写入一次"), Battle.GetDeathOutcomeAssignmentCount(), 1);
		TestNull(TEXT("死亡终局后不得再向存活座位 0 发起后续锦囊询问"), Battle.GetOpenRequest());
		TestEqual(TEXT("收尾后事件栈为空"), Battle.GetEventCount(), 0);
		TestFalse(TEXT("再次结算终局应失败"), FHeroKillBattleTestAccessor::TrySettleDeathOutcome(Battle, Error));
		TestEqual(TEXT("失败重算不增加终局写入次数"), Battle.GetDeathOutcomeAssignmentCount(), 1);
		TestFalse(TEXT("终局后阶段推进被阻断"), Battle.TryAdvancePhase(Error));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS19AFaultSealTest,
	"HeroKill.S19A.Fault.PartialCommitSealsAndPrecheckRetries",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 用最小确定性故障注入验证三条已写状态后的内部异常封口，并与预检零变更可重试路径对照。
 */
bool FHeroKillS19AFaultSealTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS19ATestInternal;

	// 1. 响应已提交后续体失败 + 预检拒绝零变更可重试对照。
	{
		FHeroKillBattleStartRequest Request;
		Request.BattleId = 19003ULL;
		Request.RuleSetId = TEXT("RULE_V1_DEMO");
		Request.ContentVersion = TEXT("0.1.0-demo");
		Request.Deck.DeckId = TEXT("DECK_S19A_FAULT1");
		Request.Deck.Name = TEXT("19A故障1");
		Request.Deck.Version = TEXT("0.1.0-test");
		Request.Deck.bShuffle = false;
		Request.Deck.bAllowDiscardRecycle = false;
		AddDeckEntry(Request.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Spade, 7, 1);
		AddDeckEntry(Request.Deck, TEXT("CARD_DEMO_DODGE"), EHeroKillCardSuit::Heart, 2, 1);
		AddDeckEntry(Request.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Club, 3, 2);
		Request.Seat0Hero = MakeHero(TEXT("HERO_DEMO_VANGUARD"), 4);
		Request.Seat1Hero = MakeHero(TEXT("HERO_DEMO_STRATEGIST"), 4);
		Request.OpeningCardsPerSeat = 1;
		Request.DrawPerTurn = 1;

		FHeroKillBattle Battle;
		FString Error;
		TestTrue(TEXT("故障1对局进入出牌"), Battle.TryStart(Request, Error) && AdvanceToPlay(Battle, Error));
		TestTrue(TEXT("发起杀牌"), FHeroKillBattleTestAccessor::TryBeginStrikeForTest(Battle, 1, 1, 1, { TEXT("CARD_DEMO_DODGE") }, 0, Error));

		// 先验预检拒绝：零变更且可重试。
		const uint64 MoveSeqBefore = Battle.GetZones().GetLastMoveSeq();
		const uint64 OpenSeq = Battle.GetOpenRequest()->RequestSeq;
		TestFalse(TEXT("预检拒绝不存在的防御牌"), Battle.TrySubmitResponse(MakeOpenResponse(Battle, TEXT("Defend"), 999), Error));
		TestFalse(TEXT("预检拒绝不触发内部故障"), Battle.IsInternalFaulted());
		TestEqual(TEXT("预检拒绝零移牌"), Battle.GetZones().GetLastMoveSeq(), MoveSeqBefore);
		TestTrue(TEXT("预检拒绝后原请求仍可重试"), Battle.GetOpenRequest() != nullptr && Battle.GetOpenRequest()->RequestSeq == OpenSeq);

		// 注入响应已提交后续体失败。
		FHeroKillBattleTestAccessor::SetFaultInjection(Battle, EHeroKillFaultInjectionPoint::AfterResponseCommit);
		const FHeroKillResponse ValidPass = MakeOpenResponse(Battle, TEXT("Pass"));
		TestFalse(TEXT("提交后续体失败应返回 false"), Battle.TrySubmitResponse(ValidPass, Error));
		TestTrue(TEXT("应进入内部故障封口"), Battle.IsInternalFaulted());
		TestFalse(TEXT("故障原因应可诊断"), Battle.GetInternalFaultReason().IsEmpty());
		TestEqual(TEXT("内部故障绝不伪装成规则平局"), Battle.GetMatchOutcome(), EHeroKillMatchOutcome::None);
		TestNull(TEXT("故障封口必须关闭原请求"), Battle.GetOpenRequest());
		TestFalse(TEXT("原请求不得被二次消费"), Battle.TrySubmitResponse(ValidPass, Error));
		TestFalse(TEXT("故障封口后阻断后续阶段推进"), Battle.TryAdvancePhase(Error));
	}

	// 2. 跨堆摸牌已回收移牌但未摸到牌即失败（bStateMutated == true）。
	{
		FHeroKillBattleStartRequest Request;
		Request.BattleId = 19004ULL;
		Request.RuleSetId = TEXT("RULE_V1_DEMO");
		Request.ContentVersion = TEXT("0.1.0-demo");
		Request.Deck.DeckId = TEXT("DECK_S19A_FAULT2");
		Request.Deck.Name = TEXT("19A故障2");
		Request.Deck.Version = TEXT("0.1.0-test");
		Request.Deck.bShuffle = false;
		Request.Deck.bAllowDiscardRecycle = true;
		AddDeckEntry(Request.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Spade, 7, 4);
		Request.Seat0Hero = MakeHero(TEXT("HERO_DEMO_VANGUARD"), 4);
		Request.Seat1Hero = MakeHero(TEXT("HERO_DEMO_STRATEGIST"), 4);
		Request.OpeningCardsPerSeat = 1;
		Request.DrawPerTurn = 1;

		FHeroKillBattle Battle;
		FString Error;
		TestTrue(TEXT("故障2对局开局"), Battle.TryStart(Request, Error));
		const TArray<int32> DrawIds = Battle.GetZones().GetDrawPile();
		TestTrue(TEXT("把摸牌堆移入弃牌堆以触发空堆回收"), FHeroKillBattleTestAccessor::TryArrangeCards(Battle, DrawIds, FHeroKillCardLocation::MakeDrawPile(), FHeroKillCardLocation::MakeDiscardPile(), Error));
		TestTrue(TEXT("进入判定阶段"), Battle.TryAdvancePhase(Error));

		const int32 HandBefore = Battle.GetZones().GetHandCards(0).Num();
		FHeroKillBattleTestAccessor::SetFaultInjection(Battle, EHeroKillFaultInjectionPoint::DrawAfterRecycleBeforeSecondTake);
		TestFalse(TEXT("回收后补摸失败应返回 false"), Battle.TryAdvancePhase(Error));
		TestTrue(TEXT("回收已移牌后失败必须置内部故障封口"), Battle.IsInternalFaulted());
		TestEqual(TEXT("失败时手牌未摸到新牌"), Battle.GetZones().GetHandCards(0).Num(), HandBefore);
		TestEqual(TEXT("回收移牌已把弃牌堆转入摸牌堆"), Battle.GetZones().GetDrawPile().Num(), DrawIds.Num());
		TestFalse(TEXT("封口后禁止重试二次摸牌"), Battle.TryAdvancePhase(Error));
		TestEqual(TEXT("重试被拒后手牌数保持不变"), Battle.GetZones().GetHandCards(0).Num(), HandBefore);
	}

	// 3. 延时判定已翻牌并弃置延时牌后，后续摸牌步骤失败。
	{
		FHeroKillBattleStartRequest Request;
		Request.BattleId = 19005ULL;
		Request.RuleSetId = TEXT("RULE_V1_DEMO");
		Request.ContentVersion = TEXT("0.1.0-demo");
		Request.Deck.DeckId = TEXT("DECK_S19A_FAULT3");
		Request.Deck.Name = TEXT("19A故障3");
		Request.Deck.Version = TEXT("0.1.0-test");
		Request.Deck.bShuffle = false;
		Request.Deck.bAllowDiscardRecycle = false;
		AddDeckEntry(Request.Deck, TEXT("CARD_DEMO_DELAY_SKIP"), EHeroKillCardSuit::Club, 4, 1);
		AddDeckEntry(Request.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Spade, 5, 1);
		AddDeckEntry(Request.Deck, TEXT("CARD_DEMO_PEACH"), EHeroKillCardSuit::Heart, 6, 3);
		Request.Seat0Hero = MakeHero(TEXT("HERO_DEMO_VANGUARD"), 4);
		Request.Seat1Hero = MakeHero(TEXT("HERO_DEMO_STRATEGIST"), 4);
		Request.OpeningCardsPerSeat = 1;
		Request.DrawPerTurn = 1;

		FHeroKillBattle Battle;
		FString Error;
		TestTrue(TEXT("故障3对局进入出牌"), Battle.TryStart(Request, Error) && AdvanceToPlay(Battle, Error));
		FHeroKillDelayedBinding Binding;
		Binding.EntityCardId = 1;
		Binding.Predicate.bMatchSuit = true;
		Binding.Predicate.Suit = EHeroKillCardSuit::Heart;
		Binding.DrawOnSuccess = 1;
		TestTrue(TEXT("放置带摸牌效果的延时牌"), FHeroKillBattleTestAccessor::TryPlaceDelayedForTest(Battle, Binding, 1, Error));
		TestTrue(TEXT("座位 0 结束回合"), Battle.TryEndPlay(0, Error) && Battle.TryAdvancePhase(Error) && Battle.TryAdvancePhase(Error));

		FHeroKillBattleTestAccessor::SetFaultInjection(Battle, EHeroKillFaultInjectionPoint::DelayedAfterDiscardBeforeDraw);
		TestFalse(TEXT("延时判定弃置后摸牌失败应返回 false"), Battle.TryAdvancePhase(Error));
		TestTrue(TEXT("延时判定部分提交失败必须置内部故障封口"), Battle.IsInternalFaulted());
		TestTrue(TEXT("延时牌已弃置入弃牌堆"), Battle.GetZones().GetDiscardPile().Contains(1));
		TestFalse(TEXT("封口后禁止再次推进判定阶段"), Battle.TryAdvancePhase(Error));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS19ABudgetTest,
	"HeroKill.S19A.Budget.CrossSuspendShallowLoopAndReset",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 验证跨挂起操作级事件预算：恰好 N 与 N+1、浅栈反复压弹循环、跨多次响应累计、
 * 根操作完成后归零重置，以及合法推进可正常到达 DrawRoundLimit。
 */
bool FHeroKillS19ABudgetTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS19ATestInternal;

	auto StartWithBudget = [](FHeroKillBattle& OutBattle, int32 Budget, int32 MaxRounds, FString& Error) -> bool
	{
		FHeroKillBattleStartRequest Request;
		Request.BattleId = 19006ULL;
		Request.RuleSetId = TEXT("RULE_V1_DEMO");
		Request.ContentVersion = TEXT("0.1.0-demo");
		Request.Deck.DeckId = TEXT("DECK_S19A_BUDGET");
		Request.Deck.Name = TEXT("19A预算牌表");
		Request.Deck.Version = TEXT("0.1.0-test");
		Request.Deck.bShuffle = false;
		Request.Deck.bAllowDiscardRecycle = true;
		AddDeckEntry(Request.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Spade, 7, 1);
		AddDeckEntry(Request.Deck, TEXT("CARD_DEMO_DODGE"), EHeroKillCardSuit::Heart, 2, 1);
		AddDeckEntry(Request.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Club, 8, 4);
		Request.CardsById = BuildStandardCardsById();
		Request.Seat0Hero = MakeHero(TEXT("HERO_DEMO_VANGUARD"), 4);
		Request.Seat1Hero = MakeHero(TEXT("HERO_DEMO_STRATEGIST"), 1);
		Request.OpeningCardsPerSeat = 1;
		Request.DrawPerTurn = 1;
		Request.MaxRounds = MaxRounds;
		Request.EventStackBudget = Budget;
		return OutBattle.TryStart(Request, Error) && AdvanceToPlay(OutBattle, Error);
	};

	// 1. 浅栈循环（栈深恒 <= 2）：预算 N=3 时恰好 3 次通过，第 4 次（N+1）触发 BudgetExceeded。
	{
		FHeroKillBattle Battle;
		FString Error;
		TestTrue(TEXT("浅栈循环对局"), StartWithBudget(Battle, 3, 10, Error));
		TestTrue(TEXT("根事件（第 1 次）"), FHeroKillBattleTestAccessor::TryDispatchEvents(Battle, 1, Error));
		TestTrue(TEXT("第 2 次压子并出栈"), FHeroKillBattleTestAccessor::TryPushChildEvent(Battle, Error) && FHeroKillBattleTestAccessor::TryPopChildEvent(Battle, Error));
		TestTrue(TEXT("第 3 次压子并出栈（恰好 N=3）"), FHeroKillBattleTestAccessor::TryPushChildEvent(Battle, Error) && FHeroKillBattleTestAccessor::TryPopChildEvent(Battle, Error));
		TestEqual(TEXT("累计事件数应为 3"), Battle.GetOperationEventCount(), 3);
		TestEqual(TEXT("浅栈深度仅为 1"), Battle.GetEventCount(), 1);
		TestEqual(TEXT("恰好 N 时未超预算"), Battle.GetMatchOutcome(), EHeroKillMatchOutcome::None);

		TestFalse(TEXT("第 4 次（N+1）必须触发 BudgetExceeded"), FHeroKillBattleTestAccessor::TryPushChildEvent(Battle, Error));
		TestEqual(TEXT("结局应为 BudgetExceeded"), Battle.GetMatchOutcome(), EHeroKillMatchOutcome::BudgetExceeded);
	}

	// 2. 跨挂起累计 + 下一根操作重置。
	{
		FHeroKillBattle Battle;
		FString Error;
		TestTrue(TEXT("跨挂起预算对局"), StartWithBudget(Battle, 2, 10, Error));
		TestTrue(TEXT("杀牌占 1 个事件并挂起"), FHeroKillBattleTestAccessor::TryBeginStrikeForTest(Battle, 1, 1, 1, { TEXT("CARD_DEMO_DODGE") }, 0, Error));
		TestEqual(TEXT("挂起期间操作计数保持为 1"), Battle.GetOperationEventCount(), 1);
		TestTrue(TEXT("防御子事件占第 2 个事件并收尾"), Battle.TrySubmitResponse(MakeOpenResponse(Battle, TEXT("Defend"), 2), Error));
		TestEqual(TEXT("根操作收尾后计数归零"), Battle.GetOperationEventCount(), 0);
		TestFalse(TEXT("收尾后无活动根操作"), Battle.IsOperationActive());

		// 下一根操作从零重新计数，可以再打出一张杀牌。
		TestTrue(TEXT("下一根操作从零计数应可再次出杀"), FHeroKillBattleTestAccessor::TryBeginStrikeForTest(Battle, 3, 1, 1, {}, 0, Error));
		TestEqual(TEXT("新根操作计数应为 1"), Battle.GetOperationEventCount(), 1);
		TestTrue(TEXT("放弃防御触发濒死子事件（第 2 个事件）"), Battle.TrySubmitResponse(MakeOpenResponse(Battle, TEXT("Pass")), Error));
		TestEqual(TEXT("跨两次挂起累计应为 2"), Battle.GetOperationEventCount(), 2);
	}

	// 3. 伤害前置预算拦截：预算=1 时，杀(1) 后 Pass 触发濒死需新事件 -> 扣血前拦截 BudgetExceeded。
	{
		FHeroKillBattle Battle;
		FString Error;
		TestTrue(TEXT("前置拦截对局"), StartWithBudget(Battle, 1, 10, Error));
		TestTrue(TEXT("杀牌用尽预算 1"), FHeroKillBattleTestAccessor::TryBeginStrikeForTest(Battle, 1, 1, 1, {}, 0, Error));
		TestFalse(TEXT("Pass 将触发濒死事件，超过预算 1 应前置拦截"), Battle.TrySubmitResponse(MakeOpenResponse(Battle, TEXT("Pass")), Error));
		TestEqual(TEXT("应写为 BudgetExceeded"), Battle.GetMatchOutcome(), EHeroKillMatchOutcome::BudgetExceeded);
		TestEqual(TEXT("前置拦截必须在扣血之前，目标体力仍为 1"), Battle.FindPlayer(1)->CurrentHp, 1);
	}

	// 4. 合法推进不误触预算，可正常到达 DrawRoundLimit。
	{
		FHeroKillBattle Battle;
		FString Error;
		TestTrue(TEXT("满轮对局"), StartWithBudget(Battle, 4, 1, Error));
		TestTrue(TEXT("座位 0 结束回合"), Battle.TryEndPlay(0, Error) && Battle.TryAdvancePhase(Error) && Battle.TryAdvancePhase(Error));
		TestTrue(TEXT("座位 1 进入出牌并结束"), AdvanceToPlay(Battle, Error) && Battle.TryEndPlay(1, Error));
		// 座位 1 体力为 1、手牌为 2，弃掉超出的 1 张牌后再推进结束阶段完成整轮。
		const TArray<int32> Seat1Hand = Battle.GetZones().GetHandCards(1);
		TestTrue(TEXT("座位 1 弃置超出上限的 1 张手牌"), Seat1Hand.Num() == 2 && Battle.TryDiscardForTurn(1, { Seat1Hand[0] }, Error));
		TestTrue(TEXT("座位 1 结束回合"), Battle.TryAdvancePhase(Error));
		TestEqual(TEXT("正常完成 1 轮应到达 DrawRoundLimit"), Battle.GetMatchOutcome(), EHeroKillMatchOutcome::DrawRoundLimit);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS19AEquipmentRealtimeTest,
	"HeroKill.S19A.Equipment.RealtimeDerivationAcrossAllMutations",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 验证装备属性完全由当前装备区和 CardsById 实时派生：覆盖同槽替换、弃置、转移、死亡清区与实际攻防距离校验。
 */
bool FHeroKillS19AEquipmentRealtimeTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS19ATestInternal;

	FHeroKillBattleStartRequest Request;
	Request.BattleId = 19007ULL;
	Request.RuleSetId = TEXT("RULE_V1_DEMO");
	Request.ContentVersion = TEXT("0.1.0-demo");
	Request.Deck.DeckId = TEXT("DECK_S19A_EQUIP");
	Request.Deck.Name = TEXT("19A装备派生牌表");
	Request.Deck.Version = TEXT("0.1.0-test");
	Request.Deck.bShuffle = false;
	Request.Deck.bAllowDiscardRecycle = false;
	AddDeckEntry(Request.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Spade, 7, 1);            // 实体 1 发给座位 0
	AddDeckEntry(Request.Deck, TEXT("CARD_TEST_DEF_HORSE"), EHeroKillCardSuit::Diamond, 5, 1);       // 实体 2 发给座位 1
	AddDeckEntry(Request.Deck, TEXT("CARD_TEST_WEAPON_R2"), EHeroKillCardSuit::Club, 6, 1);          // 实体 3 归座位 0 摸牌
	AddDeckEntry(Request.Deck, TEXT("CARD_TEST_WEAPON_R3"), EHeroKillCardSuit::Spade, 8, 1);         // 实体 4 留摸牌堆
	AddDeckEntry(Request.Deck, TEXT("CARD_DEMO_EQUIP_MOUNT_MINUS"), EHeroKillCardSuit::Heart, 5, 1); // 实体 5 留摸牌堆
	AddDeckEntry(Request.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Club, 9, 1);             // 实体 6 留摸牌堆
	Request.CardsById = BuildStandardCardsById();
	Request.Seat0Hero = MakeHero(TEXT("HERO_DEMO_VANGUARD"), 4);
	Request.Seat1Hero = MakeHero(TEXT("HERO_DEMO_STRATEGIST"), 1);
	Request.OpeningCardsPerSeat = 1;
	Request.DrawPerTurn = 1;

	FHeroKillBattle Battle;
	FString Error;
	TestTrue(TEXT("装备对局进入出牌"), Battle.TryStart(Request, Error) && AdvanceToPlay(Battle, Error));
	// 给座位 1 装上 +1 防御马 -> 距离升为 2，默认攻击范围 1 无法出杀。
	TestTrue(TEXT("座位 1 装上防御马"), FHeroKillBattleTestAccessor::TryArrangeCards(Battle, { 2 }, FHeroKillCardLocation::MakeHand(1), FHeroKillCardLocation::MakeEquipment(1, EHeroKillEquipmentSlot::DefensiveHorse), Error));
	TestEqual(TEXT("实时防御修正应为 +1"), FHeroKillEquipmentPlay::GetDistance(Battle, 0, 1).DefensiveModifier, 1);
	TestFalse(TEXT("未装武器时出杀应因超距离被拒绝"), FHeroKillBattleTestAccessor::TryBeginStrikeForTest(Battle, 1, 1, 1, {}, 0, Error));

	// 座位 0 装上二格刀 -> 实时攻击范围变为 2；同槽换三格枪 -> 变为 3。
	TestTrue(TEXT("把三格枪与进攻马移入座位 0 手牌"), FHeroKillBattleTestAccessor::TryArrangeCards(Battle, { 4, 5 }, FHeroKillCardLocation::MakeDrawPile(), FHeroKillCardLocation::MakeHand(0), Error));
	TestTrue(TEXT("装上二格刀"), FHeroKillBattleTestAccessor::TryReplaceEquipmentForTest(Battle, 0, 3, EHeroKillEquipmentSlot::Weapon, Error));
	TestEqual(TEXT("实时攻击范围应为 2"), FHeroKillEquipmentPlay::GetDistance(Battle, 0, 1).AttackRange, 2);
	TestTrue(TEXT("同槽替换三格枪"), FHeroKillBattleTestAccessor::TryReplaceEquipmentForTest(Battle, 0, 4, EHeroKillEquipmentSlot::Weapon, Error));
	TestEqual(TEXT("同槽替换后实时攻击范围应为 3"), FHeroKillEquipmentPlay::GetDistance(Battle, 0, 1).AttackRange, 3);
	TestTrue(TEXT("装上 -1 进攻马"), FHeroKillBattleTestAccessor::TryReplaceEquipmentForTest(Battle, 0, 5, EHeroKillEquipmentSlot::OffensiveHorse, Error));
	TestEqual(TEXT("实时进攻修正应为 -1"), FHeroKillEquipmentPlay::GetDistance(Battle, 0, 1).OffensiveModifier, -1);

	// 釜底抽薪弃置防御马 -> 防御修正立即归零；探囊取物转移进攻马 -> 进攻修正立即归零。
	TestTrue(TEXT("弃置座位 1 防御马"), FHeroKillBattleTestAccessor::TryDiscardOneForTest(Battle, 1, EHeroKillCardZone::Equipment, 2, 0ULL, Error));
	TestEqual(TEXT("弃置后防御修正即时归零"), FHeroKillEquipmentPlay::GetDistance(Battle, 0, 1).DefensiveModifier, 0);
	TestTrue(TEXT("转移座位 0 进攻马到座位 1 手牌"), FHeroKillBattleTestAccessor::TryTransferForTest(Battle, 5, FHeroKillCardLocation::MakeHand(1), Error));
	TestEqual(TEXT("转移后进攻修正即时归零"), FHeroKillEquipmentPlay::GetDistance(Battle, 0, 1).OffensiveModifier, 0);

	// 重新给座位 1 装上防御马并由座位 0（三格枪）出杀击杀 -> 死亡清区后防御修正即时归零。
	TestTrue(TEXT("把防御马重新放回座位 1 装备槽"), FHeroKillBattleTestAccessor::TryArrangeCards(Battle, { 2 }, FHeroKillCardLocation::MakeDiscardPile(), FHeroKillCardLocation::MakeEquipment(1, EHeroKillEquipmentSlot::DefensiveHorse), Error));
	TestEqual(TEXT("再次装上防御马后修正为 +1"), FHeroKillEquipmentPlay::GetDistance(Battle, 0, 1).DefensiveModifier, 1);
	TestTrue(TEXT("三格枪应可命中距离 2 的目标"), FHeroKillBattleTestAccessor::TryBeginStrikeForTest(Battle, 1, 1, 1, {}, 0, Error));
	TestTrue(TEXT("目标放弃防御进入濒死"), Battle.TrySubmitResponse(MakeOpenResponse(Battle, TEXT("Pass")), Error));
	TestTrue(TEXT("双方放弃救援导致死亡清区"), Battle.TrySubmitResponse(MakeOpenResponse(Battle, TEXT("Pass")), Error) && Battle.TrySubmitResponse(MakeOpenResponse(Battle, TEXT("Pass")), Error));
	TestEqual(TEXT("死亡清区后装备槽为空"), Battle.GetZones().GetAllEquipmentCards(1).Num(), 0);
	TestEqual(TEXT("死亡清区后防御修正即时归零"), FHeroKillEquipmentPlay::GetDistance(Battle, 0, 1).DefensiveModifier, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS19AJudgmentAndEdgesTest,
	"HeroKill.S19A.Judgment.PriorityRecycleIsolationAndEdgeFixes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 验证判定原牌顶优先（不推洗牌流）、空堆回收与五区隔离、禁回收、双空、
 * 延时牌离区清理同 ID 重贴、死人回复拦截以及开局 bShuffle 开关。
 */
bool FHeroKillS19AJudgmentAndEdgesTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS19ATestInternal;

	// 1. 判定原牌顶优先（零洗牌流消耗）+ 空堆回收五区隔离 + 禁回收与双空。
	{
		FHeroKillBattleStartRequest Request;
		Request.BattleId = 19008ULL;
		Request.RuleSetId = TEXT("RULE_V1_DEMO");
		Request.ContentVersion = TEXT("0.1.0-demo");
		Request.Deck.DeckId = TEXT("DECK_S19A_JUDGE");
		Request.Deck.Name = TEXT("19A判定牌表");
		Request.Deck.Version = TEXT("0.1.0-test");
		Request.Deck.bShuffle = false;
		Request.Deck.bAllowDiscardRecycle = true;
		AddDeckEntry(Request.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Spade, 2, 1);   // 实体 1 发给座位 0 手牌
		AddDeckEntry(Request.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Club, 3, 1);    // 实体 2 发给座位 1 手牌
		AddDeckEntry(Request.Deck, TEXT("CARD_DEMO_PEACH"), EHeroKillCardSuit::Heart, 7, 1);    // 实体 3 作为原摸牌堆顶
		AddDeckEntry(Request.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Diamond, 9, 2); // 实体 4、5 移入弃牌堆
		AddDeckEntry(Request.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Spade, 10, 4);  // 实体 6~9 用作四区隔离哨兵
		Request.Seat0Hero = MakeHero(TEXT("HERO_DEMO_VANGUARD"), 4);
		Request.Seat1Hero = MakeHero(TEXT("HERO_DEMO_STRATEGIST"), 4);
		Request.BattleSeed = 19008ULL;
		Request.OpeningCardsPerSeat = 1;
		Request.DrawPerTurn = 1;

		FHeroKillBattle Battle;
		FString Error;
		TestTrue(TEXT("判定回收对局开局"), Battle.TryStart(Request, Error));
		// 安排五区哨兵：手牌(1,2)、弃牌(4,5)、装备(6)、判定(7)、结算(8)、移出(9)，摸牌堆仅剩 3。
		TestTrue(TEXT("放 4,5 到弃牌堆"), FHeroKillBattleTestAccessor::TryArrangeCards(Battle, { 4, 5 }, FHeroKillCardLocation::MakeDrawPile(), FHeroKillCardLocation::MakeDiscardPile(), Error));
		TestTrue(TEXT("放 6 到装备区"), FHeroKillBattleTestAccessor::TryArrangeCards(Battle, { 6 }, FHeroKillCardLocation::MakeDrawPile(), FHeroKillCardLocation::MakeEquipment(0, EHeroKillEquipmentSlot::Weapon), Error));
		TestTrue(TEXT("放 7 到判定区"), FHeroKillBattleTestAccessor::TryArrangeCards(Battle, { 7 }, FHeroKillCardLocation::MakeDrawPile(), FHeroKillCardLocation::MakeJudgment(0), Error));
		TestTrue(TEXT("放 8 到结算区"), FHeroKillBattleTestAccessor::TryArrangeCards(Battle, { 8 }, FHeroKillCardLocation::MakeDrawPile(), FHeroKillCardLocation::MakeSettlement(999ULL), Error));
		TestTrue(TEXT("放 9 到移出区"), FHeroKillBattleTestAccessor::TryArrangeCards(Battle, { 9 }, FHeroKillCardLocation::MakeDrawPile(), FHeroKillCardLocation::MakeRemoved(), Error));

		FHeroKillJudgmentPredicate RedPred;
		RedPred.bMatchColor = true;
		RedPred.Color = EHeroKillCardColor::Red;

		// 摸牌堆非空：必须先翻原牌顶 3，不触碰弃牌堆，洗牌流消耗保持 0。
		FHeroKillJudgmentResult TopFlip;
		TestTrue(TEXT("非空堆判定应翻原牌顶"), FHeroKillBattleTestAccessor::TryFlipJudgmentForTest(Battle, RedPred, TopFlip, Error));
		TestEqual(TEXT("应直接翻出原牌顶 3"), TopFlip.FlippedEntityId, 3);
		TestEqual(TEXT("非空堆判定不得消耗洗牌流"), Battle.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle), 0ULL);

		// 此时摸牌堆为空，弃牌堆为 {4, 5, 3}：再次判定应仅回收弃牌堆重洗后翻牌，五区哨兵纹丝不动。
		FHeroKillJudgmentResult RecycledFlip;
		TestTrue(TEXT("空堆允许回收应重洗弃牌堆再翻牌"), FHeroKillBattleTestAccessor::TryFlipJudgmentForTest(Battle, RedPred, RecycledFlip, Error));
		TestEqual(TEXT("回收后翻牌应命中红色"), RecycledFlip.Status, EHeroKillJudgmentStatus::Success);
		TestTrue(TEXT("空堆回收必须消费洗牌流"), Battle.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle) > 0ULL);
		TestTrue(TEXT("翻出的牌只能来自原弃牌堆集合"), RecycledFlip.FlippedEntityId == 3 || RecycledFlip.FlippedEntityId == 4 || RecycledFlip.FlippedEntityId == 5);
		TestEqual(TEXT("装备区哨兵隔离"), Battle.GetZones().GetEquipmentCardInSlot(0, EHeroKillEquipmentSlot::Weapon), 6);
		TestTrue(TEXT("判定区哨兵隔离"), Battle.GetZones().GetJudgmentCards(0).Contains(7));
		TestTrue(TEXT("结算区哨兵隔离"), Battle.GetZones().GetSettlementCardsByEvent(999ULL).Contains(8));
		TestTrue(TEXT("移出区哨兵隔离"), Battle.GetZones().GetRemovedPile().Contains(9));

		// 双空返回 NoJudgmentCard 且不计失败。
		const TArray<int32> RemDraw = Battle.GetZones().GetDrawPile();
		const TArray<int32> RemDisc = Battle.GetZones().GetDiscardPile();
		if (RemDraw.Num() > 0)
		{
			TestTrue(TEXT("清摸牌堆"), FHeroKillBattleTestAccessor::TryArrangeCards(Battle, RemDraw, FHeroKillCardLocation::MakeDrawPile(), FHeroKillCardLocation::MakeRemoved(), Error));
		}
		if (RemDisc.Num() > 0)
		{
			TestTrue(TEXT("清弃牌堆"), FHeroKillBattleTestAccessor::TryArrangeCards(Battle, RemDisc, FHeroKillCardLocation::MakeDiscardPile(), FHeroKillCardLocation::MakeRemoved(), Error));
		}
		const int32 FailBefore = Battle.GetJudgmentFailureCount();
		FHeroKillJudgmentResult EmptyFlip;
		TestTrue(TEXT("双空判定应正常返回"), FHeroKillBattleTestAccessor::TryFlipJudgmentForTest(Battle, RedPred, EmptyFlip, Error));
		TestEqual(TEXT("双空应为 NoJudgmentCard"), EmptyFlip.Status, EHeroKillJudgmentStatus::NoJudgmentCard);
		TestEqual(TEXT("无牌可翻不增加失败次数"), Battle.GetJudgmentFailureCount(), FailBefore);

		// 禁回收且摸牌堆空、弃牌堆非空 -> 返回 NoJudgmentCard 且不触碰弃牌堆。
		Request.Deck.bAllowDiscardRecycle = false;
		FHeroKillBattle NoRecycleBattle;
		TestTrue(TEXT("禁回收对局开局"), NoRecycleBattle.TryStart(Request, Error));
		const TArray<int32> AllDraw = NoRecycleBattle.GetZones().GetDrawPile();
		TestTrue(TEXT("全部移入弃牌堆"), FHeroKillBattleTestAccessor::TryArrangeCards(NoRecycleBattle, AllDraw, FHeroKillCardLocation::MakeDrawPile(), FHeroKillCardLocation::MakeDiscardPile(), Error));
		FHeroKillJudgmentResult DisabledFlip;
		TestTrue(TEXT("禁回收空堆应正常返回"), FHeroKillBattleTestAccessor::TryFlipJudgmentForTest(NoRecycleBattle, RedPred, DisabledFlip, Error));
		TestEqual(TEXT("禁回收空堆应返回 NoJudgmentCard"), DisabledFlip.Status, EHeroKillJudgmentStatus::NoJudgmentCard);
		TestEqual(TEXT("禁回收不推进洗牌流"), NoRecycleBattle.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle), 0ULL);
		TestEqual(TEXT("禁回收弃牌堆张数不变"), NoRecycleBattle.GetZones().GetDiscardPile().Num(), AllDraw.Num());
	}

	// 2. 延时牌离区清理绑定 + 同实体 ID 重贴新绑定 + 死人回复拒绝。
	{
		FHeroKillBattleStartRequest Request;
		Request.BattleId = 19009ULL;
		Request.RuleSetId = TEXT("RULE_V1_DEMO");
		Request.ContentVersion = TEXT("0.1.0-demo");
		Request.Deck.DeckId = TEXT("DECK_S19A_REBIND");
		Request.Deck.Name = TEXT("19A重贴牌表");
		Request.Deck.Version = TEXT("0.1.0-test");
		Request.Deck.bShuffle = false;
		Request.Deck.bAllowDiscardRecycle = false;
		AddDeckEntry(Request.Deck, TEXT("CARD_DEMO_DELAY_SKIP"), EHeroKillCardSuit::Club, 4, 1); // 实体 1 发给座位 0
		AddDeckEntry(Request.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Spade, 5, 1);    // 实体 2 发给座位 1
		AddDeckEntry(Request.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Spade, 8, 4);    // 实体 3~6 留摸牌堆（全黑桃）
		Request.Seat0Hero = MakeHero(TEXT("HERO_DEMO_VANGUARD"), 4);
		Request.Seat1Hero = MakeHero(TEXT("HERO_DEMO_STRATEGIST"), 4);
		Request.OpeningCardsPerSeat = 1;
		Request.DrawPerTurn = 1;

		FHeroKillBattle Battle;
		FString Error;
		TestTrue(TEXT("重贴对局进入出牌"), Battle.TryStart(Request, Error) && AdvanceToPlay(Battle, Error));
		FHeroKillDelayedBinding OldBinding;
		OldBinding.EntityCardId = 1;
		OldBinding.Predicate.bMatchSuit = true;
		OldBinding.Predicate.Suit = EHeroKillCardSuit::Heart; // 旧绑定：红桃安全，黑桃跳过出牌
		OldBinding.bSkipPlayOnFail = true;
		TestTrue(TEXT("贴上旧绑定延时牌"), FHeroKillBattleTestAccessor::TryPlaceDelayedForTest(Battle, OldBinding, 1, Error));
		// 弃置判定区延时牌并回收同一实体 ID 回手牌，改贴新绑定（黑桃生效且不跳过出牌）。
		TestTrue(TEXT("拆掉判定区延时牌以触发清理"), FHeroKillBattleTestAccessor::TryDiscardOneForTest(Battle, 1, EHeroKillCardZone::Judgment, 1, 0ULL, Error));
		TestTrue(TEXT("将同实体 ID 放回座位 0 手牌"), FHeroKillBattleTestAccessor::TryArrangeCards(Battle, { 1 }, FHeroKillCardLocation::MakeDiscardPile(), FHeroKillCardLocation::MakeHand(0), Error));

		FHeroKillDelayedBinding NewBinding;
		NewBinding.EntityCardId = 1;
		NewBinding.Predicate.bMatchSuit = true;
		NewBinding.Predicate.Suit = EHeroKillCardSuit::Spade; // 新绑定：黑桃生效且摸 1 张、不跳过出牌
		NewBinding.DrawOnSuccess = 1;
		NewBinding.bSkipPlayOnFail = false;
		TestTrue(TEXT("同实体 ID 重新贴上新绑定"), FHeroKillBattleTestAccessor::TryPlaceDelayedForTest(Battle, NewBinding, 1, Error));
		TestTrue(TEXT("座位 0 结束回合"), Battle.TryEndPlay(0, Error) && Battle.TryAdvancePhase(Error) && Battle.TryAdvancePhase(Error));

		const int32 Seat1HandBefore = Battle.GetZones().GetHandCards(1).Num();
		TestTrue(TEXT("座位 1 进入判定阶段按新绑定结算"), Battle.TryAdvancePhase(Error));
		TestEqual(TEXT("新绑定黑桃应生效"), Battle.GetLastJudgmentStatus(), static_cast<uint8>(EHeroKillJudgmentStatus::Success));
		TestFalse(TEXT("不应命中旧绑定的跳过出牌"), Battle.ShouldSkipPlayThisTurn());
		TestEqual(TEXT("新绑定生效后应摸 1 张牌"), Battle.GetZones().GetHandCards(1).Num(), Seat1HandBefore + 1);

		// 死人回复必须被拒绝。
		TestTrue(TEXT("把座位 1 置为死亡"), FHeroKillBattleTestAccessor::TrySetSeatHp(Battle, 1, 0, Error));
		TestFalse(TEXT("已死亡角色不得回复体力"), FHeroKillBattleTestAccessor::TryRecoverHpForTest(Battle, 1, 1, Error));
		TestFalse(TEXT("死人回复拒绝后仍为死亡"), Battle.FindPlayer(1)->bAlive);
		TestEqual(TEXT("死人回复拒绝后体力仍为 0"), Battle.FindPlayer(1)->CurrentHp, 0);
	}

	// 3. 开局 bShuffle 开关与洗牌流断言。
	{
		FHeroKillBattleStartRequest BaseReq;
		BaseReq.BattleId = 19010ULL;
		BaseReq.RuleSetId = TEXT("RULE_V1_DEMO");
		BaseReq.ContentVersion = TEXT("0.1.0-demo");
		BaseReq.Deck.DeckId = TEXT("DECK_S19A_SHUFFLE");
		BaseReq.Deck.Name = TEXT("19A开局洗牌牌表");
		BaseReq.Deck.Version = TEXT("0.1.0-test");
		BaseReq.Deck.bAllowDiscardRecycle = false;
		for (int32 Rank = 1; Rank <= 12; ++Rank)
		{
			AddDeckEntry(BaseReq.Deck, TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Spade, Rank, 1);
		}
		BaseReq.Seat0Hero = MakeHero(TEXT("HERO_DEMO_VANGUARD"), 4);
		BaseReq.Seat1Hero = MakeHero(TEXT("HERO_DEMO_STRATEGIST"), 4);
		BaseReq.BattleSeed = 20261213ULL;
		BaseReq.OpeningCardsPerSeat = 2;
		BaseReq.DrawPerTurn = 1;

		FHeroKillBattle NoShuffle;
		FString Error;
		BaseReq.Deck.bShuffle = false;
		TestTrue(TEXT("bShuffle=false 应开局成功"), NoShuffle.TryStart(BaseReq, Error));
		TestEqual(TEXT("bShuffle=false 不得推进洗牌流"), NoShuffle.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle), 0ULL);
		TestEqual(TEXT("bShuffle=false 座位 0 第一张应为实体牌 1"), NoShuffle.GetZones().GetHandCards(0)[0], 1);

		FHeroKillBattle ShuffledA;
		FHeroKillBattle ShuffledB;
		BaseReq.Deck.bShuffle = true;
		TestTrue(TEXT("bShuffle=true 第一次开局"), ShuffledA.TryStart(BaseReq, Error));
		TestTrue(TEXT("bShuffle=true 同种子第二次开局"), ShuffledB.TryStart(BaseReq, Error));
		TestTrue(TEXT("bShuffle=true 必须推进洗牌流"), ShuffledA.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle) > 0ULL);
		TestEqual(TEXT("同种子两次洗牌流消费步数一致"), ShuffledA.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle), ShuffledB.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle));
		TestEqual(TEXT("同种子开局手牌完全一致"), ShuffledA.GetZones().GetHandCards(0), ShuffledB.GetZones().GetHandCards(0));
		TestEqual(TEXT("同种子余下摸牌堆完全一致"), ShuffledA.GetZones().GetDrawPile(), ShuffledB.GetZones().GetDrawPile());
		TestTrue(TEXT("洗牌后牌序与未洗牌不同"), ShuffledA.GetZones().GetDrawPile() != NoShuffle.GetZones().GetDrawPile());
	}
	return true;
}
