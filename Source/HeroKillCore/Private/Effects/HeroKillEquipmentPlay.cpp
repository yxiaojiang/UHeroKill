// 版权与工程归属：HeroKill
// 职责：实现装备同槽原子替换与基于当前装备区和 CardsById 的实时属性派生。
// 依赖：HeroKillEquipmentPlay.h、HeroKillBattle.h。
// 生命周期边界：移牌失败时不改牌区；无缓存字段，杜绝装备离场残留。

#include "Effects/HeroKillEquipmentPlay.h"

#include "Battle/HeroKillBattle.h"
#include "Decks/HeroKillHandEmptyFacts.h"
#include "Skills/HeroKillSkillAuras.h"
#include "Skills/HeroKillSkillInteraction.h"

namespace HeroKillEquipInternal
{
	/** 从卡牌静态定义中读取指定效果处理器的整型参数。 */
	bool TryReadEffectIntParam(
		const FHeroKillCardDefinition& Def,
		const TCHAR* HandlerId,
		const TCHAR* ParamName,
		int32& OutValue)
	{
		for (const FHeroKillEffectSpec& Effect : Def.Effects)
		{
			if (Effect.HandlerId != HandlerId)
			{
				continue;
			}
			const FHeroKillEffectParamValue* Param = Effect.Params.Find(ParamName);
			if (Param != nullptr && Param->TryGetInt(OutValue))
			{
				return true;
			}
		}
		return false;
	}

	/** 实时派生指定座位的武器攻击范围（无武器或未配置时默认 1）。 */
	int32 DeriveAttackRange(const FHeroKillBattle& Battle, int32 Seat, const TArray<int32>& IgnoredEquipmentIds = TArray<int32>())
	{
		const int32 WeaponId = Battle.GetZones().GetEquipmentCardInSlot(Seat, EHeroKillEquipmentSlot::Weapon);
		if (WeaponId == FHeroKillEntityCard::InvalidEntityCardId || IgnoredEquipmentIds.Contains(WeaponId))
		{
			return 1;
		}
		const FHeroKillEntityCard* Card = Battle.GetZones().FindEntityCard(WeaponId);
		if (Card == nullptr)
		{
			return 1;
		}
		const FHeroKillCardDefinition* Def = Battle.FindCardDefinition(Card->CardId);
		if (Def == nullptr)
		{
			return 1;
		}
		int32 Range = 0;
		if (TryReadEffectIntParam(*Def, TEXT("EFF_STAT_ATTACK_RANGE"), TEXT("AttackRange"), Range) && Range > 0)
		{
			return Range;
		}
		return Def->BaseDistance > 0 ? Def->BaseDistance : 1;
	}

	/** 实时派生指定座位指定坐骑槽位的距离修正（无坐骑或未配置时默认 0）。 */
	int32 DeriveDistanceDelta(const FHeroKillBattle& Battle, int32 Seat, EHeroKillEquipmentSlot Slot, const TArray<int32>& IgnoredEquipmentIds = TArray<int32>())
	{
		const int32 HorseId = Battle.GetZones().GetEquipmentCardInSlot(Seat, Slot);
		if (HorseId == FHeroKillEntityCard::InvalidEntityCardId || IgnoredEquipmentIds.Contains(HorseId))
		{
			return 0;
		}
		const FHeroKillEntityCard* Card = Battle.GetZones().FindEntityCard(HorseId);
		if (Card == nullptr)
		{
			return 0;
		}
		const FHeroKillCardDefinition* Def = Battle.FindCardDefinition(Card->CardId);
		if (Def == nullptr)
		{
			return 0;
		}
		int32 Delta = 0;
		if (TryReadEffectIntParam(*Def, TEXT("EFF_STAT_DISTANCE_OFFSET"), TEXT("DistanceDelta"), Delta))
		{
			return Delta;
		}
		return 0;
	}
}

