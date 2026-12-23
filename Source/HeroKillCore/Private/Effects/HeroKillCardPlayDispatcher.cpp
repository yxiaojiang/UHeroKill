// 版权与工程归属：HeroKill
// 职责：实现统一数据驱动出牌派发器，覆盖 10 种演示牌、脱敏目标选牌（SelectTargetCard）与测试抵消锦囊定义。
// 依赖：HeroKillCardPlayDispatcher.h、HeroKillBattle.h 及各 Effects 正式结算类。
// 生命周期边界：根事件 EventId 与结算区 SettlementEventId 共用同一编号；预检失败保证零变更。

#include "Effects/HeroKillCardPlayDispatcher.h"

#include "Battle/HeroKillBattle.h"
#include "Cards/HeroKillCardAttributes.h"
#include "Effects/HeroKillDelayedPlay.h"
#include "Effects/HeroKillEquipmentPlay.h"
#include "Effects/HeroKillJudgment.h"
#include "Effects/HeroKillOfficialTrickPlay.h"
#include "Effects/HeroKillStrikePlay.h"
#include "Effects/HeroKillTrickPlay.h"
#include "Effects/HeroKillVitality.h"
#include "Effects/HeroKillZoneEffects.h"
#include "Rules/HeroKillCombatRules.h"
#include "Skills/HeroKillSkillInteraction.h"

namespace HeroKillDispatcherInternal
{
	/** 从效果参数表中读取整数参数；不存在或类型不匹配时返回 false。 */
	bool TryGetIntParam(const FHeroKillEffectSpec& Spec, const TCHAR* Key, int32& OutValue)
	{
		const FHeroKillEffectParamValue* Param = Spec.Params.Find(Key);
		return Param != nullptr && Param->TryGetInt(OutValue);
	}

	/** 从效果参数表中读取字符串参数；不存在或类型不匹配时返回 false。 */
	bool TryGetStringParam(const FHeroKillEffectSpec& Spec, const TCHAR* Key, FString& OutValue)
	{
		const FHeroKillEffectParamValue* Param = Spec.Params.Find(Key);
		return Param != nullptr && Param->TryGetString(OutValue);
	}

	/** 将装备子类别字符串映射为装备子槽位枚举。 */
	bool TryResolveEquipSlot(const FString& SubCategory, EHeroKillEquipmentSlot& OutSlot)
	{
		if (SubCategory == TEXT("Weapon"))
		{
			OutSlot = EHeroKillEquipmentSlot::Weapon;
			return true;
		}
		if (SubCategory == TEXT("Armor"))
		{
			OutSlot = EHeroKillEquipmentSlot::Armor;
			return true;
		}
		if (SubCategory == TEXT("OffensiveMount") || SubCategory == TEXT("OffensiveHorse"))
		{
			OutSlot = EHeroKillEquipmentSlot::OffensiveHorse;
			return true;
		}
		if (SubCategory == TEXT("DefensiveMount") || SubCategory == TEXT("DefensiveHorse"))
		{
			OutSlot = EHeroKillEquipmentSlot::DefensiveHorse;
			return true;
		}
		return false;
	}

	/** 解析颜色字符串（Red / Black）为卡牌颜色枚举。 */
	bool TryParseConcreteColor(const FString& ColorStr, EHeroKillCardColor& OutColor)
	{
		if (ColorStr == TEXT("Red"))
		{
			OutColor = EHeroKillCardColor::Red;
			return true;
		}
		if (ColorStr == TEXT("Black"))
		{
			OutColor = EHeroKillCardColor::Black;
			return true;
		}
		return false;
	}

	/** 统计目标在手牌、装备、判定三区的总牌数。 */
	int32 CountTargetSelectableCards(const FHeroKillBattle& Battle, int32 TargetSeat)
	{
		return Battle.GetZones().GetHandCards(TargetSeat).Num()
			+ Battle.GetZones().GetAllEquipmentCards(TargetSeat).Num()
			+ Battle.GetZones().GetJudgmentCards(TargetSeat).Num();
	}
}

