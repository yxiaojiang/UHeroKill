// 版权与工程归属：HeroKill
// 职责：提供 M1 最小骨架试点的声明式脚本测试工具、完整状态快照比对、因果树闭合校验与 B437 隔离配置构造器。
// 依赖：HeroKillCore/Public/Kernel/*、HeroKillPlayerState.h 与 UE Core。仅在 Editor 测试模块使用。
// 生命周期边界：纯头文件测试夹具，不进入正式运行包。

#pragma once

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "HAL/PlatformMemory.h"
#include "HAL/PlatformTime.h"
#include "UObject/UObjectArray.h"
#include "Kernel/HKCombatKernel.h"
#include "Players/HeroKillPlayerState.h"

namespace HeroKillKernelPilotTestInternal
{
	/** KP-01 确定性命中种子（SkillStream 首抽 SampleU=2687 < 5000，真实触发承接与回血）。 */
	static constexpr uint64 PilotHitSeed = 20261200ULL;

	/** KP-01 确定性失掷对照种子（SkillStream 首抽 SampleU=7808 >= 5000）。 */
	static constexpr uint64 PilotMissSeed = 20261223ULL;

	/** KP-02 确定性无偏拒绝采样重抽种子（raw1=4294964975 >= 4294960000 触发重抽，raw2 产出 SampleU=1627，RawDraws=2, Attempts=1）。 */
	static constexpr uint64 PilotRejectionRedrawSeed = 70241ULL;

	/** 构造 7 席或指定席位的纯值测试牌表（默认 40 张实体牌，允许回收）。 */
	inline FHeroKillDeckDefinition MakePilotDeck(int32 CardCount = 40, bool bAllowRecycle = true)
	{
		FHeroKillDeckDefinition Deck;
		Deck.DeckId = TEXT("DECK_KERNEL_PILOT");
		Deck.Name = TEXT("KernelPilotDeck");
		Deck.Version = TEXT("1.0");
		Deck.ExpectedTotalCount = CardCount;
		Deck.bShuffle = false;
		Deck.bAllowDiscardRecycle = bAllowRecycle;
		FHeroKillDeckEntry& Entry = Deck.Entries.AddDefaulted_GetRef();
		Entry.CardId = TEXT("CARD_PILOT_DUMMY");
		Entry.Suit = EHeroKillCardSuit::Spade;
		FHeroKillCardRank::TryCreatePhysical(7, Entry.Rank);
		Entry.Count = CardCount;
		return Deck;
	}

	/** 构造标准 7 席双阵营配置（席 0 为真人，席 0/1/2/3 为我方，席 4/5/6 为敌方）。 */
	inline TArray<FHKSeatStartConfig> MakeSevenSeats(int32 InitialHp = 4, int32 MaxHp = 4)
	{
		TArray<FHKSeatStartConfig> Seats;
		for (int32 i = 0; i < 7; ++i)
		{
			FHKSeatStartConfig& S = Seats.AddDefaulted_GetRef();
			S.Seat = i;
			S.Faction = (i <= 3) ? EHeroKillBattleFaction::Ally : EHeroKillBattleFaction::Enemy;
			S.bIsHuman = (i == 0);
			S.MaxHp = MaxHp;
			S.InitialHp = InitialHp;
		}
		return Seats;
	}

	/** 借鉴 XMage 的声明式脚本应答项：按预期顺序驱动交互，索引越界立即报错，严禁夹紧。 */
	struct FScriptStep
	{
		EHKRequestKind ExpectedKind = EHKRequestKind::None;
		int32 ExpectedSeat = INDEX_NONE;
		bool bAccept = true;
		bool bCancelPayment = false;
		int32 OptionIndex = 0;
		FString OptionKeyMatch;
	};

