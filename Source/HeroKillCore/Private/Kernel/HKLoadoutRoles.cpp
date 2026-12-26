// 版权与工程归属：HeroKill
// 职责：实现配装技能四角色分离唯一解析器（监听订阅者 / 事件参与目标 / 辅印 Target 作用域 / 效果受益席），
//       贯通伤害修正、伤后、闪避后与常规原子时刻的候选收集、确认锁值、费用后重验与效果执行。
// 依赖：HKLoadoutAssembly.h。
// 生命周期边界：纯只读无状态函数，零 UObject、零浮点、零 I/O，不修改历史原子事实。

#include "Kernel/HKLoadoutAssembly.h"

FHKLoadoutEventRoles FHKLoadoutRuntime::ResolveEventRoles(int32 OwnerSeat, const FHeroKillSkillDefinition& Def, const FHKAtomicFactRecord& Fact)
{
	FHKLoadoutEventRoles Roles;
	if (OwnerSeat < 0)
	{
		return Roles;
	}
	const FString& Rule = Def.TargetRule;
	const bool bRuleSelf = (Rule == TEXT("Self"));
	const bool bRuleOther = (Rule == TEXT("Other"));
	const bool bRuleNone = (Rule == TEXT("None"));

	if (Fact.Moment == EHKAtomicMoment::H02)
	{
		const int32 Source = Fact.Participants.bExplicitSourceless ? INDEX_NONE : Fact.Participants.OriginalSourceSeat;
		const int32 Damaged = Fact.Participants.FinalDamagedSeat;
		const bool bIsSource = (Source != INDEX_NONE && OwnerSeat == Source);
		const bool bIsDamaged = (Damaged != INDEX_NONE && OwnerSeat == Damaged);
		if (!bIsSource && !bIsDamaged)
		{
			return Roles;
		}
		Roles.EventParticipantSeat = Damaged;
		Roles.SupportTargetScopeSeat = Damaged;
		if (bRuleSelf)
		{
			Roles.bSubscriberEligible = bIsDamaged;
			Roles.EffectBeneficiarySeat = OwnerSeat;
			Roles.bRequireBeneficiaryAlive = true;
		}
		else if (bRuleOther)
		{
			Roles.bSubscriberEligible = bIsSource && Damaged != INDEX_NONE && Damaged != OwnerSeat;
			Roles.EffectBeneficiarySeat = Damaged;
			Roles.bRequireBeneficiaryAlive = true;
		}
		else if (bRuleNone)
		{
			Roles.bSubscriberEligible = true;
			Roles.EffectBeneficiarySeat = OwnerSeat;
			Roles.bRequireBeneficiaryAlive = false;
		}
		else
		{
			Roles.bSubscriberEligible = true;
			Roles.EffectBeneficiarySeat = (Damaged != INDEX_NONE) ? Damaged : OwnerSeat;
			Roles.bRequireBeneficiaryAlive = (Roles.EffectBeneficiarySeat != INDEX_NONE);
		}
		return Roles;
	}

	if (Fact.Moment == EHKAtomicMoment::H08)
	{
		const int32 Source = Fact.Participants.bExplicitSourceless ? INDEX_NONE : Fact.Participants.OriginalSourceSeat;
		const int32 Damaged = Fact.Participants.FinalDamagedSeat;
		if (Source == INDEX_NONE || OwnerSeat != Source)
		{
			return Roles;
		}
		Roles.EventParticipantSeat = Damaged;
		Roles.SupportTargetScopeSeat = Damaged;
		if (bRuleSelf || bRuleNone)
		{
			Roles.bSubscriberEligible = true;
			Roles.EffectBeneficiarySeat = OwnerSeat;
			Roles.bRequireBeneficiaryAlive = bRuleSelf;
		}
		else if (bRuleOther)
		{
			Roles.bSubscriberEligible = (Damaged != INDEX_NONE && Damaged != OwnerSeat);
			Roles.EffectBeneficiarySeat = Damaged;
			Roles.bRequireBeneficiaryAlive = true;
		}
		else
		{
			Roles.bSubscriberEligible = true;
			Roles.EffectBeneficiarySeat = (Damaged != INDEX_NONE) ? Damaged : OwnerSeat;
			Roles.bRequireBeneficiaryAlive = (Roles.EffectBeneficiarySeat != INDEX_NONE);
		}
		return Roles;
	}

	if (Fact.Moment == EHKAtomicMoment::H09)
	{
		const int32 Source = Fact.Participants.bExplicitSourceless ? INDEX_NONE : Fact.Participants.OriginalSourceSeat;
		const int32 Damaged = Fact.Participants.FinalDamagedSeat;
		if (Damaged == INDEX_NONE || OwnerSeat != Damaged)
		{
			return Roles;
		}
		Roles.EventParticipantSeat = Source;
		Roles.SupportTargetScopeSeat = Source;
		if (bRuleSelf || bRuleNone)
		{
			Roles.bSubscriberEligible = true;
			Roles.EffectBeneficiarySeat = OwnerSeat;
			Roles.bRequireBeneficiaryAlive = bRuleSelf;
		}
		else if (bRuleOther)
		{
			Roles.bSubscriberEligible = (Source != INDEX_NONE && Source != OwnerSeat);
			Roles.EffectBeneficiarySeat = Source;
			Roles.bRequireBeneficiaryAlive = true;
		}
		else
		{
			Roles.bSubscriberEligible = true;
			Roles.EffectBeneficiarySeat = (Source != INDEX_NONE) ? Source : OwnerSeat;
			Roles.bRequireBeneficiaryAlive = true;
		}
		return Roles;
	}

	if (Fact.Moment == EHKAtomicMoment::A14)
	{
		const int32 Attacker = Fact.Participants.ActorSeat;
		const int32 Defender = Fact.Participants.AffectedSeat;
		const bool bIsAttacker = (Attacker != INDEX_NONE && OwnerSeat == Attacker);
		const bool bIsDefender = (Defender != INDEX_NONE && OwnerSeat == Defender);
		if (!bIsAttacker && !bIsDefender)
		{
			return Roles;
		}
		const int32 CounterParty = bIsAttacker ? Defender : Attacker;
		Roles.EventParticipantSeat = CounterParty;
		Roles.SupportTargetScopeSeat = CounterParty;
		if (bRuleSelf || bRuleNone)
		{
			Roles.bSubscriberEligible = true;
			Roles.EffectBeneficiarySeat = OwnerSeat;
			Roles.bRequireBeneficiaryAlive = bRuleSelf;
		}
		else if (bRuleOther)
		{
			Roles.bSubscriberEligible = (CounterParty != INDEX_NONE && CounterParty != OwnerSeat);
			Roles.EffectBeneficiarySeat = CounterParty;
			Roles.bRequireBeneficiaryAlive = true;
		}
		else
		{
			Roles.bSubscriberEligible = true;
			Roles.EffectBeneficiarySeat = (CounterParty != INDEX_NONE) ? CounterParty : OwnerSeat;
			Roles.bRequireBeneficiaryAlive = (Roles.EffectBeneficiarySeat != INDEX_NONE);
		}
		return Roles;
	}

	const bool bHasEventTarget = (Fact.Family == EHKAtomicFamily::A || Fact.Family == EHKAtomicFamily::H || Fact.Family == EHKAtomicFamily::L);
	const int32 Participant = bHasEventTarget ? Fact.Participants.AffectedSeat : INDEX_NONE;
	Roles.EventParticipantSeat = Participant;
	Roles.SupportTargetScopeSeat = Participant;
	if (bRuleNone)
	{
		Roles.bSubscriberEligible = true;
		Roles.EffectBeneficiarySeat = OwnerSeat;
		Roles.bRequireBeneficiaryAlive = false;
	}
	else if (bRuleSelf)
	{
		Roles.bSubscriberEligible = (Participant == INDEX_NONE || Participant == OwnerSeat);
		Roles.EffectBeneficiarySeat = OwnerSeat;
		Roles.bRequireBeneficiaryAlive = true;
	}
	else if (bRuleOther)
	{
		Roles.bSubscriberEligible = (Participant != INDEX_NONE && Participant != OwnerSeat);
		Roles.EffectBeneficiarySeat = Participant;
		Roles.bRequireBeneficiaryAlive = true;
	}
	else
	{
		Roles.bSubscriberEligible = true;
		Roles.EffectBeneficiarySeat = (Participant != INDEX_NONE) ? Participant : OwnerSeat;
		Roles.bRequireBeneficiaryAlive = (Roles.EffectBeneficiarySeat != INDEX_NONE);
	}
	return Roles;
}
