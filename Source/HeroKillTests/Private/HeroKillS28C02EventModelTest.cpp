// 版权与工程归属：HeroKill
// 职责：全量核销 HK-CORE-006 Step 28C-02（02.01～02.12 共 12 行）强类型原子事件模型、三分离与观察者脱敏投影契约。
// 依赖：AutomationTest、HKAtomicEventModel.h。
// 生命周期边界：纯内存值类型测试，零 UObject、零 I/O。

#include "CoreMinimal.h"
#include "Kernel/HKAtomicEventModel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillS28C02Tests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C02_01Test, "HeroKill.S28C02.02_01.LegalSampleBuildAndImmutability", HeroKillS28C02Tests::Flags)
bool FHeroKillS28C02_01Test::RunTest(const FString& Parameters)
{
	FHKAtomicFactRecord Draft;
	Draft.BattleId = 10ULL;
	Draft.RootEventId = 1ULL;
	Draft.ParentEventId = 1ULL;
	Draft.EventId = 2ULL;
	Draft.FactId = 100ULL;
	Draft.Moment = EHKAtomicMoment::M02;
	Draft.UnitKind = EHKUnitKind::PerBatch;
	Draft.UnitIndex = 1ULL;
	Draft.FromZone = EHeroKillCardZone::Hand;
	Draft.FromOwnerSeat = 1;
	Draft.ToZone = EHeroKillCardZone::DiscardPile;
	Draft.EntityCardIds = { 101, 102 };

	FHKFrozenAtomicFact Sealed;
	FString Err;
	TestTrue(TEXT("合法移牌事实冻结封装成功"), FHKAtomicFactBuilder::TryFreezeBusinessFact(Draft, Sealed, Err));
	TestTrue(TEXT("只读封装有效"), Sealed.IsValid());
	TestEqual(TEXT("族归属 M"), Sealed.Get().Family, EHKAtomicFamily::M);
	TestEqual(TEXT("分类为后"), Sealed.Get().Category, EHKAtomicCategory::After);
	TestEqual(TEXT("因果号完整可恢复"), Sealed.GetEventId(), 2ULL);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C02_02Test, "HeroKill.S28C02.02_02.SourcelessLightningVsMissingAttackSource", HeroKillS28C02Tests::Flags)
bool FHeroKillS28C02_02Test::RunTest(const FString& Parameters)
{
	FHKAtomicFactRecord Lightning;
	Lightning.EventId = 1ULL;
	Lightning.FactId = 1ULL;
	Lightning.Moment = EHKAtomicMoment::H01;
	Lightning.Amount = 3;
	Lightning.Participants.bExplicitSourceless = true;
	Lightning.Participants.OriginalSourceSeat = INDEX_NONE;
	Lightning.Participants.FinalDamagedSeat = 2;

	FHKAtomicFactRecord Frozen;
	FString Err;
	TestTrue(TEXT("显式无源雷伤 H01 合法"), FHKAtomicFactBuilder::TryBuildBusinessFact(Lightning, Frozen, Err));

	FHKAtomicFactRecord BadAttack;
	BadAttack.EventId = 2ULL;
	BadAttack.FactId = 2ULL;
	BadAttack.Moment = EHKAtomicMoment::A07;
	BadAttack.Participants.ActorSeat = INDEX_NONE;
	TestFalse(TEXT("缺来源攻击必须拒绝，禁止借座位 0"), FHKAtomicFactBuilder::TryBuildBusinessFact(BadAttack, Frozen, Err));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C02_03Test, "HeroKill.S28C02.02_03.TwoBackingConvertAndZeroBackingVirtual", HeroKillS28C02Tests::Flags)
