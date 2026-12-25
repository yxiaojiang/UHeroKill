// 版权与工程归属：HeroKill
// 职责：把既有对局夹具的开局请求原样换成新内核开局配置，并提供配装技能对照测试共用的推进、答复与日志查询。
// 依赖：HeroKillS21Fixture.h、HKBattleFlowKernel.h。
// 生命周期边界：仅用于自动化测试编译单元；只转换字段，不改动技能、印、牌表与体力。

#pragma once

#include "HeroKillS21Fixture.h"
#include "Kernel/HKBattleFlowKernel.h"

namespace HKLoadoutParity
{
	/** 复制开局请求：体力、牌表、种子、技能、主辅印与印槽逐字段照搬。SeatCount 大于 2 时补无配装的敌方席位。 */
	inline FHKBattleFlowStartConfig MakeConfig(const FHeroKillBattleStartRequest& Req, bool bStartInPlay, int32 SeatCount = 2)
	{
		FHKBattleFlowStartConfig Cfg;
		Cfg.BattleId = Req.BattleId;
		Cfg.BattleSeed = Req.BattleSeed;
		Cfg.OpeningCardsPerSeat = Req.OpeningCardsPerSeat;
		Cfg.BaseDrawPerTurn = Req.DrawPerTurn;
		Cfg.MaxRootBudget = Req.EventStackBudget;
		Cfg.bStartInPlayPhase = bStartInPlay;
		Cfg.Deck = Req.Deck;
		Cfg.LoadoutCatalog.CardsById = Req.CardsById;
		Cfg.LoadoutCatalog.SkillsById = Req.SkillsById;
		Cfg.LoadoutCatalog.MainSealsById = Req.MainSealsById;
		Cfg.LoadoutCatalog.SupportSealsById = Req.SupportSealsById;
		for (int32 Seat = 0; Seat < SeatCount; ++Seat)
		{
			const FHeroKillHeroDefinition& Hero = Seat == 0 ? Req.Seat0Hero : Req.Seat1Hero;
			FHKSeatStartConfig S;
			S.Seat = Seat;
			S.Faction = Seat == 0 ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
			S.bIsHuman = false;
			S.MaxHp = Hero.MaxHp;
			S.InitialHp = Hero.InitialHp > 0 ? Hero.InitialHp : Hero.MaxHp;
			Cfg.Seats.Add(S);
			if (Seat < 2)
			{
				FHKSeatLoadoutConfig Loadout;
				Loadout.Mode = Req.LoadoutMode;
				Loadout.Hero = Hero;
				Loadout.HeroStar = Seat == 0 ? Req.Seat0HeroStar : Req.Seat1HeroStar;
				Loadout.HeroLevel = Seat == 0 ? Req.Seat0HeroLevel : Req.Seat1HeroLevel;
				Loadout.Slots = Seat == 0 ? Req.Seat0Seals : Req.Seat1Seals;
				Cfg.SeatLoadouts.Add(Seat, Loadout);
			}
		}
		return Cfg;
	}

	inline FHKFlowDecisionSubmission Reply(const FHKBattleFlowKernel& K, bool bAccept, const TArray<int32>& Cards = {})
	{
		FHKFlowDecisionSubmission Sub;
		Sub.BattleId = K.GetBattleId();
		Sub.RequestSeq = K.GetOpenRequest().RequestSeq;
		Sub.ResponderSeat = K.GetOpenRequest().ResponderSeat;
		Sub.Kind = K.GetOpenFlowRequestKind();
		Sub.bAccept = bAccept;
		Sub.ChosenEntityCardIds = Cards;
		return Sub;
	}

	inline bool IsSkillAsk(const FHKBattleFlowKernel& K)
	{
		return K.HasOpenRequest() && K.GetOpenFlowRequestKind() == EHKFlowRequestKind::WindowSkillConfirm;
	}

	/** 放弃当前全部请求。 */
	inline bool DeclineAll(FHKBattleFlowKernel& K, FString& Err)
	{
		for (int32 Guard = 0; K.HasOpenRequest() && Guard < 64; ++Guard)
		{
			if (!K.SubmitDecision(Reply(K, false), Err)) return false;
		}
		return !K.HasOpenRequest();
	}

