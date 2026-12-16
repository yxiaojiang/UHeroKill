// 版权与工程归属：HeroKill
// 职责：覆盖 Step 19B 强类型技能 JSON 负例校验、真实对局双点独立技能重验（含零值不限与零消耗快照比对）及构建面板本机 Host 校验。
// 依赖：HeroKillCore、HeroKillData、UE 平台进程与自动化测试框架。
// 生命周期边界：仅在 Editor 测试模块运行，临时文件写于 Saved 临时目录并在用例结束前清理。

#include "Battle/HeroKillBattle.h"
#include "Battle/HeroKillBattleTestAccessor.h"
#include "Effects/HeroKillCardPlayDispatcher.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformProcess.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Skills/HeroKillSkillRegistry.h"
#include "StaticData/HeroKillGameDataStore.h"

namespace HeroKillS19BSkillTestInternal
{
	/** 将默认 GameData 目录复制到独立临时目录并覆盖指定子文件，用于原子拒载负例验证。 */
	static bool CopyGameDataWithOverride(
		const FString& TempRoot,
		const FString& RelativeOverridePath,
		const FString& OverrideContent)
	{
		IFileManager::Get().DeleteDirectory(*TempRoot, false, true);
		const FString SrcRoot = FPaths::Combine(FPaths::ProjectContentDir(), TEXT("GameData"));
		const TArray<FString> Files = {
			TEXT("Rules/demo_rules.json"),
			TEXT("Cards/demo_cards.json"),
			TEXT("Decks/demo_deck.json"),
			TEXT("Heroes/demo_heroes.json"),
			TEXT("Skills/demo_skills.json")
		};
		for (const FString& Rel : Files)
		{
			FString Text;
			if (!FFileHelper::LoadFileToString(Text, *FPaths::Combine(SrcRoot, Rel)))
			{
				return false;
			}
			const FString Dst = FPaths::Combine(TempRoot, Rel);
			if (!FFileHelper::SaveStringToFile(Text, *Dst, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
			{
				return false;
			}
		}
		const FString Target = FPaths::Combine(TempRoot, RelativeOverridePath);
		return FFileHelper::SaveStringToFile(OverrideContent, *Target, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS19BSkillRecheckTest,
	"HeroKill.S19B.Skill.StronglyTypedJsonAndRealtimeTwoPointRecheck",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 覆盖 Step 19B §3.2 全部核心契约：
 * 1. 非法 cost（非对象、负数、非法颜色）与非法 effect params 均整批拒载且旧快照完好；
 * 2. 真实对局双点独立重验：先通过 TryPrepareExecute，随后因移牌、死亡、禁用、颜色不足、回合/整局上限耗尽
 *    在 TryPrepareConfirm 时精准跳过，并核验零值/缺省不限与每次重验前/后即时零消耗快照。
 */
bool FHeroKillS19BSkillRecheckTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS19BSkillTestInternal;

	const FString SrcRoot = FPaths::Combine(FPaths::ProjectContentDir(), TEXT("GameData"));
	FHeroKillGameDataStore Store;
	const FHeroKillDataLoadResult Baseline = Store.ReloadBatch(SrcRoot, FHeroKillDataBatchRequest());
	if (!TestTrue(TEXT("基线演示数据应成功加载"), Baseline.bSuccess && Store.GetActiveSnapshot().IsValid()))
	{
		return false;
	}
	const TSharedPtr<const FHeroKillGameDataSnapshot> BaselineSnap = Store.GetActiveSnapshot();

	// 验证强类型解析已正确载入演示技能的 cost.RequiredColor 与 effects.params。
	const FHeroKillSkillDefinition* ConvertSkill = BaselineSnap->SkillsById.Find(TEXT("SKILL_DEMO_CONVERT_STRIKE"));
	TestNotNull(TEXT("应存在 SKILL_DEMO_CONVERT_STRIKE"), ConvertSkill);
	if (ConvertSkill != nullptr)
	{
		TestTrue(TEXT("演武化杀应启用颜色费用门槛"), ConvertSkill->Cost.bHasRequiredColor);
		TestEqual(TEXT("演武化杀颜色要求应为 Red"), ConvertSkill->Cost.RequiredColor, EHeroKillCardColor::Red);
		TestEqual(TEXT("演武化杀强类型效果数量应为 1"), ConvertSkill->Effects.Num(), 1);
	}

	// 1. 强类型负例注入：非对象 cost、负数 DiscardCount、非法颜色 Green、非法效果参数类型（布尔/数组），均拒载且旧快照不变。
	const FString TempRoot = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("TempS19BSkillNeg"));
	FString ValidSkillsJson;
	FFileHelper::LoadFileToString(ValidSkillsJson, *FPaths::Combine(SrcRoot, TEXT("Skills/demo_skills.json")));

	const TArray<TPair<FString, FString>> NegCases = {
		{ TEXT("非对象cost"), ValidSkillsJson.Replace(TEXT("{ \"CardCount\": 1, \"RequiredColor\": \"Red\" }"), TEXT("123")) },
		{ TEXT("负数DiscardCount"), ValidSkillsJson.Replace(TEXT("\"DiscardCount\": 1"), TEXT("\"DiscardCount\": -1")) },
		{ TEXT("非法颜色Green"), ValidSkillsJson.Replace(TEXT("\"RequiredColor\": \"Red\""), TEXT("\"RequiredColor\": \"Green\"")) },
		{ TEXT("非法效果参数类型数组"), ValidSkillsJson.Replace(TEXT("\"DrawCount\": 2"), TEXT("\"DrawCount\": [2]")) },
		{ TEXT("费用合计32位溢出"), ValidSkillsJson.Replace(TEXT("\"DiscardCount\": 1"), TEXT("\"CardCount\": 2147483647, \"DiscardCount\": 1")) }
	};
	for (const TPair<FString, FString>& Case : NegCases)
	{
		TestTrue(Case.Key + TEXT("准备临时文件"), CopyGameDataWithOverride(TempRoot, TEXT("Skills/demo_skills.json"), Case.Value));
		const FHeroKillDataLoadResult NegRes = Store.ReloadBatch(TempRoot, FHeroKillDataBatchRequest());
		TestFalse(Case.Key + TEXT("应整批拒载"), NegRes.bSuccess);
		TestTrue(Case.Key + TEXT("应产出结构化诊断"), NegRes.Diagnostics.Num() > 0);
		TestEqual(Case.Key + TEXT("拒载后旧快照指针保持不变"), Store.GetActiveSnapshot().Get(), BaselineSnap.Get());
	}
	IFileManager::Get().DeleteDirectory(*TempRoot, false, true);

	// 2. 真实对局双点独立重验（先通过出队重验，局面变化后再做确认重验）。
	FHeroKillBattleStartRequest Start;
	Start.BattleId = 19250ULL;
	Start.BattleSeed = 19250ULL;
	Start.RuleSetId = BaselineSnap->RuleSetId;
	Start.ContentVersion = BaselineSnap->ContentVersion;
	Start.CardsById = BaselineSnap->CardsById;
	Start.SkillsById = BaselineSnap->SkillsById;
	// 用无进攻上下文要求的同名夹具单独验证来源锚点，真实连击时点由 Step 22 覆盖。
	auto& EquipSkill = Start.SkillsById.FindChecked(TEXT("SKILL_DEMO_EQUIP_FOLLOWUP"));
	EquipSkill.Effects[0].HandlerId = TEXT("EFF_DRAW_CARDS");

	// 添加测试技能：整局限次技、独立禁用技、独立死亡技、未绑定自带技、以及费用合计溢出技。
	FHeroKillSkillDefinition MatchLimitSkill;
	MatchLimitSkill.SkillId = TEXT("SKILL_TEST_MATCH_LIMIT");
	MatchLimitSkill.Name = TEXT("测试整局限次技");
	MatchLimitSkill.TargetRule = TEXT("Other");
	MatchLimitSkill.ConditionIds = { TEXT("COND_OWNER_ALIVE"), TEXT("COND_SOURCE_PRESENT"), TEXT("COND_TARGET_LEGAL") };
	MatchLimitSkill.LimitPerTurn = 0;
	MatchLimitSkill.LimitPerMatch = 1;
	MatchLimitSkill.bEnabled = true;
	Start.SkillsById.Add(MatchLimitSkill.SkillId, MatchLimitSkill);

	FHeroKillSkillDefinition DisableSkill;
	DisableSkill.SkillId = TEXT("SKILL_TEST_DISABLE");
	DisableSkill.Name = TEXT("测试独立禁用技");
	DisableSkill.TargetRule = TEXT("None");
	DisableSkill.ConditionIds = { TEXT("COND_OWNER_ALIVE"), TEXT("COND_SOURCE_PRESENT") };
	DisableSkill.bEnabled = true;
	Start.SkillsById.Add(DisableSkill.SkillId, DisableSkill);

	FHeroKillSkillDefinition DeathSkill;
	DeathSkill.SkillId = TEXT("SKILL_TEST_DEATH");
	DeathSkill.Name = TEXT("测试独立死亡技");
	DeathSkill.TargetRule = TEXT("None");
	DeathSkill.ConditionIds = { TEXT("COND_OWNER_ALIVE"), TEXT("COND_SOURCE_PRESENT") };
	DeathSkill.bEnabled = true;
	Start.SkillsById.Add(DeathSkill.SkillId, DeathSkill);

	FHeroKillSkillDefinition UnboundInnateSkill;
	UnboundInnateSkill.SkillId = TEXT("SKILL_TEST_UNBOUND_INNATE");
	UnboundInnateSkill.Name = TEXT("测试未绑定自带技");
	UnboundInnateSkill.TargetRule = TEXT("None");
	UnboundInnateSkill.ConditionIds = { TEXT("COND_OWNER_ALIVE"), TEXT("COND_SOURCE_PRESENT") };
	UnboundInnateSkill.bEnabled = true;
	Start.SkillsById.Add(UnboundInnateSkill.SkillId, UnboundInnateSkill);

	FHeroKillSkillDefinition OverflowCostSkill;
	OverflowCostSkill.SkillId = TEXT("SKILL_TEST_COST_OVERFLOW");
	OverflowCostSkill.Name = TEXT("测试费用溢出技");
	OverflowCostSkill.TargetRule = TEXT("None");
	OverflowCostSkill.ConditionIds = { TEXT("COND_OWNER_ALIVE"), TEXT("COND_SOURCE_PRESENT") };
	OverflowCostSkill.Cost.CardCount = MAX_int32;
	OverflowCostSkill.Cost.DiscardCount = 1;
	OverflowCostSkill.bEnabled = true;
	Start.SkillsById.Add(OverflowCostSkill.SkillId, OverflowCostSkill);

	Start.Deck.DeckId = TEXT("DECK_19B_SKILL_RECHECK");
	Start.Deck.Name = TEXT("技能重验牌表");
	Start.Deck.Version = TEXT("0.1.0-test");
	Start.Deck.bShuffle = false;
	auto AddCard = [&](const TCHAR* CardId, EHeroKillCardSuit Suit, int32 RankNum)
	{
		FHeroKillDeckEntry E;
		E.CardId = CardId;
		E.Suit = Suit;
		FHeroKillCardRank::TryCreatePhysical(RankNum, E.Rank);
		E.Count = 1;
		Start.Deck.Entries.Add(E);
		++Start.Deck.ExpectedTotalCount;
	};
	AddCard(TEXT("CARD_DEMO_EQUIP_WEAPON_TRIGGER"), EHeroKillCardSuit::Club, 1); // 实体 1 发给座位 0 武器
	AddCard(TEXT("CARD_DEMO_DODGE"), EHeroKillCardSuit::Diamond, 2);             // 实体 2 发给座位 1
	AddCard(TEXT("CARD_DEMO_PEACH"), EHeroKillCardSuit::Heart, 6);               // 实体 3 发给座位 0 唯一红牌
	AddCard(TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Spade, 7);              // 实体 4 发给座位 1
	AddCard(TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Club, 8);               // 实体 5 由座位 0 摸入黑牌
	AddCard(TEXT("CARD_DEMO_STRIKE"), EHeroKillCardSuit::Spade, 9);              // 实体 6 留在摸牌堆

	Start.Seat0Hero.HeroId = TEXT("HERO_A");
	Start.Seat0Hero.Name = TEXT("甲");
	Start.Seat0Hero.MaxHp = 4;
	Start.Seat0Hero.InitialHp = 4;
	// 显式绑定座位 0 的合法自带技能（刻意不包含 SKILL_TEST_UNBOUND_INNATE，用于验证自带来源绑定）。
	Start.Seat0Hero.InnateSkillIds = {
		TEXT("SKILL_DEMO_CONVERT_STRIKE"),
		TEXT("SKILL_DEMO_ONCE_DRAW"),
		TEXT("SKILL_TEST_MATCH_LIMIT"),
		TEXT("SKILL_TEST_DISABLE"),
		TEXT("SKILL_TEST_DEATH"),
		TEXT("SKILL_TEST_COST_OVERFLOW")
	};
	Start.Seat1Hero = Start.Seat0Hero;
	Start.Seat1Hero.HeroId = TEXT("HERO_B");
	Start.Seat1Hero.Name = TEXT("乙");
	Start.Seat1Hero.InnateSkillIds.Reset();
	Start.OpeningCardsPerSeat = 2;
	Start.DrawPerTurn = 1;

	FHeroKillBattle Battle;
	FString Error;
	TestTrue(TEXT("技能重验局开局进入出牌阶段"),
		Battle.TryStart(Start, Error) && Battle.TryAdvancePhase(Error) && Battle.TryAdvancePhase(Error) && Battle.TryAdvancePhase(Error));
	// 座位 0 装备连锋刃（实体 1）。
	TestTrue(TEXT("座位 0 装备连锋刃"), FHeroKillCardPlayDispatcher::TryPlayCard(Battle, 0, 1, {}, Error));

	FHeroKillSkillRegistry Registry;
	FHeroKillSkillInstance EquipInst, ColorInst, TurnLimitInst, MatchLimitInst, DisableInst, DeathInst, UnboundInst, OverflowInst;
	TestTrue(TEXT("登记装备技能锚点"), Registry.TryRegisterWithAnchor(0, EHeroKillSkillInstanceSource::Equipment, TEXT("SKILL_DEMO_EQUIP_FOLLOWUP"), 1, FString(), EquipInst, Error));
	TestTrue(TEXT("登记红色费用技能"), Registry.TryRegister(0, EHeroKillSkillInstanceSource::Innate, TEXT("SKILL_DEMO_CONVERT_STRIKE"), ColorInst, Error));
	TestTrue(TEXT("登记每回合限次技能"), Registry.TryRegister(0, EHeroKillSkillInstanceSource::Innate, TEXT("SKILL_DEMO_ONCE_DRAW"), TurnLimitInst, Error));
	TestTrue(TEXT("登记整局限次技能"), Registry.TryRegister(0, EHeroKillSkillInstanceSource::Innate, TEXT("SKILL_TEST_MATCH_LIMIT"), MatchLimitInst, Error));
	TestTrue(TEXT("登记独立禁用技能"), Registry.TryRegister(0, EHeroKillSkillInstanceSource::Innate, TEXT("SKILL_TEST_DISABLE"), DisableInst, Error));
	TestTrue(TEXT("登记独立死亡技能"), Registry.TryRegister(0, EHeroKillSkillInstanceSource::Innate, TEXT("SKILL_TEST_DEATH"), DeathInst, Error));
	TestTrue(TEXT("登记未绑定自带技能"), Registry.TryRegister(0, EHeroKillSkillInstanceSource::Innate, TEXT("SKILL_TEST_UNBOUND_INNATE"), UnboundInst, Error));
	TestTrue(TEXT("登记费用溢出技能"), Registry.TryRegister(0, EHeroKillSkillInstanceSource::Innate, TEXT("SKILL_TEST_COST_OVERFLOW"), OverflowInst, Error));

	FHeroKillSkillQueue Queue;
	auto AddTrig = [&](const FHeroKillSkillInstance& Inst, int32 Idx)
	{
		FHeroKillSkillTrigger T;
		T.StableInstanceId = Inst.StableInstanceId;
		T.OwnerSeat = Inst.OwnerSeat;
		T.PhaseOrder = 0;
		T.Priority = 20 - Idx;
		T.SourceCategoryName = Inst.SourceCategoryName;
		T.DefId = Inst.DefId;
		T.EffectIndex = 0;
		Queue.Add(T);
	};
	AddTrig(EquipInst, 0);
	AddTrig(ColorInst, 1);
	AddTrig(TurnLimitInst, 2);
	AddTrig(MatchLimitInst, 3);
	AddTrig(DisableInst, 4);
	AddTrig(DeathInst, 5);
	AddTrig(UnboundInst, 6);
	AddTrig(OverflowInst, 7);
	Queue.Sort(0);

	FHeroKillSkillRecheckContext Ctx;
	Ctx.Battle = &Battle;
	Ctx.bHasTargetSeat = true;
	Ctx.TargetSeat = 1;
	FHeroKillSkillRecheckContext SelfCtx = Ctx;
	SelfCtx.TargetSeat = 0;

	// 完整全牌区快照：每次重验前后逐区核对实体列表（含顺序）、计次与技能随机流，杜绝等量换牌或他区变化漏检。
	struct FFullZoneSnapshot
	{
		TArray<int32> DrawPile;
		TArray<int32> DiscardPile;
		TArray<int32> RemovedPile;
		TArray<int32> Settlement;
		TArray<int32> Hand0;
		TArray<int32> Hand1;
		TArray<int32> Equip0;
		TArray<int32> Equip1;
		TArray<int32> Judge0;
		TArray<int32> Judge1;

		static FFullZoneSnapshot Capture(const FHeroKillBattle& InBattle)
		{
			FFullZoneSnapshot S;
			const FHeroKillCardZoneManager& Z = InBattle.GetZones();
			S.DrawPile = Z.GetDrawPile();
			S.DiscardPile = Z.GetDiscardPile();
			S.RemovedPile = Z.GetRemovedPile();
			S.Settlement = Z.GetSettlementPile();
			S.Hand0 = Z.GetHandCards(0);
			S.Hand1 = Z.GetHandCards(1);
			S.Equip0 = Z.GetAllEquipmentCards(0);
			S.Equip1 = Z.GetAllEquipmentCards(1);
			S.Judge0 = Z.GetJudgmentCards(0);
			S.Judge1 = Z.GetJudgmentCards(1);
			return S;
		}

		bool Equals(const FFullZoneSnapshot& Other) const
		{
			return DrawPile == Other.DrawPile
				&& DiscardPile == Other.DiscardPile
				&& RemovedPile == Other.RemovedPile
				&& Settlement == Other.Settlement
				&& Hand0 == Other.Hand0
				&& Hand1 == Other.Hand1
				&& Equip0 == Other.Equip0
				&& Equip1 == Other.Equip1
				&& Judge0 == Other.Judge0
				&& Judge1 == Other.Judge1;
		}
	};

	auto AssertZeroCostRecheck = [&](int32 QueueIdx, bool bConfirm, bool bExpectPass, const FHeroKillSkillRecheckContext& InCtx, const TCHAR* Label) -> FHeroKillSkillSkip
	{
		const FFullZoneSnapshot ZonesBefore = FFullZoneSnapshot::Capture(Battle);
		const uint64 SkillDrawsBefore = Battle.GetRng().GetSkillStream().GetRawDrawsConsumed();
		const uint64 InstId = Queue.GetOrdered()[QueueIdx].StableInstanceId;
		const int32 TurnUsedBefore = Registry.Find(InstId)->UsedThisTurn;
		const int32 MatchUsedBefore = Registry.Find(InstId)->UsedThisMatch;

		FHeroKillSkillSkip Skip;
		const bool bOk = bConfirm
			? Queue.TryPrepareConfirm(QueueIdx, Registry, InCtx, Skip)
			: Queue.TryPrepareExecute(QueueIdx, Registry, InCtx, Skip);
		TestEqual(Label, bOk, bExpectPass);
		TestTrue(FString(Label) + TEXT("全牌区内容与顺序零变更"), ZonesBefore.Equals(FFullZoneSnapshot::Capture(Battle)));
		TestEqual(FString(Label) + TEXT("不推进技能流"), Battle.GetRng().GetSkillStream().GetRawDrawsConsumed(), SkillDrawsBefore);
		TestEqual(FString(Label) + TEXT("不改本回合已用次数"), Registry.Find(InstId)->UsedThisTurn, TurnUsedBefore);
		TestEqual(FString(Label) + TEXT("不改整局已用次数"), Registry.Find(InstId)->UsedThisMatch, MatchUsedBefore);
		return Skip;
	};

	// (a) 费用合计溢出（CardCount=MAX_int32, DiscardCount=1）在出队与确认双点均须拒绝且零消耗。
	{
		const FHeroKillSkillSkip S1 = AssertZeroCostRecheck(7, false, false, Ctx, TEXT("费用溢出技在出队重验应拒绝"));
		TestTrue(TEXT("费用溢出出队原因应为手牌不足"), S1.Reason.Contains(TEXT("手牌张数不足")));
		const FHeroKillSkillSkip S2 = AssertZeroCostRecheck(7, true, false, Ctx, TEXT("费用溢出技在确认重验应拒绝"));
		TestTrue(TEXT("费用溢出确认原因应为手牌不足"), S2.Reason.Contains(TEXT("手牌张数不足")));
	}

	// (b) 未绑定自带来源技能在出队与确认双点均须以来源不在位拒绝。
	{
		const FHeroKillSkillSkip S1 = AssertZeroCostRecheck(6, false, false, Ctx, TEXT("未绑定自带技在出队重验应拒绝"));
		TestTrue(TEXT("未绑定自带技出队原因应为来源不在位"), S1.Reason.Contains(TEXT("来源已不在位")));
		const FHeroKillSkillSkip S2 = AssertZeroCostRecheck(6, true, false, Ctx, TEXT("未绑定自带技在确认重验应拒绝"));
		TestTrue(TEXT("未绑定自带技确认原因应为来源不在位"), S2.Reason.Contains(TEXT("来源已不在位")));
	}

	// (c) 缺少目标上下文时安全跳过且写明原因。
	{
		FHeroKillSkillRecheckContext NoTargetCtx = Ctx;
		NoTargetCtx.bHasTargetSeat = false;
		const FHeroKillSkillSkip NoTargetSkip = AssertZeroCostRecheck(3, false, false, NoTargetCtx, TEXT("缺目标上下文时出队重验应跳过"));
		TestTrue(TEXT("缺目标上下文原因准确"), NoTargetSkip.Reason.Contains(TEXT("缺少目标上下文")));
	}

	// (d) 零值/缺省不限契约：
	//     - SKILL_DEMO_CONVERT_STRIKE 的 LimitPerTurn=0 且 LimitPerMatch=0，写入高已用次数仍放行；
	//     - SKILL_DEMO_ONCE_DRAW 缺省整局上限（LimitPerMatch=0），写入高整局已用次数但本回合为 0 仍放行。
	TestTrue(TEXT("写入高已用次数测试零值不限"), Registry.TestOnly_SetUsageCount(ColorInst.StableInstanceId, 99, 99, Error));
	AssertZeroCostRecheck(1, false, true, Ctx, TEXT("零值不限技能在出队重验应通过"));
	TestTrue(TEXT("写入高整局已用次数测试缺省整局不限"), Registry.TestOnly_SetUsageCount(TurnLimitInst.StableInstanceId, 0, 99, Error));
	AssertZeroCostRecheck(2, false, true, SelfCtx, TEXT("缺省整局上限技能在出队重验应通过"));

	// (e) 逐项分离场景：每项均先通过出队重验，再仅改变该单一条件，随后断言确认重验精确跳过原因与零消耗：
	//     1. 整局上限耗尽（MatchLimitInst: LimitPerMatch=1）
	AssertZeroCostRecheck(3, false, true, Ctx, TEXT("整局限次技能未耗尽时出队应通过"));
	TestTrue(TEXT("置整局已用次数为 1"), Registry.TestOnly_SetUsageCount(MatchLimitInst.StableInstanceId, 0, 1, Error));
	{
		const FHeroKillSkillSkip S = AssertZeroCostRecheck(3, true, false, Ctx, TEXT("整局上限恰耗尽后确认重验应跳过"));
		TestTrue(TEXT("整局上限跳过原因准确"), S.Reason.Contains(TEXT("整局技能使用次数已耗尽")));
	}

	//     2. 每回合上限耗尽（TurnLimitInst: LimitPerTurn=1, LimitPerMatch=0）
	AssertZeroCostRecheck(2, false, true, SelfCtx, TEXT("回合限次技能未耗尽时出队应通过"));
	TestTrue(TEXT("置本回合已用次数为 1"), Registry.TestOnly_SetUsageCount(TurnLimitInst.StableInstanceId, 1, 99, Error));
	{
		const FHeroKillSkillSkip S = AssertZeroCostRecheck(2, true, false, SelfCtx, TEXT("回合上限恰耗尽后确认重验应跳过"));
		TestTrue(TEXT("回合上限跳过原因准确"), S.Reason.Contains(TEXT("本回合技能使用次数已耗尽")));
	}

	//     3. 独立禁用场景（DisableInst）
	AssertZeroCostRecheck(4, false, true, Ctx, TEXT("未禁用技能在出队重验应通过"));
	TestTrue(TEXT("禁用独立测试技能"), Registry.TryDisable(DisableInst.StableInstanceId, Error));
	{
		const FHeroKillSkillSkip S = AssertZeroCostRecheck(4, true, false, Ctx, TEXT("技能被禁用后确认重验应跳过"));
		TestTrue(TEXT("禁用跳过原因准确"), S.Reason.Contains(TEXT("技能已被禁用")));
	}

	//     4. 颜色费用不足场景（ColorInst）
	AssertZeroCostRecheck(1, false, true, Ctx, TEXT("持有红牌时颜色费用技出队应通过"));
	TestTrue(TEXT("移走座位 0 唯一红牌"), FHeroKillBattleTestAccessor::TryDiscardOneForTest(Battle, 0, EHeroKillCardZone::Hand, 3, 999ULL, Error));
	{
		const FHeroKillSkillSkip S = AssertZeroCostRecheck(1, true, false, Ctx, TEXT("唯一红牌移走后确认重验应因颜色不足跳过"));
		TestTrue(TEXT("颜色不足跳过原因准确"), S.Reason.Contains(TEXT("满足颜色要求的手牌张数不足")));
	}

	//     5. 装备来源离区场景（EquipInst）
	AssertZeroCostRecheck(0, false, true, Ctx, TEXT("装备在位时出队应通过"));
	TestTrue(TEXT("拆掉座位 0 装备连锋刃"), FHeroKillBattleTestAccessor::TryDiscardOneForTest(Battle, 0, EHeroKillCardZone::Equipment, 1, 1000ULL, Error));
	{
		const FHeroKillSkillSkip S = AssertZeroCostRecheck(0, true, false, Ctx, TEXT("装备离区后确认重验应跳过"));
		TestTrue(TEXT("装备离区跳过原因准确"), S.Reason.Contains(TEXT("来源已不在位")));
	}

	//     6. 独立持有者死亡场景（DeathInst，零费用且未禁用，唯一变化为座位 0 体力归零）
	AssertZeroCostRecheck(5, false, true, Ctx, TEXT("持有者存活时独立死亡技出队应通过"));
	TestTrue(TEXT("将持有者体力置 0 致死"), FHeroKillBattleTestAccessor::TrySetSeatHp(Battle, 0, 0, Error));
	{
		const FHeroKillSkillSkip S = AssertZeroCostRecheck(5, true, false, Ctx, TEXT("持有者死亡后确认重验应跳过"));
		TestTrue(TEXT("持有者死亡跳过原因准确"), S.Reason.Contains(TEXT("持有者已阵亡")));
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS19BBuildPanelHostTest,
	"HeroKill.S19B.Tools.BuildPanelLocalHostGuard",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 验证 Tools/Scripts/BuildPanelServer.py 的 GET / POST 本机 Host 头校验：
 * 仅放行带实际绑定端口的 127.0.0.1:<port> 与 localhost:<port>，伪造 Host 或错误端口返回 403。
 */
bool FHeroKillS19BBuildPanelHostTest::RunTest(const FString& Parameters)
{
	const FString ScriptDir = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectDir(), TEXT("Tools/Scripts")));
	const FString TempPy = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("TempS19BPanelHostTest.py")));
	const FString PyCode = FString::Printf(
		TEXT("import sys, threading, http.client\n"
		     "sys.path.insert(0, r'%s')\n"
		     "import BuildPanelServer as S\n"
		     "srv = S.ThreadingHTTPServer(('127.0.0.1', 0), S.BuildPanelHandler)\n"
		     "port = srv.server_port\n"
		     "t = threading.Thread(target=srv.serve_forever, daemon=True)\n"
		     "t.start()\n"
		     "def req(method, path, host, headers=None, body=b''):\n"
		     "    c = http.client.HTTPConnection('127.0.0.1', port, timeout=5)\n"
		     "    h = {'Host': host}\n"
		     "    if headers:\n"
		     "        h.update(headers)\n"
		     "    c.request(method, path, body=body, headers=h)\n"
		     "    r = c.getresponse()\n"
		     "    r.read()\n"
		     "    c.close()\n"
		     "    return r.status\n"
		     "codes = [\n"
		     "    req('GET', '/', f'127.0.0.1:{port}'),\n"
		     "    req('GET', '/api/status', f'localhost:{port}'),\n"
		     "    req('GET', '/', f'evil.example:{port}'),\n"
		     "    req('POST', '/api/run', '127.0.0.1:1', {'X-Panel-Token': S.PANEL_TOKEN, 'Content-Length': '2'}, b'{}'),\n"
		     "]\n"
		     "srv.shutdown()\n"
		     "srv.server_close()\n"
		     "print(codes)\n"
		     "sys.exit(0 if codes == [200, 200, 403, 403] else 1)\n"),
		*ScriptDir);
	TestTrue(TEXT("写入临时 Python 校验脚本"), FFileHelper::SaveStringToFile(PyCode, *TempPy, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM));

	int32 ReturnCode = -1;
	FString StdOut;
	FString StdErr;
	const bool bLaunched = FPlatformProcess::ExecProcess(
		TEXT("python"),
		*FString::Printf(TEXT("\"%s\""), *TempPy),
		&ReturnCode,
		&StdOut,
		&StdErr);
	IFileManager::Get().Delete(*TempPy, false, true);
	TestTrue(TEXT("应成功调用 python 执行构建面板 Host 校验测试"), bLaunched);
	TestEqual(FString::Printf(TEXT("Host 校验断言应通过（stdout=%s, stderr=%s）"), *StdOut.TrimStartAndEnd(), *StdErr.TrimStartAndEnd()), ReturnCode, 0);
	return true;
}