namespace HeroKillEquipInternal
{
	/** 在注册表副本上先卸后装，支持同槽换上授予同名技能的新实体。 */
	bool StageEquipmentSkills(
		const FHeroKillBattle& Battle,
		const FHeroKillCardMoveBatchRequest& Request,
		FHeroKillSkillRegistry& Registry,
		FString& OutError)
	{
		for (const FHeroKillCardMoveItem& Item : Request.Items)
		{
			if (Item.FromLocation.Zone == EHeroKillCardZone::Equipment && Item.FromLocation != Item.ToLocation)
			{
				Registry.UnregisterEquipment(Item.FromLocation.OwnerSeat, Item.EntityCardId);
			}
		}
		for (const FHeroKillCardMoveItem& Item : Request.Items)
		{
			if (Item.ToLocation.Zone != EHeroKillCardZone::Equipment || Item.FromLocation == Item.ToLocation)
			{
				continue;
			}
			const FHeroKillEntityCard* Card = Battle.GetZones().FindEntityCard(Item.EntityCardId);
			const FHeroKillCardDefinition* CardDef = Card ? Battle.FindCardDefinition(Card->CardId) : nullptr;
			if (CardDef == nullptr || CardDef->GrantedSkillId.IsEmpty())
			{
				continue;
			}
			const FHeroKillSkillDefinition* Skill = Battle.FindSkillDefinition(CardDef->GrantedSkillId);
			if (Skill == nullptr || Skill->SourceCategory != EHeroKillSkillDefSource::Equipment)
			{
				OutError = FString::Printf(TEXT("装备 %s 授予的技能 %s 缺失或来源类别非法"), *CardDef->CardId, *CardDef->GrantedSkillId);
				return false;
			}
			FHeroKillSkillInstance Instance;
			uint64 ContributorId = 0;
			if (!Registry.TryRegisterWithPolicy(
				Item.ToLocation.OwnerSeat, EHeroKillSkillInstanceSource::Equipment, *Skill, Item.EntityCardId,
				FString(), 0, Instance, ContributorId, OutError))
			{
				return false;
			}
		}
		return true;
	}
}

FHeroKillCardMoveResult FHeroKillBattle::MoveCardsWithEquipment(const FHeroKillCardMoveBatchRequest& Request)
{
	TArray<int32> HandCountsBefore;
	HandCountsBefore.Reserve(Players.Num());
	for (int32 Seat = 0; Seat < Players.Num(); ++Seat)
	{
		HandCountsBefore.Add(Zones.GetHandCards(Seat).Num());
	}

	FHeroKillCardMoveResult Result;
	if (!Request.Items.ContainsByPredicate([](const FHeroKillCardMoveItem& Item)
	{
		return Item.FromLocation.Zone == EHeroKillCardZone::Equipment || Item.ToLocation.Zone == EHeroKillCardZone::Equipment;
	}))
	{
		Result = Zones.MoveCards(Request);
	}
	else
	{
		FHeroKillSkillRegistry Staged = SkillRegistry;
		if (!HeroKillEquipInternal::StageEquipmentSkills(*this, Request, Staged, Result.ErrorReason))
		{
			return Result;
		}
		Result = Zones.MoveCards(Request);
		if (Result.bSuccess)
		{
			SkillRegistry = MoveTemp(Staged);
		}
	}

	if (Result.bSuccess)
	{
		TArray<FHeroKillHandEmptyFact> Facts;
		FHeroKillHandEmptyFacts::Collect(*this, Request, HandCountsBefore, Facts);
		Result.EmptiedHandSeats.Reset();
		for (const FHeroKillHandEmptyFact& Fact : Facts)
		{
			Result.EmptiedHandSeats.Add(Fact.HolderSeat);
		}
		FString DispatchError;
		if (!FHeroKillHandEmptyFacts::Dispatch(*this, Facts, DispatchError))
		{
			Result.bSuccess = false;
			Result.ErrorReason = DispatchError;
		}
	}
	return Result;
}

bool FHeroKillBattle::DrawCardsForS28B(int32 Seat, int32 Count, uint64 BatchEventId, FString& OutError)
{
	const FHeroKillDrawResult Drawn = Zones.DrawCards(Seat, Count, Rng, BatchEventId);
	if (!Drawn.bSuccess)
	{
		OutError = Drawn.ErrorReason;
		return false;
	}
	OutError.Reset();
	return true;
}

