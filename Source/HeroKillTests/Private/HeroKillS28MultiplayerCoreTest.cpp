// 版权与工程归属：HeroKill
// 职责：覆盖 Step 28 多人 2～7 人双阵营核心全链路、七人座位 6→2 贯通、跨环距离与光环、默认目标/非法座位零副作用、
//       非零先手/轮次计数/跳过整回合、B81 二轮求药、B132 回合归属者中途死亡收尾、修订版 B76 与 B83 真人即死终局。
// 依赖：HeroKillCore、HeroKillBattleTestAccessor、HeroKillCardPlayDispatcher 与 UE AutomationTest。
// 生命周期边界：纯内存隔离夹具，绝不触碰数据库、真实存档或外部路径。

#include "CoreMinimal.h"
#include "Battle/HeroKillBattle.h"
#include "Battle/HeroKillBattleTestAccessor.h"
#include "Effects/HeroKillCardPlayDispatcher.h"
#include "Effects/HeroKillDamagePlay.h"
#include "Effects/HeroKillEquipmentPlay.h"
#include "Effects/HeroKillTrickPlay.h"
#include "Misc/AutomationTest.h"
#include "Seals/HeroKillSingleHeroLoadout.h"
#include "Skills/HeroKillSkillRegistry.h"

namespace HeroKillS28TestInternal
{
	FHeroKillHeroDefinition MakeHero(const FString& HeroId, int32 Hp = 4, const TArray<FString>& InnateSkills = {})
	{
		FHeroKillHeroDefinition Hero;
		Hero.HeroId = HeroId;
		Hero.Name = HeroId;
		Hero.Faction = TEXT("君");
		Hero.MaxHp = Hp;
		Hero.InitialHp = Hp;
		Hero.MainSealSlotCount = 2;
		Hero.SupportSealSlotCount = 2;
		Hero.InnateSkillIds = InnateSkills;
		Hero.bEnabled = true;
		return Hero;
	}

