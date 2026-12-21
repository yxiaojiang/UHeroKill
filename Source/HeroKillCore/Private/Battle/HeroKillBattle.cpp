// 版权与工程归属：HeroKill
// 职责：实现双座位对局的深拷贝开局、按 bShuffle 洗牌、按座次发牌、卡牌定义查询与共用救援牌名单生成。
// 依赖：HeroKillBattle.h。
// 生命周期边界：失败路径不替换当前对局。成功后牌表、卡牌定义、英雄和玩家状态都落在本对象内部。

#include "Battle/HeroKillBattle.h"

namespace HeroKillBattleInternal
{
	/** 用英雄副本填一个座位。体力取定义里的初始值，回合计数保持 0。 */
	FHeroKillPlayerState MakePlayer(
		int32 Seat,
		const FHeroKillHeroDefinition& Hero,
		EHeroKillBattleFaction Faction = EHeroKillBattleFaction::Ally,
		bool bIsHuman = false)
	{
		FHeroKillPlayerState Player;
		Player.Seat = Seat;
		Player.Faction = Faction;
		Player.bIsHuman = bIsHuman;
		Player.bSkipFullTurn = false;
		Player.Hero = Hero;
		Player.MaxHp = Hero.MaxHp;
		Player.CurrentHp = Hero.InitialHp;
		Player.bAlive = Player.CurrentHp > 0;
		Player.CompletedTurnCount = 0;
		return Player;
	}
}