	/** 从当前位置推进阶段，直到出现技能确认。 */
	inline bool AdvanceToSkillAsk(FHKBattleFlowKernel& K, FString& Err)
	{
		for (int32 Guard = 0; Guard < 12; ++Guard)
		{
			if (IsSkillAsk(K)) return true;
			if (K.HasOpenRequest()) return false;
			const bool bMoved = K.GetPhase() == EHeroKillTurnPhase::Play ? K.TryEndPlay(K.GetTurnOwnerSeat(), Err) : K.TryAdvancePhase(Err);
			if (!bMoved) return false;
		}
		return false;
	}

	/** 放弃沿途确认并推进到出牌阶段。 */
	inline bool AdvanceToPlay(FHKBattleFlowKernel& K, FString& Err)
	{
		for (int32 Guard = 0; Guard < 8; ++Guard)
		{
			if (!DeclineAll(K, Err)) return false;
			if (K.GetPhase() == EHeroKillTurnPhase::Play) return true;
			if (!K.TryAdvancePhase(Err)) return false;
		}
		return false;
	}

	/** 按席位、技能与主槽查找来源；MainSlot 为 INDEX_NONE 时取第一个同名实例。 */
	inline const FHKSourceInstance* FindSource(const FHKBattleFlowKernel& K, int32 Seat, const FString& SkillId, int32 MainSlot = INDEX_NONE)
	{
		for (const FHKLoadoutSkillInstance& Skill : K.GetLoadoutRuntime().GetSkills())
		{
			if (Skill.OwnerSeat == Seat && Skill.SkillId == SkillId
				&& (MainSlot == INDEX_NONE || Skill.Contributors.ContainsByPredicate([MainSlot](const FHKLoadoutContributor& C) { return C.MainSlotIndex == MainSlot; })))
			{
				return K.GetRegistry().FindInstance(Skill.SourceInstanceId);
			}
		}
		return nullptr;
	}

	/** 求有效定义；失败时返回未设置。 */
	inline TOptional<FHKEffectiveSkill> Resolve(const FHKBattleFlowKernel& K, const FHKSourceInstance* Inst, int32 TargetSeat)
	{
		FHKEffectiveSkill Out;
		if (!Inst || !K.GetLoadoutRuntime().ResolveEffectiveSkill(Inst->SourceInstanceId, TargetSeat, K.GetRegistry(),
			[&K](int32 Seat) { return K.FindPlayer(Seat) && K.FindPlayer(Seat)->CurrentHp > 0; }, Out))
		{
			return {};
		}
		return Out;
	}