bool FHeroKillCardPlayDispatcher::TryPlayCard(
	FHeroKillBattle& Battle,
	int32 Seat,
	int32 EntityCardId,
	const TArray<int32>& TargetSeats,
	FString& OutError)
{
	using namespace HeroKillDispatcherInternal;

	// 1. 统一顶层行动闸门校验（未故障、未终局、无挂起请求、空栈、当前行动方、存活、出牌阶段）。
	if (!Battle.EnsureCanAct(Seat, EHeroKillTurnPhase::Play, TEXT("统一出牌派发"), OutError))
	{
		return false;
	}

	// 2. 查实体牌在行动方手牌中，并查局内深拷贝卡牌定义。
	const FHeroKillEntityCard* EntityCard = Battle.Zones.FindEntityCard(EntityCardId);
	if (EntityCard == nullptr || EntityCard->Location != FHeroKillCardLocation::MakeHand(Seat))
	{
		OutError = TEXT("指定实体牌不在当前行动方手牌中");
		return false;
	}
	const FHeroKillCardDefinition* Def = Battle.FindCardDefinition(EntityCard->CardId);
	if (Def == nullptr || !Def->bEnabled)
	{
		OutError = FString::Printf(TEXT("卡牌定义 %s 缺失或未启用"), *EntityCard->CardId);
		return false;
	}
	if (Def->Timing != TEXT("PlayPhase") && Def->Timing != TEXT("PlayPhaseOrDying"))
	{
		OutError = FString::Printf(TEXT("卡牌 %s 的使用时机 %s 不允许在出牌阶段主动打出"), *Def->CardId, *Def->Timing);
		return false;
	}
	if (Def->Effects.Num() == 0)
	{
		OutError = FString::Printf(TEXT("卡牌 %s 缺少可执行的效果定义"), *Def->CardId);
		return false;
	}

	const FHeroKillEffectSpec& PrimaryEffect = Def->Effects[0];
	const FString& HandlerId = PrimaryEffect.HandlerId;

	// 3. 按主效果处理器派发至对应的正式结算路径。
	// 3.1 基础进攻牌（杀）：EFF_DEAL_DAMAGE
	if (HandlerId == TEXT("EFF_DEAL_DAMAGE"))
	{
		int32 MaxTargets = Def->MaxTargets > 0 ? Def->MaxTargets : 1;
		bool bAllowMulti = false;
		const int32 WeaponId = Battle.GetZones().GetEquipmentCardInSlot(Seat, EHeroKillEquipmentSlot::Weapon);
		const FHeroKillEntityCard* WeaponCard = Battle.GetZones().FindEntityCard(WeaponId);
		const FHeroKillCardDefinition* WeaponDef = WeaponCard ? Battle.FindCardDefinition(WeaponCard->CardId) : nullptr;
		const bool bEmptyHandAfterPlay = Battle.GetZones().GetHandCards(Seat).Num() == 1;
		if (WeaponDef != nullptr && bEmptyHandAfterPlay)
		{
			for (const FHeroKillEffectSpec& WeaponEffect : WeaponDef->Effects)
			{
				if (WeaponEffect.HandlerId == TEXT("EFF_STAT_EMPTY_HAND_MULTI"))
				{
					int32 EmptyMax = 3;
					TryGetIntParam(WeaponEffect, TEXT("MaxTargets"), EmptyMax);
					MaxTargets = FMath::Max(MaxTargets, EmptyMax);
					bAllowMulti = true;
				}
			}
		}
		if ((!bAllowMulti && TargetSeats.Num() != 1)
			|| TargetSeats.Num() < FMath::Max(1, Def->MinTargets)
			|| TargetSeats.Num() > MaxTargets)
		{
			OutError = TEXT("进攻牌目标数量不符合卡牌定义");
			return false;
		}
		int32 Damage = 1;
		if (PrimaryEffect.Params.Contains(TEXT("Damage")))
		{
			if (!TryGetIntParam(PrimaryEffect, TEXT("Damage"), Damage) || Damage <= 0)
			{
				OutError = TEXT("进攻牌 Damage 参数必须为正整数");
				return false;
			}
		}
		if (TargetSeats.Num() == 1)
		{
			return FHeroKillStrikePlay::TryBegin(
				Battle,
				EntityCardId,
				TargetSeats[0],
				Damage,
				Def->ResponseCardIds,
				Def->LimitPerTurn,
				OutError);
		}
		return FHeroKillStrikePlay::TryBeginMultiTarget(
			Battle,
			EntityCardId,
			TargetSeats,
			Damage,
			Def->ResponseCardIds,
			Def->LimitPerTurn,
			false,
			OutError);
	}

	// 3.2 回复牌（桃）：EFF_HEAL_HP（出牌阶段自回血；允许空目标或显式传入自身座位）
	if (HandlerId == TEXT("EFF_HEAL_HP"))
	{
		if (TargetSeats.Num() > 1 || (TargetSeats.Num() == 1 && TargetSeats[0] != Seat))
		{
			OutError = TEXT("出牌阶段回复牌只能对自身使用");
			return false;
		}
		int32 HealAmount = 1;
		if (PrimaryEffect.Params.Contains(TEXT("Heal")))
		{
			if (!TryGetIntParam(PrimaryEffect, TEXT("Heal"), HealAmount) || HealAmount <= 0)
			{
				OutError = TEXT("回复牌 Heal 参数必须为正整数");
				return false;
			}
		}
		return FHeroKillVitality::TryUseRecoverCard(Battle, Seat, EntityCardId, HealAmount, OutError);
	}

	// 3.3 摸牌锦囊（无中生有或带抵消白名单的摸牌锦囊）：EFF_DRAW_CARDS
	if (HandlerId == TEXT("EFF_DRAW_CARDS"))
	{
		if (TargetSeats.Num() < Def->MinTargets || TargetSeats.Num() > Def->MaxTargets)
		{
			OutError = TEXT("摸牌锦囊目标数量不符合卡牌定义");
			return false;
		}
		int32 DrawCount = 0;
		if (!TryGetIntParam(PrimaryEffect, TEXT("DrawCount"), DrawCount) || DrawCount <= 0)
		{
			OutError = TEXT("摸牌锦囊 DrawCount 参数必须为正整数");
			return false;
		}
		const int32 EffectSeat = TargetSeats.Num() == 1 ? TargetSeats[0] : Seat;
		const FHeroKillPlayerState* TargetPlayer = Battle.FindPlayer(EffectSeat);
		if (TargetPlayer == nullptr || !TargetPlayer->bAlive)
		{
			OutError = TEXT("摸牌目标不存在或已死亡");
			return false;
		}
		int32 DefaultResponder = INDEX_NONE;
		if (!Def->ResponseCardIds.IsEmpty())
		{
			if (Battle.Trick.bActive || Battle.Dying.bActive)
			{
				OutError = TEXT("已有未结束的锦囊或濒死");
				return false;
			}
			DefaultResponder = (TargetSeats.Num() == 1 && TargetSeats[0] != Seat)
				? TargetSeats[0]
				: Battle.FindDefaultOpponentSeat(Seat);
			if (!Battle.IsValidSeat(DefaultResponder))
			{
				OutError = TEXT("找不到可用的默认抵消响应座位");
				return false;
			}
		}

		const FString CommandTag = FString::Printf(TEXT("PlayCard(Seat=%d,Card=%d,Def=%s,Draw=%d)"), Seat, EntityCardId, *Def->CardId, DrawCount);
		Battle.BeginRootOperation(CommandTag);
		uint64 EventId = 0ULL;
		if (!Battle.TryAllocateEventId(EventId, OutError))
		{
			return false;
		}
		FHeroKillCardMoveBatchRequest ToSettle;
		ToSettle.BatchEventId = EventId;
		ToSettle.ReasonTag = TEXT("PlayDrawTrick");
		FHeroKillCardMoveItem MoveIn;
		MoveIn.EntityCardId = EntityCardId;
		MoveIn.FromLocation = EntityCard->Location;
		MoveIn.ToLocation = FHeroKillCardLocation::MakeSettlement(EventId);
		MoveIn.InsertPosition = EHeroKillZoneInsertPosition::Back;
		ToSettle.Items.Add(MoveIn);
		const FHeroKillCardMoveResult MovedIn = Battle.MoveCardsWithEquipment(ToSettle);
		if (!MovedIn.bSuccess)
		{
			OutError = MovedIn.ErrorReason;
			Battle.MarkInternalFault(OutError);
			return false;
		}
		FHeroKillEventFrame Frame;
		Frame.EventId = EventId;
		Frame.FrameKind = EHeroKillEventFrameKind::Trick;
		Frame.ParentEventId = 0ULL;
		Battle.EventStack.Add(Frame);
		Battle.bRoundProgress = true;
		Battle.RecordCommittedInput(CommandTag, true);
		return FHeroKillTrickPlay::TryExecuteLockedDrawTrick(
			Battle,
			EventId,
			Seat,
			*Def,
			EHeroKillUsageMode::Native,
			{ EntityCardId },
			EffectSeat,
			DefaultResponder,
			DrawCount,
			true,
			OutError,
			Def->CardId == TEXT("CARD_EX_NIHILO"));
	}

	// 3.4 弃置/转移目标牌（过拆 / 顺牵）：EFF_DISCARD_TARGET_CARD / EFF_TRANSFER_TARGET_CARD
	if (HandlerId == TEXT("EFF_DISCARD_TARGET_CARD") || HandlerId == TEXT("EFF_TRANSFER_TARGET_CARD"))
	{
		const bool bTransfer = (HandlerId == TEXT("EFF_TRANSFER_TARGET_CARD"));
		int32 Count = 0;
		if (!TryGetIntParam(PrimaryEffect, TEXT("Count"), Count) || Count != 1)
		{
			OutError = TEXT("目标选牌效果当前仅支持 Count == 1");
			return false;
		}
		if (TargetSeats.Num() != 1 || TargetSeats.Num() < Def->MinTargets || TargetSeats.Num() > Def->MaxTargets)
		{
			OutError = TEXT("选牌锦囊必须且只能指定 1 名目标");
			return false;
		}
		const int32 TargetSeat = TargetSeats[0];
		if (TargetSeat == Seat)
		{
			OutError = TEXT("不能对自己使用弃置或转移目标牌锦囊");
			return false;
		}
		const FHeroKillPlayerState* TargetPlayer = Battle.FindPlayer(TargetSeat);
		if (TargetPlayer == nullptr || !TargetPlayer->bAlive)
		{
			OutError = TEXT("选牌目标不存在或已死亡");
			return false;
		}
		if (bTransfer && Def->BaseDistance > 0)
		{
			// 转移目标牌额外校验实时距离 <= BaseDistance（受进攻马/防御马影响，不受武器攻击范围影响）。
			const FHeroKillDistanceInput Distance = FHeroKillEquipmentPlay::GetDistance(Battle, Seat, TargetSeat);
			const int32 ActualDistance = FHeroKillCombatRules::ComputeDistance(Distance);
			if (ActualDistance > Def->BaseDistance)
			{
				OutError = TEXT("目标超出顺牵距离");
				return false;
			}
		}
		if (CountTargetSelectableCards(Battle, TargetSeat) <= 0)
		{
			OutError = TEXT("目标手牌区、装备区与判定区均为空，无法选牌");
			return false;
		}

		const FString CommandTag = FString::Printf(
			TEXT("PlaySelectTrick(Seat=%d,Card=%d,Def=%s,Target=%d,Transfer=%d)"),
			Seat,
			EntityCardId,
			*Def->CardId,
			TargetSeat,
			bTransfer ? 1 : 0);
		Battle.BeginRootOperation(CommandTag);
		uint64 EventId = 0ULL;
		if (!Battle.TryAllocateEventId(EventId, OutError))
		{
			return false;
		}
		FHeroKillCardMoveBatchRequest ToSettle;
		ToSettle.BatchEventId = EventId;
		ToSettle.ReasonTag = bTransfer ? TEXT("PlayStealTrick") : TEXT("PlayDiscardTrick");
		FHeroKillCardMoveItem MoveIn;
		MoveIn.EntityCardId = EntityCardId;
		MoveIn.FromLocation = EntityCard->Location;
		MoveIn.ToLocation = FHeroKillCardLocation::MakeSettlement(EventId);
		MoveIn.InsertPosition = EHeroKillZoneInsertPosition::Back;
		ToSettle.Items.Add(MoveIn);
		const FHeroKillCardMoveResult MovedIn = Battle.MoveCardsWithEquipment(ToSettle);
		if (!MovedIn.bSuccess)
		{
			OutError = MovedIn.ErrorReason;
			Battle.MarkInternalFault(OutError);
			return false;
		}

		FHeroKillEventFrame Frame;
		Frame.EventId = EventId;
		Frame.ParentEventId = 0ULL;
		Battle.EventStack.Add(Frame);
		Battle.bRoundProgress = true;
		Battle.RecordCommittedInput(CommandTag, true);
		Battle.S28B.LastUsageMode = EHeroKillUsageMode::Native;
		FHeroKillSkillInteraction::TriggerMiaojiForTrickUsage(Battle, Seat, *Def, EHeroKillUsageMode::Native, EventId);

		// 构造脱敏候选列表：手牌仅暴露不透明盲选令牌并内部锁定映射，装备/判定公开实体 ID。
		Battle.SelectTarget.Reset();
		Battle.SelectTarget.bActive = true;
		Battle.SelectTarget.bTransfer = bTransfer;
		Battle.SelectTarget.EventId = EventId;
		Battle.SelectTarget.ActorSeat = Seat;
		Battle.SelectTarget.TargetSeat = TargetSeat;
		Battle.SelectTarget.SourceCardId = EntityCardId;

		if (!Def->ResponseCardIds.IsEmpty())
		{
			Battle.EventStack.Last().FrameKind = EHeroKillEventFrameKind::Trick;
			Battle.Trick.Reset();
			Battle.Trick.bActive = true;
			Battle.Trick.EventId = EventId;
			Battle.Trick.SourceSeat = Seat;
			Battle.Trick.Mode = EHeroKillTrickMode::SelectTarget;
			Battle.Trick.TargetSeats = { TargetSeat };
			Battle.Trick.BaseCardIds = { EntityCardId };
			Battle.Trick.EffectiveCardId = Def->CardId;
			Battle.Trick.bRecordActivePlayOnFinish = true;
			return FHeroKillTrickPlay::StartSpecialNullify(Battle, OutError);
		}
		return BeginTargetSelection(Battle, OutError);
	}

	// 3.5 延时判定牌（乐思 / 画地为牢）：EFF_DELAY_JUDGMENT_SKIP_PLAY
	if (HandlerId == TEXT("EFF_DELAY_JUDGMENT_SKIP_PLAY"))
	{
		if (TargetSeats.Num() != 1 || TargetSeats.Num() < Def->MinTargets || TargetSeats.Num() > Def->MaxTargets)
		{
			OutError = TEXT("延时判定牌必须且只能指定 1 名目标");
			return false;
		}
		if (TargetSeats[0] == Seat)
		{
			OutError = TEXT("延时跳过出牌不能对自己放置");
			return false;
		}
		FString SafeSuitStr;
		EHeroKillCardSuit SafeSuit = EHeroKillCardSuit::None;
		if (!TryGetStringParam(PrimaryEffect, TEXT("SafeSuit"), SafeSuitStr)
			|| !FHeroKillCardAttributeRules::TryParseConcreteSuit(SafeSuitStr, SafeSuit))
		{
			OutError = TEXT("延时判定牌缺少合法的 SafeSuit 参数");
			return false;
		}
		FHeroKillDelayedBinding Binding;
		Binding.EntityCardId = EntityCardId;
		Binding.CardName = Def->CardId;
		Binding.Predicate.bMatchSuit = true;
		Binding.Predicate.Suit = SafeSuit;
		Binding.bSkipPlayOnFail = true;
		Binding.DrawOnSuccess = 0;
		return FHeroKillDelayedPlay::TryPlace(Battle, Binding, TargetSeats[0], OutError);
	}

	// 3.5b 传递型延时致伤牌（手捧雷）：EFF_DELAY_JUDGMENT_LIGHTNING
	if (HandlerId == TEXT("EFF_DELAY_JUDGMENT_LIGHTNING"))
	{
		if (TargetSeats.Num() > 1 || (TargetSeats.Num() == 1 && TargetSeats[0] != Seat))
		{
			OutError = TEXT("手捧雷只能放置于自身判定区");
			return false;
		}
		FString MatchSuitStr = TEXT("Spade");
		TryGetStringParam(PrimaryEffect, TEXT("MatchSuit"), MatchSuitStr);
		EHeroKillCardSuit MatchSuit = EHeroKillCardSuit::Spade;
		if (!FHeroKillCardAttributeRules::TryParseConcreteSuit(MatchSuitStr, MatchSuit))
		{
			OutError = TEXT("手捧雷缺少合法的 MatchSuit 参数");
			return false;
		}
		int32 RankMin = 2;
		int32 RankMax = 9;
		int32 Damage = 3;
		TryGetIntParam(PrimaryEffect, TEXT("RankMin"), RankMin);
		TryGetIntParam(PrimaryEffect, TEXT("RankMax"), RankMax);
		TryGetIntParam(PrimaryEffect, TEXT("Damage"), Damage);
		if (RankMin < 1 || RankMax > 13 || RankMin > RankMax || Damage <= 0)
		{
			OutError = TEXT("手捧雷点数区间或伤害参数非法");
			return false;
		}
		FHeroKillDelayedBinding Binding;
		Binding.EntityCardId = EntityCardId;
		Binding.CardName = Def->CardId;
		Binding.Predicate.bMatchSuit = true;
		Binding.Predicate.Suit = MatchSuit;
		Binding.Predicate.bMatchRank = true;
		Binding.Predicate.RankMin = RankMin;
		Binding.Predicate.RankMax = RankMax;
		Binding.bDamageDelayed = true;
		Binding.DamageAmount = Damage;
		Binding.bTransferOnFailOrNoCard = true;
		Binding.OriginSeat = Seat;
		Binding.bAllowTakeAfterRescue = true;
		return FHeroKillDelayedPlay::TryPlace(Battle, Binding, Seat, OutError);
	}

	// 3.5c 决斗：EFF_DUEL
	if (HandlerId == TEXT("EFF_DUEL"))
	{
		if (TargetSeats.Num() != 1 || TargetSeats.Num() < Def->MinTargets || TargetSeats.Num() > Def->MaxTargets)
		{
			OutError = TEXT("决斗必须且只能指定 1 名目标");
			return false;
		}
		FString StrikeCardId = TEXT("CARD_STRIKE");
		TryGetStringParam(PrimaryEffect, TEXT("StrikeCardId"), StrikeCardId);
		if (StrikeCardId.IsEmpty())
		{
			OutError = TEXT("决斗缺少合法的 StrikeCardId 参数");
			return false;
		}
		return FHeroKillTrickPlay::TryBeginDuel(Battle, EntityCardId, TargetSeats[0], { StrikeCardId }, 1, 1, OutError, true);
	}

	// 3.5d 借刀杀人：EFF_BORROW_KNIFE（TargetSeats = [持武器者, 受击者]）
	if (HandlerId == TEXT("EFF_BORROW_KNIFE"))
	{
		if (TargetSeats.Num() != 2)
		{
			OutError = TEXT("借刀杀人必须指定 2 个座位（依次为持武器者与受击者）");
			return false;
		}
		const int32 HolderSeat = TargetSeats[0];
		const int32 VictimSeat = TargetSeats[1];
		if (HolderSeat == Seat)
		{
			OutError = TEXT("借刀杀人不能指定自己作为持武器者");
			return false;
		}
		const FHeroKillPlayerState* Holder = Battle.FindPlayer(HolderSeat);
		const FHeroKillPlayerState* Victim = Battle.FindPlayer(VictimSeat);
		if (Holder == nullptr || !Holder->bAlive || Victim == nullptr || !Victim->bAlive || HolderSeat == VictimSeat)
		{
			OutError = TEXT("借刀持武器者或受击者无效");
			return false;
		}
		if (Battle.GetZones().GetEquipmentCardInSlot(HolderSeat, EHeroKillEquipmentSlot::Weapon) == FHeroKillEntityCard::InvalidEntityCardId)
		{
			OutError = TEXT("借刀目标装备区没有实体武器");
			return false;
		}
		const FHeroKillDistanceInput HolderDist = FHeroKillEquipmentPlay::GetDistance(Battle, HolderSeat, VictimSeat);
		if (!FHeroKillCombatRules::IsWithinAttackRange(HolderDist))
		{
			OutError = TEXT("受击者不在持武器者的攻击范围内");
			return false;
		}
		FString StrikeCardId = TEXT("CARD_STRIKE");
		TryGetStringParam(PrimaryEffect, TEXT("StrikeCardId"), StrikeCardId);
		return FHeroKillTrickPlay::TryBeginBorrowKnife(Battle, EntityCardId, HolderSeat, VictimSeat, { StrikeCardId }, OutError, true);
	}

	// 3.5e 五谷丰登：EFF_HARVEST_POOL（支持威强优先座位与蝶魂钩子）
	if (HandlerId == TEXT("EFF_HARVEST_POOL"))
	{
		if (TargetSeats.Num() > 0)
		{
			OutError = TEXT("五谷丰登为全场群体锦囊，无需手传目标");
			return false;
		}
		TArray<int32> AliveTargets;
		const int32 SeatCount = Battle.GetSeatCount();
		const int32 PrioritySeat = Battle.PhaseHookConfig.HarvestPrioritySeat;
		if (Battle.IsValidSeat(PrioritySeat))
		{
			const FHeroKillPlayerState* PriorityPlayer = Battle.FindPlayer(PrioritySeat);
			if (PriorityPlayer != nullptr && PriorityPlayer->bAlive)
			{
				AliveTargets.Add(PrioritySeat);
			}
		}
		for (int32 Step = 0; Step < SeatCount; ++Step)
		{
			const int32 Candidate = (Seat + Step) % SeatCount;
			const FHeroKillPlayerState* CandidatePlayer = Battle.FindPlayer(Candidate);
			if (CandidatePlayer != nullptr && CandidatePlayer->bAlive && !AliveTargets.Contains(Candidate))
			{
				AliveTargets.Add(Candidate);
			}
		}
		return FHeroKillTrickPlay::TryBeginHarvestPool(Battle, EntityCardId, AliveTargets, AliveTargets.Num(), OutError, true);
	}

	// 3.5f 群体响应锦囊（烽火狼烟 / 万箭齐发）：EFF_AOE_STRIKE_OR_DAMAGE / EFF_AOE_DODGE_OR_DAMAGE
	if (HandlerId == TEXT("EFF_AOE_STRIKE_OR_DAMAGE") || HandlerId == TEXT("EFF_AOE_DODGE_OR_DAMAGE"))
	{
		if (TargetSeats.Num() > 0)
		{
			OutError = TEXT("群体进攻锦囊无需手传目标");
			return false;
		}
		const bool bIsDodge = (HandlerId == TEXT("EFF_AOE_DODGE_OR_DAMAGE"));
		FString RequiredCardId = bIsDodge ? TEXT("CARD_DODGE") : TEXT("CARD_STRIKE");
		TryGetStringParam(PrimaryEffect, TEXT("RequiredCardId"), RequiredCardId);
		int32 Damage = 1;
		TryGetIntParam(PrimaryEffect, TEXT("Damage"), Damage);
		return FHeroKillOfficialTrickPlay::TryBeginAoeRespond(Battle, EntityCardId, { RequiredCardId }, bIsDodge, Damage, OutError);
	}

	// 3.5g 休养生息：EFF_AOE_HEAL（全员满血禁发）
	if (HandlerId == TEXT("EFF_AOE_HEAL"))
	{
		if (TargetSeats.Num() > 0)
		{
			OutError = TEXT("休养生息无需手传目标");
			return false;
		}
		int32 HealAmount = 1;
		TryGetIntParam(PrimaryEffect, TEXT("Heal"), HealAmount);
		return FHeroKillOfficialTrickPlay::TryExecuteRecuperate(Battle, EntityCardId, HealAmount, OutError);
	}

	// 3.6 即时判定摸牌（观星判）：EFF_IMMEDIATE_JUDGMENT_DRAW
	if (HandlerId == TEXT("EFF_IMMEDIATE_JUDGMENT_DRAW"))
	{
		if (TargetSeats.Num() < Def->MinTargets || TargetSeats.Num() > Def->MaxTargets)
		{
			OutError = TEXT("即时判定牌目标数量不符合卡牌定义");
			return false;
		}
		FString MatchColorStr;
		EHeroKillCardColor MatchColor = EHeroKillCardColor::None;
		int32 DrawCount = 0;
		if (!TryGetStringParam(PrimaryEffect, TEXT("MatchColor"), MatchColorStr)
			|| !TryParseConcreteColor(MatchColorStr, MatchColor)
			|| !TryGetIntParam(PrimaryEffect, TEXT("DrawCount"), DrawCount)
			|| DrawCount <= 0)
		{
			OutError = TEXT("即时判定牌缺少合法的 MatchColor 或 DrawCount 参数");
			return false;
		}

		const FString CommandTag = FString::Printf(
			TEXT("PlayImmediateJudgment(Seat=%d,Card=%d,Def=%s,Color=%s,Draw=%d)"),
			Seat,
			EntityCardId,
			*Def->CardId,
			*MatchColorStr,
			DrawCount);
		Battle.BeginRootOperation(CommandTag);
		uint64 EventId = 0ULL;
		if (!Battle.TryAllocateEventId(EventId, OutError))
		{
			return false;
		}
		FHeroKillCardMoveBatchRequest ToSettle;
		ToSettle.BatchEventId = EventId;
		ToSettle.ReasonTag = TEXT("PlayImmediateJudgment");
		FHeroKillCardMoveItem MoveIn;
		MoveIn.EntityCardId = EntityCardId;
		MoveIn.FromLocation = EntityCard->Location;
		MoveIn.ToLocation = FHeroKillCardLocation::MakeSettlement(EventId);
		MoveIn.InsertPosition = EHeroKillZoneInsertPosition::Back;
		ToSettle.Items.Add(MoveIn);
		const FHeroKillCardMoveResult MovedIn = Battle.MoveCardsWithEquipment(ToSettle);
		if (!MovedIn.bSuccess)
		{
			OutError = MovedIn.ErrorReason;
			Battle.MarkInternalFault(OutError);
			return false;
		}

		FHeroKillEventFrame Frame;
		Frame.EventId = EventId;
		Frame.ParentEventId = 0ULL;
		Battle.EventStack.Add(Frame);
		Battle.bRoundProgress = true;
		Battle.RecordCommittedInput(CommandTag, true);
		Battle.S28B.LastUsageMode = EHeroKillUsageMode::Native;
		FHeroKillSkillInteraction::TriggerMiaojiForTrickUsage(Battle, Seat, *Def, EHeroKillUsageMode::Native, EventId);

		FHeroKillJudgmentPredicate Predicate;
		Predicate.bMatchColor = true;
		Predicate.Color = MatchColor;
		FHeroKillJudgmentResult Flip;
		if (!FHeroKillJudgment::TryFlip(Battle, Predicate, Flip, OutError))
		{
			if (Battle.MatchOutcome != EHeroKillMatchOutcome::BudgetExceeded && !Battle.bInternalFaulted)
			{
				Battle.MarkInternalFault(OutError);
			}
			return false;
		}
		if (Flip.Status == EHeroKillJudgmentStatus::Success)
		{
			const FHeroKillDrawResult Drawn = FHeroKillZoneEffects::TryDrawForSeat(Battle, Seat, DrawCount, EventId);
			if (!Drawn.bSuccess)
			{
				OutError = Drawn.ErrorReason;
				if (Battle.MatchOutcome != EHeroKillMatchOutcome::BudgetExceeded && !Battle.bInternalFaulted)
				{
					Battle.MarkInternalFault(OutError);
				}
				return false;
			}
		}

		const FHeroKillEntityCard* Current = Battle.Zones.FindEntityCard(EntityCardId);
		if (Current != nullptr && Current->Location == FHeroKillCardLocation::MakeSettlement(EventId))
		{
			FHeroKillCardMoveBatchRequest ToDiscard;
			ToDiscard.BatchEventId = EventId;
			ToDiscard.ReasonTag = TEXT("PlayImmediateJudgmentFinish");
			FHeroKillCardMoveItem MoveOut;
			MoveOut.EntityCardId = EntityCardId;
			MoveOut.FromLocation = Current->Location;
			MoveOut.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
			MoveOut.InsertPosition = EHeroKillZoneInsertPosition::Back;
			ToDiscard.Items.Add(MoveOut);
			const FHeroKillCardMoveResult MovedOut = Battle.MoveCardsWithEquipment(ToDiscard);
			if (!MovedOut.bSuccess)
			{
				OutError = MovedOut.ErrorReason;
				Battle.MarkInternalFault(OutError);
				return false;
			}
		}
		if (Battle.EventStack.Num() > 0 && Battle.EventStack.Last().EventId == EventId)
		{
			Battle.EventStack.Pop();
		}
		FHeroKillSkillInteraction::RecordSettledActivePlay(Battle, Seat, Def->CardId, false);
		Battle.EndRootOperation();
		OutError.Reset();
		return true;
	}

	// 3.7 装备牌（武器 / 坐骑 / 防具）：EFF_STAT_DISTANCE_OFFSET / EFF_STAT_ATTACK_RANGE
	if (Def->Category == EHeroKillCardCategory::Equipment
		|| HandlerId == TEXT("EFF_STAT_DISTANCE_OFFSET")
		|| HandlerId == TEXT("EFF_STAT_ATTACK_RANGE"))
	{
		if (TargetSeats.Num() < Def->MinTargets || TargetSeats.Num() > Def->MaxTargets)
		{
			OutError = TEXT("装备牌目标数量不符合卡牌定义");
			return false;
		}
		EHeroKillEquipmentSlot EquipSlot = EHeroKillEquipmentSlot::None;
		if (!TryResolveEquipSlot(Def->SubCategory, EquipSlot))
		{
			OutError = FString::Printf(TEXT("无法识别的装备子槽位 %s"), *Def->SubCategory);
			return false;
		}
		return FHeroKillEquipmentPlay::TryReplace(Battle, Seat, EntityCardId, EquipSlot, OutError);
	}

	OutError = FString::Printf(TEXT("未接入统一出牌派发的效果处理器 %s"), *HandlerId);
	return false;
}