bool FHeroKillBattle::TryStart(const FHeroKillBattleStartRequest& Request, FString& OutError)
{
	// 开局入口面向新对局或重开，不走回合内行动闸门；全部校验通过后才原子替换当前对象。
	if (Request.BattleId == 0ULL)
	{
		OutError = TEXT("对局 ID 必须大于 0");
		return false;
	}
	if (Request.RuleSetId.IsEmpty() || Request.ContentVersion.IsEmpty())
	{
		OutError = TEXT("规则集 ID 和内容版本不得为空");
		return false;
	}
	if (Request.OpeningCardsPerSeat <= 0)
	{
		OutError = TEXT("开局每位发牌张数必须大于 0");
		return false;
	}
	if (Request.DrawPerTurn <= 0)
	{
		OutError = TEXT("每回合摸牌张数必须大于 0");
		return false;
	}
	if (Request.MaxRounds <= 0 || Request.EventStackBudget <= 0)
	{
		OutError = TEXT("最大轮数和事件预算都必须为正整数");
		return false;
	}
	if (Request.HandLimitOverride < -1)
	{
		OutError = TEXT("手牌上限覆盖只能是 -1（按体力）或非负整数");
		return false;
	}

	const bool bUseSeatConfigs = !Request.Seats.IsEmpty();
	int32 SeatCount = 2;
	int32 StartActiveSeat = 0;
	int32 FoundHumanSeat = -1;
	FString HeroError;

	if (bUseSeatConfigs)
	{
		SeatCount = Request.Seats.Num();
		if (SeatCount < 2 || SeatCount > FHeroKillSkillRegistry::MaxSupportedSeats)
		{
			OutError = FString::Printf(TEXT("座位数必须位于 2..%d 之间（实际 %d）"), FHeroKillSkillRegistry::MaxSupportedSeats, SeatCount);
			return false;
		}
		if (Request.FirstActiveSeat < 0 || Request.FirstActiveSeat >= SeatCount)
		{
			OutError = FString::Printf(TEXT("先手座位号 %d 越界（有效范围 0..%d）"), Request.FirstActiveSeat, SeatCount - 1);
			return false;
		}
		StartActiveSeat = Request.FirstActiveSeat;

		int32 AllyCount = 0;
		int32 EnemyCount = 0;
		int32 HumanCount = 0;
		TSet<FString> SeenHeroIds;
		for (int32 Seat = 0; Seat < SeatCount; ++Seat)
		{
			const FHeroKillBattleSeatConfig& Cfg = Request.Seats[Seat];
			if (!Cfg.Hero.Validate(HeroError))
			{
				OutError = FString::Printf(TEXT("座位 %d 英雄非法：%s"), Seat, *HeroError);
				return false;
			}
			if (Request.LoadoutMode == EHeroKillLoadoutMode::Official && SeenHeroIds.Contains(Cfg.Hero.HeroId))
			{
				OutError = FString::Printf(TEXT("正式局全场英雄禁止重复：%s（座位 %d）"), *Cfg.Hero.HeroId, Seat);
				return false;
			}
			SeenHeroIds.Add(Cfg.Hero.HeroId);

			if (Cfg.Faction == EHeroKillBattleFaction::Ally)
			{
				++AllyCount;
			}
			else if (Cfg.Faction == EHeroKillBattleFaction::Enemy)
			{
				++EnemyCount;
			}
			else
			{
				OutError = FString::Printf(TEXT("座位 %d 阵营非法"), Seat);
				return false;
			}

			if (Cfg.bIsHuman)
			{
				if (Cfg.Faction != EHeroKillBattleFaction::Ally)
				{
					OutError = FString::Printf(TEXT("真人座位 %d 必须归属我方阵营（Ally），禁止配置为敌方"), Seat);
					return false;
				}
				++HumanCount;
				FoundHumanSeat = Seat;
			}
		}
		if (AllyCount == 0 || EnemyCount == 0)
		{
			OutError = TEXT("双阵营对局必须确保我方与敌方各自至少有 1 名参与者");
			return false;
		}
		if (HumanCount > 1)
		{
			OutError = FString::Printf(TEXT("单机多人对局最多允许 1 名真人参与者（实际 %d）"), HumanCount);
			return false;
		}
	}
	else
	{
		if (!Request.Seat0Hero.Validate(HeroError) || !Request.Seat1Hero.Validate(HeroError))
		{
			OutError = HeroError;
			return false;
		}
		if (Request.LoadoutMode == EHeroKillLoadoutMode::Official && Request.Seat0Hero.HeroId == Request.Seat1Hero.HeroId)
		{
			OutError = FString::Printf(TEXT("正式局全场英雄禁止重复：%s"), *Request.Seat0Hero.HeroId);
			return false;
		}
		if (Request.FirstActiveSeat != 0 && Request.FirstActiveSeat != 1)
		{
			OutError = FString::Printf(TEXT("双座位先手座位号 %d 越界（有效范围 0..1）"), Request.FirstActiveSeat);
			return false;
		}
		StartActiveSeat = Request.FirstActiveSeat;
	}

	// 先在临时对局里完成深拷贝、展开、可选洗牌和发牌；任一步失败均丢弃临时对象，不碰当前对局。
	FHeroKillBattle Candidate;
	Candidate.BattleId = Request.BattleId;
	Candidate.BattleSeed = Request.BattleSeed;
	Candidate.RuleSetId = Request.RuleSetId;
	Candidate.ContentVersion = Request.ContentVersion;
	Candidate.RoundCount = 0;
	Candidate.DrawPerTurn = Request.DrawPerTurn;
	Candidate.MaxRounds = Request.MaxRounds;
	Candidate.EventStackBudget = Request.EventStackBudget;
	Candidate.HandLimitOverride = Request.HandLimitOverride;
	Candidate.bTeamBattle = bUseSeatConfigs;
	Candidate.HumanSeat = FoundHumanSeat;
	Candidate.FirstActiveSeat = StartActiveSeat;
	Candidate.ActiveSeat = StartActiveSeat;
	Candidate.Phase = EHeroKillTurnPhase::Start;
	Candidate.bDrawConsumedThisTurn = false;
	Candidate.NextMoveBatchSeq = 1ULL;
	Candidate.CardsById = Request.CardsById;
	Candidate.SkillsById = Request.SkillsById;
	Candidate.MainSealsById = Request.MainSealsById;
	Candidate.SupportSealsById = Request.SupportSealsById;
	Candidate.DeckCopy = Request.Deck;
	Candidate.Rng = FHeroKillBattleRng(Request.BattleSeed);
	Candidate.Players.Reset();
	Candidate.SeatHeroStars.SetNum(SeatCount);
	Candidate.SeatHeroLevels.SetNum(SeatCount);
	Candidate.EquippedSeals.SetNum(SeatCount);

	if (bUseSeatConfigs)
	{
		for (int32 Seat = 0; Seat < SeatCount; ++Seat)
		{
			const FHeroKillBattleSeatConfig& Cfg = Request.Seats[Seat];
			Candidate.Players.Add(HeroKillBattleInternal::MakePlayer(Seat, Cfg.Hero, Cfg.Faction, Cfg.bIsHuman));
			Candidate.SeatHeroStars[Seat] = Cfg.HeroStar;
			Candidate.SeatHeroLevels[Seat] = Cfg.HeroLevel;
		}
	}
	else
	{
		Candidate.Players.Add(HeroKillBattleInternal::MakePlayer(0, Request.Seat0Hero, EHeroKillBattleFaction::Ally, true));
		Candidate.Players.Add(HeroKillBattleInternal::MakePlayer(1, Request.Seat1Hero, EHeroKillBattleFaction::Enemy, false));
		Candidate.SeatHeroStars[0] = Request.Seat0HeroStar;
		Candidate.SeatHeroLevels[0] = Request.Seat0HeroLevel;
		Candidate.SeatHeroStars[1] = Request.Seat1HeroStar;
		Candidate.SeatHeroLevels[1] = Request.Seat1HeroLevel;
	}

	// Step 20/28：新局初始化时重建技能注册表并自动注册全部座位英雄的自带技能（新局天然重置整局计次）。
	for (int32 Seat = 0; Seat < Candidate.Players.Num(); ++Seat)
	{
		for (const FString& SkillId : Candidate.Players[Seat].Hero.InnateSkillIds)
		{
			if (SkillId.IsEmpty())
			{
				continue;
			}
			FHeroKillSkillInstance IgnoredInst;
			FString IgnoredErr;
			Candidate.SkillRegistry.TryRegister(Seat, EHeroKillSkillInstanceSource::Innate, SkillId, IgnoredInst, IgnoredErr);
		}
	}

	Candidate.LoadoutMode = Request.LoadoutMode;

	for (int32 Seat = 0; Seat < Candidate.Players.Num(); ++Seat)
	{
		const TArray<FHeroKillSealSlot>& Slots = bUseSeatConfigs
			? Request.Seats[Seat].Seals
			: (Seat == 0 ? Request.Seat0Seals : Request.Seat1Seals);
		if (Candidate.LoadoutMode == EHeroKillLoadoutMode::Official)
		{
			FHeroKillSingleHeroLoadoutInput LoadoutInput;
			LoadoutInput.Mode = EHeroKillLoadoutMode::Official;
			LoadoutInput.Hero = &Candidate.Players[Seat].Hero;
			LoadoutInput.HeroStar = Candidate.SeatHeroStars[Seat];
			LoadoutInput.HeroLevel = Candidate.SeatHeroLevels[Seat];
			LoadoutInput.Slots = Slots;
			LoadoutInput.CardsById = &Candidate.CardsById;
			LoadoutInput.SkillsById = &Candidate.SkillsById;
			LoadoutInput.MainSealsById = &Candidate.MainSealsById;
			LoadoutInput.SupportSealsById = &Candidate.SupportSealsById;
			LoadoutInput.bIncludeBindingDiagnostics = true;
			const FHeroKillSingleHeroLoadoutResult Validation = FHeroKillSingleHeroLoadoutValidator::Validate(LoadoutInput);
			if (!Validation.bValid)
			{
				OutError = Validation.SlotIssues.Num() > 0 ? Validation.SlotIssues[0].Reason : Validation.HeroIssueReason;
				return false;
			}
		}

		TSet<int32> SeenMainSlots;
		TSet<int32> SeenSupportSlots;
		for (const FHeroKillSealSlot& Slot : Slots)
		{
			TSet<int32>& Seen = Slot.Category == EHeroKillSealCategory::Main ? SeenMainSlots : SeenSupportSlots;
			if (Seen.Contains(Slot.SlotIndex))
			{
				OutError = FString::Printf(TEXT("座位 %d 开局配装重复声明槽位 %d（%s）"), Seat, Slot.SlotIndex, *Slot.SealId);
				return false;
			}
			Seen.Add(Slot.SlotIndex);
			FHeroKillSealSlotError Error;
			if (!Candidate.TrySetSealSlot(Seat, Slot, Error))
			{
				OutError = MoveTemp(Error.Reason);
				return false;
			}
		}
	}

	if (!Candidate.Zones.InitializeFromDeck(Candidate.DeckCopy, SeatCount, OutError))
	{
		return false;
	}

	if (Candidate.DeckCopy.bShuffle)
	{
		// 尊重牌表 bShuffle 开关：true 时在开局发牌前消费洗牌流洗牌；false 时保持原序且零消耗。
		if (!Candidate.Zones.ShuffleDrawPile(Candidate.Rng, OutError))
		{
			return false;
		}
	}

	const FHeroKillOpeningDealResult Deal = Candidate.Zones.DealOpeningHands(Request.OpeningCardsPerSeat, Candidate.BattleId);
	if (!Deal.bSuccess)
	{
		OutError = Deal.ErrorReason;
		return false;
	}

	*this = MoveTemp(Candidate);
	OutError.Reset();
	return true;
}