bool FHeroKillS28C02_03Test::RunTest(const FString& Parameters)
{
	FHKAtomicFactRecord TwoBacking;
	TwoBacking.EventId = 1ULL;
	TwoBacking.FactId = 1ULL;
	TwoBacking.LogicalCardId = 50ULL;
	TwoBacking.Moment = EHKAtomicMoment::C07;
	TwoBacking.Participants.ActorSeat = 1;
	TwoBacking.BackingCardIds = { 11, 12 };
	TwoBacking.bIsVirtualCard = true;
	FHKAtomicFactRecord FrozenA, FrozenB;
	FString Err;
	TestTrue(TEXT("双底牌有序转化合法"), FHKAtomicFactBuilder::TryBuildBusinessFact(TwoBacking, FrozenA, Err));
	TestEqual(TEXT("双底牌保持有序"), FrozenA.BackingCardIds[0], 11);
	TestEqual(TEXT("双底牌第二张保持有序"), FrozenA.BackingCardIds[1], 12);

	FHKAtomicFactRecord ZeroBacking = TwoBacking;
	ZeroBacking.FactId = 2ULL;
	ZeroBacking.LogicalCardId = 51ULL;
	ZeroBacking.BackingCardIds.Reset();
	TestTrue(TEXT("零底牌虚拟闪合法"), FHKAtomicFactBuilder::TryBuildBusinessFact(ZeroBacking, FrozenB, Err));
	TestEqual(TEXT("零底牌计数 0"), FrozenB.BackingCardIds.Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C02_04Test, "HeroKill.S28C02.02_04.RejectDuplicateEntityBadOwnerAndNegativeHeal", HeroKillS28C02Tests::Flags)
bool FHeroKillS28C02_04Test::RunTest(const FString& Parameters)
{
	FHKAtomicFactRecord Frozen;
	FString Err;

	FHKAtomicFactRecord Dup;
	Dup.EventId = 1ULL; Dup.FactId = 1ULL; Dup.Moment = EHKAtomicMoment::M02;
	Dup.FromZone = EHeroKillCardZone::Hand; Dup.FromOwnerSeat = 0;
	Dup.EntityCardIds = { 7, 7 };
	TestFalse(TEXT("重复实体必须拒绝"), FHKAtomicFactBuilder::TryBuildBusinessFact(Dup, Frozen, Err));

	FHKAtomicFactRecord BadOwner;
	BadOwner.EventId = 2ULL; BadOwner.FactId = 2ULL; BadOwner.Moment = EHKAtomicMoment::M02;
	BadOwner.FromZone = EHeroKillCardZone::Hand; BadOwner.FromOwnerSeat = INDEX_NONE;
	BadOwner.EntityCardIds = { 8 };
	TestFalse(TEXT("错误归属必须拒绝"), FHKAtomicFactBuilder::TryBuildBusinessFact(BadOwner, Frozen, Err));

	FHKAtomicFactRecord BadToOwner;
	BadToOwner.EventId = 4ULL; BadToOwner.FactId = 4ULL; BadToOwner.Moment = EHKAtomicMoment::M02;
	BadToOwner.FromZone = EHeroKillCardZone::DrawPile; BadToOwner.FromOwnerSeat = INDEX_NONE;
	BadToOwner.ToZone = EHeroKillCardZone::Hand; BadToOwner.ToOwnerSeat = INDEX_NONE;
	BadToOwner.EntityCardIds = { 9 };
	TestFalse(TEXT("公共区移入手牌缺少目的归属必须拒绝"), FHKAtomicFactBuilder::TryBuildBusinessFact(BadToOwner, Frozen, Err));

	FHKAtomicFactRecord NegHeal;
	NegHeal.EventId = 3ULL; NegHeal.FactId = 3ULL; NegHeal.Moment = EHKAtomicMoment::H15;
	NegHeal.Amount = -1;
	TestFalse(TEXT("负实回必须拒绝"), FHKAtomicFactBuilder::TryBuildBusinessFact(NegHeal, Frozen, Err));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C02_05Test, "HeroKill.S28C02.02_05.DrawTwoOneBatchVsTwoDrawOneBatches", HeroKillS28C02Tests::Flags)
bool FHeroKillS28C02_05Test::RunTest(const FString& Parameters)
{
	FHKAtomicFactRecord DrawTwo;
	DrawTwo.EventId = 1ULL; DrawTwo.FactId = 1ULL; DrawTwo.BusinessBatchId = 900ULL;
	DrawTwo.Moment = EHKAtomicMoment::D05; DrawTwo.EntityCardIds = { 1, 2 };
	FHKAtomicFactRecord FrozenTwo;
	FString Err;
	TestTrue(TEXT("一摸二构造成功"), FHKAtomicFactBuilder::TryBuildBusinessFact(DrawTwo, FrozenTwo, Err));
	TestEqual(TEXT("一批两张"), FrozenTwo.EntityCardIds.Num(), 2);

	FHKAtomicFactRecord DrawOneA = DrawTwo;
	DrawOneA.FactId = 2ULL; DrawOneA.BusinessBatchId = 901ULL; DrawOneA.EntityCardIds = { 3 };
	FHKAtomicFactRecord DrawOneB = DrawTwo;
	DrawOneB.FactId = 3ULL; DrawOneB.BusinessBatchId = 902ULL; DrawOneB.EntityCardIds = { 4 };
	FHKAtomicFactRecord FA, FB;
	TestTrue(TEXT("两次摸一 A 成功"), FHKAtomicFactBuilder::TryBuildBusinessFact(DrawOneA, FA, Err));
	TestTrue(TEXT("两次摸一 B 成功"), FHKAtomicFactBuilder::TryBuildBusinessFact(DrawOneB, FB, Err));
	TestNotEqual(TEXT("两次摸一批号不同"), FA.BusinessBatchId, FB.BusinessBatchId);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C02_06Test, "HeroKill.S28C02.02_06.TwoPointDamageSharedDamageIdProjections", HeroKillS28C02Tests::Flags)
bool FHeroKillS28C02_06Test::RunTest(const FString& Parameters)
{
	FHKFactParticipants Parts;
	Parts.OriginalSourceSeat = 0;
	Parts.AffectedSeat = 1;
	Parts.FinalDamagedSeat = 1;
	TArray<FHKAtomicFactRecord> Projs;
	FString Err;
	TestTrue(TEXT("2点单笔伤害投影构造成功"), FHKAtomicFactBuilder::TryBuildMultiPointDamageProjections(1ULL, 1ULL, 1ULL, 2ULL, 777ULL, 10ULL, Parts, 2, Projs, Err));
	TestEqual(TEXT("包含 H07/H08/H09/H10 四投影"), Projs.Num(), 4);
	for (const FHKAtomicFactRecord& P : Projs)
	{
		TestEqual(TEXT("共享同一 DamageId"), P.DamageId, 777ULL);
		TestEqual(TEXT("包含 2 点索引"), P.PointIndices.Num(), 2);
	}
	// 验证按点展开产生 2 个独立单位索引，按笔展开仅 1 个单位索引（M2-R1-02）
	TArray<uint64> PerPtUnits, PerEvtUnits;
	FHKAtomicFactBuilder::ExpandUnitIndicesForFact(Projs[2], EHKUnitKind::PerDamagePoint, PerPtUnits);
	FHKAtomicFactBuilder::ExpandUnitIndicesForFact(Projs[2], EHKUnitKind::PerDamageEvent, PerEvtUnits);
	TestEqual(TEXT("2点伤害按点展开为 2 个单位"), PerPtUnits.Num(), 2);
	TestEqual(TEXT("2点伤害按笔展开为 1 个单位"), PerEvtUnits.Num(), 1);
	TestEqual(TEXT("按笔单位索引等于 DamageId"), PerEvtUnits[0], 777ULL);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C02_07Test, "HeroKill.S28C02.02_07.OverlappingTargetsKeepDistinctTargetItemIds", HeroKillS28C02Tests::Flags)
bool FHeroKillS28C02_07Test::RunTest(const FString& Parameters)
{
	FHKAtomicFactRecord Item1;
	Item1.EventId = 1ULL; Item1.FactId = 1ULL; Item1.TargetItemId = 1001ULL;
	Item1.Moment = EHKAtomicMoment::A06; Item1.Participants.AffectedSeat = 3;
	FHKAtomicFactRecord Item2 = Item1;
	Item2.FactId = 2ULL; Item2.TargetItemId = 1002ULL;
	FHKAtomicFactRecord F1, F2;
	FString Err;
	TestTrue(TEXT("重叠目标 1 构造成功"), FHKAtomicFactBuilder::TryBuildBusinessFact(Item1, F1, Err));
	TestTrue(TEXT("重叠目标 2 构造成功"), FHKAtomicFactBuilder::TryBuildBusinessFact(Item2, F2, Err));
	TestEqual(TEXT("席位相同"), F1.Participants.AffectedSeat, F2.Participants.AffectedSeat);
	TestNotEqual(TEXT("目标项号必须不同"), F1.TargetItemId, F2.TargetItemId);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C02_08Test, "HeroKill.S28C02.02_08.LegacyTimingAndTestFactBoundary", HeroKillS28C02Tests::Flags)
bool FHeroKillS28C02_08Test::RunTest(const FString& Parameters)
{
	EHKAtomicMoment Parsed = EHKAtomicMoment::None;
	bool bEmptyActive = false;
	FString Err;
	TestTrue(TEXT("空时机按主动技语义保留"), FHKAtomicCatalog::TryParseBusinessTiming(TEXT(""), Parsed, bEmptyActive, Err));
	TestTrue(TEXT("ActivePlayPhase 不作为自动事件监听"), FHKAtomicCatalog::TryParseBusinessTiming(TEXT("ActivePlayPhase"), Parsed, bEmptyActive, Err) && bEmptyActive);
	TestTrue(TEXT("AfterDealDamage 兼容 H08"), FHKAtomicCatalog::TryParseBusinessTiming(TEXT("AfterDealDamage"), Parsed, bEmptyActive, Err) && Parsed == EHKAtomicMoment::H08);
	TestTrue(TEXT("AfterTakeDamage 兼容 H09"), FHKAtomicCatalog::TryParseBusinessTiming(TEXT("AfterTakeDamage"), Parsed, bEmptyActive, Err) && Parsed == EHKAtomicMoment::H09);
	FHKAtomicCatalog::TryParseBusinessTiming(TEXT(""), Parsed, bEmptyActive, Err);
	TestTrue(TEXT("空串标记 bEmptyActive"), bEmptyActive);
	TestTrue(TEXT("旧 OnStrikeHit 映射为 A15"), FHKAtomicCatalog::TryParseBusinessTiming(TEXT("OnStrikeHit"), Parsed, bEmptyActive, Err));
	TestEqual(TEXT("OnStrikeHit == A15"), Parsed, EHKAtomicMoment::A15);
	TestTrue(TEXT("demo_skills.json 的 BeforeStrikeDamage 映射为 H02"), FHKAtomicCatalog::TryParseBusinessTiming(TEXT("BeforeStrikeDamage"), Parsed, bEmptyActive, Err));
	TestEqual(TEXT("BeforeStrikeDamage == H02"), Parsed, EHKAtomicMoment::H02);
	TestTrue(TEXT("demo_skills.json 的 AfterStrikeDefended 映射为 A14"), FHKAtomicCatalog::TryParseBusinessTiming(TEXT("AfterStrikeDefended"), Parsed, bEmptyActive, Err));
	TestEqual(TEXT("AfterStrikeDefended == A14"), Parsed, EHKAtomicMoment::A14);
	TestFalse(TEXT("非法时机名称拒绝"), FHKAtomicCatalog::TryParseBusinessTiming(TEXT("OnUnknownBogusTiming"), Parsed, bEmptyActive, Err));
	TestFalse(TEXT("测试保留时机在业务解析中拒绝"), FHKAtomicCatalog::TryParseBusinessTiming(TEXT("TIMING_TEST_CUSTOM"), Parsed, bEmptyActive, Err));

	FHKAtomicFactRecord BadBiz;
	BadBiz.EventId = 1ULL; BadBiz.FactId = 1ULL; BadBiz.Moment = EHKAtomicMoment::TestControlledFact;
	FHKAtomicFactRecord Out;
	TestFalse(TEXT("业务构造入口拒绝 TestControlledFact"), FHKAtomicFactBuilder::TryBuildBusinessFact(BadBiz, Out, Err));
	TestEqual(TEXT("目录仍精确为 164 项"), FHKAtomicCatalog::GetAllEntries().Num(), 164);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C02_09Test, "HeroKill.S28C02.02_09.ValueStabilityAfterContainerRelease", HeroKillS28C02Tests::Flags)
bool FHeroKillS28C02_09Test::RunTest(const FString& Parameters)
{
	FHKAtomicFactRecord Saved;
	{
		TArray<FHKAtomicFactRecord> Temp;
		FHKAtomicFactRecord Draft;
		Draft.EventId = 9ULL; Draft.FactId = 99ULL; Draft.Moment = EHKAtomicMoment::D05;
		Draft.EntityCardIds = { 41, 42 };
		FString Err;
		FHKAtomicFactRecord Frozen;
		TestTrue(TEXT("临时容器内构造成功"), FHKAtomicFactBuilder::TryBuildBusinessFact(Draft, Frozen, Err));
		Temp.Add(Frozen);
		Saved = Temp[0];
	}
	TestEqual(TEXT("原容器释放后 FactId 稳定"), Saved.FactId, 99ULL);
	TestEqual(TEXT("原容器释放后实体值稳定"), Saved.EntityCardIds.Num(), 2);
	TestEqual(TEXT("实体 0 值不变"), Saved.EntityCardIds[0], 41);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C02_10Test, "HeroKill.S28C02.02_10.ObserverMaskedProjectionZeroLeak", HeroKillS28C02Tests::Flags)
bool FHeroKillS28C02_10Test::RunTest(const FString& Parameters)
{
	FHKAtomicFactRecord Draft;
	Draft.EventId = 5ULL; Draft.FactId = 55ULL; Draft.Moment = EHKAtomicMoment::D05;
	Draft.ToOwnerSeat = 1; Draft.bIsPublicCard = false; Draft.EntityCardIds = { 301, 302 };
	FHKAtomicFactRecord Frozen;
	FString Err;
	TestTrue(TEXT("暗摸事实构造成功"), FHKAtomicFactBuilder::TryBuildBusinessFact(Draft, Frozen, Err));

	const FHKMaskedFactView SelfView = FHKAtomicFactBuilder::ProjectForObserver(Frozen, 1);
	const FHKMaskedFactView OppView = FHKAtomicFactBuilder::ProjectForObserver(Frozen, 2);
	const FHKMaskedFactView BystanderView = FHKAtomicFactBuilder::ProjectForObserver(Frozen, 4);
	TestEqual(TEXT("本人可见 2 张暗牌实体"), SelfView.VisibleEntityCardIds.Num(), 2);
	TestEqual(TEXT("对手不可见暗牌实体"), OppView.VisibleEntityCardIds.Num(), 0);
	TestEqual(TEXT("旁观不可见暗牌实体"), BystanderView.VisibleEntityCardIds.Num(), 0);
	TestEqual(TEXT("公开张数仍可见"), OppView.CardCount, 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C02_11Test, "HeroKill.S28C02.02_11.ThreeWaySeparationSelfTargetOnOtherDamage", HeroKillS28C02Tests::Flags)
bool FHeroKillS28C02_11Test::RunTest(const FString& Parameters)
{
	FHKFactParticipants Parts;
	Parts.OriginalSourceSeat = 0; // 甲
	Parts.AffectedSeat = 1;       // 乙
	Parts.FinalDamagedSeat = 1;
	const int32 OwnerC = 2;       // 丙

	TestTrue(TEXT("丙以 AnySeat 匹配甲伤乙"), FHKAtomicFactBuilder::DoesOwnerMatchSubscription(Parts, OwnerC, EHKSubscriptionRelation::AnySeat));
	int32 EffectSeat = INDEX_NONE;
	bool bDeferred = false;
	TestTrue(TEXT("丙效果目标 Self 解析为丙"), FHKAtomicFactBuilder::TryResolveEffectTarget(Parts, OwnerC, EHKEffectTargetRule::Self, EffectSeat, bDeferred));
	TestEqual(TEXT("效果席为丙(2)"), EffectSeat, OwnerC);
	TestEqual(TEXT("历史事实受伤席仍为乙(1)，绝不串写"), Parts.AffectedSeat, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C02_12Test, "HeroKill.S28C02.02_12.SourcelessDeferredTargetAndSameSeatDedup", HeroKillS28C02Tests::Flags)
bool FHeroKillS28C02_12Test::RunTest(const FString& Parameters)
{
	FHKFactParticipants Sourceless;
	Sourceless.bExplicitSourceless = true;
	Sourceless.OriginalSourceSeat = INDEX_NONE;
	Sourceless.AffectedSeat = 1;
	Sourceless.FinalDamagedSeat = 1;

	int32 Target = INDEX_NONE;
	bool bDeferred = false;
	TestFalse(TEXT("无源伤害取 FactOriginalSource 必须跳过，绝不伪造目标"),
		FHKAtomicFactBuilder::TryResolveEffectTarget(Sourceless, 2, EHKEffectTargetRule::FactOriginalSource, Target, bDeferred));
	TestTrue(TEXT("延后选人保留未定状态且不改历史"),
		FHKAtomicFactBuilder::TryResolveEffectTarget(Sourceless, 2, EHKEffectTargetRule::DeferredSelect, Target, bDeferred));
	TestTrue(TEXT("延后标记为 true"), bDeferred);
	TestEqual(TEXT("历史受伤席未改变"), Sourceless.AffectedSeat, 1);

	// 同一机会键去重（同席多角色命中同一规则同一单位仅给 1 个机会）
	TSet<FHKOpportunityKey> Keys;
	FHKOpportunityKey K1{ 10ULL, EHKAtomicMoment::H09, 5ULL, 1U, 0, EHKUnitKind::PerDamageEvent, 1ULL };
	FHKOpportunityKey K2 = K1;
	Keys.Add(K1);
	Keys.Add(K2);
	TestEqual(TEXT("同规则同单位去重为 1 个机会"), Keys.Num(), 1);
	return true;
}

#endif