	inline uint64 SkillDraws(const FHKBattleFlowKernel& K)
	{
		return K.GetBattleRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill);
	}

	inline bool LogHas(const FHKBattleFlowKernel& K, const FString& A, const FString& B = FString())
	{
		return K.GetExecutionLog().ContainsByPredicate([&](const FString& Line) { return Line.Contains(A) && (B.IsEmpty() || Line.Contains(B)); });
	}

	/** 取含指定片段的日志行，用于顺序与换槽对照。 */
	inline TArray<FString> LogLines(const FHKBattleFlowKernel& K, const FString& Part)
	{
		return K.GetExecutionLog().FilterByPredicate([&Part](const FString& Line) { return Line.Contains(Part); });
	}

	inline FHeroKillEffectSpec MakeEffect(const TCHAR* Handler, const TCHAR* Param = nullptr, int32 Value = 0)
	{
		FHeroKillEffectSpec E;
		E.HandlerId = Handler;
		if (Param) E.Params.Add(Param, FHeroKillEffectParamValue::MakeInt(Value));
		return E;
	}

	inline FHeroKillSkillDefinition MakeSkill(const TCHAR* Id, EHeroKillSkillTriggerMode Mode, const TCHAR* Timing, const TCHAR* TargetRule, int32 Prob, const FHeroKillEffectSpec& Effect)
	{
		FHeroKillSkillDefinition S;
		S.SkillId = Id;
		S.Name = Id;
		S.SourceCategory = EHeroKillSkillDefSource::Innate;
		S.TriggerMode = Mode;
		S.ListenTiming = Timing;
		S.TargetRule = TargetRule;
		S.bAskBeforeRoll = Mode == EHeroKillSkillTriggerMode::OptionalTrigger;
		S.BaseProbBp = Prob;
		S.Effects.Add(Effect);
		return S;
	}

	/** 单条整数修正辅印。 */
	inline FHeroKillSupportSealDefinition MakeIntSeal(const TCHAR* SealId, const TCHAR* TargetSkill, EHeroKillSealModifierKind Kind, EHeroKillSealModifierOp Op, const TCHAR* Param, int32 Value)
	{
		FHeroKillSupportSealDefinition S;
		S.SealId = SealId;
		S.Levels.AddDefaulted_GetRef().Level = 1;
		FHeroKillSealModifierDefinition& M = S.Modifiers.AddDefaulted_GetRef();
		M.ModifierId = SealId;
		M.Scope = EHeroKillSealBindingScope::Owner;
		M.TargetSkillId = TargetSkill;
		M.Kind = Kind;
		M.Op = Op;
		M.Parameter = Param;
		M.Value = FHeroKillSealModifierValue::MakeInt(Value);
		return S;
	}

	/** 向辅印追加一条子效果。 */
	inline void AddSubEffect(FHeroKillSupportSealDefinition& Seal, const TCHAR* ModifierId, const TCHAR* TargetSkill, const TCHAR* Timing, const FHeroKillEffectSpec& Effect, int32 Priority = 0)
	{
		if (Seal.Levels.IsEmpty()) Seal.Levels.AddDefaulted_GetRef().Level = 1;
		FHeroKillSealModifierDefinition& M = Seal.Modifiers.AddDefaulted_GetRef();
		M.ModifierId = ModifierId;
		M.Scope = EHeroKillSealBindingScope::Owner;
		M.TargetSkillId = TargetSkill;
		M.Kind = EHeroKillSealModifierKind::AppendedSubEffect;
		M.Op = EHeroKillSealModifierOp::AppendEffect;
		M.Parameter = TEXT("Effects");
		M.Priority = Priority;
		M.Value.Type = FHeroKillSealModifierValue::EType::SubEffect;
		M.Value.SubEffect.TriggerTiming = Timing;
		M.Value.SubEffect.Effect = Effect;
	}

	/** 按判定记录涉及的统计分组汇总自然分母与生效数，同一分组只计一次。 */
	inline FHeroKillFunnelCounts SumFunnel(const FHKBattleFlowKernel& K)
	{
		FHeroKillFunnelCounts Sum;
		TSet<FString> Seen;
		for (const FHKProbJudgmentRecord& Rec : K.GetProbabilityRuntime().GetRecords())
		{
			const FString Id = FString::Printf(TEXT("%s|%d|%s|%d"), *Rec.SourceId, Rec.Level, *Rec.UnitLabel, Rec.FinalThreshold);
			const FHeroKillFunnelCounts* Counts = K.GetProbabilityRuntime().GetFunnel().Find(FHeroKillFunnelKey{ Rec.SourceId, Rec.Level, Rec.UnitLabel, Rec.FinalThreshold });
			if (Counts && !Seen.Contains(Id))
			{
				Sum.NaturalJudgments += Counts->NaturalJudgments;
				Sum.EffectsApplied += Counts->EffectsApplied;
			}
			Seen.Add(Id);
		}
		return Sum;
	}

	inline int32 FindCard(const FHKBattleFlowKernel& K, int32 Seat, const TCHAR* CardId)
	{
		for (int32 Id : K.GetZones().GetHandCards(Seat))
		{
			const FHeroKillEntityCard* C = K.GetZones().FindEntityCard(Id);
			if (C && C->CardId == CardId) return Id;
		}
		return FHeroKillEntityCard::InvalidEntityCardId;
	}
}