const FHeroKillPlayerState* FHeroKillBattle::FindPlayer(int32 Seat) const
{
	if (Seat < 0 || Seat >= Players.Num())
	{
		return nullptr;
	}
	return &Players[Seat];
}

FHeroKillPlayerState* FHeroKillBattle::FindPlayerMutable(int32 Seat)
{
	if (Seat < 0 || Seat >= Players.Num())
	{
		return nullptr;
	}
	return &Players[Seat];
}

int32 FHeroKillBattle::FindNextAliveSeat(int32 FromSeat) const
{
	const int32 SeatCount = Players.Num();
	if (SeatCount <= 0)
	{
		return INDEX_NONE;
	}
	const int32 Start = (FromSeat >= 0 && FromSeat < SeatCount) ? FromSeat : 0;
	for (int32 Step = 1; Step <= SeatCount; ++Step)
	{
		const int32 CandidateSeat = (Start + Step) % SeatCount;
		if (Players[CandidateSeat].bAlive)
		{
			return CandidateSeat;
		}
	}
	return INDEX_NONE;
}

int32 FHeroKillBattle::FindDefaultOpponentSeat(int32 FromSeat) const
{
	const FHeroKillPlayerState* Actor = FindPlayer(FromSeat);
	if (Actor == nullptr)
	{
		return INDEX_NONE;
	}
	const int32 SeatCount = Players.Num();
	// 优先沿逆时针查找首个存活的敌对阵营座位。
	for (int32 Step = 1; Step < SeatCount; ++Step)
	{
		const int32 CandidateSeat = (FromSeat + Step) % SeatCount;
		const FHeroKillPlayerState& Candidate = Players[CandidateSeat];
		if (Candidate.bAlive && Candidate.Faction != Actor->Faction)
		{
			return CandidateSeat;
		}
	}
	// 兼容旧双座位测试或特殊同阵营场景：回退首个其他存活座位。
	for (int32 Step = 1; Step < SeatCount; ++Step)
	{
		const int32 CandidateSeat = (FromSeat + Step) % SeatCount;
		if (Players[CandidateSeat].bAlive)
		{
			return CandidateSeat;
		}
	}
	return INDEX_NONE;
}

