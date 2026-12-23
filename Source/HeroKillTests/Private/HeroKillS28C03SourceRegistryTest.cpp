// 版权与工程归属：HeroKill
// 职责：全量核销 HK-CORE-006 Step 28C-03（03.01～03.13 共 13 行）全场监听注册表 HKSourceRegistry 生命周期与三分离候选收集契约。
// 依赖：AutomationTest、HKSourceRegistry.h。
// 生命周期边界：纯内存测试，零 UObject、零随机流消耗。

#include "CoreMinimal.h"
#include "Kernel/HKControlledNestingKernel.h"
#include "Kernel/HKSourceRegistry.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HeroKillS28C03Tests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	FHKAtomicFactRecord MakeDamageFact(uint64 FactId, uint64 CommitSeq, int32 SrcSeat, int32 OrigVictim, int32 FinalVictim, bool bSourceless = false)
	{
		FHKAtomicFactRecord Draft;
		Draft.BattleId = 1ULL;
		Draft.RootEventId = 1ULL;
		Draft.EventId = FactId;
		Draft.FactId = FactId;
		Draft.CommitSeq = CommitSeq;
		Draft.Moment = EHKAtomicMoment::H09;
		Draft.Amount = 1;
		Draft.Participants.ActorSeat = SrcSeat;
		Draft.Participants.OriginalSourceSeat = bSourceless ? INDEX_NONE : SrcSeat;
		Draft.Participants.AffectedSeat = OrigVictim;
		Draft.Participants.FinalDamagedSeat = FinalVictim;
		Draft.Participants.bExplicitSourceless = bSourceless;
		FHKAtomicFactRecord Frozen;
		FString Err;
		FHKAtomicFactBuilder::TryBuildBusinessFact(Draft, Frozen, Err);
		return Frozen;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C03_01Test, "HeroKill.S28C03.03_01.SevenSeatRemoteListenerNoFactionFilter", HeroKillS28C03Tests::Flags)
bool FHeroKillS28C03_01Test::RunTest(const FString& Parameters)
{
	FHKSourceRegistry Reg;
	FHKSourceRegistrationSpec Spec;
	Spec.OwnerSeat = 4;
	Spec.SkillId = TEXT("REMOTE_WATCH");
	Spec.ListenMoment = EHKAtomicMoment::H09;
	Spec.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
	Spec.EffectTargetRule = EHKEffectTargetRule::Self;
	uint64 Id = 0ULL; uint32 Gen = 0U; FString Err;
	TestTrue(TEXT("远席 4 注册成功"), Reg.TryRegisterSource(Spec, 1ULL, Id, Gen, Err));

	const FHKAtomicFactRecord Fact = HeroKillS28C03Tests::MakeDamageFact(10ULL, 2ULL, 6, 2, 2);
	TArray<FHKCandidateEntry> Cands; TArray<FHKCandidateExclusion> Excls;
	Reg.CollectCandidates(Fact, 7, Cands, Excls);
	TestEqual(TEXT("远席 4 在候选中"), Cands.Num(), 1);
	TestEqual(TEXT("候选席位为 4"), Cands[0].OwnerSeat, 4);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C03_02Test, "HeroKill.S28C03.03_02.FiveSourceCategoriesDistinguishable", HeroKillS28C03Tests::Flags)