	/** 显式允许中途挂起的部分脚本执行入口（用于验证中间态或注入边界）。 */
	inline bool RunScriptPartial(FHKCombatKernel& Kernel, const TArray<FScriptStep>& Steps, FString& OutError)
	{
		for (int32 i = 0; i < Steps.Num(); ++i)
		{
			const FHKDecisionRequest& Req = Kernel.GetOpenRequest();
			if (!Req.bOpen)
			{
				OutError = FString::Printf(TEXT("脚本第 %d 步期望开放请求，但实际无开放请求。"), i);
				return false;
			}
			const FScriptStep& Step = Steps[i];
			if (Req.Kind != Step.ExpectedKind || Req.ResponderSeat != Step.ExpectedSeat)
			{
				OutError = FString::Printf(
					TEXT("脚本第 %d 步请求不匹配：期望 Kind=%d Seat=%d，实际 Kind=%d Seat=%d"),
					i,
					static_cast<int32>(Step.ExpectedKind),
					Step.ExpectedSeat,
					static_cast<int32>(Req.Kind),
					Req.ResponderSeat);
				return false;
			}
			FHKDecisionSubmission Sub;
			Sub.BattleId = Req.BattleId;
			Sub.RequestSeq = Req.RequestSeq;
			Sub.ResponderSeat = Req.ResponderSeat;
			Sub.Kind = Req.Kind;
			Sub.bAccept = Step.bAccept;
			Sub.bCancelPayment = Step.bCancelPayment;
			if (Step.bAccept && !Req.Options.IsEmpty())
			{
				if (!Step.OptionKeyMatch.IsEmpty())
				{
					bool bFound = false;
					for (const FHKRequestOption& Opt : Req.Options)
					{
						if (Opt.OptionKey == Step.OptionKeyMatch)
						{
							Sub.ChosenToken = Opt.OpaqueToken;
							bFound = true;
							break;
						}
					}
					if (!bFound)
					{
						OutError = FString::Printf(TEXT("脚本第 %d 步未找到匹配键 %s"), i, *Step.OptionKeyMatch);
						return false;
					}
				}
				else
				{
					if (!Req.Options.IsValidIndex(Step.OptionIndex))
					{
						OutError = FString::Printf(
							TEXT("脚本第 %d 步选项下标越界：%d（候选项数量 %d）"),
							i,
							Step.OptionIndex,
							Req.Options.Num());
						return false;
					}
					Sub.ChosenToken = Req.Options[Step.OptionIndex].OpaqueToken;
				}
			}
			if (!Kernel.SubmitDecision(Sub, OutError))
			{
				return false;
			}
		}
		return true;
	}

	/** 要求脚本执行完毕后全部事件帧、上下文、预留额度彻底结清且未发生 Faulted 的完整脚本入口。 */
	inline bool RunScriptToCompletion(
		FHKCombatKernel& Kernel,
		const TArray<FScriptStep>& Steps,
		FString& OutError,
		bool bAllowTerminal = false)
	{
		if (!RunScriptPartial(Kernel, Steps, OutError))
		{
			return false;
		}
		if (Kernel.GetOutcome() == EHKBattleOutcome::Faulted)
		{
			const FHKFaultInfo& F = Kernel.GetFaultInfo();
			OutError = FString::Printf(
				TEXT("完整脚本结束后对局处于 Faulted（Code=%d, Root=%llu, Event=%llu, Reason=%s）"),
				static_cast<int32>(F.Code),
				F.RootEventId,
				F.EventId,
				*F.Reason);
			return false;
		}
		if (!bAllowTerminal && Kernel.GetOutcome() != EHKBattleOutcome::InProgress)
		{
			OutError = FString::Printf(TEXT("完整脚本预期 InProgress，但实际 Outcome=%d"), static_cast<int32>(Kernel.GetOutcome()));
			return false;
		}
		if (bAllowTerminal && Kernel.GetOutcome() != EHKBattleOutcome::AllyWin && Kernel.GetOutcome() != EHKBattleOutcome::EnemyWin)
		{
			OutError = FString::Printf(TEXT("完整脚本预期正常终局，但实际 Outcome=%d"), static_cast<int32>(Kernel.GetOutcome()));
			return false;
		}
		if (Kernel.GetOpenRequest().bOpen)
		{
			OutError = FString::Printf(
				TEXT("完整脚本结束后仍残留开放请求：Kind=%d Seat=%d Seq=%llu"),
				static_cast<int32>(Kernel.GetOpenRequest().Kind),
				Kernel.GetOpenRequest().ResponderSeat,
				Kernel.GetOpenRequest().RequestSeq);
			return false;
		}
		if (Kernel.GetFrameStackDepth() != 0)
		{
			OutError = FString::Printf(TEXT("完整脚本结束后帧栈未清空，剩余深度=%d"), Kernel.GetFrameStackDepth());
			return false;
		}
		if (Kernel.GetActiveContextCount() != 0)
		{
			OutError = FString::Printf(TEXT("完整脚本结束后仍残留活跃上下文池槽：%d"), Kernel.GetActiveContextCount());
			return false;
		}
		if (Kernel.GetBudgetState().ReservedCount != 0)
		{
			OutError = FString::Printf(TEXT("完整脚本结束后仍残留未核销预算预留：%d"), Kernel.GetBudgetState().ReservedCount);
			return false;
		}
		return true;
	}