int32 FHeroKillBattle::ComputeBaseRingDistance(int32 ActorSeat, int32 TargetSeat) const
{
	const FHeroKillPlayerState* Actor = FindPlayer(ActorSeat);
	const FHeroKillPlayerState* Target = FindPlayer(TargetSeat);
	if (Actor == nullptr || Target == nullptr || !Actor->bAlive || !Target->bAlive)
	{
		return INDEX_NONE;
	}
	if (ActorSeat == TargetSeat)
	{
		return 0;
	}
	// 仅统计当前存活座位构成的环形序列最短路径距离（逆时针与顺时针取小）。
	const int32 SeatCount = Players.Num();
	int32 AliveCount = 0;
	int32 ActorAliveIdx = INDEX_NONE;
	int32 TargetAliveIdx = INDEX_NONE;
	for (int32 Seat = 0; Seat < SeatCount; ++Seat)
	{
		if (!Players[Seat].bAlive)
		{
			continue;
		}
		if (Seat == ActorSeat)
		{
			ActorAliveIdx = AliveCount;
		}
		if (Seat == TargetSeat)
		{
			TargetAliveIdx = AliveCount;
		}
		++AliveCount;
	}
	if (AliveCount <= 1 || ActorAliveIdx == INDEX_NONE || TargetAliveIdx == INDEX_NONE)
	{
		return INDEX_NONE;
	}
	const int32 Ccw = (TargetAliveIdx - ActorAliveIdx + AliveCount) % AliveCount;
	const int32 Cw = (ActorAliveIdx - TargetAliveIdx + AliveCount) % AliveCount;
	return FMath::Min(Ccw, Cw);
}

