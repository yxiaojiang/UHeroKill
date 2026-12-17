// 版权与工程归属：HeroKill
// 职责：验证 Step 21 持续光环禁用与恢复不重影、转化技 0..N 底牌约束与结算、父子技能连锁与去重、三种同名冲突策略及互锁循环预算熔断。
// 依赖：HeroKillCore 对局、光环、转化、技能执行器、注册表与测试访问器。
// 生命周期边界：仅在 Editor 自动化测试中运行。

#include "Misc/AutomationTest.h"

#include "Battle/HeroKillBattle.h"
#include "Battle/HeroKillBattleTestAccessor.h"
#include "Cards/HeroKillCardAttributes.h"
#include "Effects/HeroKillCardPlayDispatcher.h"
#include "Effects/HeroKillEquipmentPlay.h"
#include "Skills/HeroKillSkillAuras.h"
#include "Skills/HeroKillSkillExecutor.h"
#include "HeroKillS21Fixture.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS21AuraDisableRestoreTest,
	"HeroKill.S21.Aura.DisableRemovesAndReenableRestoresOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHeroKillS21AuraDisableRestoreTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS21TestInternal;

	// 构造覆盖全部 4 类被动光环的技能：攻击范围+2、进攻距离-1、手牌上限+2、出杀次数+1、造成伤害+1；座位 1 配减伤-1。
	FHeroKillSkillDefinition Aura0;
	Aura0.SkillId = TEXT("SKILL_S21_AURA_ALL");
	Aura0.Name = TEXT("演武全光环");
	Aura0.SourceCategory = EHeroKillSkillDefSource::Innate;
	Aura0.TriggerMode = EHeroKillSkillTriggerMode::Passive;
	Aura0.TargetRule = TEXT("Self");
	{
		FHeroKillEffectSpec E1; E1.HandlerId = TEXT("EFF_AURA_ATTACK_RANGE"); E1.Params.Add(TEXT("AttackRangeDelta"), FHeroKillEffectParamValue::MakeInt(2));
		FHeroKillEffectSpec E2; E2.HandlerId = TEXT("EFF_AURA_DISTANCE_OFFSET"); E2.Params.Add(TEXT("OffensiveDelta"), FHeroKillEffectParamValue::MakeInt(-1));
		FHeroKillEffectSpec E3; E3.HandlerId = TEXT("EFF_AURA_HAND_LIMIT"); E3.Params.Add(TEXT("HandLimitDelta"), FHeroKillEffectParamValue::MakeInt(2));
		FHeroKillEffectSpec E4; E4.HandlerId = TEXT("EFF_AURA_STRIKE_LIMIT"); E4.Params.Add(TEXT("StrikeLimitDelta"), FHeroKillEffectParamValue::MakeInt(1));
		FHeroKillEffectSpec E5; E5.HandlerId = TEXT("EFF_AURA_DAMAGE_MOD"); E5.Params.Add(TEXT("DealDamageDelta"), FHeroKillEffectParamValue::MakeInt(1));
		Aura0.Effects = { E1, E2, E3, E4, E5 };
	}

	FHeroKillSkillDefinition Aura1;
	Aura1.SkillId = TEXT("SKILL_S21_AURA_DEF");
	Aura1.Name = TEXT("演武减伤光环");
	Aura1.SourceCategory = EHeroKillSkillDefSource::Innate;
	Aura1.TriggerMode = EHeroKillSkillTriggerMode::Passive;
	Aura1.TargetRule = TEXT("Self");
	{
		FHeroKillEffectSpec E1; E1.HandlerId = TEXT("EFF_AURA_DAMAGE_MOD"); E1.Params.Add(TEXT("TakeDamageDelta"), FHeroKillEffectParamValue::MakeInt(-1));
		FHeroKillEffectSpec E2; E2.HandlerId = TEXT("EFF_AURA_DISTANCE_OFFSET"); E2.Params.Add(TEXT("DefensiveDelta"), FHeroKillEffectParamValue::MakeInt(1));
		Aura1.Effects = { E1, E2 };
	}

	TMap<FString, FHeroKillSkillDefinition> Skills;
	Skills.Add(Aura0.SkillId, Aura0);
	Skills.Add(Aura1.SkillId, Aura1);

	FHeroKillBattle Battle;
	FString Error;
	TestTrue(TEXT("开局应成功"), Battle.TryStart(MakeBaseRequest(2101ULL, 2101ULL, { Aura0.SkillId }, { Aura1.SkillId }, Skills), Error));
	TestTrue(TEXT("推进至出牌阶段"), AdvanceToPlay(Battle, Error));

	const uint64 Aura0Id = FindInstId(Battle, 0, Aura0.SkillId);
	const uint64 Aura1Id = FindInstId(Battle, 1, Aura1.SkillId);

	// 1. 启用态实时汇总验证。
	{
		const FHeroKillDistanceInput Dist = FHeroKillEquipmentPlay::GetDistance(Battle, 0, 1);
		TestEqual(TEXT("攻击范围 = 1 + 2 = 3"), Dist.AttackRange, 3);
		TestEqual(TEXT("进攻距离修正 = -1"), Dist.OffensiveModifier, -1);
		TestEqual(TEXT("防御距离修正 = +1"), Dist.DefensiveModifier, 1);
		TestEqual(TEXT("出杀次数上限 = 1 + 1 = 2"), FHeroKillSkillAuras::ResolveEffectiveStrikeLimit(Battle, 0, 1), 2);
		TestEqual(TEXT("手牌上限增量 = +2"), FHeroKillSkillAuras::DeriveSeatAura(Battle, 0).HandLimitDelta, 2);
	}

	// 2. 禁用座位 0 与座位 1 光环：所有修正即时归零。
	FHeroKillSkillRegistry& Reg = FHeroKillBattleTestAccessor::GetSkillRegistryMutableForTest(Battle);
	TestTrue(TEXT("禁用座位 0 光环"), Reg.TryDisable(Aura0Id, Error));
	TestTrue(TEXT("禁用座位 1 光环"), Reg.TryDisable(Aura1Id, Error));
	{
		const FHeroKillDistanceInput Dist = FHeroKillEquipmentPlay::GetDistance(Battle, 0, 1);
		TestEqual(TEXT("禁用后攻击范围回归 1"), Dist.AttackRange, 1);
		TestEqual(TEXT("禁用后进攻距离修正回归 0"), Dist.OffensiveModifier, 0);
		TestEqual(TEXT("禁用后防御距离修正回归 0"), Dist.DefensiveModifier, 0);
		TestEqual(TEXT("禁用后出杀次数回归 1"), FHeroKillSkillAuras::ResolveEffectiveStrikeLimit(Battle, 0, 1), 1);
		TestEqual(TEXT("禁用后手牌上限增量回归 0"), FHeroKillSkillAuras::DeriveSeatAura(Battle, 0).HandLimitDelta, 0);
	}

	// 3. 连续两次恢复启用座位 0 光环：绝不重复叠加。
	TestTrue(TEXT("第一次恢复座位 0 光环"), Reg.TryEnable(Aura0Id, Error));
	TestTrue(TEXT("第二次恢复座位 0 光环（幂等）"), Reg.TryEnable(Aura0Id, Error));
	{
		const FHeroKillDistanceInput Dist = FHeroKillEquipmentPlay::GetDistance(Battle, 0, 1);
		TestEqual(TEXT("恢复后攻击范围恰为 3，不重影"), Dist.AttackRange, 3);
		TestEqual(TEXT("恢复后进攻距离修正恰为 -1"), Dist.OffensiveModifier, -1);
		TestEqual(TEXT("恢复后出杀次数恰为 2"), FHeroKillSkillAuras::ResolveEffectiveStrikeLimit(Battle, 0, 1), 2);
	}

	// 4. 实战检验出杀次数 +1 与增伤 +1：座位 0 连续出两张杀，座位 1 放弃防御，每张杀实际扣 2 点血（1+1=2）。
	TArray<int32> Strikes;
	for (const int32 Cid : Battle.GetZones().GetHandCards(0))
	{
		if (Battle.GetZones().FindEntityCard(Cid)->CardId == TEXT("CARD_STRIKE"))
		{
			Strikes.Add(Cid);
		}
	}
	TestTrue(TEXT("座位 0 至少有 2 张杀"), Strikes.Num() >= 2);
	if (Strikes.Num() >= 2)
	{
		TestTrue(TEXT("第 1 张杀应成功"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, Strikes[0], { 1 }, Error));
		TestTrue(TEXT("第 1 张杀放弃防御"), SubmitSimpleResponse(Battle, TEXT("Pass"), Error));
		TestEqual(TEXT("增伤光环生效：座位 1 体力 4 -> 2"), Battle.FindPlayer(1)->CurrentHp, 2);

		// 禁用后不能出第 2 张杀；恢复后可以出第 2 张杀。
		TestTrue(TEXT("再次禁用光环"), Reg.TryDisable(Aura0Id, Error));
		TestFalse(TEXT("禁用后出杀上限回归 1，第 2 张杀应被拒"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, Strikes[1], { 1 }, Error));
		TestTrue(TEXT("重新恢复光环"), Reg.TryEnable(Aura0Id, Error));
		TestTrue(TEXT("重新恢复后可出第 2 张杀"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, Strikes[1], { 1 }, Error));
		// 重新启用座位 1 减伤光环 -1，与座位 0 增伤 +1 抵消 -> 本次伤害回归 1 点（2 -> 1）。
		TestTrue(TEXT("恢复座位 1 减伤光环"), Reg.TryEnable(Aura1Id, Error));
		TestTrue(TEXT("第 2 张杀放弃防御"), SubmitSimpleResponse(Battle, TEXT("Pass"), Error));
		TestEqual(TEXT("攻+1 与 防-1 实时抵消，座位 1 体力 2 -> 1"), Battle.FindPlayer(1)->CurrentHp, 1);
	}

	// 5. 实战检验手牌上限 +2：此时座位 0 体力 4 + 光环 2 = 上限 6，手牌 4 张无需弃牌直接过弃牌阶段。
	TestTrue(TEXT("结束出牌阶段"), Battle.TryEndPlay(0, Error));
	TestTrue(TEXT("手牌上限含光环，未超限直接进入结束阶段"), Battle.TryAdvancePhase(Error));
	TestEqual(TEXT("已进入结束阶段"), Battle.GetPhase(), EHeroKillTurnPhase::End);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS21VirtualConvertTest,
	"HeroKill.S21.VirtualConvert.ZeroOneMultiBaseAndIllegalRejected",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHeroKillS21VirtualConvertTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS21TestInternal;

	// 技能 A：1 张红桃基础牌转化杀（测花色/颜色/类型/区域严格校验与 1 底牌转化）。
	FHeroKillSkillDefinition ConvOne;
	ConvOne.SkillId = TEXT("SKILL_S21_CONV_1");
	ConvOne.Name = TEXT("演武红桃化杀");
	ConvOne.SourceCategory = EHeroKillSkillDefSource::Innate;
	ConvOne.TriggerMode = EHeroKillSkillTriggerMode::Active;
	ConvOne.TargetRule = TEXT("Other");
	ConvOne.Cost.CardCount = 1;
	ConvOne.Cost.bHasRequiredColor = true;
	ConvOne.Cost.RequiredColor = EHeroKillCardColor::Red;
	ConvOne.CostCardCount = 1;
	{
		FHeroKillEffectSpec E;
		E.HandlerId = TEXT("EFF_VIRTUAL_CARD_CONVERT");
		E.Params.Add(TEXT("VirtualCardId"), FHeroKillEffectParamValue::MakeString(TEXT("CARD_STRIKE")));
		E.Params.Add(TEXT("RequiredSuit"), FHeroKillEffectParamValue::MakeString(TEXT("Heart")));
		E.Params.Add(TEXT("RequiredCategory"), FHeroKillEffectParamValue::MakeString(TEXT("Basic")));
		ConvOne.Effects.Add(E);
	}

	// 技能 B：0 底牌虚拟摸牌锦囊（0 底牌零实体移牌）。
	FHeroKillSkillDefinition ConvZero;
	ConvZero.SkillId = TEXT("SKILL_S21_CONV_0");
	ConvZero.Name = TEXT("演武虚空取牌");
	ConvZero.SourceCategory = EHeroKillSkillDefSource::Innate;
	ConvZero.TriggerMode = EHeroKillSkillTriggerMode::Active;
	ConvZero.TargetRule = TEXT("Self");
	ConvZero.Cost.CardCount = 0;
	{
		FHeroKillEffectSpec E;
		E.HandlerId = TEXT("EFF_VIRTUAL_CARD_CONVERT");
		E.Params.Add(TEXT("VirtualCardId"), FHeroKillEffectParamValue::MakeString(TEXT("CARD_DRAW")));
		ConvZero.Effects.Add(E);
	}

	// 技能 C：2 底牌转化杀（允许手牌+装备区，测多底牌派生与双底牌收尾入弃牌堆）。
	FHeroKillSkillDefinition ConvTwo;
	ConvTwo.SkillId = TEXT("SKILL_S21_CONV_2");
	ConvTwo.Name = TEXT("演武双牌化杀");
	ConvTwo.SourceCategory = EHeroKillSkillDefSource::Innate;
	ConvTwo.TriggerMode = EHeroKillSkillTriggerMode::Active;
	ConvTwo.TargetRule = TEXT("Other");
	ConvTwo.Cost.CardCount = 2;
	ConvTwo.CostCardCount = 2;
	{
		FHeroKillEffectSpec E;
		E.HandlerId = TEXT("EFF_VIRTUAL_CARD_CONVERT");
		E.Params.Add(TEXT("VirtualCardId"), FHeroKillEffectParamValue::MakeString(TEXT("CARD_STRIKE")));
		E.Params.Add(TEXT("AllowedSourceZones"), FHeroKillEffectParamValue::MakeString(TEXT("Hand,Equipment")));
		ConvTwo.Effects.Add(E);
	}

	TMap<FString, FHeroKillSkillDefinition> Skills;
	Skills.Add(ConvOne.SkillId, ConvOne);
	Skills.Add(ConvZero.SkillId, ConvZero);
	Skills.Add(ConvTwo.SkillId, ConvTwo);

	FHeroKillBattle Battle;
	FString Error;
	TestTrue(TEXT("开局应成功"), Battle.TryStart(MakeBaseRequest(2102ULL, 2102ULL, { ConvOne.SkillId, ConvZero.SkillId, ConvTwo.SkillId }, {}, Skills), Error));
	TestTrue(TEXT("推进至出牌阶段"), AdvanceToPlay(Battle, Error));

	const uint64 Conv1Id = FindInstId(Battle, 0, ConvOne.SkillId);
	const uint64 Conv0Id = FindInstId(Battle, 0, ConvZero.SkillId);
	const uint64 Conv2Id = FindInstId(Battle, 0, ConvTwo.SkillId);

	// 找手牌中的红桃杀、方块桃、黑桃杀、梅花武器。
	int32 HeartStrike = 0, DiamondPeach = 0, SpadeStrike = 0, ClubWeapon = 0;
	for (const int32 Cid : Battle.GetZones().GetHandCards(0))
	{
		const FHeroKillEntityCard* C = Battle.GetZones().FindEntityCard(Cid);
		if (C->Suit == EHeroKillCardSuit::Heart && C->CardId == TEXT("CARD_STRIKE") && HeartStrike == 0) HeartStrike = Cid;
		else if (C->Suit == EHeroKillCardSuit::Diamond && C->CardId == TEXT("CARD_PEACH") && DiamondPeach == 0) DiamondPeach = Cid;
		else if (C->Suit == EHeroKillCardSuit::Spade && C->CardId == TEXT("CARD_STRIKE") && SpadeStrike == 0) SpadeStrike = Cid;
		else if (C->CardId == TEXT("CARD_WEAPON") && ClubWeapon == 0) ClubWeapon = Cid;
	}
	if (!TestTrue(TEXT("座位 0 手牌应齐备红桃杀/方块桃/黑桃杀/梅花武器"),
		HeartStrike > 0 && DiamondPeach > 0 && SpadeStrike > 0 && ClubWeapon > 0))
	{
		return false;
	}

	// 1. 非法底牌组合必须直接拒绝且零变更。
	const TArray<int32> HandSnapshot = Battle.GetZones().GetHandCards(0);
	TestFalse(TEXT("黑桃牌违反 RequiredColor=Red 拒绝"), Battle.TrySetActiveSkillIntent(0, Conv1Id, { SpadeStrike }, 1, Error));
	TestFalse(TEXT("方块牌违反 RequiredSuit=Heart 拒绝"), Battle.TrySetActiveSkillIntent(0, Conv1Id, { DiamondPeach }, 1, Error));
	TestFalse(TEXT("装备牌违反 RequiredCategory=Basic 拒绝"), Battle.TrySetActiveSkillIntent(0, Conv1Id, { ClubWeapon }, 1, Error));
	TestFalse(TEXT("空底牌违反 CardCount=1 拒绝"), Battle.TrySetActiveSkillIntent(0, Conv1Id, {}, 1, Error));
	TestFalse(TEXT("重复底牌拒绝"), Battle.TrySetActiveSkillIntent(0, Conv2Id, { HeartStrike, HeartStrike }, 1, Error));
	TestEqual(TEXT("全部非法拒绝后手牌零变更"), Battle.GetZones().GetHandCards(0), HandSnapshot);

	// 2. 0 底牌转化：无物理移牌，派生无花色/无色/无点数，正常摸 1 张牌。
	const int32 HandBeforeZero = Battle.GetZones().GetHandCards(0).Num();
	const int32 DiscardBeforeZero = Battle.GetZones().GetDiscardPile().Num();
	TestTrue(TEXT("设置 0 底牌转化意图"), Battle.TrySetActiveSkillIntent(0, Conv0Id, {}, 0, Error));
	TestTrue(TEXT("提交 0 底牌转化"), Battle.TryCommitActiveSkillIntent(0, Error));
	const FHeroKillVirtualCard* V0 = Battle.GetLastConvertedVirtualCard();
	if (TestNotNull(TEXT("记录了 0 底牌虚拟牌"), V0))
	{
		TestFalse(TEXT("0 底牌不需要物理移牌"), V0->RequiresPhysicalMove());
		TestEqual(TEXT("0 底牌无花色"), V0->GetDerivedSuit(), EHeroKillCardSuit::None);
		TestEqual(TEXT("0 底牌无颜色"), V0->GetDerivedColor(), EHeroKillCardColor::None);
		TestTrue(TEXT("0 底牌无点数"), V0->GetDerivedRank().IsNoRank());
	}
	TestEqual(TEXT("0 底牌转化摸 1 张牌"), Battle.GetZones().GetHandCards(0).Num(), HandBeforeZero + 1);
	TestEqual(TEXT("0 底牌转化弃牌堆不增"), Battle.GetZones().GetDiscardPile().Num(), DiscardBeforeZero);

	// 3. 1 底牌转化杀：红桃基础牌锁入结算区，派生红桃/红/原点数，对方放弃防御后扣血且底牌入弃牌堆。
	TestTrue(TEXT("设置 1 底牌转化意图"), Battle.TrySetActiveSkillIntent(0, Conv1Id, { HeartStrike }, 1, Error));
	TestTrue(TEXT("提交 1 底牌转化杀"), Battle.TryCommitActiveSkillIntent(0, Error));
	const FHeroKillVirtualCard* V1 = Battle.GetLastConvertedVirtualCard();
	if (TestNotNull(TEXT("记录了 1 底牌虚拟牌"), V1))
	{
		TestTrue(TEXT("1 底牌需要物理移牌"), V1->RequiresPhysicalMove());
		TestEqual(TEXT("1 底牌继承红桃花色"), V1->GetDerivedSuit(), EHeroKillCardSuit::Heart);
		TestEqual(TEXT("1 底牌继承红色"), V1->GetDerivedColor(), EHeroKillCardColor::Red);
	}
	TestEqual(TEXT("底牌已锁入结算区"), Battle.GetZones().FindEntityCard(HeartStrike)->Location.Zone, EHeroKillCardZone::Settlement);
	TestTrue(TEXT("座位 1 放弃防御"), SubmitSimpleResponse(Battle, TEXT("Pass"), Error));
	TestEqual(TEXT("座位 1 扣 1 点血"), Battle.FindPlayer(1)->CurrentHp, 3);
	TestTrue(TEXT("结算完毕底牌入弃牌堆"), Battle.GetZones().GetDiscardPile().Contains(HeartStrike));
	TestEqual(TEXT("事件栈清空"), Battle.GetEventCount(), 0);

	// 4. 装备武器后推进到下轮自己回合，测 2 底牌（手牌 + 装备区）转化杀。
	TestTrue(TEXT("装上梅花武器"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, ClubWeapon, {}, Error));
	// 推进到座位 0 下一回合出牌阶段。
	TestTrue(TEXT("结束座位 0 出牌"), Battle.TryEndPlay(0, Error));
	// 座位 0 弃超限手牌（保留方块桃用于下回合 2 底牌转化）。
	const TArray<int32> S0Hand = Battle.GetZones().GetHandCards(0);
	if (S0Hand.Num() > 4)
	{
		TArray<int32> S0Excess;
		for (const int32 Cid : S0Hand)
		{
			if (Cid != DiamondPeach && S0Excess.Num() < S0Hand.Num() - 4)
			{
				S0Excess.Add(Cid);
			}
		}
		TestTrue(TEXT("座位 0 弃超限牌"), Battle.TryDiscardForTurn(0, S0Excess, Error));
	}
	else
	{
		TestTrue(TEXT("座位 0 过弃牌"), Battle.TryAdvancePhase(Error));
	}
	TestTrue(TEXT("座位 0 结束阶段"), Battle.TryAdvancePhase(Error));
	// 座位 1 整回合空过。
	TestTrue(TEXT("座位 1 推进到出牌"), AdvanceToPlay(Battle, Error));
	TestTrue(TEXT("座位 1 结束出牌"), Battle.TryEndPlay(1, Error));
	const TArray<int32> S1Hand = Battle.GetZones().GetHandCards(1);
	if (S1Hand.Num() > 3)
	{
		TArray<int32> Excess;
		for (int32 i = 0; i < S1Hand.Num() - 3; ++i) Excess.Add(S1Hand[i]);
		TestTrue(TEXT("座位 1 弃超限牌"), Battle.TryDiscardForTurn(1, Excess, Error));
	}
	else
	{
		TestTrue(TEXT("座位 1 过弃牌"), Battle.TryAdvancePhase(Error));
	}
	TestTrue(TEXT("座位 1 结束阶段"), Battle.TryAdvancePhase(Error));
	TestTrue(TEXT("座位 0 下一回合推进到出牌"), AdvanceToPlay(Battle, Error));

	// 2 底牌：1 张手牌方块桃 + 1 张装备区梅花武器（混色 -> 无花色/无色/无点数）。
	TestTrue(TEXT("设置 2 底牌（手牌+装备）转化杀意图"), Battle.TrySetActiveSkillIntent(0, Conv2Id, { DiamondPeach, ClubWeapon }, 1, Error));
	TestTrue(TEXT("提交 2 底牌转化杀"), Battle.TryCommitActiveSkillIntent(0, Error));
	const FHeroKillVirtualCard* V2 = Battle.GetLastConvertedVirtualCard();
	if (TestNotNull(TEXT("记录了 2 底牌虚拟牌"), V2))
	{
		TestEqual(TEXT("2 底牌混色无花色"), V2->GetDerivedSuit(), EHeroKillCardSuit::None);
		TestEqual(TEXT("2 底牌混色无颜色"), V2->GetDerivedColor(), EHeroKillCardColor::None);
		TestTrue(TEXT("2 底牌一律无点数"), V2->GetDerivedRank().IsNoRank());
	}
	TestTrue(TEXT("座位 1 放弃防御"), SubmitSimpleResponse(Battle, TEXT("Pass"), Error));
	TestEqual(TEXT("座位 1 再扣 1 点血"), Battle.FindPlayer(1)->CurrentHp, 2);
	TestTrue(TEXT("底牌 1 入弃牌堆"), Battle.GetZones().GetDiscardPile().Contains(DiamondPeach));
	TestTrue(TEXT("底牌 2（原装备）入弃牌堆"), Battle.GetZones().GetDiscardPile().Contains(ClubWeapon));
	TestEqual(TEXT("事件栈清空"), Battle.GetEventCount(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS21ParentChildChainAndDedupTest,
	"HeroKill.S21.Chain.ParentChildResumeAndDedupNoReentry",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHeroKillS21ParentChildChainAndDedupTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS21TestInternal;

	// 1. 父子异步连锁：父队列含 P1(优先级10，触发子时点 OnChild) 和 P2(优先级5，摸1张)；子时点 C1 为可选技(摸1张)。
	FHeroKillSkillDefinition P1;
	P1.SkillId = TEXT("SKILL_S21_PARENT_1");
	P1.Name = TEXT("演武父技一");
	P1.SourceCategory = EHeroKillSkillDefSource::Innate;
	P1.TriggerMode = EHeroKillSkillTriggerMode::MandatoryTrigger;
	P1.ListenTiming = TEXT("OnParentChain");
	P1.TargetRule = TEXT("Self");
	P1.Priority = 10;
	{
		FHeroKillEffectSpec E;
		E.HandlerId = TEXT("EFF_TRIGGER_TIMING");
		E.Params.Add(TEXT("ChildTiming"), FHeroKillEffectParamValue::MakeString(TEXT("OnChildChain")));
		P1.Effects.Add(E);
	}

	FHeroKillSkillDefinition P2;
	P2.SkillId = TEXT("SKILL_S21_PARENT_2");
	P2.Name = TEXT("演武父技二");
	P2.SourceCategory = EHeroKillSkillDefSource::Innate;
	P2.TriggerMode = EHeroKillSkillTriggerMode::MandatoryTrigger;
	P2.ListenTiming = TEXT("OnParentChain");
	P2.TargetRule = TEXT("Self");
	P2.Priority = 5;
	{
		FHeroKillEffectSpec E;
		E.HandlerId = TEXT("EFF_DRAW_CARDS");
		E.Params.Add(TEXT("DrawCount"), FHeroKillEffectParamValue::MakeInt(1));
		P2.Effects.Add(E);
	}

	FHeroKillSkillDefinition C1;
	C1.SkillId = TEXT("SKILL_S21_CHILD_OPT");
	C1.Name = TEXT("演武子可选技");
	C1.SourceCategory = EHeroKillSkillDefSource::Innate;
	C1.TriggerMode = EHeroKillSkillTriggerMode::OptionalTrigger;
	C1.ListenTiming = TEXT("OnChildChain");
	C1.TargetRule = TEXT("Self");
	C1.bAskBeforeRoll = true;
	{
		FHeroKillEffectSpec E;
		E.HandlerId = TEXT("EFF_DRAW_CARDS");
		E.Params.Add(TEXT("DrawCount"), FHeroKillEffectParamValue::MakeInt(1));
		C1.Effects.Add(E);
	}

	// 2. 同事件去重验证：D1 触发同 EventId 的 OnDedupTest（自己监听 OnDedupTest），第二次必须按四元组去重跳过。
	FHeroKillSkillDefinition D1;
	D1.SkillId = TEXT("SKILL_S21_DEDUP_SELF");
	D1.Name = TEXT("演武同事件去重技");
	D1.SourceCategory = EHeroKillSkillDefSource::Innate;
	D1.TriggerMode = EHeroKillSkillTriggerMode::MandatoryTrigger;
	D1.ListenTiming = TEXT("OnDedupTest");
	D1.TargetRule = TEXT("Self");
	{
		FHeroKillEffectSpec E1;
		E1.HandlerId = TEXT("EFF_DRAW_CARDS");
		E1.Params.Add(TEXT("DrawCount"), FHeroKillEffectParamValue::MakeInt(1));
		FHeroKillEffectSpec E2;
		E2.HandlerId = TEXT("EFF_TRIGGER_TIMING");
		E2.Params.Add(TEXT("ChildTiming"), FHeroKillEffectParamValue::MakeString(TEXT("OnDedupTest")));
		E2.Params.Add(TEXT("SameEventDedupTest"), FHeroKillEffectParamValue::MakeBool(true));
		D1.Effects = { E1, E2 };
	}

	// 3. 禁止重入策略验证：R1（ReentryPolicy=Deny）监听 OnReentryTest 并派发新子事件 OnReentryTest，嵌套自身必须被拦截。
	FHeroKillSkillDefinition R1;
	R1.SkillId = TEXT("SKILL_S21_NO_REENTRY");
	R1.Name = TEXT("演武禁重入技");
	R1.SourceCategory = EHeroKillSkillDefSource::Innate;
	R1.TriggerMode = EHeroKillSkillTriggerMode::MandatoryTrigger;
	R1.ListenTiming = TEXT("OnReentryTest");
	R1.TargetRule = TEXT("Self");
	R1.ReentryPolicy = EHeroKillSkillReentryPolicy::Deny;
	{
		FHeroKillEffectSpec E1;
		E1.HandlerId = TEXT("EFF_DRAW_CARDS");
		E1.Params.Add(TEXT("DrawCount"), FHeroKillEffectParamValue::MakeInt(1));
		FHeroKillEffectSpec E2;
		E2.HandlerId = TEXT("EFF_TRIGGER_TIMING");
		E2.Params.Add(TEXT("ChildTiming"), FHeroKillEffectParamValue::MakeString(TEXT("OnReentryTest")));
		R1.Effects = { E1, E2 };
	}

	TMap<FString, FHeroKillSkillDefinition> Skills;
	Skills.Add(P1.SkillId, P1);
	Skills.Add(P2.SkillId, P2);
	Skills.Add(C1.SkillId, C1);
	Skills.Add(D1.SkillId, D1);
	Skills.Add(R1.SkillId, R1);

	FHeroKillBattle Battle;
	FString Error;
	TestTrue(TEXT("开局应成功"), Battle.TryStart(
		MakeBaseRequest(2103ULL, 2103ULL, { P1.SkillId, P2.SkillId, C1.SkillId, D1.SkillId, R1.SkillId }, {}, Skills), Error));
	TestTrue(TEXT("推进至出牌阶段"), AdvanceToPlay(Battle, Error));

	// 验证 A：父子异步连锁恢复父下一游标。
	const int32 HandBeforeA = Battle.GetZones().GetHandCards(0).Num();
	TestTrue(TEXT("触发父时点应挂起子可选技"), FHeroKillSkillExecutor::TryTriggerTiming(Battle, TEXT("OnParentChain"), true, 0, {}, Error));
	const FHeroKillDecisionRequest* ChildReq = Battle.GetOpenRequest();
	if (TestNotNull(TEXT("子可选技打开 SkillConfirm"), ChildReq))
	{
		TestEqual(TEXT("挂起请求属于子技能 C1"), ChildReq->SkillDefId, C1.SkillId);
		TestTrue(TEXT("确认发动子技能 C1"), SubmitSimpleResponse(Battle, TEXT("Activate"), Error));
	}
	TestNull(TEXT("连锁全部收尾无挂起请求"), Battle.GetOpenRequest());
	TestEqual(TEXT("事件栈清空"), Battle.GetEventCount(), 0);
	TestEqual(TEXT("C1 摸 1 张 + 恢复父游标 P2 摸 1 张 = 共摸 2 张"), Battle.GetZones().GetHandCards(0).Num(), HandBeforeA + 2);

	// 验证 B：同事件四元组去重。
	const int32 HandBeforeB = Battle.GetZones().GetHandCards(0).Num();
	const int32 LogBeforeB = Battle.GetSkillExecutionLog().Num();
	TestTrue(TEXT("触发同事件去重测试"), FHeroKillSkillExecutor::TryTriggerTiming(Battle, TEXT("OnDedupTest"), true, 0, {}, Error));
	TestEqual(TEXT("同事件只执行一次摸 1 张"), Battle.GetZones().GetHandCards(0).Num(), HandBeforeB + 1);
	bool bFoundDedupSkip = false;
	for (int32 i = LogBeforeB; i < Battle.GetSkillExecutionLog().Num(); ++i)
	{
		if (Battle.GetSkillExecutionLog()[i].bSkipped && Battle.GetSkillExecutionLog()[i].SkipReason.Contains(TEXT("去重")))
		{
			bFoundDedupSkip = true;
		}
	}
	TestTrue(TEXT("执行日志记录了四元组去重跳过"), bFoundDedupSkip);

	// 验证 C：ReentryPolicy::Deny 拦截嵌套自身重入。
	const int32 HandBeforeC = Battle.GetZones().GetHandCards(0).Num();
	const int32 LogBeforeC = Battle.GetSkillExecutionLog().Num();
	TestTrue(TEXT("触发禁重入测试"), FHeroKillSkillExecutor::TryTriggerTiming(Battle, TEXT("OnReentryTest"), true, 0, {}, Error));
	TestEqual(TEXT("禁重入只摸 1 张，不递归"), Battle.GetZones().GetHandCards(0).Num(), HandBeforeC + 1);
	bool bFoundReentrySkip = false;
	for (int32 i = LogBeforeC; i < Battle.GetSkillExecutionLog().Num(); ++i)
	{
		if (Battle.GetSkillExecutionLog()[i].bSkipped && Battle.GetSkillExecutionLog()[i].SkipReason.Contains(TEXT("禁止重入")))
		{
			bFoundReentrySkip = true;
		}
	}
	TestTrue(TEXT("执行日志记录了禁止重入跳过"), bFoundReentrySkip);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS21SameNameConflictPoliciesTest,
	"HeroKill.S21.SameNameConflict.RejectMergeAndIndependent",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHeroKillS21SameNameConflictPoliciesTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS21TestInternal;

	FHeroKillSkillDefinition RejectDef;
	RejectDef.SkillId = TEXT("SKILL_S21_CONFLICT_REJECT");
	RejectDef.Name = TEXT("演武拒绝同名");
	RejectDef.TriggerMode = EHeroKillSkillTriggerMode::MandatoryTrigger;
	RejectDef.ListenTiming = TEXT("OnRejectTest");
	RejectDef.TargetRule = TEXT("Self");
	RejectDef.SameNamePolicy = EHeroKillSameNameConflictPolicy::Reject;
	{ FHeroKillEffectSpec E; E.HandlerId = TEXT("EFF_DRAW_CARDS"); E.Params.Add(TEXT("DrawCount"), FHeroKillEffectParamValue::MakeInt(1)); RejectDef.Effects.Add(E); }

	FHeroKillSkillDefinition MergeDef;
	MergeDef.SkillId = TEXT("SKILL_S21_CONFLICT_MERGE");
	MergeDef.Name = TEXT("演武合并同名");
	MergeDef.TriggerMode = EHeroKillSkillTriggerMode::MandatoryTrigger;
	MergeDef.ListenTiming = TEXT("OnMergeTest");
	MergeDef.TargetRule = TEXT("Self");
	MergeDef.BaseProbBp = 3000;
	MergeDef.LimitPerTurn = 2;
	MergeDef.SameNamePolicy = EHeroKillSameNameConflictPolicy::Merge;
	{ FHeroKillEffectSpec E; E.HandlerId = TEXT("EFF_DRAW_CARDS"); E.Params.Add(TEXT("DrawCount"), FHeroKillEffectParamValue::MakeInt(1)); MergeDef.Effects.Add(E); }

	FHeroKillSkillDefinition IndepDef;
	IndepDef.SkillId = TEXT("SKILL_S21_CONFLICT_INDEP");
	IndepDef.Name = TEXT("演武独立同名");
	IndepDef.TriggerMode = EHeroKillSkillTriggerMode::MandatoryTrigger;
	IndepDef.ListenTiming = TEXT("OnIndepTest");
	IndepDef.TargetRule = TEXT("Self");
	IndepDef.BaseProbBp = 10000;
	IndepDef.SameNamePolicy = EHeroKillSameNameConflictPolicy::Independent;
	{ FHeroKillEffectSpec E; E.HandlerId = TEXT("EFF_DRAW_CARDS"); E.Params.Add(TEXT("DrawCount"), FHeroKillEffectParamValue::MakeInt(1)); IndepDef.Effects.Add(E); }

	TMap<FString, FHeroKillSkillDefinition> Skills;
	Skills.Add(RejectDef.SkillId, RejectDef);
	Skills.Add(MergeDef.SkillId, MergeDef);
	Skills.Add(IndepDef.SkillId, IndepDef);

	FHeroKillBattle Battle;
	FString Error;
	TestTrue(TEXT("开局应成功"), Battle.TryStart(
		MakeBaseRequest(2104ULL, 2104ULL, { RejectDef.SkillId, MergeDef.SkillId, IndepDef.SkillId }, {}, Skills), Error));
	TestTrue(TEXT("推进至出牌阶段"), AdvanceToPlay(Battle, Error));

	FHeroKillSkillRegistry& Reg = FHeroKillBattleTestAccessor::GetSkillRegistryMutableForTest(Battle);

	// 本夹具验证跨来源策略，使用真实在位的状态锚点；主印槽位锚点由 Step 24 专门验证。
	const FString StatusId = TEXT("STATUS_S21_SAME_NAME");
	FHeroKillBattleTestAccessor::FindPlayerMutable(Battle, 0)->OngoingStatuses.Add({StatusId});
	// 1. Reject 策略：已存在自带实例时，再从状态装配同名技能必须拒绝。
	{
		const int32 NumBefore = Reg.Num();
		FHeroKillSkillInstance OutInst;
		uint64 ContribId = 0ULL;
		TestFalse(TEXT("Reject 策略拒绝同名二次装配"), Reg.TryRegisterWithPolicy(0, EHeroKillSkillInstanceSource::Temporary, RejectDef, 0, StatusId, 0, OutInst, ContribId, Error));
		TestEqual(TEXT("拒绝后实例数不变"), Reg.Num(), NumBefore);
	}

	// 2. Merge 策略：追加第二个贡献者（+2000bp），共享同一实例号、一次判定与一份限次；移除第二个贡献者后仅重算余项。
	{
		const uint64 MergeInstId = FindInstId(Battle, 0, MergeDef.SkillId);
		FHeroKillSkillInstance MergedInst;
		uint64 Contrib2Id = 0ULL;
		TestTrue(TEXT("Merge 策略合并第二个贡献者（+2000bp）"),
			Reg.TryRegisterWithPolicy(0, EHeroKillSkillInstanceSource::Temporary, MergeDef, 0, StatusId, 2000, MergedInst, Contrib2Id, Error));
		TestEqual(TEXT("合并共享同一 StableInstanceId"), MergedInst.StableInstanceId, MergeInstId);

		FHeroKillBattleTestAccessor::SetNextSkillRollOverrideForTest(Battle, EHeroKillPermyriadForce::Success);
		const int32 HandBefore = Battle.GetZones().GetHandCards(0).Num();
		TestTrue(TEXT("触发合并技能（两贡献者在位）"), FHeroKillSkillExecutor::TryTriggerTiming(Battle, TEXT("OnMergeTest"), true, 0, {}, Error));
		TestEqual(TEXT("合并技能共享一次判定只摸 1 张"), Battle.GetZones().GetHandCards(0).Num(), HandBefore + 1);
		TestEqual(TEXT("合并技能共享一份计次 = 1"), Battle.GetSkillRegistry().Find(MergeInstId)->UsedThisTurn, 1);
		TestEqual(TEXT("两贡献者在位时合并阈值为 3000 + 2000 = 5000"), Battle.GetSkillExecutionLog().Last().FinalThreshold, 5000);

		// 移除第二个贡献者，保留第一个 Innate 贡献者：重算余项阈值为 3000，且保留已用次数 1。
		TestTrue(TEXT("移除合并技能的第二个贡献者"), Reg.TryRemoveContributor(MergeInstId, Contrib2Id, Error));
		FHeroKillBattleTestAccessor::SetNextSkillRollOverrideForTest(Battle, EHeroKillPermyriadForce::Success);
		TestTrue(TEXT("移除单个贡献者后再次触发合并技能"), FHeroKillSkillExecutor::TryTriggerTiming(Battle, TEXT("OnMergeTest"), true, 0, {}, Error));
		TestEqual(TEXT("移除 +2000 贡献者后仅按余项重算为 3000"), Battle.GetSkillExecutionLog().Last().FinalThreshold, 3000);
		TestEqual(TEXT("保留历史计次并累加至 2"), Battle.GetSkillRegistry().Find(MergeInstId)->UsedThisTurn, 2);
	}

	// 3. Independent 策略：从状态再登记一份同名技能，各自独立计数与触发。
	{
		const uint64 Indep1Id = FindInstId(Battle, 0, IndepDef.SkillId);
		FHeroKillSkillInstance Indep2;
		uint64 ContribId = 0ULL;
		TestTrue(TEXT("Independent 策略注册第二份独立实例"),
			Reg.TryRegisterWithPolicy(0, EHeroKillSkillInstanceSource::Temporary, IndepDef, 0, StatusId, 0, Indep2, ContribId, Error));
		TestNotEqual(TEXT("独立实例拥有不同 StableInstanceId"), Indep2.StableInstanceId, Indep1Id);

		const int32 HandBefore = Battle.GetZones().GetHandCards(0).Num();
		TestTrue(TEXT("触发独立同名技能"), FHeroKillSkillExecutor::TryTriggerTiming(Battle, TEXT("OnIndepTest"), true, 0, {}, Error));
		TestEqual(TEXT("两份独立实例各自触发一次共摸 2 张"), Battle.GetZones().GetHandCards(0).Num(), HandBefore + 2);
		TestEqual(TEXT("实例 1 独立计次 = 1"), Battle.GetSkillRegistry().Find(Indep1Id)->UsedThisTurn, 1);
		TestEqual(TEXT("实例 2 独立计次 = 1"), Battle.GetSkillRegistry().Find(Indep2.StableInstanceId)->UsedThisTurn, 1);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS21MutualRecursionBudgetCircuitBreakerTest,
	"HeroKill.S21.Budget.MutualRecursionHaltsWithFullDiagnostic",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHeroKillS21MutualRecursionBudgetCircuitBreakerTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS21TestInternal;

	// 人造互锁死循环：LoopA 监听 OnLoopA 触发 OnLoopB，LoopB 监听 OnLoopB 触发 OnLoopA。
	FHeroKillSkillDefinition LoopA;
	LoopA.SkillId = TEXT("SKILL_S21_LOOP_A");
	LoopA.Name = TEXT("演武互锁甲");
	LoopA.TriggerMode = EHeroKillSkillTriggerMode::MandatoryTrigger;
	LoopA.ListenTiming = TEXT("OnLoopA");
	LoopA.TargetRule = TEXT("Self");
	{
		FHeroKillEffectSpec E;
		E.HandlerId = TEXT("EFF_TRIGGER_TIMING");
		E.Params.Add(TEXT("ChildTiming"), FHeroKillEffectParamValue::MakeString(TEXT("OnLoopB")));
		LoopA.Effects.Add(E);
	}

	FHeroKillSkillDefinition LoopB;
	LoopB.SkillId = TEXT("SKILL_S21_LOOP_B");
	LoopB.Name = TEXT("演武互锁乙");
	LoopB.TriggerMode = EHeroKillSkillTriggerMode::MandatoryTrigger;
	LoopB.ListenTiming = TEXT("OnLoopB");
	LoopB.TargetRule = TEXT("Self");
	{
		FHeroKillEffectSpec E;
		E.HandlerId = TEXT("EFF_TRIGGER_TIMING");
		E.Params.Add(TEXT("ChildTiming"), FHeroKillEffectParamValue::MakeString(TEXT("OnLoopA")));
		LoopB.Effects.Add(E);
	}

	TMap<FString, FHeroKillSkillDefinition> Skills;
	Skills.Add(LoopA.SkillId, LoopA);
	Skills.Add(LoopB.SkillId, LoopB);

	const int32 Budget = 12;
	FHeroKillBattle Battle;
	FString Error;
	if (!TestTrue(TEXT("开局应成功"), Battle.TryStart(
		MakeBaseRequest(2105ULL, 210501ULL, { LoopA.SkillId, LoopB.SkillId }, {}, Skills, Budget), Error)))
	{
		AddInfo(Error);
		return false;
	}
	TestTrue(TEXT("推进至出牌阶段"), AdvanceToPlay(Battle, Error));

	// 触发互锁死循环：必须在预算上限 12 处安全熔断并导出完整复现诊断快照。
	TestFalse(TEXT("互锁循环在预算上限处熔断返回 false"),
		FHeroKillSkillExecutor::TryTriggerTiming(Battle, TEXT("OnLoopA"), true, 0, {}, Error));
	TestEqual(TEXT("结局标记为 BudgetExceeded 异常（绝不伪装平局）"), Battle.GetMatchOutcome(), EHeroKillMatchOutcome::BudgetExceeded);
	TestFalse(TEXT("预算熔断不得误标内部故障"), Battle.IsInternalFaulted());

	const FHeroKillBudgetDiagnostic& Diag = Battle.GetBudgetDiagnostic();
	TestTrue(TEXT("导出有效预算诊断快照"), Diag.bValid);
	TestEqual(TEXT("快照保留对局 ID"), Diag.BattleId, 2105ULL);
	TestEqual(TEXT("快照保留随机种子"), Diag.BattleSeed, 210501ULL);
	TestEqual(TEXT("快照事件链长度恰等于预算上限 12"), Diag.OperationEventChain.Num(), Budget);
	TestTrue(TEXT("快照包含完整技能触发事件链"), Diag.TriggerEventTrace.Num() >= 10);
	TestTrue(TEXT("快照包含玩家输入序列"), Diag.InputSequence.Num() > 0);
	TestEqual(TEXT("快照保留当前局面座位 0 体力"), Diag.Seat0Hp, Battle.FindPlayer(0)->CurrentHp);
	TestEqual(TEXT("快照保留当前局面座位 1 体力"), Diag.Seat1Hp, Battle.FindPlayer(1)->CurrentHp);
	TestEqual(TEXT("快照保留当前局面座位 0 手牌数"), Diag.Seat0HandCount, Battle.GetZones().GetHandCards(0).Num());
	TestEqual(TEXT("快照保留当前局面摸牌堆余量"), Diag.DrawPileCount, Battle.GetZones().GetDrawPile().Num());

	// 熔断后封锁后续顶层操作。
	TestFalse(TEXT("BudgetExceeded 暂停后拒绝后续结束出牌"), Battle.TryEndPlay(0, Error));
	return true;
}