	FHeroKillCardDefinition MakeSimpleCard(const FString& CardId, EHeroKillCardCategory Category, const TCHAR* HandlerId, const TCHAR* ParamName = nullptr, int32 ParamValue = 0)
	{
		FHeroKillCardDefinition Def;
		Def.CardId = CardId;
		Def.Name = CardId;
		Def.Category = Category;
		Def.Timing = TEXT("PlayPhase");
		Def.MinTargets = 0;
		Def.MaxTargets = 0;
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

	FHeroKillDeckDefinition MakeDeck(const TArray<TPair<FString, int32>>& Entries)
	{
		FHeroKillDeckDefinition Deck;
		Deck.DeckId = TEXT("DECK_S28");
		Deck.Name = TEXT("S28 多人测试牌表");
		Deck.Version = TEXT("1.0");
		Deck.bShuffle = false;
		Deck.bAllowDiscardRecycle = true;
		int32 Rank = 1;
		int32 Total = 0;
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

	FHeroKillBattleStartRequest MakeCommonRequest(uint64 BattleId = 28001ULL)
	{
		FHeroKillBattleStartRequest Req;
		Req.BattleId = BattleId;
		Req.RuleSetId = TEXT("R1");
		Req.ContentVersion = TEXT("0.2.0");
		Req.BattleSeed = 2828ULL;
		Req.OpeningCardsPerSeat = 2;
		Req.DrawPerTurn = 1;
		Req.MaxRounds = 100;
		Req.EventStackBudget = 256;

		// 基础卡牌与可救援/抵消/装备定义
		FHeroKillCardDefinition Peach = MakeSimpleCard(TEXT("CARD_PEACH"), EHeroKillCardCategory::Basic, TEXT("EFF_HEAL_HP"), TEXT("Heal"), 1);
		Peach.Timing = TEXT("PlayPhase,Dying");
		Req.CardsById.Add(Peach.CardId, Peach);

		FHeroKillCardDefinition Nullify = MakeSimpleCard(TEXT("CARD_NULLIFY"), EHeroKillCardCategory::Trick, TEXT("EFF_NONE"));
		Req.CardsById.Add(Nullify.CardId, Nullify);

		FHeroKillCardDefinition DrawTrick = MakeSimpleCard(TEXT("CARD_DRAW_TRICK"), EHeroKillCardCategory::Trick, TEXT("EFF_DRAW_CARDS"), TEXT("DrawCount"), 1);
		DrawTrick.ResponseCardIds = { TEXT("CARD_NULLIFY") };
		Req.CardsById.Add(DrawTrick.CardId, DrawTrick);

		FHeroKillCardDefinition Weapon3 = MakeSimpleCard(TEXT("CARD_WEAPON_3"), EHeroKillCardCategory::Equipment, TEXT("EFF_STAT_ATTACK_RANGE"), TEXT("AttackRange"), 3);
		Weapon3.SubCategory = TEXT("Weapon");
		Req.CardsById.Add(Weapon3.CardId, Weapon3);

		FHeroKillCardDefinition HorseOff = MakeSimpleCard(TEXT("CARD_HORSE_M1"), EHeroKillCardCategory::Equipment, TEXT("EFF_STAT_DISTANCE_OFFSET"), TEXT("DistanceDelta"), -1);
		HorseOff.SubCategory = TEXT("OffensiveHorse");
		Req.CardsById.Add(HorseOff.CardId, HorseOff);

		FHeroKillCardDefinition HorseDef = MakeSimpleCard(TEXT("CARD_HORSE_P1"), EHeroKillCardCategory::Equipment, TEXT("EFF_STAT_DISTANCE_OFFSET"), TEXT("DistanceDelta"), 1);
		HorseDef.SubCategory = TEXT("DefensiveHorse");
		Req.CardsById.Add(HorseDef.CardId, HorseDef);

		Req.Deck = MakeDeck({
			{ TEXT("CARD_PEACH"), 20 },
			{ TEXT("CARD_DRAW_TRICK"), 10 },
			{ TEXT("CARD_NULLIFY"), 10 },
			{ TEXT("CARD_WEAPON_3"), 2 },
			{ TEXT("CARD_HORSE_M1"), 2 },
			{ TEXT("CARD_HORSE_P1"), 2 }
		});
		return Req;
	}

	void EnterPlayPhase(FHeroKillBattle& Battle, FString& OutErr)
	{
		// 依次推进阶段：起始(Start) → 判定(Judgment) → 摸牌(Draw) → 出牌(Play)
		Battle.TryAdvancePhase(OutErr);
		Battle.TryAdvancePhase(OutErr);
		Battle.TryAdvancePhase(OutErr);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS28SevenSeatFullChainTest,
	"HeroKill.S28.Multiplayer.SevenSeatFullChainAndDistance",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS28SevenSeatFullChainTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS28TestInternal;
	FString Err;

	// 1. 合法性边界：座位数 1/8、单一阵营、越界先手与正式局重复英雄必须拒收且不改状态
	{
		FHeroKillBattle Battle;
		FHeroKillBattleStartRequest BadOne = MakeCommonRequest(1);
		BadOne.Seats.Add({ MakeHero(TEXT("H0")), EHeroKillBattleFaction::Ally, true, 1, 1, {} });
		TestFalse(TEXT("拒绝 1 人局"), Battle.TryStart(BadOne, Err));

		FHeroKillBattleStartRequest BadEight = MakeCommonRequest(2);
		for (int32 i = 0; i < 8; ++i)
		{
			BadEight.Seats.Add({ MakeHero(FString::Printf(TEXT("H%d"), i)), i == 0 ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy, i == 0, 1, 1, {} });
		}
		TestFalse(TEXT("拒绝 8 人局"), Battle.TryStart(BadEight, Err));

		FHeroKillBattleStartRequest SingleTeam = MakeCommonRequest(3);
		SingleTeam.Seats.Add({ MakeHero(TEXT("H0")), EHeroKillBattleFaction::Ally, true, 1, 1, {} });
		SingleTeam.Seats.Add({ MakeHero(TEXT("H1")), EHeroKillBattleFaction::Ally, false, 1, 1, {} });
		TestFalse(TEXT("拒绝单一阵营开局"), Battle.TryStart(SingleTeam, Err));

		FHeroKillBattleStartRequest BadFirst = MakeCommonRequest(4);
		BadFirst.Seats.Add({ MakeHero(TEXT("H0")), EHeroKillBattleFaction::Ally, true, 1, 1, {} });
		BadFirst.Seats.Add({ MakeHero(TEXT("H1")), EHeroKillBattleFaction::Enemy, false, 1, 1, {} });
		BadFirst.FirstActiveSeat = 7;
		TestFalse(TEXT("拒绝越界先手座位 7"), Battle.TryStart(BadFirst, Err));
		BadFirst.FirstActiveSeat = -1;
		TestFalse(TEXT("拒绝越界先手座位 -1"), Battle.TryStart(BadFirst, Err));

		FHeroKillBattleStartRequest DupOfficial = MakeCommonRequest(5);
		DupOfficial.LoadoutMode = EHeroKillLoadoutMode::Official;
		DupOfficial.Seats.Add({ MakeHero(TEXT("SAME_HERO")), EHeroKillBattleFaction::Ally, true, 1, 1, {} });
		DupOfficial.Seats.Add({ MakeHero(TEXT("SAME_HERO")), EHeroKillBattleFaction::Enemy, false, 1, 1, {} });
		TestFalse(TEXT("正式局拒绝全场重复英雄"), Battle.TryStart(DupOfficial, Err));

		// S28-R1-04：旧双席正式入口同样必须禁止重复英雄，演示模式仍兼容
		FHeroKillBattleStartRequest LegacyDupOfficial = MakeCommonRequest(6);
		LegacyDupOfficial.LoadoutMode = EHeroKillLoadoutMode::Official;
		LegacyDupOfficial.Seat0Hero = MakeHero(TEXT("SAME_LEGACY"));
		LegacyDupOfficial.Seat1Hero = MakeHero(TEXT("SAME_LEGACY"));
		TestFalse(TEXT("旧双席正式入口拒绝重复英雄"), Battle.TryStart(LegacyDupOfficial, Err));

		FHeroKillBattleStartRequest LegacyDupDemo = MakeCommonRequest(7);
		LegacyDupDemo.LoadoutMode = EHeroKillLoadoutMode::Demo;
		LegacyDupDemo.Seat0Hero = MakeHero(TEXT("SAME_LEGACY"));
		LegacyDupDemo.Seat1Hero = MakeHero(TEXT("SAME_LEGACY"));
		{
			FHeroKillBattle DemoBattle;
			TestTrue(TEXT("旧双席演示入口保持重复英雄兼容"), DemoBattle.TryStart(LegacyDupDemo, Err));
		}

		// S28-R1-04：真人座位必须归属我方阵营（Ally），禁止配为敌方
		FHeroKillBattleStartRequest HumanEnemy = MakeCommonRequest(8);
		HumanEnemy.Seats = {
			{ MakeHero(TEXT("H0")), EHeroKillBattleFaction::Enemy, true, 1, 1, {} },
			{ MakeHero(TEXT("H1")), EHeroKillBattleFaction::Ally, false, 1, 1, {} },
			{ MakeHero(TEXT("H2")), EHeroKillBattleFaction::Enemy, false, 1, 1, {} }
		};
		TestFalse(TEXT("拒绝将真人座位配置为敌方阵营"), Battle.TryStart(HumanEnemy, Err));

		// 纯电脑双阵营模拟仍允许正常开局
		FHeroKillBattleStartRequest AllAi = MakeCommonRequest(9);
		AllAi.Seats = {
			{ MakeHero(TEXT("AI_A")), EHeroKillBattleFaction::Ally, false, 1, 1, {} },
			{ MakeHero(TEXT("AI_E")), EHeroKillBattleFaction::Enemy, false, 1, 1, {} }
		};
		{
			FHeroKillBattle AiBattle;
			TestTrue(TEXT("纯电脑双阵营模拟允许开局"), AiBattle.TryStart(AllAi, Err));
		}
		TestEqual(TEXT("全部非法开局后 BattleId 保持 0"), Battle.GetBattleId(), static_cast<uint64>(0));
	}

	// 2. 七人局（0..6）：0 真人我方、1 电脑我方、2..6 电脑敌方，任意非零先手 Seat 6
	FHeroKillBattleStartRequest Req = MakeCommonRequest(28001ULL);
	Req.FirstActiveSeat = 6;
	// S28-R1-05：登记转化摸牌技与距离/攻击范围被动光环技
	{
		FHeroKillSkillDefinition ConvDraw;
		ConvDraw.SkillId = TEXT("SK_S28_CONV_DRAW");
		ConvDraw.Name = TEXT("演武转化取牌");
		ConvDraw.SourceCategory = EHeroKillSkillDefSource::Innate;
		ConvDraw.TriggerMode = EHeroKillSkillTriggerMode::Active;
		ConvDraw.TargetRule = TEXT("None");
		ConvDraw.bEnabled = true;
		ConvDraw.Cost.CardCount = 1;
		FHeroKillEffectSpec ConvEff;
		ConvEff.HandlerId = TEXT("EFF_VIRTUAL_CARD_CONVERT");
		ConvEff.Params.Add(TEXT("VirtualCardId"), FHeroKillEffectParamValue::MakeString(TEXT("CARD_DRAW_TRICK")));
		ConvDraw.Effects.Add(MoveTemp(ConvEff));
		Req.SkillsById.Add(ConvDraw.SkillId, MoveTemp(ConvDraw));

		FHeroKillSkillDefinition AuraAtk;
		AuraAtk.SkillId = TEXT("SK_S28_AURA_RANGE");
		AuraAtk.Name = TEXT("演武远程光环");
		AuraAtk.SourceCategory = EHeroKillSkillDefSource::Innate;
		AuraAtk.TriggerMode = EHeroKillSkillTriggerMode::Passive;
		AuraAtk.TargetRule = TEXT("Self");
		AuraAtk.bEnabled = true;
		FHeroKillEffectSpec AtkEff;
		AtkEff.HandlerId = TEXT("EFF_AURA_ATTACK_RANGE");
		AtkEff.Params.Add(TEXT("AttackRangeDelta"), FHeroKillEffectParamValue::MakeInt(2));
		AuraAtk.Effects.Add(MoveTemp(AtkEff));
		Req.SkillsById.Add(AuraAtk.SkillId, MoveTemp(AuraAtk));

		FHeroKillSkillDefinition AuraOff;
		AuraOff.SkillId = TEXT("SK_S28_AURA_OFF");
		AuraOff.Name = TEXT("演武近距光环");
		AuraOff.SourceCategory = EHeroKillSkillDefSource::Innate;
		AuraOff.TriggerMode = EHeroKillSkillTriggerMode::Passive;
		AuraOff.TargetRule = TEXT("Self");
		AuraOff.bEnabled = true;
		FHeroKillEffectSpec OffEff;
		OffEff.HandlerId = TEXT("EFF_AURA_DISTANCE_OFFSET");
		OffEff.Params.Add(TEXT("OffensiveDelta"), FHeroKillEffectParamValue::MakeInt(-5));
		AuraOff.Effects.Add(MoveTemp(OffEff));
		Req.SkillsById.Add(AuraOff.SkillId, MoveTemp(AuraOff));
	}
	for (int32 i = 0; i < 7; ++i)
	{
		const EHeroKillBattleFaction Faction = (i <= 1) ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
		TArray<FString> Innates;
		if (i == 6) Innates.Add(TEXT("SK_S28_CONV_DRAW"));
		Req.Seats.Add({ MakeHero(FString::Printf(TEXT("H_%d"), i), 4, Innates), Faction, i == 0, 1, 1, {} });
	}

	FHeroKillBattle Battle;
	if (!TestTrue(TEXT("七人局先手座位 6 开局成功"), Battle.TryStart(Req, Err))) return false;
	TestEqual(TEXT("总座位数为 7"), Battle.GetSeatCount(), 7);
	TestEqual(TEXT("当前先手行动座位为 6"), Battle.GetActiveSeat(), 6);
	TestEqual(TEXT("真人座位为 0"), Battle.GetHumanSeat(), 0);
	TestTrue(TEXT("团队模式已启用"), Battle.IsTeamBattle());

	// 3. 技能注册表非法座位 (-1/7) 零副作用拒绝 + 末席 6 环形逆时针队列排序
	{
		FHeroKillSkillRegistry& Reg = FHeroKillBattleTestAccessor::GetSkillRegistryMutableForTest(Battle);
		const int32 BaseCount = Reg.Num();
		FHeroKillSkillInstance BadInst, Seat6Inst;
		TestFalse(TEXT("注册拒绝非法座位 -1"), Reg.TryRegister(-1, EHeroKillSkillInstanceSource::Innate, TEXT("SK_BAD"), BadInst, Err));
		TestFalse(TEXT("注册拒绝非法座位 7"), Reg.TryRegister(7, EHeroKillSkillInstanceSource::Innate, TEXT("SK_BAD"), BadInst, Err));
		TestEqual(TEXT("非法注册零副作用"), Reg.Num(), BaseCount);
		TestTrue(TEXT("注册接受合法末席 6"), Reg.TryRegister(6, EHeroKillSkillInstanceSource::Innate, TEXT("SK_SEAT6"), Seat6Inst, Err));

		FHeroKillSkillQueue Queue;
		for (int32 S : { 2, 0, 6, 4, 1, 5, 3 })
		{
			FHeroKillSkillTrigger T;
			T.OwnerSeat = S;
			T.StableInstanceId = S + 1;
			Queue.Add(T);
		}
		Queue.Sort(6, 7);
		const TArray<int32> Expected = { 6, 0, 1, 2, 3, 4, 5 };
		for (int32 i = 0; i < Expected.Num(); ++i)
		{
			TestEqual(FString::Printf(TEXT("末席 6 排序位置 %d"), i), Queue.GetOrdered()[i].OwnerSeat, Expected[i]);
		}
	}

	// 4. 跨环基础距离 3（Seat 6 <-> Seat 2）叠加武器与 ±1 马光环 + 阵亡缩短
	{
		const FHeroKillDistanceInput BaseDist = FHeroKillEquipmentPlay::GetDistance(Battle, 6, 2);
		TestEqual(TEXT("七人存活 6->2 环形基础距离为 3"), BaseDist.BaseDistance, 3);
		TestEqual(TEXT("初始无装备距离为 3"), FHeroKillCombatRules::ComputeDistance(BaseDist), 3);
		TestFalse(TEXT("初始攻击范围 1 无法打到距离 3 的座位 2"), FHeroKillCombatRules::IsWithinAttackRange(BaseDist));

		auto FindEntityByCardId = [&](const FString& TargetCardId) -> int32
		{
			for (int32 Id : Battle.GetZones().GetDrawPile())
			{
				const FHeroKillEntityCard* C = Battle.GetZones().FindEntityCard(Id);
				if (C != nullptr && C->CardId == TargetCardId) return Id;
			}
			return 0;
		};
		const int32 WepId = FindEntityByCardId(TEXT("CARD_WEAPON_3"));
		const int32 OffHorseId = FindEntityByCardId(TEXT("CARD_HORSE_M1"));
		const int32 DefHorseId = FindEntityByCardId(TEXT("CARD_HORSE_P1"));
		TestTrue(TEXT("摆武器到座位 6"), FHeroKillBattleTestAccessor::TryArrangeCards(Battle, { WepId }, FHeroKillCardLocation::MakeDrawPile(), FHeroKillCardLocation::MakeEquipment(6, EHeroKillEquipmentSlot::Weapon), Err));
		TestTrue(TEXT("摆-1马到座位 6"), FHeroKillBattleTestAccessor::TryArrangeCards(Battle, { OffHorseId }, FHeroKillCardLocation::MakeDrawPile(), FHeroKillCardLocation::MakeEquipment(6, EHeroKillEquipmentSlot::OffensiveHorse), Err));
		TestTrue(TEXT("摆+1马到座位 2"), FHeroKillBattleTestAccessor::TryArrangeCards(Battle, { DefHorseId }, FHeroKillCardLocation::MakeDrawPile(), FHeroKillCardLocation::MakeEquipment(2, EHeroKillEquipmentSlot::DefensiveHorse), Err));

		const FHeroKillDistanceInput EquipDist = FHeroKillEquipmentPlay::GetDistance(Battle, 6, 2);
		TestEqual(TEXT("武器 3 + (-1/+1) 后 6->2 攻击范围为 3"), EquipDist.AttackRange, 3);
		TestEqual(TEXT("武器 3 + (-1/+1) 后 6->2 计算距离仍为 3"), FHeroKillCombatRules::ComputeDistance(EquipDist), 3);
		TestTrue(TEXT("装备后座位 6 可以打到座位 2"), FHeroKillCombatRules::IsWithinAttackRange(EquipDist));

		// S28-R1-05：在装备之上叠加非零被动技能光环（附带真实持续状态锚点），验证范围/距离即时生效、禁用撤销及最低下限 1
		FHeroKillSkillRegistry& Reg = FHeroKillBattleTestAccessor::GetSkillRegistryMutableForTest(Battle);
		FHeroKillSkillInstance AuraAtkInst, AuraOffInst;
		TestTrue(TEXT("添加攻击范围光环状态锚点"), FHeroKillBattleTestAccessor::TryAddSeatStatus(Battle, 6, TEXT("ST_S28_AURA_RANGE"), 1, false, Err));
		TestTrue(TEXT("添加减距光环状态锚点"), FHeroKillBattleTestAccessor::TryAddSeatStatus(Battle, 6, TEXT("ST_S28_AURA_OFF"), 1, false, Err));
		TestTrue(TEXT("注册座位 6 攻击范围 +2 光环"), Reg.TryRegisterWithAnchor(6, EHeroKillSkillInstanceSource::Temporary, TEXT("SK_S28_AURA_RANGE"), 0, TEXT("ST_S28_AURA_RANGE"), AuraAtkInst, Err));
		TestTrue(TEXT("卸载座位 2 的 +1 马"), FHeroKillBattleTestAccessor::TryArrangeCards(Battle, { DefHorseId }, FHeroKillCardLocation::MakeEquipment(2, EHeroKillEquipmentSlot::DefensiveHorse), FHeroKillCardLocation::MakeDrawPile(), Err));
		const FHeroKillDistanceInput WithAuraRange = FHeroKillEquipmentPlay::GetDistance(Battle, 6, 2);
		TestEqual(TEXT("装备 3 + 光环 +2 后攻击范围为 5"), WithAuraRange.AttackRange, 5);
		TestEqual(TEXT("仅剩 -1 马时 6->2 距离降为 2"), FHeroKillCombatRules::ComputeDistance(WithAuraRange), 2);
		TestTrue(TEXT("注册座位 6 进攻距离 -5 光环"), Reg.TryRegisterWithAnchor(6, EHeroKillSkillInstanceSource::Temporary, TEXT("SK_S28_AURA_OFF"), 0, TEXT("ST_S28_AURA_OFF"), AuraOffInst, Err));
		const FHeroKillDistanceInput WithAuraOff = FHeroKillEquipmentPlay::GetDistance(Battle, 6, 2);
		TestEqual(TEXT("强减距光环后距离仍保底为 1"), FHeroKillCombatRules::ComputeDistance(WithAuraOff), 1);
		TestTrue(TEXT("禁用攻击范围光环"), Reg.TryDisable(AuraAtkInst.StableInstanceId, Err));
		TestTrue(TEXT("禁用减距光环"), Reg.TryDisable(AuraOffInst.StableInstanceId, Err));
		const FHeroKillDistanceInput AuraDisabled = FHeroKillEquipmentPlay::GetDistance(Battle, 6, 2);
		TestEqual(TEXT("禁用光环后攻击范围恢复为 3"), AuraDisabled.AttackRange, 3);
		TestEqual(TEXT("禁用光环后距离恢复为 2"), FHeroKillCombatRules::ComputeDistance(AuraDisabled), 2);

		// 模拟座位 0 死亡（随后恢复存活），验证环形距离自动缩短为 2
		FHeroKillPlayerState* P0 = FHeroKillBattleTestAccessor::FindPlayerMutable(Battle, 0);
		P0->bAlive = false;
		TestEqual(TEXT("座位 0 阵亡后 6->2 存活基础距离缩短为 2"), Battle.ComputeBaseRingDistance(6, 2), 2);
		P0->bAlive = true;
	}

	// 5. 座位 6 发起锦囊 -> 座位 2 响应挂起恢复 + 非法座位 (-1/7) 零副作用拒绝 + 实体默认目标 Seat 6 -> Seat 0
	{
		EnterPlayPhase(Battle, Err);
		auto PullFromDrawToHand = [&](int32 Seat, const FString& TargetCardId) -> int32
		{
			for (int32 Id : Battle.GetZones().GetDrawPile())
			{
				const FHeroKillEntityCard* C = Battle.GetZones().FindEntityCard(Id);
				if (C != nullptr && C->CardId == TargetCardId)
				{
					FString MoveErr;
					if (FHeroKillBattleTestAccessor::TryArrangeCards(Battle, { Id }, FHeroKillCardLocation::MakeDrawPile(), FHeroKillCardLocation::MakeHand(Seat), MoveErr))
					{
						return Id;
					}
				}
			}
			return 0;
		};

		const int32 Trick1 = PullFromDrawToHand(6, TEXT("CARD_DRAW_TRICK"));
		const int32 Nullify2 = PullFromDrawToHand(2, TEXT("CARD_NULLIFY"));
		const int32 TrickDefault = PullFromDrawToHand(6, TEXT("CARD_DRAW_TRICK"));
		TestTrue(TEXT("准备锦囊与无懈牌"), Trick1 > 0 && Nullify2 > 0 && TrickDefault > 0);

		const int32 Hand6Before = Battle.GetZones().GetHandCards(6).Num();
		TestFalse(TEXT("锦囊拒绝非法目标座位 -1"), FHeroKillBattleTestAccessor::TryBeginTrickForTest(Battle, Trick1, { { -1, 0, 1, -1 } }, { TEXT("CARD_NULLIFY") }, Err));
		TestFalse(TEXT("锦囊拒绝非法目标座位 7"), FHeroKillBattleTestAccessor::TryBeginTrickForTest(Battle, Trick1, { { 7, 0, 1, -1 } }, { TEXT("CARD_NULLIFY") }, Err));
		TestEqual(TEXT("非法目标拒绝零副作用（手牌数不变）"), Battle.GetZones().GetHandCards(6).Num(), Hand6Before);

		// 座位 6 指定座位 2 为目标
		TestTrue(TEXT("座位 6 发起锦囊指向座位 2"), FHeroKillBattleTestAccessor::TryBeginTrickForTest(Battle, Trick1, { { 2, 0, 1, -1 } }, { TEXT("CARD_NULLIFY") }, Err));
		const FHeroKillDecisionRequest* OpenReq = Battle.GetOpenRequest();
		if (!TestNotNull(TEXT("挂起等待座位 2 响应"), OpenReq)) return false;
		TestEqual(TEXT("挂起响应方精确为座位 2"), OpenReq->ResponderSeat, 2);

		FHeroKillResponse NullifyResp;
		NullifyResp.BattleId = Battle.GetBattleId();
		NullifyResp.RequestSeq = OpenReq->RequestSeq;
		NullifyResp.ResponderSeat = 2;
		NullifyResp.Kind = OpenReq->Kind;
		NullifyResp.ChosenAction = TEXT("Nullify");
		NullifyResp.EntityCardId = Nullify2;
		TestTrue(TEXT("座位 2 提交无懈抵消恢复成功"), Battle.TrySubmitResponse(NullifyResp, Err));
		TestNull(TEXT("恢复后无挂起请求"), Battle.GetOpenRequest());
		TestEqual(TEXT("恢复后事件栈为空"), Battle.GetEventCount(), 0);

		// 实体无目标抽牌锦囊（带抵消名单）：座位 6（敌方）默认由逆时针首个存活敌对阵营座位 0 响应（绝非 1-6=-5）
		TestTrue(TEXT("实体默认目标锦囊发起成功"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 6, TrickDefault, {}, Err));
		const FHeroKillDecisionRequest* DefaultReq = Battle.GetOpenRequest();
		if (!TestNotNull(TEXT("默认目标锦囊挂起"), DefaultReq)) return false;
		TestEqual(TEXT("座位 6 默认响应方为敌对阵营 Seat 0"), DefaultReq->ResponderSeat, 0);

		FHeroKillResponse ResolveResp;
		ResolveResp.BattleId = Battle.GetBattleId();
		ResolveResp.RequestSeq = DefaultReq->RequestSeq;
		ResolveResp.ResponderSeat = 0;
		ResolveResp.Kind = DefaultReq->Kind;
		ResolveResp.ChosenAction = TEXT("Resolve");
		TestTrue(TEXT("座位 0 放行完成摸牌"), Battle.TrySubmitResponse(ResolveResp, Err));

		// S28-R1-05：七人局座位 6 主动转化技（无显式目标）默认由敌对座位 0 响应、费用只扣 1 次、受益方为座位 6
		uint64 ConvInstId = 0ULL;
		for (const FHeroKillSkillInstance& Inst : Battle.GetSkillRegistry().GetAllInstances())
		{
			if (Inst.OwnerSeat == 6 && Inst.DefId == TEXT("SK_S28_CONV_DRAW"))
			{
				ConvInstId = Inst.StableInstanceId;
				break;
			}
		}
		if (!TestTrue(TEXT("找到座位 6 的转化技实例"), ConvInstId > 0ULL)) return false;
		const int32 ConvCostCard = Battle.GetZones().GetHandCards(6)[0];
		const int32 Hand6PreConv = Battle.GetZones().GetHandCards(6).Num();
		const int32 DiscardPreConv = Battle.GetZones().GetDiscardPile().Num();
		TestFalse(TEXT("转化技拒绝越界目标座位 7 且零副作用"), Battle.TrySetActiveSkillIntent(6, ConvInstId, { ConvCostCard }, 7, Err));
		TestFalse(TEXT("转化技拒绝越界目标座位 -2 且零副作用"), Battle.TrySetActiveSkillIntent(6, ConvInstId, { ConvCostCard }, -2, Err));
		TestEqual(TEXT("转化技越界拒绝后手牌数不变"), Battle.GetZones().GetHandCards(6).Num(), Hand6PreConv);
		TestTrue(TEXT("转化技无显式目标设置意图成功"), Battle.TrySetActiveSkillIntent(6, ConvInstId, { ConvCostCard }, -1, Err));
		TestTrue(TEXT("转化技提交成功并挂起默认响应"), Battle.TryCommitActiveSkillIntent(6, Err));
		const FHeroKillDecisionRequest* ConvReq = Battle.GetOpenRequest();
		if (!TestNotNull(TEXT("转化技默认响应挂起"), ConvReq)) return false;
		TestEqual(TEXT("座位 6 转化默认响应方为敌对座位 0"), ConvReq->ResponderSeat, 0);
		FHeroKillResponse ConvResolve;
		ConvResolve.BattleId = Battle.GetBattleId();
		ConvResolve.RequestSeq = ConvReq->RequestSeq;
		ConvResolve.ResponderSeat = 0;
		ConvResolve.Kind = ConvReq->Kind;
		ConvResolve.ChosenAction = TEXT("Resolve");
		TestTrue(TEXT("座位 0 放行转化摸牌"), Battle.TrySubmitResponse(ConvResolve, Err));
		TestEqual(TEXT("转化费牌只弃 1 张且受益方座位 6 摸 1 张（净变动 0）"), Battle.GetZones().GetHandCards(6).Num(), Hand6PreConv);
		TestEqual(TEXT("弃牌堆恰好增加 1 张转化底牌"), Battle.GetZones().GetDiscardPile().Num(), DiscardPreConv + 1);
		TestNull(TEXT("转化完成后无挂起请求"), Battle.GetOpenRequest());
		TestEqual(TEXT("转化完成后事件栈为空"), Battle.GetEventCount(), 0);
	}

	// 5.5 S28-R1-04：伤害入口拒绝非法显式来源座位（7 / -2），零血量/事件副作用；允许 -1 无来源哨兵
	{
		const int32 Hp0Before = Battle.FindPlayer(0)->CurrentHp;
		FHeroKillDamageRequest BadSrcHigh;
		BadSrcHigh.SourceSeat = 7;
		BadSrcHigh.TargetSeat = 0;
		BadSrcHigh.BaseDamage = 1;
		TestFalse(TEXT("伤害入口拒绝非法来源座位 7"), FHeroKillBattleTestAccessor::ApplyDamageForTest(Battle, BadSrcHigh, Err));
		FHeroKillDamageRequest BadSrcLow;
		BadSrcLow.SourceSeat = -2;
		BadSrcLow.TargetSeat = 0;
		BadSrcLow.BaseDamage = 1;
		TestFalse(TEXT("伤害入口拒绝非法来源座位 -2"), FHeroKillBattleTestAccessor::ApplyDamageForTest(Battle, BadSrcLow, Err));
		TestEqual(TEXT("非法来源拒绝后目标体力零变化"), Battle.FindPlayer(0)->CurrentHp, Hp0Before);
		TestEqual(TEXT("非法来源拒绝后事件栈为空"), Battle.GetEventCount(), 0);

		FHeroKillDamageRequest NoSource;
		NoSource.SourceSeat = INDEX_NONE;
		NoSource.TargetSeat = 0;
		NoSource.BaseDamage = 1;
		TestTrue(TEXT("允许 -1 作为无来源伤害哨兵"), FHeroKillBattleTestAccessor::ApplyDamageForTest(Battle, NoSource, Err));
		TestEqual(TEXT("无来源伤害正常扣血 1 点"), Battle.FindPlayer(0)->CurrentHp, Hp0Before - 1);
	}

	// 6. 求药自回合归属者座位 6 起算，跳过敌方，仅询问我方存活座位 0 -> 1
	{
		FHeroKillDamageRequest Dmg;
		Dmg.SourceSeat = 6;
		Dmg.TargetSeat = 1;
		Dmg.BaseDamage = 4;
		TestTrue(TEXT("将我方座位 1 打入濒死"), FHeroKillBattleTestAccessor::ApplyDamageForTest(Battle, Dmg, Err));
		const FHeroKillDecisionRequest* DyingReq = Battle.GetOpenRequest();
		if (!TestNotNull(TEXT("濒死挂起"), DyingReq)) return false;
		TestEqual(TEXT("求药自回合归属者 6 逆时针跳过敌方，首问我方座位 0"), DyingReq->ResponderSeat, 0);
	}

	// 7. Step 27 单将预览兼容性复验（Official 模式空槽合法，无虚构双人局）
	{
		FHeroKillHeroDefinition Hero = MakeHero(TEXT("S27_COMPAT_HERO"), 4);
		FHeroKillSingleHeroLoadoutInput Input;
		Input.Mode = EHeroKillLoadoutMode::Official;
		Input.Hero = &Hero;
		Input.HeroStar = 1;
		Input.HeroLevel = 1;
		TestTrue(TEXT("Step 27 单将正式预览兼容通过"), FHeroKillSingleHeroLoadoutValidator::Validate(Input).bValid);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS28MultiplayerRulesTest,
	"HeroKill.S28.Multiplayer.RoundRotationB81B132B76AndHumanDeath",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS28MultiplayerRulesTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS28TestInternal;
	FString Err;

	// ==================== 1. 真实整轮计数、跳过整回合与 B132 回合归属者中途死亡收尾 ====================
	{
		FHeroKillBattleStartRequest Req = MakeCommonRequest(28101ULL);
		Req.FirstActiveSeat = 2;
		Req.Seats = {
			{ MakeHero(TEXT("A0")), EHeroKillBattleFaction::Ally, true, 1, 1, {} },
			{ MakeHero(TEXT("A1")), EHeroKillBattleFaction::Ally, false, 1, 1, {} },
			{ MakeHero(TEXT("E2")), EHeroKillBattleFaction::Enemy, false, 1, 1, {} },
			{ MakeHero(TEXT("E3")), EHeroKillBattleFaction::Enemy, false, 1, 1, {} }
		};
		FHeroKillBattle Battle;
		if (!TestTrue(TEXT("四人局开局"), Battle.TryStart(Req, Err))) return false;
		TestEqual(TEXT("任意先手为 2"), Battle.GetActiveSeat(), 2);

		auto PassTurn = [&]()
		{
			EnterPlayPhase(Battle, Err);
			Battle.TryEndPlay(Battle.GetActiveSeat(), Err);
			// 推进弃牌阶段(Discard) → 结束阶段(End) → 结束回合(FinishTurn)
			const int32 S = Battle.GetActiveSeat();
			const int32 Excess = Battle.GetZones().GetHandCards(S).Num() - Battle.FindPlayer(S)->CurrentHp;
			if (Excess > 0)
			{
				TArray<int32> Drop;
				for (int32 i = 0; i < Excess; ++i) Drop.Add(Battle.GetZones().GetHandCards(S)[i]);
				Battle.TryDiscardForTurn(S, Drop, Err);
			}
			else
			{
				Battle.TryAdvancePhase(Err);
			}
			Battle.TryAdvancePhase(Err);
		};

		// 给座位 1 添加回合末过期状态并安排跳过整回合
		TestTrue(TEXT("添加回合末过期状态"), FHeroKillBattleTestAccessor::TryAddSeatStatus(Battle, 1, TEXT("TMP_CLK"), 1, true, Err));
		Battle.ScheduleSkipFullTurn(1);

		PassTurn(); // 2 -> 3
		TestEqual(TEXT("2 结束后轮到 3"), Battle.GetActiveSeat(), 3);
		TestEqual(TEXT("尚未满一轮"), Battle.GetCompletedRounds(), 0);
		PassTurn(); // 3 -> 0
		TestEqual(TEXT("3 结束后轮到 0"), Battle.GetActiveSeat(), 0);
		TestEqual(TEXT("尚未满一轮"), Battle.GetCompletedRounds(), 0);
		PassTurn(); // 0 结束 -> 1 跳整回合结算时钟 -> 满 1 轮并轮到 2
		TestEqual(TEXT("跳过整回合座位 1 后回到 2"), Battle.GetActiveSeat(), 2);
		TestEqual(TEXT("全体存活各完一回合（含跳过 1）计 1 轮"), Battle.GetCompletedRounds(), 1);
		TestEqual(TEXT("跳过整回合仍结算过点到期状态时钟"), Battle.FindPlayer(1)->OngoingStatuses.Num(), 0);

		// B132（S28-R1-01）：经真实伤害与求药放弃链击杀当前回合归属者 2，自动收尾并移交一次到 3
		TestTrue(TEXT("给座位 2 加回合末状态"), FHeroKillBattleTestAccessor::TryAddSeatStatus(Battle, 2, TEXT("B132_CLK"), 1, true, Err));
		const int32 RoundBeforeB132 = Battle.GetRoundCount();
		FHeroKillDamageRequest Dmg2;
		Dmg2.SourceSeat = 0;
		Dmg2.TargetSeat = 2;
		Dmg2.BaseDamage = 4;
		TestTrue(TEXT("B132 对当前行动席 2 造成致命伤害"), FHeroKillBattleTestAccessor::ApplyDamageForTest(Battle, Dmg2, Err));
		// 濒死期间尚未结清，行动席必须保持为 2，绝不提前换席
		TestEqual(TEXT("B132 求药挂起期间行动席仍为 2"), Battle.GetActiveSeat(), 2);
		while (Battle.IsDying())
		{
			const FHeroKillDecisionRequest* R = Battle.GetOpenRequest();
			if (!TestNotNull(TEXT("B132 求药请求"), R)) return false;
			FHeroKillResponse Pass;
			Pass.BattleId = Battle.GetBattleId();
			Pass.RequestSeq = R->RequestSeq;
			Pass.ResponderSeat = R->ResponderSeat;
			Pass.Kind = R->Kind;
			Pass.ChosenAction = TEXT("Pass");
			TestTrue(TEXT("B132 放弃救援"), Battle.TrySubmitResponse(Pass, Err));
		}
		TestFalse(TEXT("B132 座位 2 已阵亡"), Battle.FindPlayer(2)->bAlive);
		TestEqual(TEXT("B132 自动移交存活座位 3（无需手动调收尾）"), Battle.GetActiveSeat(), 3);
		TestEqual(TEXT("B132 仅移交一次"), Battle.GetRoundCount(), RoundBeforeB132 + 1);
		TestEqual(TEXT("B132 后回合末状态已清理"), Battle.FindPlayer(2)->OngoingStatuses.Num(), 0);
		TestEqual(TEXT("敌方仍有座位 3 存活，未终局"), Battle.GetMatchOutcome(), EHeroKillMatchOutcome::None);
		// 非终局电脑阵亡必须正常清区
		TestEqual(TEXT("非终局阵亡座位 2 手牌已清理"), Battle.GetZones().GetHandCards(2).Num(), 0);
	}

	// ==================== 2. B81（S28-R1-03）：同人连续给药、主动让过后二轮再救与无回复死亡 ====================
	{
		FHeroKillBattleStartRequest Req = MakeCommonRequest(28102ULL);
		Req.FirstActiveSeat = 0;
		Req.Seats = {
			{ MakeHero(TEXT("A0"), 4), EHeroKillBattleFaction::Ally, true, 1, 1, {} },
			{ MakeHero(TEXT("A1"), 4), EHeroKillBattleFaction::Ally, false, 1, 1, {} },
			{ MakeHero(TEXT("E2"), 4), EHeroKillBattleFaction::Enemy, false, 1, 1, {} }
		};
		auto GivePeach = [&](FHeroKillBattle& B, int32 Seat) -> int32
		{
			for (int32 Id : B.GetZones().GetDrawPile())
			{
				const FHeroKillEntityCard* C = B.GetZones().FindEntityCard(Id);
				if (C != nullptr && C->CardId == TEXT("CARD_PEACH"))
				{
					FHeroKillBattleTestAccessor::TryArrangeCards(B, { Id }, FHeroKillCardLocation::MakeDrawPile(), FHeroKillCardLocation::MakeHand(Seat), Err);
					return Id;
				}
			}
			return 0;
		};
		auto SubmitDying = [&](FHeroKillBattle& B, int32 Seat, const TCHAR* Action, int32 CardId = 0)
		{
			const FHeroKillDecisionRequest* R = B.GetOpenRequest();
			if (!TestNotNull(TEXT("求药请求存在"), R)) return false;
			TestEqual(TEXT("求药座位匹配"), R->ResponderSeat, Seat);
			FHeroKillResponse Resp;
			Resp.BattleId = B.GetBattleId();
			Resp.RequestSeq = R->RequestSeq;
			Resp.ResponderSeat = Seat;
			Resp.Kind = R->Kind;
			Resp.ChosenAction = Action;
			Resp.EntityCardId = CardId;
			return TestTrue(TEXT("提交求药响应"), B.TrySubmitResponse(Resp, Err));
		};

		// 2A：同人连续两张药（0 持两张桃，第一张救到 0 后仍应继续询问 0，而非强制换给 1）
		{
			FHeroKillBattle Battle;
			if (!TestTrue(TEXT("B81-2A 开局"), Battle.TryStart(Req, Err))) return false;
			const int32 P1 = GivePeach(Battle, 0);
			const int32 P2 = GivePeach(Battle, 0);
			FHeroKillDamageRequest Dmg{ 2, 0, 5, 0, 0 };
			TestTrue(TEXT("2A 打至 -1"), FHeroKillBattleTestAccessor::ApplyDamageForTest(Battle, Dmg, Err));
			SubmitDying(Battle, 0, TEXT("Rescue"), P1);
			TestTrue(TEXT("2A 首桃后仍濒死且继续询问座位 0"), Battle.IsDying() && Battle.GetOpenRequest() != nullptr && Battle.GetOpenRequest()->ResponderSeat == 0);
			SubmitDying(Battle, 0, TEXT("Rescue"), P2);
			TestFalse(TEXT("2A 同人二桃救回结束濒死"), Battle.IsDying());
			TestEqual(TEXT("2A 救回后体力为 1"), Battle.FindPlayer(0)->CurrentHp, 1);
		}

		// 2B：0 给 1 桃后主动放弃让过 1，整轮有回复仍 <= 0 → 重开第 2 轮，0 再次获机会救回
		{
			FHeroKillBattle Battle;
			if (!TestTrue(TEXT("B81-2B 开局"), Battle.TryStart(Req, Err))) return false;
			const int32 P1 = GivePeach(Battle, 0);
			const int32 P2 = GivePeach(Battle, 0);
			FHeroKillDamageRequest Dmg{ 2, 0, 5, 0, 0 };
			TestTrue(TEXT("2B 打至 -1"), FHeroKillBattleTestAccessor::ApplyDamageForTest(Battle, Dmg, Err));
			SubmitDying(Battle, 0, TEXT("Rescue"), P1);
			SubmitDying(Battle, 0, TEXT("Pass")); // 主动让过
			SubmitDying(Battle, 1, TEXT("Pass")); // 1 也放弃，因本轮有回复 → 重开第 2 轮
			TestTrue(TEXT("2B 开启第 2 轮求药"), Battle.IsDying() && Battle.GetMatchOutcome() == EHeroKillMatchOutcome::None);
			SubmitDying(Battle, 0, TEXT("Rescue"), P2);
			TestFalse(TEXT("2B 第 2 轮由先前放弃者救回"), Battle.IsDying());
			TestEqual(TEXT("2B 救回后体力为 1"), Battle.FindPlayer(0)->CurrentHp, 1);
		}

		// 2C：整轮无回复 → 死亡终局
		{
			FHeroKillBattle Battle;
			if (!TestTrue(TEXT("B81-2C 开局"), Battle.TryStart(Req, Err))) return false;
			FHeroKillDamageRequest Dmg{ 2, 0, 5, 0, 0 };
			TestTrue(TEXT("2C 打至 -1"), FHeroKillBattleTestAccessor::ApplyDamageForTest(Battle, Dmg, Err));
			SubmitDying(Battle, 0, TEXT("Pass"));
			SubmitDying(Battle, 1, TEXT("Pass"));
			TestEqual(TEXT("2C 整轮无回复直接判 EnemyWin"), Battle.GetMatchOutcome(), EHeroKillMatchOutcome::EnemyWin);
		}
	}

	// ==================== 3. 修订版 B76：多目标锦囊发起者中途阵亡即停 ====================
	{
		FHeroKillBattleStartRequest Req = MakeCommonRequest(28103ULL);
		Req.FirstActiveSeat = 2;
		Req.Seats = {
			{ MakeHero(TEXT("A0")), EHeroKillBattleFaction::Ally, true, 1, 1, {} },
			{ MakeHero(TEXT("A1")), EHeroKillBattleFaction::Ally, false, 1, 1, {} },
			{ MakeHero(TEXT("E2")), EHeroKillBattleFaction::Enemy, false, 1, 1, {} },
			{ MakeHero(TEXT("E3")), EHeroKillBattleFaction::Enemy, false, 1, 1, {} }
		};
		FHeroKillBattle Battle;
		if (!TestTrue(TEXT("B76 四人局开局"), Battle.TryStart(Req, Err))) return false;
		EnterPlayPhase(Battle, Err);
		int32 TrickId = 0;
		for (int32 Id : Battle.GetZones().GetDrawPile())
		{
			const FHeroKillEntityCard* C = Battle.GetZones().FindEntityCard(Id);
			if (C != nullptr && C->CardId == TEXT("CARD_DRAW_TRICK"))
			{
				TrickId = Id;
				break;
			}
		}
		TestTrue(TEXT("摆锦囊到座位 2"), FHeroKillBattleTestAccessor::TryArrangeCards(Battle, { TrickId }, FHeroKillCardLocation::MakeDrawPile(), FHeroKillCardLocation::MakeHand(2), Err));
		TestTrue(TEXT("发起多目标锦囊（0 与 1）"), FHeroKillBattleTestAccessor::TryBeginTrickForTest(Battle, TrickId, { { 0, 0, 1, -1 }, { 1, 0, 1, -1 } }, { TEXT("CARD_NULLIFY") }, Err));
		const FHeroKillDecisionRequest* First = Battle.GetOpenRequest();
		if (!TestNotNull(TEXT("首问座位 0"), First)) return false;

		// 模拟发起者座位 2 在首目标响应前已阵亡
		FHeroKillBattleTestAccessor::FindPlayerMutable(Battle, 2)->bAlive = false;
		FHeroKillResponse Resolve0;
		Resolve0.BattleId = Battle.GetBattleId();
		Resolve0.RequestSeq = First->RequestSeq;
		Resolve0.ResponderSeat = First->ResponderSeat;
		Resolve0.Kind = First->Kind;
		Resolve0.ChosenAction = TEXT("Resolve");
		TestTrue(TEXT("处理首个目标后应按修订版 B76 中止剩余目标"), Battle.TrySubmitResponse(Resolve0, Err));
		TestNull(TEXT("修订版 B76 不再询问座位 1"), Battle.GetOpenRequest());
		TestEqual(TEXT("修订版 B76 事件栈已清空"), Battle.GetEventCount(), 0);
		TestTrue(TEXT("跳过日志包含 B76"), Battle.GetTrickSkipNotes().ContainsByPredicate([](const FString& Note)
		{
			return Note.Contains(TEXT("B76"));
		}));
	}

	// ==================== 4. B83/C6：真人阵亡立即判负且不执行死亡专属移牌 ====================
	{
		FHeroKillBattleStartRequest Req = MakeCommonRequest(28104ULL);
		Req.FirstActiveSeat = 2;
		Req.Seats = {
			{ MakeHero(TEXT("A0_HUMAN"), 1), EHeroKillBattleFaction::Ally, true, 1, 1, {} },
			{ MakeHero(TEXT("A1_ALLY"), 4), EHeroKillBattleFaction::Ally, false, 1, 1, {} },
			{ MakeHero(TEXT("E2_ENEMY"), 4), EHeroKillBattleFaction::Enemy, false, 1, 1, {} }
		};
		FHeroKillBattle Battle;
		if (!TestTrue(TEXT("B83 三人局开局"), Battle.TryStart(Req, Err))) return false;
		const int32 HumanHandBefore = Battle.GetZones().GetHandCards(0).Num();
		TestTrue(TEXT("真人开局持有手牌"), HumanHandBefore > 0);

		FHeroKillDamageRequest Lethal;
		Lethal.SourceSeat = 2;
		Lethal.TargetSeat = 0;
		Lethal.BaseDamage = 1;
		TestTrue(TEXT("击倒真人进入濒死"), FHeroKillBattleTestAccessor::ApplyDamageForTest(Battle, Lethal, Err));
		while (Battle.IsDying())
		{
			const FHeroKillDecisionRequest* R = Battle.GetOpenRequest();
			if (!TestNotNull(TEXT("求药请求"), R)) return false;
			FHeroKillResponse Pass;
			Pass.BattleId = Battle.GetBattleId();
			Pass.RequestSeq = R->RequestSeq;
			Pass.ResponderSeat = R->ResponderSeat;
			Pass.Kind = R->Kind;
			Pass.ChosenAction = TEXT("Pass");
			TestTrue(TEXT("无人救援放弃"), Battle.TrySubmitResponse(Pass, Err));
		}
		TestEqual(TEXT("真人阵亡立即判 EnemyWin（即便盟友 1 仍存活）"), Battle.GetMatchOutcome(), EHeroKillMatchOutcome::EnemyWin);
		TestEqual(TEXT("B83/C6 终止死亡专属移牌（真人手牌保留未清区）"), Battle.GetZones().GetHandCards(0).Num(), HumanHandBefore);
	}

	// ==================== 5. B83（S28-R1-02）：最后一名敌方阵亡判 AllyWin 前绝不清区（保留手牌/装备/判定） ====================
	{
		FHeroKillBattleStartRequest Req = MakeCommonRequest(28105ULL);
		Req.FirstActiveSeat = 0;
		Req.Seats = {
			{ MakeHero(TEXT("A0_HUMAN"), 4), EHeroKillBattleFaction::Ally, true, 1, 1, {} },
			{ MakeHero(TEXT("A1_ALLY"), 4), EHeroKillBattleFaction::Ally, false, 1, 1, {} },
			{ MakeHero(TEXT("E2_LAST"), 1), EHeroKillBattleFaction::Enemy, false, 1, 1, {} }
		};
		FHeroKillBattle Battle;
		if (!TestTrue(TEXT("B83 末敌三人局开局"), Battle.TryStart(Req, Err))) return false;
		// 给末敌 2 摆放 1 件装备与 1 张判定牌
		int32 EquipId = 0, JudgeId = 0;
		for (int32 Id : Battle.GetZones().GetDrawPile())
		{
			const FHeroKillEntityCard* C = Battle.GetZones().FindEntityCard(Id);
			if (C == nullptr) continue;
			if (EquipId == 0 && C->CardId == TEXT("CARD_WEAPON_3")) EquipId = Id;
			if (JudgeId == 0 && C->CardId == TEXT("CARD_DRAW_TRICK")) JudgeId = Id;
		}
		TestTrue(TEXT("摆装备到末敌 2"), FHeroKillBattleTestAccessor::TryArrangeCards(Battle, { EquipId }, FHeroKillCardLocation::MakeDrawPile(), FHeroKillCardLocation::MakeEquipment(2, EHeroKillEquipmentSlot::Weapon), Err));
		TestTrue(TEXT("摆判定牌到末敌 2"), FHeroKillBattleTestAccessor::TryArrangeCards(Battle, { JudgeId }, FHeroKillCardLocation::MakeDrawPile(), FHeroKillCardLocation::MakeJudgment(2), Err));
		const int32 EnemyHandBefore = Battle.GetZones().GetHandCards(2).Num();
		const int32 EnemyEquipBefore = Battle.GetZones().GetAllEquipmentCards(2).Num();
		const int32 EnemyJudgeBefore = Battle.GetZones().GetJudgmentCards(2).Num();
		TestTrue(TEXT("末敌三区均非空"), EnemyHandBefore > 0 && EnemyEquipBefore == 1 && EnemyJudgeBefore == 1);

		FHeroKillDamageRequest KillLast{ 0, 2, 1, 0, 0 };
		TestTrue(TEXT("击倒最后一名敌方进入濒死"), FHeroKillBattleTestAccessor::ApplyDamageForTest(Battle, KillLast, Err));
		while (Battle.IsDying())
		{
			const FHeroKillDecisionRequest* R = Battle.GetOpenRequest();
			if (!TestNotNull(TEXT("末敌求药请求"), R)) return false;
			FHeroKillResponse Pass{ Battle.GetBattleId(), R->RequestSeq, R->ResponderSeat, R->Kind, TEXT("Pass") };
			TestTrue(TEXT("末敌无人救援放弃"), Battle.TrySubmitResponse(Pass, Err));
		}
		TestEqual(TEXT("末敌阵亡判 AllyWin"), Battle.GetMatchOutcome(), EHeroKillMatchOutcome::AllyWin);
		TestEqual(TEXT("B83 末敌手牌未清区"), Battle.GetZones().GetHandCards(2).Num(), EnemyHandBefore);
		TestEqual(TEXT("B83 末敌装备未清区"), Battle.GetZones().GetAllEquipmentCards(2).Num(), EnemyEquipBefore);
		TestEqual(TEXT("B83 末敌判定牌未清区"), Battle.GetZones().GetJudgmentCards(2).Num(), EnemyJudgeBefore);
		TestTrue(TEXT("B83 记录终局中断日志"), Battle.GetTrickSkipNotes().ContainsByPredicate([](const FString& Note)
		{
			return Note.Contains(TEXT("B83"));
		}));
	}
	return true;
}