bool FHeroKillS28C03_02Test::RunTest(const FString& Parameters)
{
	FHKSourceRegistry Reg;
	const EHKSourceCategory Cats[5] = {
		EHKSourceCategory::Innate, EHKSourceCategory::MainSeal, EHKSourceCategory::Equipment,
		EHKSourceCategory::Status, EHKSourceCategory::IndependentSupportSeal
	};
	for (int32 i = 0; i < 5; ++i)
	{
		FHKSourceRegistrationSpec Spec;
		Spec.OwnerSeat = 0;
		Spec.SkillId = FString::Printf(TEXT("SRC_%d"), i);
		Spec.Category = Cats[i];
		Spec.AnchorKey = FString::Printf(TEXT("ANCHOR_%d"), i);
		Spec.ListenMoment = EHKAtomicMoment::H09;
		uint64 Id = 0ULL; uint32 Gen = 0U; FString Err;
		TestTrue(TEXT("五类来源注册成功"), Reg.TryRegisterSource(Spec, 1ULL, Id, Gen, Err));
		const FHKSourceInstance* Inst = Reg.FindInstance(Id);
		TestNotNull(TEXT("可按实例号查回"), Inst);
		if (Inst) TestEqual(TEXT("来源类别精确区分"), Inst->Spec.Category, Cats[i]);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C03_03Test, "HeroKill.S28C03.03_03.SameSkillDifferentOwnersIndependent", HeroKillS28C03Tests::Flags)
bool FHeroKillS28C03_03Test::RunTest(const FString& Parameters)
{
	FHKSourceRegistry Reg;
	FHKSourceRegistrationSpec S0, S3;
	S0.OwnerSeat = 0; S0.SkillId = TEXT("SHARED_SKILL"); S0.ListenMoment = EHKAtomicMoment::H09;
	S3 = S0; S3.OwnerSeat = 3;
	uint64 Id0 = 0ULL, Id3 = 0ULL; uint32 G0 = 0U, G3 = 0U; FString Err;
	TestTrue(TEXT("席 0 注册"), Reg.TryRegisterSource(S0, 1ULL, Id0, G0, Err));
	TestTrue(TEXT("席 3 注册同名技能"), Reg.TryRegisterSource(S3, 1ULL, Id3, G3, Err));
	TestNotEqual(TEXT("不同持有者实例号独立"), Id0, Id3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C03_04Test, "HeroKill.S28C03.03_04.RejectDuplicateAndBadAnchorZeroMutation", HeroKillS28C03Tests::Flags)
bool FHeroKillS28C03_04Test::RunTest(const FString& Parameters)
{
	FHKSourceRegistry Reg;
	FHKSourceRegistrationSpec Good;
	Good.OwnerSeat = 0; Good.SkillId = TEXT("UNIQUE_SK"); Good.SameNamePolicy = EHKSourceMergePolicy::Reject;
	uint64 Id = 0ULL; uint32 Gen = 0U; FString Err;
	TestTrue(TEXT("首次注册成功"), Reg.TryRegisterSource(Good, 1ULL, Id, Gen, Err));
	TestFalse(TEXT("同主重复注册必须拒绝"), Reg.TryRegisterSource(Good, 2ULL, Id, Gen, Err));

	// 既有 Reject 策略不得被新来者以 Merge 或 Independent 绕过（M2-R1-03）
	FHKSourceRegistrationSpec BypassMerge = Good;
	BypassMerge.SameNamePolicy = EHKSourceMergePolicy::Merge;
	BypassMerge.ContributorId = TEXT("BYPASS_C");
	TestFalse(TEXT("既有 Reject 不得被 Merge 绕过"), Reg.TryRegisterSource(BypassMerge, 2ULL, Id, Gen, Err));
	FHKSourceRegistrationSpec BypassIndep = Good;
	BypassIndep.SameNamePolicy = EHKSourceMergePolicy::Independent;
	TestFalse(TEXT("既有 Reject 不得被 Independent 绕过"), Reg.TryRegisterSource(BypassIndep, 2ULL, Id, Gen, Err));

	FHKSourceRegistrationSpec BadAnchor;
	BadAnchor.OwnerSeat = 0; BadAnchor.SkillId = TEXT("EQUIP_NO_ANCHOR"); BadAnchor.Category = EHKSourceCategory::Equipment;
	TestFalse(TEXT("装备缺锚点必须拒绝"), Reg.TryRegisterSource(BadAnchor, 2ULL, Id, Gen, Err));
	TestEqual(TEXT("拒绝后原表长度不变"), Reg.GetAllInstances().Num(), 1);

	// 查/记时刻禁止作为事件监听注册，同槽替换失败必须保全旧来源与日志（M2-R1-03）
	FHKSourceRegistrationSpec QueryListen;
	QueryListen.OwnerSeat = 0; QueryListen.SkillId = TEXT("QUERY_BAD"); QueryListen.ListenMoment = EHKAtomicMoment::T12;
	TestFalse(TEXT("事件监听禁止订阅查类时刻 T12"), Reg.TryRegisterSource(QueryListen, 2ULL, Id, Gen, Err));

	FHKSourceRegistrationSpec EquipOk;
	EquipOk.OwnerSeat = 0; EquipOk.SkillId = TEXT("EQ_GOOD"); EquipOk.Category = EHKSourceCategory::Equipment;
	EquipOk.AnchorKey = TEXT("WEAPON"); EquipOk.ListenMoment = EHKAtomicMoment::M13;
	uint64 EqId = 0ULL; uint32 EqGen = 0U;
	TestTrue(TEXT("合法装备注册"), Reg.TryRegisterSource(EquipOk, 3ULL, EqId, EqGen, Err));
	const int32 LogBefore = Reg.GetLifecycleLog().Num();

	FHKSourceRegistrationSpec BadReplace = EquipOk;
	BadReplace.SkillId = TEXT(""); // 空 SkillId 触发失败
	uint64 OldId = 0ULL, NewId = 0ULL; uint32 NewGen = 0U;
	TestFalse(TEXT("非法替换必须拒绝"), Reg.TryReplaceAnchorSource(0, TEXT("WEAPON"), BadReplace, 4ULL, OldId, NewId, NewGen, Err));
	TestTrue(TEXT("替换失败后旧装备依然活跃"), Reg.FindInstance(EqId) != nullptr && Reg.FindInstance(EqId)->bActive);
	TestEqual(TEXT("替换失败零 S02 日志写入"), Reg.GetLifecycleLog().Num(), LogBefore);
	FHKSourceRegistrationSpec MergeOther = EquipOk;
	MergeOther.AnchorKey = TEXT("ARMOR"); MergeOther.SkillId = TEXT("MERGE_OTHER");
	MergeOther.SameNamePolicy = EHKSourceMergePolicy::Merge; MergeOther.ContributorId = TEXT("SHARED");
	TestTrue(TEXT("另一槽合并来源注册"), Reg.TryRegisterSource(MergeOther, 4ULL, Id, Gen, Err));
	FHKSourceRegistrationSpec ConflictReplacement = MergeOther;
	ConflictReplacement.AnchorKey = TEXT("WEAPON");
	const int32 LogBeforeConflict = Reg.GetLifecycleLog().Num();
	TestFalse(TEXT("重复合并贡献者导致同槽替换拒绝"), Reg.TryReplaceAnchorSource(0, TEXT("WEAPON"), ConflictReplacement, 5ULL, OldId, NewId, NewGen, Err));
	TestTrue(TEXT("合并冲突保留原装备"), Reg.FindInstance(EqId) != nullptr && Reg.FindInstance(EqId)->bActive);
	TestEqual(TEXT("合并冲突零日志变更"), Reg.GetLifecycleLog().Num(), LogBeforeConflict);

	// 既有 Merge 不得与新来者 Independent 冲突；同槽替换不得绕过其他槽位既有 Reject（M2-R1-03）
	FHKSourceRegistrationSpec PolicyConflictReg = MergeOther;
	PolicyConflictReg.SameNamePolicy = EHKSourceMergePolicy::Independent;
	TestFalse(TEXT("既有 Merge 拒绝新来者 Independent 策略冲突"), Reg.TryRegisterSource(PolicyConflictReg, 5ULL, Id, Gen, Err));

	FHKSourceRegistrationSpec RejectOther = EquipOk;
	RejectOther.AnchorKey = TEXT("HORSE"); RejectOther.SkillId = TEXT("REJECT_OTHER");
	RejectOther.SameNamePolicy = EHKSourceMergePolicy::Reject;
	TestTrue(TEXT("另一槽 Reject 来源注册"), Reg.TryRegisterSource(RejectOther, 5ULL, Id, Gen, Err));
	const int32 LogBeforeRejectReplace = Reg.GetLifecycleLog().Num();

	FHKSourceRegistrationSpec ReplaceBypassMerge = RejectOther;
	ReplaceBypassMerge.AnchorKey = TEXT("WEAPON");
	ReplaceBypassMerge.SameNamePolicy = EHKSourceMergePolicy::Merge;
	ReplaceBypassMerge.ContributorId = TEXT("WEAPON_C");
	TestFalse(TEXT("同槽替换以 Merge 绕过既有 Reject 必须拒绝"), Reg.TryReplaceAnchorSource(0, TEXT("WEAPON"), ReplaceBypassMerge, 6ULL, OldId, NewId, NewGen, Err));

	FHKSourceRegistrationSpec ReplaceBypassIndep = RejectOther;
	ReplaceBypassIndep.AnchorKey = TEXT("WEAPON");
	ReplaceBypassIndep.SameNamePolicy = EHKSourceMergePolicy::Independent;
	TestFalse(TEXT("同槽替换以 Independent 绕过既有 Reject 必须拒绝"), Reg.TryReplaceAnchorSource(0, TEXT("WEAPON"), ReplaceBypassIndep, 6ULL, OldId, NewId, NewGen, Err));

	FHKSourceRegistrationSpec ReplacePolicyConflict = MergeOther;
	ReplacePolicyConflict.AnchorKey = TEXT("WEAPON");
	ReplacePolicyConflict.SameNamePolicy = EHKSourceMergePolicy::Independent;
	TestFalse(TEXT("同槽替换策略冲突必须拒绝"), Reg.TryReplaceAnchorSource(0, TEXT("WEAPON"), ReplacePolicyConflict, 6ULL, OldId, NewId, NewGen, Err));
	TestTrue(TEXT("策略冲突后原装备依然活跃"), Reg.FindInstance(EqId) != nullptr && Reg.FindInstance(EqId)->bActive);
	TestEqual(TEXT("策略冲突零日志变更"), Reg.GetLifecycleLog().Num(), LogBeforeRejectReplace);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C03_05Test, "HeroKill.S28C03.03_05.MergeTwoContributorsDeactivateOnlyOnLast", HeroKillS28C03Tests::Flags)
bool FHeroKillS28C03_05Test::RunTest(const FString& Parameters)
{
	FHKSourceRegistry Reg;
	FHKSourceRegistrationSpec S1;
	S1.OwnerSeat = 1; S1.SkillId = TEXT("MERGED_SK"); S1.SameNamePolicy = EHKSourceMergePolicy::Merge; S1.ContributorId = TEXT("C1");
	FHKSourceRegistrationSpec S2 = S1; S2.ContributorId = TEXT("C2");
	uint64 Id1 = 0ULL, Id2 = 0ULL; uint32 G1 = 0U, G2 = 0U; FString Err;
	TestTrue(TEXT("贡献者 1 注册"), Reg.TryRegisterSource(S1, 1ULL, Id1, G1, Err));
	TestTrue(TEXT("贡献者 2 合并"), Reg.TryRegisterSource(S2, 2ULL, Id2, G2, Err));
	TestEqual(TEXT("合并返回同一实例号"), Id1, Id2);

	bool bDeact = false;
	TestTrue(TEXT("撤 C1 成功"), Reg.TryRemoveContributor(Id1, TEXT("C1"), 3ULL, bDeact, Err));
	TestFalse(TEXT("撤首个贡献者不失效"), bDeact);
	TestTrue(TEXT("撤末项 C2 成功"), Reg.TryRemoveContributor(Id1, TEXT("C2"), 4ULL, bDeact, Err));
	TestTrue(TEXT("撤末项贡献者才失效"), bDeact);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C03_06Test, "HeroKill.S28C03.03_06.SlotReplaceGenerationNoRetroactiveMatch", HeroKillS28C03Tests::Flags)
bool FHeroKillS28C03_06Test::RunTest(const FString& Parameters)
{
	FHKSourceRegistry Reg;
	FHKSourceRegistrationSpec OldEquip;
	OldEquip.OwnerSeat = 0; OldEquip.SkillId = TEXT("EQ_SK"); OldEquip.Category = EHKSourceCategory::Equipment;
	OldEquip.AnchorKey = TEXT("SLOT_WEAPON"); OldEquip.ListenMoment = EHKAtomicMoment::M13; OldEquip.bLeaveZoneExclusive = true;
	uint64 IdOld = 0ULL; uint32 GenOld = 0U; FString Err;
	TestTrue(TEXT("旧装备注册"), Reg.TryRegisterSource(OldEquip, 1ULL, IdOld, GenOld, Err));

	uint64 ReplacedOld = 0ULL, IdNew = 0ULL; uint32 GenNew = 0U;
	TestTrue(TEXT("同槽替换成功"), Reg.TryReplaceAnchorSource(0, TEXT("SLOT_WEAPON"), OldEquip, 10ULL, ReplacedOld, IdNew, GenNew, Err));
	TestEqual(TEXT("旧实例号一致"), ReplacedOld, IdOld);
	TestTrue(TEXT("新世代递增"), GenNew > GenOld);

	// 发生在 CommitSeq=5 的旧事实：旧离场快照可匹配，新世代(CommitSeq=10)严禁追认
	FHKAtomicFactRecord LeaveDraft;
	LeaveDraft.EventId = 5ULL; LeaveDraft.FactId = 5ULL; LeaveDraft.CommitSeq = 5ULL; LeaveDraft.Moment = EHKAtomicMoment::M13;
	FHKAtomicFactRecord LeaveFact;
	FHKAtomicFactBuilder::TryBuildBusinessFact(LeaveDraft, LeaveFact, Err);

	TArray<FHKCandidateEntry> Cands; TArray<FHKCandidateExclusion> Excls;
	Reg.CollectCandidates(LeaveFact, 7, Cands, Excls);
	TestEqual(TEXT("仅旧离场快照匹配 1 次"), Cands.Num(), 1);
	TestEqual(TEXT("命中者为旧实例"), Cands[0].SourceInstanceId, IdOld);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C03_07Test, "HeroKill.S28C03.03_07.DeadSeatDeathExclusiveVsNormalListener", HeroKillS28C03Tests::Flags)
bool FHeroKillS28C03_07Test::RunTest(const FString& Parameters)
{
	FHKSourceRegistry Reg;
	FHKSourceRegistrationSpec DeathExcl;
	DeathExcl.OwnerSeat = 2; DeathExcl.SkillId = TEXT("DEATH_EXCL"); DeathExcl.ListenMoment = EHKAtomicMoment::L09; DeathExcl.bDeathExclusive = true;
	FHKSourceRegistrationSpec Normal;
	Normal.OwnerSeat = 2; Normal.SkillId = TEXT("NORMAL_SK"); Normal.ListenMoment = EHKAtomicMoment::L09;
	uint64 Id1 = 0ULL, Id2 = 0ULL; uint32 G1 = 0U, G2 = 0U; FString Err;
	Reg.TryRegisterSource(DeathExcl, 1ULL, Id1, G1, Err);
	Reg.TryRegisterSource(Normal, 1ULL, Id2, G2, Err);
	Reg.MarkOwnerDead(2, 2ULL);

	// 归属者 2 自身死亡事实精确命中（AffectedSeat==2 且 CommitSeq==2）
	FHKAtomicFactRecord Draft;
	Draft.EventId = 3ULL; Draft.FactId = 3ULL; Draft.CommitSeq = 2ULL; Draft.Moment = EHKAtomicMoment::L09;
	Draft.Participants.AffectedSeat = 2;
	FHKAtomicFactRecord Fact;
	FHKAtomicFactBuilder::TryBuildBusinessFact(Draft, Fact, Err);
	TArray<FHKCandidateEntry> Cands; TArray<FHKCandidateExclusion> Excls;
	Reg.CollectCandidates(Fact, 7, Cands, Excls);
	TestEqual(TEXT("仅死亡专属可入历史集"), Cands.Num(), 1);
	TestEqual(TEXT("命中死亡专属"), Cands[0].SourceInstanceId, Id1);

	// 未消费的死亡专属快照不得误匹配后续他人死亡或不同提交号（主收集与独立全扫一致，M2-R1-03）
	FHKAtomicFactRecord OtherDeathDraft;
	OtherDeathDraft.EventId = 4ULL; OtherDeathDraft.FactId = 4ULL; OtherDeathDraft.CommitSeq = 5ULL; OtherDeathDraft.Moment = EHKAtomicMoment::L09;
	OtherDeathDraft.Participants.AffectedSeat = 3;
	FHKAtomicFactRecord OtherDeathFact;
	FHKAtomicFactBuilder::TryBuildBusinessFact(OtherDeathDraft, OtherDeathFact, Err);
	TArray<FHKCandidateEntry> RefCands; TArray<FHKCandidateExclusion> RefExcls;
	Reg.CollectCandidates(OtherDeathFact, 7, Cands, Excls);
	Reg.CollectCandidatesReferenceFullScan(OtherDeathFact, 7, RefCands, RefExcls);
	TestEqual(TEXT("主收集不误匹配后续他人死亡"), Cands.Num(), 0);
	TestEqual(TEXT("独立全扫不误匹配后续他人死亡"), RefCands.Num(), 0);

	FHKAtomicFactRecord LaterCommitDraft = Draft;
	LaterCommitDraft.EventId = 5ULL; LaterCommitDraft.FactId = 5ULL; LaterCommitDraft.CommitSeq = 6ULL;
	FHKAtomicFactRecord LaterCommitFact;
	FHKAtomicFactBuilder::TryBuildBusinessFact(LaterCommitDraft, LaterCommitFact, Err);
	Reg.CollectCandidates(LaterCommitFact, 7, Cands, Excls);
	Reg.CollectCandidatesReferenceFullScan(LaterCommitFact, 7, RefCands, RefExcls);
	TestEqual(TEXT("主收集不误匹配错提交号"), Cands.Num(), 0);
	TestEqual(TEXT("独立全扫不误匹配错提交号"), RefCands.Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C03_08Test, "HeroKill.S28C03.03_08.MultiDisableTokensAndDedup", HeroKillS28C03Tests::Flags)
bool FHeroKillS28C03_08Test::RunTest(const FString& Parameters)
{
	FHKSourceRegistry Reg;
	FHKSourceRegistrationSpec Spec;
	Spec.OwnerSeat = 0; Spec.SkillId = TEXT("SK_LOCK"); Spec.ListenMoment = EHKAtomicMoment::H09;
	uint64 Id = 0ULL; uint32 Gen = 0U; FString Err;
	Reg.TryRegisterSource(Spec, 1ULL, Id, Gen, Err);

	bool bChanged = false, bRestored = false;
	TestTrue(TEXT("首封锁 A"), Reg.TryAddDisableToken(Id, TEXT("A"), bChanged, Err));
	TestTrue(TEXT("首次变更为禁用"), bChanged);
	TestTrue(TEXT("重复封锁 A 不多报"), Reg.TryAddDisableToken(Id, TEXT("A"), bChanged, Err));
	TestFalse(TEXT("重复写不重复变更"), bChanged);
	TestTrue(TEXT("叠加封锁 B"), Reg.TryAddDisableToken(Id, TEXT("B"), bChanged, Err));
	TestTrue(TEXT("解除 A"), Reg.TryRemoveDisableToken(Id, TEXT("A"), bRestored, Err));
	TestFalse(TEXT("尚有 B 不得提前恢复"), bRestored);
	TestTrue(TEXT("解除 B"), Reg.TryRemoveDisableToken(Id, TEXT("B"), bRestored, Err));
	TestTrue(TEXT("全部解封后恢复"), bRestored);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C03_09Test, "HeroKill.S28C03.03_09.NonEventChannelsNeverAutoQueue", HeroKillS28C03Tests::Flags)
bool FHeroKillS28C03_09Test::RunTest(const FString& Parameters)
{
	FHKSourceRegistry Reg;
	const EHKSourceChannel NonEvent[4] = {
		EHKSourceChannel::Active, EHKSourceChannel::Aura, EHKSourceChannel::ProbModifier, EHKSourceChannel::AppendedSubEffect
	};
	for (int32 i = 0; i < 4; ++i)
	{
		FHKSourceRegistrationSpec Spec;
		Spec.OwnerSeat = 0; Spec.SkillId = FString::Printf(TEXT("CH_%d"), i);
		Spec.Channel = NonEvent[i]; Spec.ListenMoment = EHKAtomicMoment::H09;
		uint64 Id = 0ULL; uint32 Gen = 0U; FString Err;
		Reg.TryRegisterSource(Spec, 1ULL, Id, Gen, Err);
	}
	const FHKAtomicFactRecord Fact = HeroKillS28C03Tests::MakeDamageFact(1ULL, 2ULL, 0, 1, 1);
	TArray<FHKCandidateEntry> Cands; TArray<FHKCandidateExclusion> Excls;
	Reg.CollectCandidates(Fact, 7, Cands, Excls);
	TestEqual(TEXT("主动/光环/概率修正/附加效果零自动入队"), Cands.Num(), 0);
	TestEqual(TEXT("全部被分道排除"), Excls.Num(), 4);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C03_10Test, "HeroKill.S28C03.03_10.MainCollectorMatchesReferenceFullScan", HeroKillS28C03Tests::Flags)
bool FHeroKillS28C03_10Test::RunTest(const FString& Parameters)
{
	FHKSourceRegistry Reg;
	const int32 Seats[4] = { 5, 1, 6, 2 };
	for (int32 i = 0; i < 4; ++i)
	{
		FHKSourceRegistrationSpec Spec;
		Spec.OwnerSeat = Seats[i]; Spec.SkillId = FString::Printf(TEXT("SK_%d"), Seats[i]);
		Spec.ListenMoment = EHKAtomicMoment::H09; Spec.LogicalSlotIndex = 3 - i;
		uint64 Id = 0ULL; uint32 Gen = 0U; FString Err;
		Reg.TryRegisterSource(Spec, 1ULL, Id, Gen, Err);
	}
	const FHKAtomicFactRecord Fact = HeroKillS28C03Tests::MakeDamageFact(1ULL, 2ULL, 6, 2, 2);
	TArray<FHKCandidateEntry> MainCands, RefCands;
	TArray<FHKCandidateExclusion> MainExcl, RefExcl;
	Reg.CollectCandidates(Fact, 7, MainCands, MainExcl);
	Reg.CollectCandidatesReferenceFullScan(Fact, 7, RefCands, RefExcl);
	TestEqual(TEXT("主收集与独立全扫候选数一致"), MainCands.Num(), RefCands.Num());

	// 另验 2 点伤害下 PerDamagePoint 监听展开 2 个独立机会键且与独立全扫一致（M2-R1-02/03）
	FHKSourceRegistrationSpec PerPtSpec;
	PerPtSpec.OwnerSeat = 3; PerPtSpec.SkillId = TEXT("PER_PT"); PerPtSpec.ListenMoment = EHKAtomicMoment::H09;
	PerPtSpec.UnitKind = EHKUnitKind::PerDamagePoint;
	uint64 PtId = 0ULL; uint32 PtGen = 0U; FString Err;
	TestTrue(TEXT("注册按点监听"), Reg.TryRegisterSource(PerPtSpec, 1ULL, PtId, PtGen, Err));
	FHKFactParticipants DmgParts; DmgParts.OriginalSourceSeat = 6; DmgParts.AffectedSeat = 2; DmgParts.FinalDamagedSeat = 2;
	TArray<FHKAtomicFactRecord> DmgProjs;
	FHKAtomicFactBuilder::TryBuildMultiPointDamageProjections(1ULL, 1ULL, 0ULL, 10ULL, 88ULL, 20ULL, DmgParts, 2, DmgProjs, Err);
	DmgProjs[2].CommitSeq = 2ULL;
	Reg.CollectCandidates(DmgProjs[2], 7, MainCands, MainExcl);
	Reg.CollectCandidatesReferenceFullScan(DmgProjs[2], 7, RefCands, RefExcl);
	int32 PtOppCount = 0;
	for (const FHKCandidateEntry& C : MainCands) if (C.SourceInstanceId == PtId) ++PtOppCount;
	TestEqual(TEXT("2 点伤害按点监听精确产生 2 个机会键"), PtOppCount, 2);
	TestEqual(TEXT("主收集与独立全扫多单位展开总数一致"), MainCands.Num(), RefCands.Num());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C03_11Test, "HeroKill.S28C03.03_11.SevenSeatSixHurtsTwoRemoteFourSelfTarget", HeroKillS28C03Tests::Flags)
bool FHeroKillS28C03_11Test::RunTest(const FString& Parameters)
{
	FHKSourceRegistry Reg;
	FHKSourceRegistrationSpec Remote4;
	Remote4.OwnerSeat = 4; Remote4.SkillId = TEXT("REMOTE_SELF"); Remote4.ListenMoment = EHKAtomicMoment::H09;
	Remote4.SubscriptionRelation = EHKSubscriptionRelation::AnySeat; Remote4.EffectTargetRule = EHKEffectTargetRule::Self;

	FHKSourceRegistrationSpec VictimOnly4;
	VictimOnly4.OwnerSeat = 4; VictimOnly4.SkillId = TEXT("VICTIM_ONLY"); VictimOnly4.ListenMoment = EHKAtomicMoment::H09;
	VictimOnly4.SubscriptionRelation = EHKSubscriptionRelation::FinalDamaged; VictimOnly4.EffectTargetRule = EHKEffectTargetRule::Self;

	uint64 IdA = 0ULL, IdB = 0ULL; uint32 GA = 0U, GB = 0U; FString Err;
	Reg.TryRegisterSource(Remote4, 1ULL, IdA, GA, Err);
	Reg.TryRegisterSource(VictimOnly4, 1ULL, IdB, GB, Err);

	const FHKAtomicFactRecord Fact = HeroKillS28C03Tests::MakeDamageFact(1ULL, 2ULL, 6, 2, 2);
	TArray<FHKCandidateEntry> Cands; TArray<FHKCandidateExclusion> Excls;
	Reg.CollectCandidates(Fact, 7, Cands, Excls);
	TestEqual(TEXT("仅 AnySeat 远席 4 入列，受击限定项不入列"), Cands.Num(), 1);
	TestEqual(TEXT("4 的自身效果目标是 4"), Cands[0].ResolvedEffectTargetSeat, 4);
	TestEqual(TEXT("排除列表定位受击限定项"), Excls.Num(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C03_12Test, "HeroKill.S28C03.03_12.TransferredDamageAndSourcelessFilter", HeroKillS28C03Tests::Flags)
bool FHeroKillS28C03_12Test::RunTest(const FString& Parameters)
{
	FHKSourceRegistry Reg;
	FHKSourceRegistrationSpec OrigWatch;
	OrigWatch.OwnerSeat = 1; OrigWatch.SkillId = TEXT("ORIG_VICTIM"); OrigWatch.ListenMoment = EHKAtomicMoment::H09;
	OrigWatch.SubscriptionRelation = EHKSubscriptionRelation::Affected;
	FHKSourceRegistrationSpec FinalWatch;
	FinalWatch.OwnerSeat = 3; FinalWatch.SkillId = TEXT("FINAL_VICTIM"); FinalWatch.ListenMoment = EHKAtomicMoment::H09;
	FinalWatch.SubscriptionRelation = EHKSubscriptionRelation::FinalDamaged;
	FHKSourceRegistrationSpec SrcOnly;
	SrcOnly.OwnerSeat = 0; SrcOnly.SkillId = TEXT("SRC_ONLY"); SrcOnly.ListenMoment = EHKAtomicMoment::H09;
	SrcOnly.SubscriptionRelation = EHKSubscriptionRelation::OriginalSource;
	FHKSourceRegistrationSpec Bystander;
	Bystander.OwnerSeat = 5; Bystander.SkillId = TEXT("BYSTANDER"); Bystander.ListenMoment = EHKAtomicMoment::H09;
	Bystander.SubscriptionRelation = EHKSubscriptionRelation::Bystander;

	uint64 Id = 0ULL; uint32 Gen = 0U; FString Err;
	Reg.TryRegisterSource(OrigWatch, 1ULL, Id, Gen, Err);
	Reg.TryRegisterSource(FinalWatch, 1ULL, Id, Gen, Err);
	Reg.TryRegisterSource(SrcOnly, 1ULL, Id, Gen, Err);
	Reg.TryRegisterSource(Bystander, 1ULL, Id, Gen, Err);

	const FHKAtomicFactRecord Transferred = HeroKillS28C03Tests::MakeDamageFact(1ULL, 2ULL, 0, 1, 3, false);
	TArray<FHKCandidateEntry> Cands; TArray<FHKCandidateExclusion> Excls;
	Reg.CollectCandidates(Transferred, 7, Cands, Excls);
	TestEqual(TEXT("转移伤害原目标 1、最终受伤 3、来源 0、旁观 5 分别精准匹配"), Cands.Num(), 4);

	const FHKAtomicFactRecord Sourceless = HeroKillS28C03Tests::MakeDamageFact(2ULL, 3ULL, INDEX_NONE, 1, 3, true);
	Reg.CollectCandidates(Sourceless, 7, Cands, Excls);
	TestEqual(TEXT("无源伤害排除攻方专属、保留旁观与受伤席"), Cands.Num(), 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillS28C03_13Test, "HeroKill.S28C03.03_13.DoubleDisableDeathSnapshotOnceAndNewEquipNoRetro", HeroKillS28C03Tests::Flags)
bool FHeroKillS28C03_13Test::RunTest(const FString& Parameters)
{
	FHKSourceRegistry Reg;
	FHKSourceRegistrationSpec DeathSkill;
	DeathSkill.OwnerSeat = 2; DeathSkill.SkillId = TEXT("DEATH_ONCE"); DeathSkill.ListenMoment = EHKAtomicMoment::L09; DeathSkill.bDeathExclusive = true;
	uint64 Id = 0ULL; uint32 Gen = 0U; FString Err;
	Reg.TryRegisterSource(DeathSkill, 1ULL, Id, Gen, Err);

	bool bChg = false, bRest = false;
	Reg.TryAddDisableToken(Id, TEXT("LOCK_1"), bChg, Err);
	Reg.TryAddDisableToken(Id, TEXT("LOCK_2"), bChg, Err);
	Reg.TryRemoveDisableToken(Id, TEXT("LOCK_1"), bRest, Err);
	TestFalse(TEXT("两锁解一不得恢复"), bRest);
	Reg.TryRemoveDisableToken(Id, TEXT("LOCK_2"), bRest, Err);
	TestTrue(TEXT("末锁解除恢复"), bRest);

	Reg.MarkOwnerDead(2, 2ULL);
	FHKAtomicFactRecord Draft;
	Draft.EventId = 3ULL; Draft.FactId = 3ULL; Draft.CommitSeq = 2ULL; Draft.Moment = EHKAtomicMoment::L09;
	Draft.Participants.AffectedSeat = 2;
	FHKAtomicFactRecord Fact;
	FHKAtomicFactBuilder::TryBuildBusinessFact(Draft, Fact, Err);

	TArray<FHKCandidateEntry> Cands; TArray<FHKCandidateExclusion> Excls;
	Reg.CollectCandidates(Fact, 7, Cands, Excls);
	TestEqual(TEXT("死亡专属首次匹配 1 次"), Cands.Num(), 1);
	Reg.MarkHistoricalSnapshotConsumed(Id, true);
	Reg.CollectCandidates(Fact, 7, Cands, Excls);
	TestEqual(TEXT("消费后历史快照不得重复匹配"), Cands.Num(), 0);

	// 新内核 FHKAtomicKernel 贯通实测（M2-R1-03）：① 死亡专属执行一次且不误匹配他人死亡；② 同包中途注册不追认；③ LimitPerTurn=1 限次拦截
	auto MakeFourSeatCfg = [](uint64 BattleId) -> FHKAtomicStartConfig
	{
		FHKAtomicStartConfig Cfg;
		Cfg.BattleId = BattleId; Cfg.BattleSeed = BattleId; Cfg.TurnOwnerSeat = 0;
		for (int32 s = 0; s < 4; ++s)
		{
			FHKSeatStartConfig Seat;
			Seat.Seat = s; Seat.Faction = (s % 2 == 0) ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
			Seat.bIsHuman = (s == 0); Seat.MaxHp = 4; Seat.InitialHp = 4;
			Cfg.Seats.Add(Seat);
		}
		return Cfg;
	};
	FHKAtomicEffectStep Noop; Noop.HandlerId = TEXT("EFF_NOOP");

	// ① 新内核死亡专属贯通：未消费不误匹配他人死亡 -> 自身死亡执行 1 次 -> 消费后二次 L09 不复发
	{
		FHKAtomicStartConfig Cfg = MakeFourSeatCfg(3131ULL);
		FHKAtomicSourceBehavior DeathEx;
		DeathEx.Registration.OwnerSeat = 2; DeathEx.Registration.SkillId = TEXT("K_DEATH_EX");
		DeathEx.Registration.ListenMoment = EHKAtomicMoment::L09;
		DeathEx.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
		DeathEx.Registration.bMandatory = true; DeathEx.Registration.bDeathExclusive = true;
		DeathEx.MainEffects.Add(Noop);
		FHKAtomicSourceBehavior DeathNorm;
		DeathNorm.Registration.OwnerSeat = 2; DeathNorm.Registration.SkillId = TEXT("K_DEATH_NORM");
		DeathNorm.Registration.ListenMoment = EHKAtomicMoment::L09;
		DeathNorm.Registration.SubscriptionRelation = EHKSubscriptionRelation::AnySeat;
		DeathNorm.Registration.bMandatory = true;
		DeathNorm.MainEffects.Add(Noop);
		Cfg.SourceBehaviors = { DeathEx, DeathNorm };

		FHKAtomicKernel K;
		TestTrue(TEXT("死亡专属内核开局成功"), K.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err));
		K.TestOnly_MarkSeatDeadNonTerminal(2);
		const uint64 DeathSeq2 = K.GetRegistry().GetAllInstances()[0].DeathSnapshotCommitSeq;
		K.TestOnly_MarkSeatDeadNonTerminal(3);

		FHKAtomicFactRecord OtherDeath;
		OtherDeath.BattleId = 3131ULL; OtherDeath.RootEventId = 1ULL; OtherDeath.EventId = 10ULL; OtherDeath.FactId = 10ULL;
		OtherDeath.CommitSeq = DeathSeq2 + 1ULL; OtherDeath.Moment = EHKAtomicMoment::L09;
		OtherDeath.Participants.AffectedSeat = 3;
		TestTrue(TEXT("提交他人死亡事实 L09"), K.SubmitBusinessFact(OtherDeath, Err));
		TestEqual(TEXT("他人死亡不触发席 2 死亡专属"), K.GetEffectExecCount(TEXT("K_DEATH_EX:Main:0")), 0);
		TestFalse(TEXT("他人死亡不消耗席 2 死亡快照"), K.GetRegistry().GetAllInstances()[0].bDeathSnapshotConsumed);

		FHKAtomicFactRecord OwnDeath;
		OwnDeath.BattleId = 3131ULL; OwnDeath.RootEventId = 2ULL; OwnDeath.EventId = 11ULL; OwnDeath.FactId = 11ULL;
		OwnDeath.CommitSeq = DeathSeq2; OwnDeath.Moment = EHKAtomicMoment::L09;
		OwnDeath.Participants.AffectedSeat = 2;
		TestTrue(TEXT("提交归属者自身死亡事实 L09"), K.SubmitBusinessFact(OwnDeath, Err));
		TestEqual(TEXT("死亡专属在内核执行 1 次"), K.GetEffectExecCount(TEXT("K_DEATH_EX:Main:0")), 1);
		TestEqual(TEXT("普通监听不因死亡触发"), K.GetEffectExecCount(TEXT("K_DEATH_NORM:Main:0")), 0);
		TestTrue(TEXT("死亡快照已标记消费"), K.GetRegistry().GetAllInstances()[0].bDeathSnapshotConsumed);

		FHKAtomicFactRecord RepeatOwnDeath = OwnDeath;
		RepeatOwnDeath.EventId = 12ULL; RepeatOwnDeath.FactId = 12ULL;
		TestTrue(TEXT("再次提交同锚定死亡事实"), K.SubmitBusinessFact(RepeatOwnDeath, Err));
		TestEqual(TEXT("已消费死亡快照绝不复发"), K.GetEffectExecCount(TEXT("K_DEATH_EX:Main:0")), 1);
	}

	// ② 同包中途调用 TestOnly_RegisterMidMatchSource：同包后续投影不追认，后续独立事实正常触发
	{
		FHKAtomicStartConfig Cfg = MakeFourSeatCfg(3132ULL);
		FHKAtomicSourceBehavior PauseH07;
		PauseH07.Registration.OwnerSeat = 0; PauseH07.Registration.SkillId = TEXT("PAUSE_H07");
		PauseH07.Registration.ListenMoment = EHKAtomicMoment::H07; PauseH07.bAskConfirm = true;
		PauseH07.MainEffects.Add(Noop);
		Cfg.SourceBehaviors = { PauseH07 };

		FHKAtomicKernel K;
		TestTrue(TEXT("同包冻结内核开局成功"), K.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err));
		FHKFactParticipants DmgParts; DmgParts.OriginalSourceSeat = 0; DmgParts.AffectedSeat = 1; DmgParts.FinalDamagedSeat = 1;
		TArray<FHKAtomicFactRecord> Projs;
		TestTrue(TEXT("构造四投影伤害包"), FHKAtomicFactBuilder::TryBuildMultiPointDamageProjections(3132ULL, 1ULL, 0ULL, 20ULL, 77ULL, 100ULL, DmgParts, 1, Projs, Err));
		TestTrue(TEXT("提交多投影伤害包并停于 H07"), K.SubmitBusinessFactPackage(Projs, Err));
		TestTrue(TEXT("首个投影 H07 挂起等待确认"), K.GetOpenRequest().bOpen);

		FHKSourceRegistrationSpec MidSpec;
		MidSpec.OwnerSeat = 1; MidSpec.SkillId = TEXT("MID_EQUIP_H09");
		MidSpec.Category = EHKSourceCategory::Equipment; MidSpec.AnchorKey = TEXT("WEAPON");
		MidSpec.ListenMoment = EHKAtomicMoment::H09; MidSpec.bMandatory = true;
		uint64 MidId = 0ULL;
		TestTrue(TEXT("同包中途注册新装备来源"), K.TestOnly_RegisterMidMatchSource(MidSpec, MidId, Err));
		TestTrue(TEXT("新注册实例号非零"), MidId != 0ULL);

		const FHKDecisionRequest Req = K.GetOpenRequest();
		TestTrue(TEXT("放行 H07 推进完同包 H08/H09/H10"), K.SubmitDecision({ Req.BattleId, Req.RequestSeq, Req.ResponderSeat, Req.Kind, EHKAtomicFrameKind::AtomicWindow, true }, Err));
		TestEqual(TEXT("H07 监听执行 1 次"), K.GetEffectExecCount(TEXT("PAUSE_H07:Main:0")), 1);
		TestEqual(TEXT("中途注册新来源绝不追认同包后续投影 H09"), K.GetEffectExecCount(TEXT("MID_EQUIP_H09:Main:0")), 0);

		FHKAtomicFactRecord NextH09;
		NextH09.BattleId = 3132ULL; NextH09.RootEventId = 2ULL; NextH09.EventId = 30ULL; NextH09.FactId = 200ULL;
		NextH09.Moment = EHKAtomicMoment::H09; NextH09.Amount = 1; NextH09.Participants = DmgParts;
		TestTrue(TEXT("提交后续独立 H09 事实"), K.SubmitBusinessFact(NextH09, Err));
		TestEqual(TEXT("新来源在后续独立事实正常执行 1 次"), K.GetEffectExecCount(TEXT("MID_EQUIP_H09:Main:0")), 1);
	}

	// ③ LimitPerTurn=1：首次执行扣减额度后，第二次独立事实被额度拦截
	{
		FHKAtomicStartConfig Cfg = MakeFourSeatCfg(3133ULL);
		FHKAtomicSourceBehavior OncePerTurn;
		OncePerTurn.Registration.OwnerSeat = 0; OncePerTurn.Registration.SkillId = TEXT("ONCE_PER_TURN");
		OncePerTurn.Registration.ListenMoment = EHKAtomicMoment::TestControlledFact;
		OncePerTurn.Registration.ControlledTestKind = 1;
		OncePerTurn.Registration.bMandatory = true; OncePerTurn.Registration.LimitPerTurn = 1;
		OncePerTurn.MainEffects.Add(Noop);
		Cfg.SourceBehaviors = { OncePerTurn };

		FHKAtomicKernel K;
		TestTrue(TEXT("限次内核开局成功"), K.TryStartWithTestPrivilege(Cfg, FHKTestPrivilegeToken::GrantForAutomation(), Err));
		const uint64 QuotaInstId = K.GetRegistry().GetAllInstances()[0].SourceInstanceId;
		FHKFactParticipants P; P.ActorSeat = 0; P.TurnOwnerSeat = 0;
		TestTrue(TEXT("首次独立事实触发"), K.TestOnly_SubmitControlledRootFact(1, 1, P, Err));
		TestEqual(TEXT("首次执行计数为 1"), K.GetEffectExecCount(TEXT("ONCE_PER_TURN:Main:0")), 1);
		TestEqual(TEXT("本回合已用额度为 1"), K.GetRegistry().FindInstance(QuotaInstId)->UsedThisTurn, 1);
		TestFalse(TEXT("首次执行后无可用额度"), K.GetRegistry().HasAvailableQuota(QuotaInstId));

		TestTrue(TEXT("第二次独立事实进入窗口"), K.TestOnly_SubmitControlledRootFact(1, 2, P, Err));
		TestEqual(TEXT("二次事实被限次拦截，执行计数仍为 1"), K.GetEffectExecCount(TEXT("ONCE_PER_TURN:Main:0")), 1);
		TestEqual(TEXT("限次拦截后已用额度不变"), K.GetRegistry().FindInstance(QuotaInstId)->UsedThisTurn, 1);
	}
	return true;
}

#endif
