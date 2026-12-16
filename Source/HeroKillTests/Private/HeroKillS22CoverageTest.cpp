// 版权与工程归属：HeroKill
// 职责：在固定牌序下核销当前演示卡牌、英雄和装备来源生命周期。
// 依赖：正式数据加载器、正式出牌与响应入口，以及编辑器专用的固定判定与牌区夹具。
// 生命周期边界：每个场景独立创建内存对局，只在 Editor 自动化模块运行。

#include "HeroKillS21Fixture.h"

#include "Battle/HeroKillBattleTestAccessor.h"
#include "Effects/HeroKillCardPlayDispatcher.h"
#include "Effects/HeroKillEquipmentPlay.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "StaticData/HeroKillGameDataLoader.h"

namespace HeroKillS22Test
{
	using namespace HeroKillS21TestInternal;

	const TCHAR* const Strike = TEXT("CARD_DEMO_STRIKE");
	const TCHAR* const Dodge = TEXT("CARD_DEMO_DODGE");
	const TCHAR* const Peach = TEXT("CARD_DEMO_PEACH");
	const TCHAR* const Draw = TEXT("CARD_DEMO_DRAW_TWO");
	const TCHAR* const Discard = TEXT("CARD_DEMO_DISCARD_ONE");
	const TCHAR* const Steal = TEXT("CARD_DEMO_STEAL_ONE");
	const TCHAR* const Delay = TEXT("CARD_DEMO_DELAY_SKIP");
	const TCHAR* const Judgment = TEXT("CARD_DEMO_JUDGMENT_DRAW");
	const TCHAR* const Mount = TEXT("CARD_DEMO_EQUIP_MOUNT_MINUS");
	const TCHAR* const Weapon = TEXT("CARD_DEMO_EQUIP_WEAPON_TRIGGER");
	const TCHAR* const Vanguard = TEXT("HERO_DEMO_VANGUARD");
	const TCHAR* const Strategist = TEXT("HERO_DEMO_STRATEGIST");
	const TCHAR* const Convert = TEXT("SKILL_DEMO_CONVERT_STRIKE");
	const TCHAR* const Critical = TEXT("SKILL_DEMO_PROB_EXTRA_DMG");
	const TCHAR* const OnceDraw = TEXT("SKILL_DEMO_ONCE_DRAW");
	const TCHAR* const Followup = TEXT("SKILL_DEMO_EQUIP_FOLLOWUP");
	const TCHAR* const CardIds[] = { Strike, Dodge, Peach, Draw, Discard, Steal, Delay, Judgment, Mount, Weapon };

	/** 通过正式加载器读取项目快照。失败时由用例记录错误。 */
	FHeroKillDataLoadResult LoadDemo()
	{
		return FHeroKillGameDataLoader::LoadAndValidateBatch(
			FPaths::Combine(FPaths::ProjectContentDir(), TEXT("GameData")), FHeroKillDataBatchRequest());
	}

	/** 创建会按座次交错发牌的固定牌表，偶数实体为黑色，奇数实体为红色。 */
	FHeroKillBattleStartRequest MakeRequest(const FHeroKillGameDataSnapshot& Snapshot, const TArray<FString>& CardOrder)
	{
		auto Req = MakeBaseRequest(22001, 7913, {}, {}, Snapshot.SkillsById);
		Req.CardsById = Snapshot.CardsById;
		Req.OpeningCardsPerSeat = 2;
		Req.DrawPerTurn = 1;
		Req.Deck.Entries.Reset();
		Req.Deck.bAllowDiscardRecycle = false;
		Req.Deck.ExpectedTotalCount = CardOrder.Num();
		for (int32 Index = 0; Index < CardOrder.Num(); ++Index)
		{
			auto& Entry = Req.Deck.Entries.AddDefaulted_GetRef();
			Entry.CardId = CardOrder[Index];
			Entry.Suit = Index % 2 == 0 ? EHeroKillCardSuit::Heart : EHeroKillCardSuit::Spade;
			FHeroKillCardRank::TryCreatePhysical(7, Entry.Rank);
			Entry.Count = 1;
		}
		return Req;
	}

	/** 对测试断言暴露实体牌当前位置，找不到实体时返回缺省位置。 */
	FHeroKillCardLocation Location(const FHeroKillBattle& Battle, int32 CardId)
	{
		const auto* Card = Battle.GetZones().FindEntityCard(CardId);
		return Card != nullptr ? Card->Location : FHeroKillCardLocation();
	}
}