bool FHeroKillEquipmentPlay::TryReplace(
	FHeroKillBattle& Battle,
	int32 Seat,
	int32 EntityCardId,
	EHeroKillEquipmentSlot Slot,
	FString& OutError)
{
	if (!Battle.EnsureCanAct(Seat, EHeroKillTurnPhase::Play, TEXT("装备"), OutError))
	{
		return false;
	}
	if (Slot == EHeroKillEquipmentSlot::None)
	{
		OutError = TEXT("装备子槽不能为空");
		return false;
	}
	const FHeroKillEntityCard* Card = Battle.Zones.FindEntityCard(EntityCardId);
	if (Card == nullptr || Card->Location != FHeroKillCardLocation::MakeHand(Seat))
	{
		OutError = TEXT("新装备不在该座位手牌中");
		return false;
	}

	FHeroKillCardMoveBatchRequest Request;
	Request.ReasonTag = TEXT("EquipReplace");
	const int32 OldId = Battle.Zones.GetEquipmentCardInSlot(Seat, Slot);
	if (OldId != FHeroKillEntityCard::InvalidEntityCardId)
	{
		FHeroKillCardMoveItem Unequip;
		Unequip.EntityCardId = OldId;
		Unequip.FromLocation = FHeroKillCardLocation::MakeEquipment(Seat, Slot);
		Unequip.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
		Unequip.InsertPosition = EHeroKillZoneInsertPosition::Back;
		Request.Items.Add(Unequip);
	}
	FHeroKillCardMoveItem Equip;
	Equip.EntityCardId = EntityCardId;
	Equip.FromLocation = Card->Location;
	Equip.ToLocation = FHeroKillCardLocation::MakeEquipment(Seat, Slot);
	Equip.InsertPosition = EHeroKillZoneInsertPosition::Back;
	Request.Items.Add(Equip);
	// 缺定义或同名策略拒绝均属出牌预检失败，不能推进根操作编号。
	FHeroKillSkillRegistry Staged = Battle.SkillRegistry;
	if (!HeroKillEquipInternal::StageEquipmentSkills(Battle, Request, Staged, OutError))
	{
		return false;
	}
	// 先记根操作并查事件预算、分配事件号，再执行移牌。
	const FString CommandTag = FString::Printf(TEXT("Equip(Seat=%d,Card=%d,Slot=%u)"), Seat, EntityCardId, static_cast<uint32>(Slot));
	Battle.BeginRootOperation(CommandTag);
	uint64 EventId = 0ULL;
	if (!Battle.TryAllocateEventId(EventId, OutError))
	{
		return false;
	}

	Request.BatchEventId = EventId;
	TArray<int32> HandCountsBefore;
	for (int32 HandSeat = 0; HandSeat < Battle.GetSeatCount(); ++HandSeat)
	{
		HandCountsBefore.Add(Battle.Zones.GetHandCards(HandSeat).Num());
	}
	const FHeroKillCardMoveResult Moved = Battle.Zones.MoveCards(Request);
	if (!Moved.bSuccess)
	{
		OutError = Moved.ErrorReason;
		Battle.MarkInternalFault(OutError);
		return false;
	}

	Battle.SkillRegistry = MoveTemp(Staged);
	TArray<FHeroKillHandEmptyFact> Facts;
	FHeroKillHandEmptyFacts::Collect(Battle, Request, HandCountsBefore, Facts);
	if (!FHeroKillHandEmptyFacts::Dispatch(Battle, Facts, OutError))
	{
		Battle.MarkInternalFault(OutError);
		return false;
	}
	Battle.bRoundProgress = true;
	Battle.RecordCommittedInput(CommandTag, true);
	const FHeroKillEntityCard* Equipped = Battle.Zones.FindEntityCard(EntityCardId);
	if (Equipped != nullptr)
	{
		FHeroKillSkillInteraction::RecordSettledActivePlay(Battle, Seat, Equipped->CardId, true);
	}
	Battle.EndRootOperation();
	OutError.Reset();
	return true;
}

FHeroKillDistanceInput FHeroKillEquipmentPlay::GetDistance(const FHeroKillBattle& Battle, int32 ActorSeat, int32 TargetSeat)
{
	return GetDistanceIgnoring(Battle, ActorSeat, TargetSeat, TArray<int32>());
}

FHeroKillDistanceInput FHeroKillEquipmentPlay::GetDistanceIgnoring(
	const FHeroKillBattle& Battle,
	int32 ActorSeat,
	int32 TargetSeat,
	const TArray<int32>& IgnoredEquipmentIds)
{
	using namespace HeroKillEquipInternal;

	FHeroKillDistanceInput Distance;
	const bool bActorOk = Battle.IsValidSeat(ActorSeat);
	const bool bTargetOk = Battle.IsValidSeat(TargetSeat);
	const int32 RingDist = (bActorOk && bTargetOk) ? Battle.ComputeBaseRingDistance(ActorSeat, TargetSeat) : INDEX_NONE;
	Distance.BaseDistance = (RingDist >= 0) ? RingDist : 1;
	Distance.AttackRange = bActorOk ? DeriveAttackRange(Battle, ActorSeat, IgnoredEquipmentIds) : 1;
	Distance.OffensiveModifier = bActorOk ? DeriveDistanceDelta(Battle, ActorSeat, EHeroKillEquipmentSlot::OffensiveHorse, IgnoredEquipmentIds) : 0;
	Distance.DefensiveModifier = bTargetOk ? DeriveDistanceDelta(Battle, TargetSeat, EHeroKillEquipmentSlot::DefensiveHorse, IgnoredEquipmentIds) : 0;

	if (bActorOk)
	{
		const FHeroKillSkillAuraSummary ActorAura = FHeroKillSkillAuras::DeriveSeatAuraIgnoring(Battle, ActorSeat, IgnoredEquipmentIds);
		Distance.AttackRange = FMath::Max(1, Distance.AttackRange + ActorAura.AttackRangeDelta);
		Distance.OffensiveModifier += ActorAura.OffensiveDistanceDelta;
	}
	if (bTargetOk)
	{
		const FHeroKillSkillAuraSummary TargetAura = FHeroKillSkillAuras::DeriveSeatAura(Battle, TargetSeat);
		Distance.DefensiveModifier += TargetAura.DefensiveDistanceDelta;
	}
	return Distance;
}