bool FHeroKillCardPlayDispatcher::BeginTargetSelection(FHeroKillBattle& Battle, FString& OutError)
{
	const int32 Seat = Battle.SelectTarget.ActorSeat;
	const int32 TargetSeat = Battle.SelectTarget.TargetSeat;
	const uint64 EventId = Battle.SelectTarget.EventId;

	int32 NextHandToken = 1;
	for (const int32 HandEntityId : Battle.Zones.GetHandCards(TargetSeat))
	{
		FHeroKillSelectCandidate Cand;
		Cand.Zone = EHeroKillCardZone::Hand;
		Cand.PublicEntityCardId = 0;
		Cand.HandOpaqueToken = NextHandToken;
		Battle.SelectTarget.HandTokenToEntityId.Add(NextHandToken, HandEntityId);
		Battle.SelectTarget.Candidates.Add(Cand);
		++NextHandToken;
	}
	for (const int32 EquipEntityId : Battle.Zones.GetAllEquipmentCards(TargetSeat))
	{
		FHeroKillSelectCandidate Cand;
		Cand.Zone = EHeroKillCardZone::Equipment;
		Cand.PublicEntityCardId = EquipEntityId;
		Cand.HandOpaqueToken = 0;
		Battle.SelectTarget.Candidates.Add(Cand);
	}
	for (const int32 JudgeEntityId : Battle.Zones.GetJudgmentCards(TargetSeat))
	{
		FHeroKillSelectCandidate Cand;
		Cand.Zone = EHeroKillCardZone::Judgment;
		Cand.PublicEntityCardId = JudgeEntityId;
		Cand.HandOpaqueToken = 0;
		Battle.SelectTarget.Candidates.Add(Cand);
	}

	if (!Battle.TrySuspendForDecision(Seat, EHeroKillRequestKind::SelectTargetCard, EventId, { TEXT("SelectCard") }, OutError))
	{
		Battle.SelectTarget.Reset();
		Battle.MarkInternalFault(OutError);
		return false;
	}
	Battle.OpenRequest.TargetSeat = TargetSeat;
	Battle.OpenRequest.SelectCandidates = Battle.SelectTarget.Candidates;
	OutError.Reset();
	return true;
}