	/** 导出完整内核状态摘要字符串（全 7 牌区实体归属、7 席生命/存活、三流 RNG、自然统计、请求、预算、活跃池槽与轨迹长度）。 */
	inline FString CaptureFullKernelSnapshot(const FHKCombatKernel& Kernel)
	{
		FString Out;
		Out += FString::Printf(
			TEXT("Out=%d|Open=%d:%llu:%d:%d|Stack=%d|Ctx=%d|Bud=%d/%d/%llu|Rng=%llu/%llu/%llu|Nat=%d/%d|Trace=%d"),
			static_cast<int32>(Kernel.GetOutcome()),
			Kernel.GetOpenRequest().bOpen ? 1 : 0,
			Kernel.GetOpenRequest().RequestSeq,
			Kernel.GetOpenRequest().ResponderSeat,
			static_cast<int32>(Kernel.GetOpenRequest().Kind),
			Kernel.GetFrameStackDepth(),
			Kernel.GetActiveContextCount(),
			Kernel.GetBudgetState().UsedCount,
			Kernel.GetBudgetState().ReservedCount,
			Kernel.GetBudgetState().ActiveRootEventId,
			Kernel.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Shuffle),
			Kernel.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::Skill),
			Kernel.GetRng().GetStreamConsumedDraws(EHeroKillRngStream::AI),
			Kernel.GetNaturalRollStats().Attempts,
			Kernel.GetNaturalRollStats().Successes,
			Kernel.GetCanonicalTrace().Num());

		for (int32 Seat = 0; Seat < 7; ++Seat)
		{
			const FHeroKillPlayerState* P = Kernel.FindPlayer(Seat);
			if (P != nullptr)
			{
				Out += FString::Printf(TEXT("|P%d=%d:%d"), Seat, P->CurrentHp, P->bAlive ? 1 : 0);
			}
			Out += FString::Printf(TEXT("|H%d="), Seat);
			for (int32 Id : Kernel.GetZones().GetHandCards(Seat)) { Out += FString::Printf(TEXT("%d,"), Id); }
			Out += FString::Printf(TEXT("|E%d="), Seat);
			for (int32 Id : Kernel.GetZones().GetAllEquipmentCards(Seat)) { Out += FString::Printf(TEXT("%d,"), Id); }
			Out += FString::Printf(TEXT("|J%d="), Seat);
			for (int32 Id : Kernel.GetZones().GetJudgmentCards(Seat)) { Out += FString::Printf(TEXT("%d,"), Id); }
		}
		Out += TEXT("|Draw=");
		for (int32 Id : Kernel.GetZones().GetDrawPile()) { Out += FString::Printf(TEXT("%d,"), Id); }
		Out += TEXT("|Dis=");
		for (int32 Id : Kernel.GetZones().GetDiscardPile()) { Out += FString::Printf(TEXT("%d,"), Id); }
		Out += TEXT("|Set=");
		for (int32 Id : Kernel.GetZones().GetSettlementPile()) { Out += FString::Printf(TEXT("%d,"), Id); }
		return Out;
	}

	/** 校验规范轨迹中每条记录的 Root/Parent/Event 满足无自父、无环路、同 EventId 不可变父身份与同根闭合。 */
	inline bool VerifyCanonicalTraceTreeClosure(const FHKCombatKernel& Kernel, FString& OutError)
	{
		TMap<uint64, TPair<uint64, uint64>> EventIdToRootParent;
		for (const FHKTraceEntry& E : Kernel.GetCanonicalTrace())
		{
			if (E.EventId != 0ULL && E.ParentEventId == E.EventId)
			{
				OutError = FString::Printf(TEXT("轨迹 %llu(%s) 存在自父环：EventId=ParentEventId=%llu"), E.Seq, *E.Tag, E.EventId);
				return false;
			}
			if (E.RootEventId == 0ULL && E.Tag != TEXT("Terminal"))
			{
				OutError = FString::Printf(TEXT("轨迹 %llu(%s) 缺少 RootEventId"), E.Seq, *E.Tag);
				return false;
			}
			if (E.ParentEventId != 0ULL)
			{
				const TPair<uint64, uint64>* ParentInfo = EventIdToRootParent.Find(E.ParentEventId);
				if (ParentInfo == nullptr && E.ParentEventId != E.RootEventId)
				{
					OutError = FString::Printf(
						TEXT("轨迹 %llu(%s) 的 ParentEventId=%llu 未在先前事件或根事件中出现"),
						E.Seq,
						*E.Tag,
						E.ParentEventId);
					return false;
				}
				if (ParentInfo != nullptr && ParentInfo->Key != E.RootEventId)
				{
					OutError = FString::Printf(
						TEXT("轨迹 %llu(%s) 存在跨根串接：Root=%llu，但 Parent=%llu 归属 Root=%llu"),
						E.Seq,
						*E.Tag,
						E.RootEventId,
						E.ParentEventId,
						ParentInfo->Key);
					return false;
				}
			}
			if (E.EventId != 0ULL)
			{
				const TPair<uint64, uint64>* Existing = EventIdToRootParent.Find(E.EventId);
				if (Existing != nullptr)
				{
					if (Existing->Key != E.RootEventId || Existing->Value != E.ParentEventId)
					{
						OutError = FString::Printf(
							TEXT("轨迹 %llu(%s) 同 EventId=%llu 根父不一致：原(%llu,%llu) vs 新(%llu,%llu)"),
							E.Seq,
							*E.Tag,
							E.EventId,
							Existing->Key,
							Existing->Value,
							E.RootEventId,
							E.ParentEventId);
						return false;
					}
				}
				else
				{
					EventIdToRootParent.Add(E.EventId, TPair<uint64, uint64>(E.RootEventId, E.ParentEventId));
				}
			}
		}

		// 沿父链回溯验证全树无环。
		const int32 MaxHops = EventIdToRootParent.Num() + 1;
		for (const TPair<uint64, TPair<uint64, uint64>>& Pair : EventIdToRootParent)
		{
			uint64 Cur = Pair.Value.Value;
			int32 Hops = 0;
			while (Cur != 0ULL)
			{
				if (++Hops > MaxHops)
				{
					OutError = FString::Printf(TEXT("事件 %llu 的父链存在环路"), Pair.Key);
					return false;
				}
				const TPair<uint64, uint64>* Next = EventIdToRootParent.Find(Cur);
				if (Next == nullptr)
				{
					if (Cur == Pair.Value.Key)
					{
						break;
					}
					OutError = FString::Printf(TEXT("事件 %llu 的祖先 %llu 缺失"), Pair.Key, Cur);
					return false;
				}
				Cur = Next->Value;
			}
		}
		return true;
	}

	/** 构造 B437 龙鳞刀三区连环嵌套最小隔离配置（可选挂载第三方承接回血与多来源排序挑战）。 */
	inline FHKStartConfig MakeB437Config(
		uint64 BattleSeed,
		bool bIncludeThirdParty,
		bool bTargetHasEquipAndJudge,
		int32 DeckCardCount,
		bool bReverseSourceOrder = false,
		bool bSwapLogicalSlots = false,
		bool bIncludeMultiSourceChallenge = false)
	{
		FHKStartConfig Cfg;
		Cfg.BattleId = 7001ULL;
		Cfg.BattleSeed = BattleSeed;
		Cfg.TurnOwnerSeat = 1;
		Cfg.Deck = MakePilotDeck(DeckCardCount, false);
		Cfg.Seats = MakeSevenSeats(3, 4);

		Cfg.InitialHandBySeat.Add(4, { 1 });
		if (bTargetHasEquipAndJudge)
		{
			Cfg.InitialEquipBySeat.Add(4, { 2 });
			Cfg.InitialJudgmentBySeat.Add(4, { 3 });
		}

		FHKPilotSourceDef Longlin;
		Longlin.SourceKey = TEXT("PILOT_LONGLIN_B437");
		Longlin.HandlerId = TEXT("PILOT_TEST_B437");
		Longlin.OwnerSeat = 1;
		Longlin.Moment = EHKTriggerMoment::BeforeAttackHitDamage;
		Longlin.EffectKind = EHKPilotEffectKind::LockPreventDamageAndSequentialDiscard;
		Longlin.bOnlyWhenOwnerIsSubject = false;
		Longlin.bMandatory = false;
		Longlin.ParamValue = 2;
		Longlin.LogicalSlotIndex = bSwapLogicalSlots ? 4 : 0;

		FHKPilotSourceDef Qiangyun;
		Qiangyun.SourceKey = TEXT("PILOT_QIANGYUN_DRAW2");
		Qiangyun.HandlerId = TEXT("PILOT_TEST_DRAW2");
		Qiangyun.OwnerSeat = 4;
		Qiangyun.Moment = EHKTriggerMoment::HandEmpty;
		Qiangyun.EffectKind = EHKPilotEffectKind::DrawCards;
		Qiangyun.bOnlyWhenOwnerIsSubject = true;
		Qiangyun.bMandatory = true;
		Qiangyun.ParamValue = 2;
		Qiangyun.LogicalSlotIndex = bSwapLogicalSlots ? 3 : 1;

		FHKPilotSourceDef ThirdParty;
		ThirdParty.SourceKey = TEXT("PILOT_THIRD_INHERIT_HEAL");
		ThirdParty.HandlerId = TEXT("PILOT_TEST_INHERIT_HEAL");
		ThirdParty.OwnerSeat = 2;
		ThirdParty.Moment = EHKTriggerMoment::CardsMoved;
		ThirdParty.EffectKind = EHKPilotEffectKind::InheritDiscardedAndOptionalHeal;
		ThirdParty.bOnlyWhenOwnerIsSubject = false;
		ThirdParty.bMandatory = false;
		ThirdParty.bUseProbability = true;
		ThirdParty.ProbThresholdBp = 5000;
		ThirdParty.ParamValue = 1;
		ThirdParty.LogicalSlotIndex = bSwapLogicalSlots ? 2 : 2;

		Cfg.Sources.Add(Longlin);
		Cfg.Sources.Add(Qiangyun);
		if (bIncludeThirdParty)
		{
			Cfg.Sources.Add(ThirdParty);
		}
		if (bIncludeMultiSourceChallenge)
		{
			// 追加多席位不同优先级强制监听，用于 KP-08 真实考验反序注册与换槽下的 B68 席优先排序。
			FHKPilotSourceDef Seat5Obs;
			Seat5Obs.SourceKey = TEXT("PILOT_OBS_S5_HIGH");
			Seat5Obs.HandlerId = TEXT("PILOT_TEST_OBS");
			Seat5Obs.OwnerSeat = 5;
			Seat5Obs.Moment = EHKTriggerMoment::CardsMoved;
			Seat5Obs.EffectKind = EHKPilotEffectKind::RecordOrHealSelf;
			Seat5Obs.bOnlyWhenOwnerIsSubject = false;
			Seat5Obs.bMandatory = true;
			Seat5Obs.Priority = 90;
			Seat5Obs.ParamValue = 0;
			Seat5Obs.LogicalSlotIndex = bSwapLogicalSlots ? 1 : 3;

			FHKPilotSourceDef Seat3Obs = Seat5Obs;
			Seat3Obs.SourceKey = TEXT("PILOT_OBS_S3_LOW");
			Seat3Obs.OwnerSeat = 3;
			Seat3Obs.Priority = 10;
			Seat3Obs.LogicalSlotIndex = bSwapLogicalSlots ? 0 : 4;

			Cfg.Sources.Add(Seat5Obs);
			Cfg.Sources.Add(Seat3Obs);
		}
		if (bReverseSourceOrder)
		{
			Algo::Reverse(Cfg.Sources);
		}
		return Cfg;
	}

	inline TArray<FString> ExportCanonicalTraceStrings(const FHKCombatKernel& Kernel)
	{
		TArray<FString> Out;
		Out.Reserve(Kernel.GetCanonicalTrace().Num());
		for (const FHKTraceEntry& Entry : Kernel.GetCanonicalTrace())
		{
			Out.Add(Entry.ToCanonicalString());
		}
		return Out;
	}
}