bool FHeroKillBattle::IsAlliesWith(int32 SeatA, int32 SeatB) const
{
	const FHeroKillPlayerState* A = FindPlayer(SeatA);
	const FHeroKillPlayerState* B = FindPlayer(SeatB);
	if (A == nullptr || B == nullptr)
	{
		return false;
	}
	return A->Faction == B->Faction;
}

void FHeroKillBattle::ScheduleSkipFullTurn(int32 Seat)
{
	if (FHeroKillPlayerState* Player = FindPlayerMutable(Seat))
	{
		if (Player->bAlive)
		{
			Player->bSkipFullTurn = true;
		}
	}
}

const FHeroKillCardDefinition* FHeroKillBattle::FindCardDefinition(const FString& CardId) const
{
	return CardsById.Find(CardId);
}

const FHeroKillSkillDefinition* FHeroKillBattle::FindSkillDefinition(const FString& SkillId) const
{
	return SkillsById.Find(SkillId);
}

TArray<FString> FHeroKillBattle::GetSharedRescueCardIds() const
{
	TArray<FString> Result;
	for (const TPair<FString, FHeroKillCardDefinition>& Pair : CardsById)
	{
		const FHeroKillCardDefinition& Def = Pair.Value;
		if (!Def.bEnabled || !Def.Timing.Contains(TEXT("Dying")))
		{
			continue;
		}
		const bool bHasHeal = Def.Effects.ContainsByPredicate([](const FHeroKillEffectSpec& Effect)
		{
			return Effect.HandlerId == TEXT("EFF_HEAL_HP");
		});
		if (bHasHeal)
		{
			Result.Add(Def.CardId);
		}
	}
	Result.Sort();
	return Result;
}

bool FHeroKillBattle::TryResolveRescueHealAmount(const FString& CardId, int32& OutHealAmount, FString& OutError) const
{
	OutHealAmount = 0;
	const FHeroKillCardDefinition* Def = FindCardDefinition(CardId);
	if (Def == nullptr)
	{
		OutError = FString::Printf(TEXT("局内缺少救援牌定义：%s"), *CardId);
		return false;
	}
	if (!Def->bEnabled)
	{
		OutError = FString::Printf(TEXT("救援牌定义已禁用：%s"), *CardId);
		return false;
	}
	if (!Def->Timing.Contains(TEXT("Dying")))
	{
		OutError = FString::Printf(TEXT("卡牌未授权濒死救援时机：%s"), *CardId);
		return false;
	}
	const FHeroKillEffectSpec* HealEffect = Def->Effects.FindByPredicate([](const FHeroKillEffectSpec& Effect)
	{
		return Effect.HandlerId == TEXT("EFF_HEAL_HP");
	});
	if (HealEffect == nullptr)
	{
		OutError = FString::Printf(TEXT("救援牌定义缺少 EFF_HEAL_HP 效果：%s"), *CardId);
		return false;
	}
	int32 HealAmount = 1;
	if (const FHeroKillEffectParamValue* Param = HealEffect->Params.Find(TEXT("Heal")))
	{
		if (!Param->TryGetInt(HealAmount) || HealAmount <= 0)
		{
			OutError = FString::Printf(TEXT("救援牌 Heal 参数必须为正整数：%s"), *CardId);
			return false;
		}
	}
	OutHealAmount = HealAmount;
	OutError.Reset();
	return true;
}