bool FHeroKillCardPlayDispatcher::ContinueAfterSelectResponse(
	FHeroKillBattle& Battle,
	const FHeroKillResponse& Response,
	FString& OutError)
{
	if (!Battle.SelectTarget.bActive)
	{
		OutError = TEXT("没有正在进行的目标选牌续体");
		return false;
	}

	const uint64 EventId = Battle.SelectTarget.EventId;
	const int32 ActorSeat = Battle.SelectTarget.ActorSeat;
	const int32 TargetSeat = Battle.SelectTarget.TargetSeat;
	const int32 SourceCardId = Battle.SelectTarget.SourceCardId;
	const bool bTransfer = Battle.SelectTarget.bTransfer;

	// 解析最终目标实体 ID（暗手牌经内部锁定令牌映射还原，明牌直接使用公共实体 ID）。
	int32 TargetEntityId = 0;
	if (Response.TargetZone == EHeroKillCardZone::Hand)
	{
		const int32* MappedId = Battle.SelectTarget.HandTokenToEntityId.Find(Response.TargetSlotOrEntityId);
		if (MappedId == nullptr)
		{
			OutError = TEXT("暗手牌盲选令牌不存在");
			return false;
		}
		TargetEntityId = *MappedId;
	}
	else
	{
		TargetEntityId = Response.TargetSlotOrEntityId;
	}

	bool bEffectOk = false;
	if (bTransfer)
	{
		bEffectOk = FHeroKillZoneEffects::TryTransfer(
			Battle,
			TargetEntityId,
			FHeroKillCardLocation::MakeHand(ActorSeat),
			OutError);
	}
	else
	{
		bEffectOk = FHeroKillZoneEffects::TryDiscardOne(
			Battle,
			TargetSeat,
			Response.TargetZone,
			TargetEntityId,
			EventId,
			OutError);
	}
	if (!bEffectOk)
	{
		Battle.SelectTarget.Reset();
		return false;
	}

	// 收尾：仅当出牌底牌仍在当前 EventId 结算区时才移入弃牌堆。
	const FHeroKillEntityCard* SourceCard = Battle.Zones.FindEntityCard(SourceCardId);
	if (SourceCard != nullptr && SourceCard->Location == FHeroKillCardLocation::MakeSettlement(EventId))
	{
		FHeroKillCardMoveBatchRequest ToDiscard;
		ToDiscard.BatchEventId = EventId;
		ToDiscard.ReasonTag = bTransfer ? TEXT("StealTrickFinish") : TEXT("DiscardTrickFinish");
		FHeroKillCardMoveItem MoveOut;
		MoveOut.EntityCardId = SourceCardId;
		MoveOut.FromLocation = SourceCard->Location;
		MoveOut.ToLocation = FHeroKillCardLocation::MakeDiscardPile();
		MoveOut.InsertPosition = EHeroKillZoneInsertPosition::Back;
		ToDiscard.Items.Add(MoveOut);
		const FHeroKillCardMoveResult MovedOut = Battle.MoveCardsWithEquipment(ToDiscard);
		if (!MovedOut.bSuccess)
		{
			OutError = MovedOut.ErrorReason;
			Battle.SelectTarget.Reset();
			return false;
		}
	}

	if (Battle.EventStack.Num() > 0 && Battle.EventStack.Last().EventId == EventId)
	{
		Battle.EventStack.Pop();
	}
	if (SourceCard != nullptr)
	{
		FHeroKillSkillInteraction::RecordSettledActivePlay(Battle, ActorSeat, SourceCard->CardId, false);
	}
	Battle.SelectTarget.Reset();
	Battle.EndRootOperation();
	OutError.Reset();
	return true;
}