IMPLEMENT_COMPLEX_AUTOMATION_TEST(FHeroKillS22CardTest, "HeroKill.S22",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

void FHeroKillS22CardTest::GetTests(TArray<FString>& OutNames, TArray<FString>& OutCommands) const
{
	for (const TCHAR* CardId : HeroKillS22Test::CardIds)
	{
		OutNames.Add(FString(CardId) + TEXT(".LegalIllegalSettlement"));
		OutCommands.Add(CardId);
	}
}

bool FHeroKillS22CardTest::RunTest(const FString& CardId)
{
	using namespace HeroKillS22Test;
	const auto Loaded = LoadDemo();
	if (!TestTrue(TEXT("演示清单可以加载"), Loaded.bSuccess))
	{
		return false;
	}
	const bool bDodge = CardId == Dodge;
	const bool bStrike = CardId == Strike || bDodge;
	auto Req = MakeRequest(*Loaded.Snapshot, {
		bDodge ? FString(Strike) : CardId, Dodge, Peach, Strike, Weapon, Peach, Strike, Peach, Dodge, Strike, Peach
	});
	if (CardId == Judgment)
	{
		Req.Deck.Entries[5].Suit = EHeroKillCardSuit::Heart;
	}
	FHeroKillBattle Battle;
	FString Error;
	if (!TestTrue(TEXT("固定牌序进入出牌"), Battle.TryStart(Req, Error) && AdvanceToPlay(Battle, Error)))
	{
		AddError(Error);
		return false;
	}
	if (CardId == Peach)
	{
		TestTrue(TEXT("预置可回复体力"), FHeroKillBattleTestAccessor::TrySetSeatHp(Battle, 0, 3, Error));
	}
	const bool bOther = bStrike || CardId == Discard || CardId == Steal || CardId == Delay;
	const TArray<int32> Targets = bOther ? TArray<int32>{1} : CardId == Peach ? TArray<int32>{0} : TArray<int32>{};
	const TArray<int32> InvalidTargets = bOther ? TArray<int32>{0} : TArray<int32>{1, 0};
	const auto HandBefore = Battle.GetZones().GetHandCards(0);
	const auto PileBefore = Battle.GetZones().GetDrawPile();
	TestFalse(TEXT("非法目标或主动出闪被拒绝"),
		FHeroKillCardPlayDispatcher::TryPlayCard(Battle, bDodge ? 1 : 0, bDodge ? 2 : 1, InvalidTargets, Error));
	TestTrue(TEXT("非法出牌保持手牌、牌堆和事件栈原样"), HandBefore == Battle.GetZones().GetHandCards(0)
		&& PileBefore == Battle.GetZones().GetDrawPile() && Battle.GetOpenRequest() == nullptr && Battle.GetEventCount() == 0);

	if (!TestTrue(TEXT("合法出牌"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, 1, Targets, Error)))
	{
		AddError(Error);
		return false;
	}
	auto EndLocation = FHeroKillCardLocation::MakeDiscardPile();
	if (bStrike)
	{
		TestTrue(TEXT("处理防御"), SubmitSimpleResponse(Battle, bDodge ? TEXT("Defend") : TEXT("Pass"), Error, bDodge ? 2 : 0));
		TestEqual(TEXT("闪抵消伤害，放弃则扣血"), Battle.FindPlayer(1)->CurrentHp, bDodge ? 4 : 3);
		TestEqual(TEXT("闪的实体去向"), Location(Battle, 2), bDodge ? EndLocation : FHeroKillCardLocation::MakeHand(1));
	}
	else if (CardId == Peach)
	{
		TestEqual(TEXT("回复一点体力"), Battle.FindPlayer(0)->CurrentHp, 4);
	}
	else if (CardId == Draw || CardId == Judgment)
	{
		TestEqual(TEXT("摸入两张指定牌"), Battle.GetZones().GetHandCards(0).Num(), HandBefore.Num() + 1);
		if (CardId == Judgment)
		{
			TestEqual(TEXT("红色判定牌进弃牌堆"), Location(Battle, 6), EndLocation);
			TestTrue(TEXT("按原牌序摸到实体 7 和 8"), Battle.GetZones().GetHandCards(0).Contains(7)
				&& Battle.GetZones().GetHandCards(0).Contains(8));
		}
	}
	else if (CardId == Discard || CardId == Steal)
	{
		const auto* Open = Battle.GetOpenRequest();
		if (!TestNotNull(TEXT("弃置和转移要求选目标牌"), Open) || Open->SelectCandidates.IsEmpty())
		{
			return false;
		}
		FHeroKillResponse Response;
		Response.BattleId = Open->BattleId;
		Response.RequestSeq = Open->RequestSeq;
		Response.ResponderSeat = Open->ResponderSeat;
		Response.Kind = Open->Kind;
		Response.ChosenAction = TEXT("SelectCard");
		Response.TargetZone = EHeroKillCardZone::Hand;
		Response.TargetSlotOrEntityId = Open->SelectCandidates[0].HandOpaqueToken;
		TestTrue(TEXT("提交暗手牌盲选"), Battle.TrySubmitResponse(Response, Error));
		TestEqual(TEXT("目标实体落入对应区域"), Location(Battle, 2),
			CardId == Steal ? FHeroKillCardLocation::MakeHand(0) : EndLocation);
	}
	else if (CardId == Delay)
	{
		TestEqual(TEXT("延时牌先进入目标判定区"), Location(Battle, 1), FHeroKillCardLocation::MakeJudgment(1));
		TestTrue(TEXT("进入次位判定阶段"), Battle.TryEndPlay(0, Error)
			&& Battle.TryAdvancePhase(Error) && Battle.TryAdvancePhase(Error) && Battle.TryAdvancePhase(Error));
		TestTrue(TEXT("判定牌结算"), Battle.TryAdvancePhase(Error));
		TestEqual(TEXT("判定翻牌也进入弃牌堆"), Location(Battle, 6), EndLocation);
	}
	else if (CardId == Mount || CardId == Weapon)
	{
		EndLocation = FHeroKillCardLocation::MakeEquipment(0,
			CardId == Mount ? EHeroKillEquipmentSlot::OffensiveHorse : EHeroKillEquipmentSlot::Weapon);
		const auto Distance = FHeroKillEquipmentPlay::GetDistance(Battle, 0, 1);
		TestEqual(TEXT("装备属性即时生效"), CardId == Mount ? Distance.OffensiveModifier : Distance.AttackRange,
			CardId == Mount ? -1 : 2);
	}
	TestEqual(TEXT("使用后实体去向准确"), Location(Battle, 1), EndLocation);
	TestNull(TEXT("动作收尾后无决策遗留"), Battle.GetOpenRequest());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS22WeaponTest, "HeroKill.S22.CARD_DEMO_EQUIP_WEAPON_TRIGGER.ReplaceAndFollowup",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS22WeaponTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS22Test;
	const auto Loaded = LoadDemo();
	if (!TestTrue(TEXT("演示清单可以加载"), Loaded.bSuccess))
	{
		return false;
	}
	auto Req = MakeRequest(*Loaded.Snapshot, {Weapon, Dodge, Strike, Dodge, Weapon, Peach, Strike, Peach});
	Req.OpeningCardsPerSeat = 3;
	for (int32 Scenario = 0; Scenario < 3; ++Scenario)
	{
		const bool bRemovedWhilePending = Scenario == 2;
		const bool bActivate = Scenario != 0;
		FHeroKillBattle Battle;
		FString Error;
		if (!TestTrue(TEXT("首把连锋刃入区"), Battle.TryStart(Req, Error) && AdvanceToPlay(Battle, Error)
			&& FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, 1, {}, Error)))
		{
			AddError(Error);
			return false;
		}
		const uint64 OldId = FindInstId(Battle, 0, Followup);
		TestTrue(TEXT("第一把武器获得独立实例"), OldId > 0);
		TestTrue(TEXT("同槽替换同名武器"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, 5, {}, Error));
		const uint64 NewId = FindInstId(Battle, 0, Followup);
		TestTrue(TEXT("新武器只登记一次且旧实例已注销"), NewId > OldId && Battle.GetSkillRegistry().Num() == 1);
		TestNull(TEXT("旧实例不可再定位"), Battle.GetSkillRegistry().Find(OldId));
		TestEqual(TEXT("旧武器进入弃牌堆"), Location(Battle, 1), FHeroKillCardLocation::MakeDiscardPile());

		if (!TestTrue(TEXT("闪抵消杀后进入连击确认"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, 3, {1}, Error)
			&& SubmitSimpleResponse(Battle, TEXT("Defend"), Error, 2)))
		{
			AddError(Error);
			return false;
		}
		const auto* Open = Battle.GetOpenRequest();
		if (!TestNotNull(TEXT("连击确认请求存在"), Open))
		{
			return false;
		}
		TestEqual(TEXT("请求绑定新武器实例"), Open->SkillInstanceId, NewId);
		FHeroKillResponse Choice;
		Choice.BattleId = Open->BattleId;
		Choice.RequestSeq = Open->RequestSeq;
		Choice.Kind = Open->Kind;
		Choice.ResponderSeat = Open->ResponderSeat;
		Choice.ChosenAction = bActivate ? TEXT("Activate") : TEXT("Decline");
		if (bActivate)
		{
			Choice.CostEntityCardIds = {7};
		}
		const uint64 BeforeRoll = Battle.GetRng().GetSkillStream().GetRawDrawsConsumed();
		if (bRemovedWhilePending)
		{
			TestTrue(TEXT("等待确认时移走武器"), FHeroKillBattleTestAccessor::TryDiscardOneForTest(
				Battle, 0, EHeroKillCardZone::Equipment, 5, 22001, Error));
		}
		TestTrue(TEXT("提交发动或放弃"), Battle.TrySubmitResponse(Choice, Error));
		const bool bFollowup = bActivate && !bRemovedWhilePending;
		TestEqual(TEXT("仅有效发动弃置费用"), Location(Battle, 7), bFollowup
			? FHeroKillCardLocation::MakeDiscardPile() : FHeroKillCardLocation::MakeHand(0));
		if (!bFollowup)
		{
			TestEqual(TEXT("跳过或放弃未消耗技能随机流"), Battle.GetRng().GetSkillStream().GetRawDrawsConsumed(), BeforeRoll);
		}
		if (bFollowup)
		{
			const auto* Defense = Battle.GetOpenRequest();
			if (!TestNotNull(TEXT("追击打开独立防御请求"), Defense))
			{
				return false;
			}
			TestEqual(TEXT("追击可正常出闪"), Defense->Kind, EHeroKillRequestKind::StrikeDefend);
			TestTrue(TEXT("追击被闪后收尾"), SubmitSimpleResponse(Battle, TEXT("Defend"), Error, 4));
		}
		TestNull(TEXT("追击结束无额外请求"), Battle.GetOpenRequest());
		if (!bRemovedWhilePending)
		{
			TestTrue(TEXT("外部拆除武器"), FHeroKillBattleTestAccessor::TryDiscardOneForTest(
				Battle, 0, EHeroKillCardZone::Equipment, 5, 22001, Error));
		}
		TestEqual(TEXT("离区后注册表无残留"), Battle.GetSkillRegistry().Num(), 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS22VanguardTest, "HeroKill.S22.HERO_DEMO_VANGUARD.ConvertAndCritical",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS22VanguardTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS22Test;
	const auto Loaded = LoadDemo();
	if (!TestTrue(TEXT("演示清单可以加载"), Loaded.bSuccess))
	{
		return false;
	}
	auto Req = MakeRequest(*Loaded.Snapshot, {Peach, Dodge, Peach, Strike, Strike, Peach, Strike, Peach});
	Req.Deck.Entries[2].Suit = EHeroKillCardSuit::Spade;
	Req.Seat0Hero = Loaded.Snapshot->HeroesById.FindChecked(Vanguard);
	TestEqual(TEXT("演武先锋当前自带技能数"), Req.Seat0Hero.InnateSkillIds.Num(), 2);

	for (const auto Force : {EHeroKillPermyriadForce::Success, EHeroKillPermyriadForce::Fail})
	{
		FHeroKillBattle Battle;
		FString Error;
		if (!TestTrue(TEXT("先锋进入出牌"), Battle.TryStart(Req, Error) && AdvanceToPlay(Battle, Error)))
		{
			return false;
		}
		const uint64 ConvertId = FindInstId(Battle, 0, Convert);
		const uint64 CriticalId = FindInstId(Battle, 0, Critical);
		TestTrue(TEXT("自带技能已注册"), ConvertId > 0 && CriticalId > 0);
		TestFalse(TEXT("黑色牌不能用作化杀底牌"), Battle.TrySetActiveSkillIntent(0, ConvertId, {3}, 1, Error)
			&& Battle.TryCommitActiveSkillIntent(0, Error));
		TestEqual(TEXT("被拒底牌保持手牌"), Location(Battle, 3), FHeroKillCardLocation::MakeHand(0));
		auto& Registry = FHeroKillBattleTestAccessor::GetSkillRegistryMutableForTest(Battle);
		TestTrue(TEXT("禁用化杀"), Registry.TryDisable(ConvertId, Error));
		TestFalse(TEXT("禁用期间发动被拒"), Battle.TrySetActiveSkillIntent(0, ConvertId, {1}, 1, Error));
		TestTrue(TEXT("恢复化杀"), Registry.TryEnable(ConvertId, Error));
		TestTrue(TEXT("红牌转化并发动"), Battle.TrySetActiveSkillIntent(0, ConvertId, {1}, 1, Error)
			&& Battle.TryCommitActiveSkillIntent(0, Error));
		TestTrue(TEXT("放弃闪后进入暴击确认"), SubmitSimpleResponse(Battle, TEXT("Pass"), Error));
		const auto* Open = Battle.GetOpenRequest();
		if (!TestNotNull(TEXT("先询问是否暴击"), Open))
		{
			return false;
		}
		TestEqual(TEXT("确认请求为先锋自带暴击"), Open->SkillInstanceId, CriticalId);
		TestEqual(TEXT("确认前未扣血"), Battle.FindPlayer(1)->CurrentHp, 4);
		FHeroKillBattleTestAccessor::SetNextSkillRollOverrideForTest(Battle, Force);
		TestTrue(TEXT("确认暴击后结算"), SubmitSimpleResponse(Battle, TEXT("Activate"), Error));
		TestEqual(TEXT("判定成功只追加一点伤害"), Battle.FindPlayer(1)->CurrentHp,
			Force == EHeroKillPermyriadForce::Success ? 2 : 3);
		TestEqual(TEXT("转化底牌最终弃置"), Location(Battle, 1), FHeroKillCardLocation::MakeDiscardPile());
		TestNull(TEXT("技能与攻击均已收尾"), Battle.GetOpenRequest());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS22StrategistTest, "HeroKill.S22.HERO_DEMO_STRATEGIST.OnceDrawAndTurnReset",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS22StrategistTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS22Test;
	const auto Loaded = LoadDemo();
	if (!TestTrue(TEXT("演示清单可以加载"), Loaded.bSuccess))
	{
		return false;
	}
	auto Req = MakeRequest(*Loaded.Snapshot, {Peach, Dodge, Strike, Dodge, Weapon, Peach, Strike, Peach, Peach, Peach});
	Req.Seat0Hero = Loaded.Snapshot->HeroesById.FindChecked(Strategist);
	Req.HandLimitOverride = 10;
	TestEqual(TEXT("谋士当前自带技能数"), Req.Seat0Hero.InnateSkillIds.Num(), 1);
	FHeroKillBattle Battle;
	FString Error;
	if (!TestTrue(TEXT("谋士进入出牌"), Battle.TryStart(Req, Error) && AdvanceToPlay(Battle, Error)))
	{
		return false;
	}
	const uint64 SkillId = FindInstId(Battle, 0, OnceDraw);
	TestTrue(TEXT("谋士自带蓄势"), SkillId > 0);
	TestFalse(TEXT("不能以他人为蓄势目标"), Battle.TrySetActiveSkillIntent(0, SkillId, {1}, 1, Error)
		&& Battle.TryCommitActiveSkillIntent(0, Error));
	TestTrue(TEXT("弃一摸二"), Battle.TrySetActiveSkillIntent(0, SkillId, {1}, 0, Error)
		&& Battle.TryCommitActiveSkillIntent(0, Error));
	TestEqual(TEXT("费用牌弃置"), Location(Battle, 1), FHeroKillCardLocation::MakeDiscardPile());
	TestTrue(TEXT("牌堆顶两牌进入己方手牌"), Battle.GetZones().GetHandCards(0).Contains(6)
		&& Battle.GetZones().GetHandCards(0).Contains(7));
	TestFalse(TEXT("同回合第二次发动拒绝"), Battle.TrySetActiveSkillIntent(0, SkillId, {3}, 0, Error)
		&& Battle.TryCommitActiveSkillIntent(0, Error));
	TestEqual(TEXT("拒绝时费用未移动"), Location(Battle, 3), FHeroKillCardLocation::MakeHand(0));
	TestTrue(TEXT("结束回合触发重置"), Battle.TryEndPlay(0, Error) && Battle.TryAdvancePhase(Error) && Battle.TryAdvancePhase(Error));
	const auto* Instance = Battle.GetSkillRegistry().Find(SkillId);
	if (TestNotNull(TEXT("原蓄势实例保留"), Instance))
	{
		TestEqual(TEXT("回合计次归零"), Instance->UsedThisTurn, 0);
		TestEqual(TEXT("整局计次保留"), Instance->UsedThisMatch, 1);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS22EquipmentMechanicsTest, "HeroKill.S22.Equipment.JudgmentConversionArmorAndHitDiscard",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS22EquipmentMechanicsTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS22Test;
	const auto Loaded = LoadDemo();
	if (!TestTrue(TEXT("演示清单可以加载"), Loaded.bSuccess))
	{
		return false;
	}
	const FString Armor = TEXT("CARD_TEST_S22_ARMOR");
	const FString ArmorSkill = TEXT("SKILL_TEST_S22_ARMOR");
	const FString WeaponSkill = TEXT("SKILL_TEST_S22_WEAPON");
	auto SetEquipSkill = [](FHeroKillSkillDefinition& Skill, const FString& Id,
		EHeroKillSkillTriggerMode Mode, const TCHAR* Timing, const TCHAR* Target, const TCHAR* Handler)
	{
		Skill.SkillId = Id;
		Skill.Name = Id;
		Skill.SourceCategory = EHeroKillSkillDefSource::Equipment;
		Skill.TriggerMode = Mode;
		Skill.ListenTiming = Timing;
		Skill.TargetRule = Target;
		Skill.BaseProbBp = 10000;
		Skill.bEnabled = true;
		Skill.Effects.AddDefaulted_GetRef().HandlerId = Handler;
	};

	// 同一防具提供一点减伤，分别验证装备的判定摸牌、无视防具及命中弃置防具。
	for (const FString Handler : {FString(TEXT("EFF_JUDGMENT_DRAW")), FString(TEXT("EFF_AURA_IGNORE_ARMOR")), FString(TEXT("EFF_DISCARD_ON_HIT"))})
	{
		const bool bIgnoreArmor = Handler == TEXT("EFF_AURA_IGNORE_ARMOR");
		const bool bDiscardOnHit = Handler == TEXT("EFF_DISCARD_ON_HIT");
		auto Req = MakeRequest(*Loaded.Snapshot, {Weapon, Armor, Strike, Peach, Peach, Strike, Peach,
			Peach, Strike, Peach, Dodge, Peach, Strike});
		Req.HandLimitOverride = 20;
		Req.CardsById.FindChecked(Strike).Effects[0].Params.Add(TEXT("Damage"), FHeroKillEffectParamValue::MakeInt(2));
		auto ArmorDef = MakeCardDef(*Armor, EHeroKillCardCategory::Equipment, TEXT("Armor"), TEXT("PlayPhase"),
			TEXT("EFF_STAT_ATTACK_RANGE"), TEXT("AttackRange"), 1);
		ArmorDef.GrantedSkillId = ArmorSkill;
		Req.CardsById.Add(Armor, ArmorDef);
		auto& ArmorDefSkill = Req.SkillsById.Add(ArmorSkill);
		SetEquipSkill(ArmorDefSkill, ArmorSkill, EHeroKillSkillTriggerMode::Passive, TEXT(""), TEXT("None"), TEXT("EFF_AURA_DAMAGE_MOD"));
		ArmorDefSkill.Effects[0].Params.Add(TEXT("TakeDamageDelta"), FHeroKillEffectParamValue::MakeInt(-1));

		auto& WeaponDefSkill = Req.SkillsById.Add(WeaponSkill);
		SetEquipSkill(WeaponDefSkill, WeaponSkill,
			bIgnoreArmor ? EHeroKillSkillTriggerMode::Passive : EHeroKillSkillTriggerMode::MandatoryTrigger,
			bIgnoreArmor ? TEXT("") : TEXT("AfterDealDamage"), bIgnoreArmor ? TEXT("None") : bDiscardOnHit ? TEXT("Other") : TEXT("Self"),
			*Handler);
		WeaponDefSkill.Effects[0].Params.Add(TEXT("JudgmentColor"), FHeroKillEffectParamValue::MakeString(TEXT("Black")));
		Req.CardsById.FindChecked(Weapon).GrantedSkillId = WeaponSkill;

		FHeroKillBattle Battle;
		FString Error;
		if (!TestTrue(TEXT("双方经正式入口装配后回到攻击方回合"), Battle.TryStart(Req, Error) && AdvanceToPlay(Battle, Error)
			&& FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, 1, {}, Error)
			&& Battle.TryEndPlay(0, Error) && Battle.TryAdvancePhase(Error) && Battle.TryAdvancePhase(Error)
			&& AdvanceToPlay(Battle, Error) && FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 1, 2, {}, Error)
			&& Battle.TryEndPlay(1, Error) && Battle.TryAdvancePhase(Error) && Battle.TryAdvancePhase(Error)
			&& AdvanceToPlay(Battle, Error)))
		{
			AddError(Error);
			return false;
		}
		TestTrue(TEXT("对方放弃防御"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, 3, {1}, Error)
			&& SubmitSimpleResponse(Battle, TEXT("Pass"), Error));
		TestEqual(TEXT("只有无视防具时跳过防具减伤"), Battle.FindPlayer(1)->CurrentHp, bIgnoreArmor ? 2 : 3);
		TestEqual(TEXT("红黑判定牌实体仅在判定技能发动时离开牌堆"), Location(Battle, 8).Zone,
			Handler == TEXT("EFF_JUDGMENT_DRAW") ? EHeroKillCardZone::DiscardPile : EHeroKillCardZone::DrawPile);
		TestEqual(TEXT("黑色判定成功时摸入下一张牌"), Location(Battle, 9).Zone,
			Handler == TEXT("EFF_JUDGMENT_DRAW") ? EHeroKillCardZone::Hand : EHeroKillCardZone::DrawPile);
		TestEqual(TEXT("命中弃置只在对应效果生效时注销防具"), Location(Battle, 2).Zone,
			bDiscardOnHit ? EHeroKillCardZone::DiscardPile : EHeroKillCardZone::Equipment);
		TestEqual(TEXT("防具离区后技能来源同步注销"), FindInstId(Battle, 1, ArmorSkill) == 0, bDiscardOnHit);
	}

	// 武器作为自身转化技能的底牌，离区后先注销旧实例，再继续完成虚拟杀。
	{
		auto Req = MakeRequest(*Loaded.Snapshot, {Weapon, Dodge, Peach, Strike, Peach, Strike, Peach, Strike});
		auto& Skill = Req.SkillsById.Add(WeaponSkill);
		SetEquipSkill(Skill, WeaponSkill, EHeroKillSkillTriggerMode::Active, TEXT(""), TEXT("Other"), TEXT("EFF_VIRTUAL_CARD_CONVERT"));
		Skill.Cost.CardCount = 1;
		Skill.Effects[0].Params.Add(TEXT("VirtualCardId"), FHeroKillEffectParamValue::MakeString(Strike));
		Skill.Effects[0].Params.Add(TEXT("AllowedSourceZones"), FHeroKillEffectParamValue::MakeString(TEXT("Equipment")));
		Req.CardsById.FindChecked(Weapon).GrantedSkillId = WeaponSkill;
		FHeroKillBattle Battle;
		FString Error;
		TestTrue(TEXT("装备授予主动转化"), Battle.TryStart(Req, Error) && AdvanceToPlay(Battle, Error)
			&& FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, 1, {}, Error));
		const uint64 InstanceId = FindInstId(Battle, 0, WeaponSkill);
		if (!TestTrue(TEXT("消耗装备本身转化为虚拟杀"), Battle.TrySetActiveSkillIntent(0, InstanceId, {1}, 1, Error)
			&& Battle.TryCommitActiveSkillIntent(0, Error)))
		{
			AddError(Error);
			return false;
		}
		TestNull(TEXT("转化底牌离区后旧装备技能已注销"), Battle.GetSkillRegistry().Find(InstanceId));
		TestTrue(TEXT("转化出的杀可正常被闪"), SubmitSimpleResponse(Battle, TEXT("Defend"), Error, 2));
		TestEqual(TEXT("装备底牌按虚拟杀收尾弃置"), Location(Battle, 1), FHeroKillCardLocation::MakeDiscardPile());
	}
	return true;
}
