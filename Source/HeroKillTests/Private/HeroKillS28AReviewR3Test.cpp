// 版权与工程归属：HeroKill
// 职责：永久复现并验证 Step 28A 第 3 轮 L2 复审全部反例（K16、K18、K19、K20、K21）及 B248～251、B76/B274/B289、B132 真实时序。
// 依赖：HeroKillCore、HeroKillBattleTestAccessor、HeroKillSkillRegistry 与 UE AutomationTest。
// 生命周期边界：纯内存隔离夹具，零数据库/路径依赖，禁止硬编码正式英雄 ID。

#include "CoreMinimal.h"
#include "Battle/HeroKillBattle.h"
#include "Battle/HeroKillBattleTestAccessor.h"
#include "Effects/HeroKillDamagePlay.h"
#include "Effects/HeroKillStrikePlay.h"
#include "Misc/AutomationTest.h"

namespace HeroKillS28AR3ProbeInternal
{
	FHeroKillHeroDefinition MakeHero(const FString& Id, int32 Hp = 4)
	{
		FHeroKillHeroDefinition Hero;
		Hero.HeroId = Id;
		Hero.Name = Id;
		Hero.Faction = TEXT("君");
		Hero.MaxHp = Hp;
		Hero.InitialHp = Hp;
		Hero.MainSealSlotCount = 2;
		Hero.SupportSealSlotCount = 2;
		Hero.bEnabled = true;
		return Hero;
	}

	FHeroKillCardDefinition MakeCard(
		const FString& CardId,
		EHeroKillCardCategory Category,
		const TCHAR* HandlerId,
		const TCHAR* ParamName = nullptr,
		int32 ParamValue = 0)
	{
		FHeroKillCardDefinition Def;
		Def.CardId = CardId;
		Def.Name = CardId;
		Def.Category = Category;
		Def.Timing = TEXT("PlayPhase");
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

	FHeroKillBattleStartRequest MakeReq(uint64 BattleId, int32 HumanSeat = 0, int32 ReactSkillSeat = -1, const TArray<int32>& ExtraReactSeats = {})
	{
		FHeroKillBattleStartRequest Req;
		Req.BattleId = BattleId;
		Req.RuleSetId = TEXT("R1");
		Req.ContentVersion = TEXT("0.2.0");
		Req.BattleSeed = 28030ULL;
		Req.OpeningCardsPerSeat = 2;
		Req.DrawPerTurn = 1;
		Req.MaxRounds = 100;
		Req.EventStackBudget = 256;
		Req.HandLimitOverride = 12;
		Req.LoadoutMode = EHeroKillLoadoutMode::Official;

		FHeroKillCardDefinition Strike = MakeCard(TEXT("CARD_STRIKE"), EHeroKillCardCategory::Basic, TEXT("EFF_DEAL_DAMAGE"), TEXT("Damage"), 1);
		Strike.ResponseCardIds = { TEXT("CARD_DODGE") };
		Req.CardsById.Add(Strike.CardId, Strike);
		Req.CardsById.Add(TEXT("CARD_DODGE"), MakeCard(TEXT("CARD_DODGE"), EHeroKillCardCategory::Basic, TEXT("EFF_NONE")));

		FHeroKillCardDefinition Peach = MakeCard(TEXT("CARD_PEACH"), EHeroKillCardCategory::Basic, TEXT("EFF_HEAL_HP"), TEXT("Heal"), 1);
		Peach.Timing = TEXT("PlayPhase,Dying");
		Req.CardsById.Add(Peach.CardId, Peach);

		if (ReactSkillSeat >= 0 || ExtraReactSeats.Num() > 0)
		{
			FHeroKillSkillDefinition Skill;
			Skill.SkillId = TEXT("SK_REACT_PAUSE");
			Skill.Name = TEXT("受伤反应暂停夹具");
			Skill.SourceCategory = EHeroKillSkillDefSource::Innate;
			Skill.TriggerMode = EHeroKillSkillTriggerMode::OptionalTrigger;
			Skill.ListenTiming = TEXT("AfterTakeDamage");
			Skill.TargetRule = TEXT("Self");
			Skill.bEnabled = true;
			Skill.BaseProbBp = 10000;
			FHeroKillEffectSpec Eff;
			Eff.HandlerId = TEXT("EFF_DRAW_CARDS");
			Eff.Params.Add(TEXT("DrawCount"), FHeroKillEffectParamValue::MakeInt(1));
			Skill.Effects.Add(MoveTemp(Eff));
			Skill.EffectHandlerIds.Add(TEXT("EFF_DRAW_CARDS"));
			Req.SkillsById.Add(Skill.SkillId, Skill);
		}

		FHeroKillDeckDefinition Deck;
		Deck.DeckId = TEXT("DECK_S28A_R3");
		Deck.Name = TEXT("S28A R3 回归牌表");
		Deck.Version = TEXT("1.0");
		Deck.bShuffle = false;
		Deck.bAllowDiscardRecycle = true;
		const TArray<TPair<FString, int32>> Entries = {
			{ TEXT("CARD_STRIKE"), 12 },
			{ TEXT("CARD_DODGE"), 8 },
			{ TEXT("CARD_PEACH"), 8 }
		};
		int32 Total = 0;
		int32 Rank = 1;
		for (const auto& P : Entries)
		{
			FHeroKillDeckEntry E;
			E.CardId = P.Key;
			E.Suit = EHeroKillCardSuit::Spade;
			FHeroKillCardRank::TryCreatePhysical(Rank, E.Rank);
			E.Count = P.Value;
			Total += P.Value;
			Deck.Entries.Add(E);
			Rank = (Rank % 13) + 1;
		}
		Deck.ExpectedTotalCount = Total;
		Req.Deck = Deck;

		auto AddSeat = [&Req, HumanSeat, ReactSkillSeat, &ExtraReactSeats](int32 SeatIdx, const FString& Id, EHeroKillBattleFaction Faction)
		{
			FHeroKillBattleSeatConfig S;
			S.Hero = MakeHero(Id, 4);
			if (SeatIdx == ReactSkillSeat || ExtraReactSeats.Contains(SeatIdx))
			{
				S.Hero.InnateSkillIds.Add(TEXT("SK_REACT_PAUSE"));
			}
			S.Faction = Faction;
			S.bIsHuman = (SeatIdx == HumanSeat);
			Req.Seats.Add(S);
		};
		AddSeat(0, TEXT("H_R3_0"), EHeroKillBattleFaction::Ally);
		AddSeat(1, TEXT("H_R3_1"), EHeroKillBattleFaction::Ally);
		AddSeat(2, TEXT("H_R3_2"), EHeroKillBattleFaction::Enemy);
		return Req;
	}

	int32 MoveToHand(FHeroKillBattle& Battle, const FString& CardId, int32 Seat, FString& OutErr)
	{
		for (const int32 Id : Battle.GetZones().GetDrawPile())
		{
			const FHeroKillEntityCard* C = Battle.GetZones().FindEntityCard(Id);
			if (C != nullptr && C->CardId == CardId)
			{
				if (FHeroKillBattleTestAccessor::TryArrangeCards(Battle, { Id }, FHeroKillCardLocation::MakeDrawPile(), FHeroKillCardLocation::MakeHand(Seat), OutErr))
				{
					return Id;
				}
				return 0;
			}
		}
		return 0;
	}

	bool EnterPlay(FHeroKillBattle& Battle, FString& OutErr)
	{
		return Battle.TryAdvancePhase(OutErr) && Battle.TryAdvancePhase(OutErr) && Battle.TryAdvancePhase(OutErr);
	}

	FHeroKillResponse MakeResp(const FHeroKillBattle& Battle, const FString& Action, int32 CardId = 0, int32 TargetSeat = -1)
	{
		const FHeroKillDecisionRequest* Req = Battle.GetOpenRequest();
		FHeroKillResponse R;
		if (Req != nullptr)
		{
			R.BattleId = Req->BattleId;
			R.RequestSeq = Req->RequestSeq;
			R.ResponderSeat = Req->ResponderSeat;
			R.Kind = Req->Kind;
		}
		R.ChosenAction = Action;
		R.EntityCardId = CardId;
		R.ChosenTargetSeat = TargetSeat;
		return R;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS28AR3NestedDyingAndCounterTest,
	"HeroKill.S28A.ReviewR3.NestedDyingTerminalAndAfterDamageCounter",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS28AR3NestedDyingAndCounterTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS28AR3ProbeInternal;

	// K16：外层 0 濒死，0 放弃后轮到 1 求药时插入 2→1 致命攻击；1 阵亡后跳过死人救援席并推进 0 死亡判负，无残栈无卡死。
	{
		FHeroKillBattle Battle;
		FString Err;
		TestTrue(TEXT("K16 开局"), Battle.TryStart(MakeReq(28701ULL, 0), Err));
		TestTrue(TEXT("进入出牌阶段"), EnterPlay(Battle, Err));

		FHeroKillDamageRequest Dmg0;
		Dmg0.SourceSeat = 2;
		Dmg0.TargetSeat = 0;
		Dmg0.BaseDamage = 4;
		const int32 Hand0Before = Battle.GetZones().GetHandCards(0).Num();
		TestTrue(TEXT("2 对 0 造成 4 伤进濒死"), FHeroKillBattleTestAccessor::ApplyDamageForTest(Battle, Dmg0, Err));
		TestEqual(TEXT("先问 0"), Battle.GetOpenRequest()->ResponderSeat, 0);
		TestTrue(TEXT("0 放弃求药"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		TestEqual(TEXT("轮到 1 求药"), Battle.GetOpenRequest()->ResponderSeat, 1);

		TestTrue(TEXT("求药期间插入 2→1 4 伤攻击"), FHeroKillBattleTestAccessor::TryBeginNestedStrikeForTest(Battle, 2, 1, 4, { TEXT("CARD_DODGE") }, 0ULL, false, Err));
		TestTrue(TEXT("1 放弃防御进入内层濒死"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		TestTrue(TEXT("内层救援 1 让过"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		TestTrue(TEXT("内层救援 2 让过"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));

		TestFalse(TEXT("K16：座位 1 已阵亡"), Battle.FindPlayer(1)->bAlive);
		TestFalse(TEXT("K16：座位 0 已跳过死人并确认阵亡"), Battle.FindPlayer(0)->bAlive);
		TestEqual(TEXT("K16：真人死亡判 EnemyWin"), static_cast<uint8>(Battle.GetMatchOutcome()), static_cast<uint8>(EHeroKillMatchOutcome::EnemyWin));
		TestNull(TEXT("K16：无残留请求"), Battle.GetOpenRequest());
		TestFalse(TEXT("K16：IsDying 必须为 false"), Battle.IsDying());
		TestEqual(TEXT("K16：事件栈彻底清空"), Battle.GetEventStackDepth(), 0);
		TestEqual(TEXT("K16：B83 真人手牌未清区"), Battle.GetZones().GetHandCards(0).Num(), Hand0Before);
	}

	// K18：外层 2 濒死，求药期间 1→0 造成 4 伤致真人 0 阵亡判 EnemyWin；作废全部续体且栈深归 0、IsDying 为 false。
	{
		FHeroKillBattle Battle;
		FString Err;
		TestTrue(TEXT("K18 开局"), Battle.TryStart(MakeReq(28702ULL, 0), Err));
		TestTrue(TEXT("进入出牌阶段"), EnterPlay(Battle, Err));

		FHeroKillDamageRequest Dmg2;
		Dmg2.SourceSeat = 0;
		Dmg2.TargetSeat = 2;
		Dmg2.BaseDamage = 4;
		const int32 Hand0Before = Battle.GetZones().GetHandCards(0).Num();
		TestTrue(TEXT("0 对 2 造成 4 伤进濒死"), FHeroKillBattleTestAccessor::ApplyDamageForTest(Battle, Dmg2, Err));
		TestTrue(TEXT("求药期间 1→0 攻击 4 伤"), FHeroKillBattleTestAccessor::TryBeginNestedStrikeForTest(Battle, 1, 0, 4, { TEXT("CARD_DODGE") }, 0ULL, false, Err));
		TestTrue(TEXT("0 放弃防御进内层濒死"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		TestTrue(TEXT("内层救援 1 让过"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		TestTrue(TEXT("内层救援 2 让过"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));

		TestEqual(TEXT("K18：判 EnemyWin"), static_cast<uint8>(Battle.GetMatchOutcome()), static_cast<uint8>(EHeroKillMatchOutcome::EnemyWin));
		TestNull(TEXT("K18：无残留请求"), Battle.GetOpenRequest());
		TestFalse(TEXT("K18：IsDying 必须为 false"), Battle.IsDying());
		TestEqual(TEXT("K18：事件栈彻底清空"), Battle.GetEventStackDepth(), 0);
		TestEqual(TEXT("K18：B83 真人手牌保留"), Battle.GetZones().GetHandCards(0).Num(), Hand0Before);
	}

	// B248～251 真实掉血后反击（命中与落空两条路径）均回到同一掉血窗口再补刀，原伤害不重扣。
	for (int32 PathIdx = 0; PathIdx < 2; ++PathIdx)
	{
		const bool bCounterHit = (PathIdx == 0);
		FHeroKillBattle Battle;
		FString Err;
		TestTrue(TEXT("B248 开局"), Battle.TryStart(MakeReq(28703ULL + PathIdx, 0, 2), Err));
		TestTrue(TEXT("进入出牌阶段"), EnterPlay(Battle, Err));

		const int32 StrikeId = MoveToHand(Battle, TEXT("CARD_STRIKE"), 0, Err);
		const int32 Dodge0 = bCounterHit ? 0 : MoveToHand(Battle, TEXT("CARD_DODGE"), 0, Err);
		TestTrue(TEXT("0 攻击 2"), FHeroKillBattleTestAccessor::TryBeginStrikeForTest(Battle, StrikeId, 2, 1, { TEXT("CARD_DODGE") }, 1, Err));
		TestTrue(TEXT("2 放弃防御并实际扣 1 血"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		// 此时必须已经实际掉血（4 -> 3），且停在 AfterTakeDamage 窗口。
		TestEqual(TEXT("原目标已实际掉血至 3"), Battle.FindPlayer(2)->CurrentHp, 3);
		TestNotNull(TEXT("停在受伤后技能确认窗口"), Battle.GetOpenRequest());
		if (Battle.GetOpenRequest() == nullptr) { return false; }
		TestEqual(TEXT("请求类型为 SkillConfirm"), static_cast<uint8>(Battle.GetOpenRequest()->Kind), static_cast<uint8>(EHeroKillRequestKind::SkillConfirm));
		const uint64 ConfirmOldSeq = Battle.GetOpenRequest()->RequestSeq;

		// 掉血后发起真实嵌套反击 2→0。
		TestTrue(TEXT("掉血后发起反击 2→0"), FHeroKillBattleTestAccessor::TryBeginNestedStrikeForTest(Battle, 2, 0, 1, { TEXT("CARD_DODGE") }, 0ULL, false, Err));
		if (bCounterHit)
		{
			TestTrue(TEXT("反击命中：0 放弃扣 1 血"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
			TestEqual(TEXT("反击命中后 0 为 3 血"), Battle.FindPlayer(0)->CurrentHp, 3);
		}
		else
		{
			TestTrue(TEXT("反击落空：0 出闪"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Defend"), Dodge0), Err));
			TestEqual(TEXT("反击落空后 0 仍为 4 血"), Battle.FindPlayer(0)->CurrentHp, 4);
		}
		// 回到同一掉血窗口，重签 SkillConfirm 新序号并拒绝旧序号。
		TestNotNull(TEXT("反击结束后回到原受伤窗口"), Battle.GetOpenRequest());
		if (Battle.GetOpenRequest() == nullptr) { return false; }
		TestEqual(TEXT("恢复类型为 SkillConfirm"), static_cast<uint8>(Battle.GetOpenRequest()->Kind), static_cast<uint8>(EHeroKillRequestKind::SkillConfirm));
		TestTrue(TEXT("重签全新序号"), Battle.GetOpenRequest()->RequestSeq > ConfirmOldSeq);
		TestEqual(TEXT("原目标血量仍为 3（未重扣）"), Battle.FindPlayer(2)->CurrentHp, 3);

		FHeroKillResponse StaleConfirm = MakeResp(Battle, TEXT("Decline"));
		StaleConfirm.RequestSeq = ConfirmOldSeq;
		TestFalse(TEXT("旧 SkillConfirm 序号重放被拒"), Battle.TrySubmitResponse(StaleConfirm, Err));

		// 在同一掉血窗口登记追击补刀，放弃反应技能后补刀挂起。
		FHeroKillBattleTestAccessor::ScheduleStrikeFollowupForTest(Battle, TEXT("CARD_STRIKE"));
		TestTrue(TEXT("结束受伤后窗口触发补刀"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Decline")), Err));
		TestEqual(TEXT("进入补刀前原目标仍为 3 血（原伤不重扣）"), Battle.FindPlayer(2)->CurrentHp, 3);
		TestNotNull(TEXT("补刀请求打开"), Battle.GetOpenRequest());
		TestEqual(TEXT("补刀目标仍为 2"), Battle.GetOpenRequest()->ResponderSeat, 2);
		TestTrue(TEXT("2 放弃补刀再扣 1 血"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		TestEqual(TEXT("补刀后 2 血量降至 2"), Battle.FindPlayer(2)->CurrentHp, 2);
		// 补刀本身亦触发真实受伤后窗口 SK_REACT_PAUSE，放弃后全部父子帧彻底清空。
		if (Battle.GetOpenRequest() != nullptr && Battle.GetOpenRequest()->Kind == EHeroKillRequestKind::SkillConfirm)
		{
			TestTrue(TEXT("放弃补刀触发的受伤反应技"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Decline")), Err));
		}
		TestEqual(TEXT("补刀收尾栈清空"), Battle.GetEventStackDepth(), 0);
	}

	// 求药前窗口（TransferDamageRespond）与求药中打断（DyingRescue）区分验证。
	{
		FHeroKillBattle Battle;
		FString Err;
		TestTrue(TEXT("求药前/中区分开局"), Battle.TryStart(MakeReq(28705ULL, 0), Err));
		TestTrue(TEXT("进入出牌阶段"), EnterPlay(Battle, Err));
		FHeroKillDamageRequest Dmg;
		Dmg.SourceSeat = 0;
		Dmg.TargetSeat = 2;
		Dmg.BaseDamage = 4;
		TestTrue(TEXT("发起扣血前转伤窗口"), FHeroKillBattleTestAccessor::TryApplyDamageWithTransferForTest(Battle, Dmg, true, false, Err));
		TestEqual(TEXT("求药前为 TransferDamageRespond（尚未扣血）"), static_cast<uint8>(Battle.GetOpenRequest()->Kind), static_cast<uint8>(EHeroKillRequestKind::TransferDamageRespond));
		TestEqual(TEXT("尚未扣血仍为 4"), Battle.FindPlayer(2)->CurrentHp, 4);
		TestTrue(TEXT("放弃转伤后才扣血进入 DyingRescue"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		TestEqual(TEXT("进入求药中 DyingRescue"), static_cast<uint8>(Battle.GetOpenRequest()->Kind), static_cast<uint8>(EHeroKillRequestKind::DyingRescue));
		TestEqual(TEXT("已扣血至 0"), Battle.FindPlayer(2)->CurrentHp, 0);
	}

	// 第 4 轮场景 13（S28A-R1-01）：双方均持 AfterTakeDamage 可选摸牌技，反击引出第二个独立 SkillConfirm，拒绝后必须恢复原事件并再补刀清栈。
	{
		FHeroKillBattle Battle;
		FString Err;
		TestTrue(TEXT("场景 13 开局"), Battle.TryStart(MakeReq(28706ULL, 0, 2, { 0 }), Err));
		TestTrue(TEXT("进入出牌阶段"), EnterPlay(Battle, Err));

		const int32 StrikeId = MoveToHand(Battle, TEXT("CARD_STRIKE"), 0, Err);
		TestTrue(TEXT("0 攻击 2"), FHeroKillBattleTestAccessor::TryBeginStrikeForTest(Battle, StrikeId, 2, 1, { TEXT("CARD_DODGE") }, 1, Err));
		TestTrue(TEXT("2 放弃防御实扣至 3 血"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		TestNotNull(TEXT("场景 13：停在 2 的 SkillConfirm"), Battle.GetOpenRequest());
		if (Battle.GetOpenRequest() == nullptr) { return false; }
		const uint64 OrigSourceEventId = Battle.GetOpenRequest()->SourceEventId;
		const uint64 OrigConfirmSeq = Battle.GetOpenRequest()->RequestSeq;
		TestEqual(TEXT("场景 13：原响应者为 2"), Battle.GetOpenRequest()->ResponderSeat, 2);

		TestTrue(TEXT("场景 13：插入反击 2→0 造成 1 伤"), FHeroKillBattleTestAccessor::TryBeginNestedStrikeForTest(Battle, 2, 0, 1, { TEXT("CARD_DODGE") }, 0ULL, false, Err));
		TestTrue(TEXT("场景 13：0 放弃防御触发独立 SkillConfirm"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		TestNotNull(TEXT("场景 13：0 收到 SkillConfirm"), Battle.GetOpenRequest());
		if (Battle.GetOpenRequest() == nullptr) { return false; }
		TestEqual(TEXT("场景 13：请求类型为 SkillConfirm"), static_cast<uint8>(Battle.GetOpenRequest()->Kind), static_cast<uint8>(EHeroKillRequestKind::SkillConfirm));
		TestEqual(TEXT("场景 13：响应者为 0"), Battle.GetOpenRequest()->ResponderSeat, 0);
		TestTrue(TEXT("场景 13：内层确认使用独立 EventId"), Battle.GetOpenRequest()->SourceEventId != OrigSourceEventId);

		TestTrue(TEXT("场景 13：拒绝 0 的受伤技"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Decline")), Err));
		TestEqual(TEXT("场景 13：0 为 3 血"), Battle.FindPlayer(0)->CurrentHp, 3);
		TestEqual(TEXT("场景 13：2 仍为 3 血"), Battle.FindPlayer(2)->CurrentHp, 3);
		TestNotNull(TEXT("场景 13：恢复 2 的原 SkillConfirm"), Battle.GetOpenRequest());
		if (Battle.GetOpenRequest() == nullptr) { return false; }
		TestEqual(TEXT("场景 13：SourceEventId 不变"), Battle.GetOpenRequest()->SourceEventId, OrigSourceEventId);
		TestTrue(TEXT("场景 13：重签新 RequestSeq"), Battle.GetOpenRequest()->RequestSeq > OrigConfirmSeq);
		TestEqual(TEXT("场景 13：恢复响应者为 2"), Battle.GetOpenRequest()->ResponderSeat, 2);

		FHeroKillResponse Stale = MakeResp(Battle, TEXT("Decline"));
		Stale.RequestSeq = OrigConfirmSeq;
		TestFalse(TEXT("场景 13：拒绝旧序号"), Battle.TrySubmitResponse(Stale, Err));

		FHeroKillBattleTestAccessor::ScheduleStrikeFollowupForTest(Battle, TEXT("CARD_STRIKE"));
		TestTrue(TEXT("场景 13：放弃 2 的受伤技触发补刀"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Decline")), Err));
		TestTrue(TEXT("场景 13：2 放弃补刀降至 2 血"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		TestEqual(TEXT("场景 13：2 血量为 2"), Battle.FindPlayer(2)->CurrentHp, 2);
		if (Battle.GetOpenRequest() != nullptr && Battle.GetOpenRequest()->Kind == EHeroKillRequestKind::SkillConfirm)
		{
			TestTrue(TEXT("场景 13：放弃补刀后的受伤技"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Decline")), Err));
		}
		TestNull(TEXT("场景 13：无残留请求"), Battle.GetOpenRequest());
		TestEqual(TEXT("场景 13：栈彻底清空"), Battle.GetEventStackDepth(), 0);
	}

	// 第 4 轮场景 14（S28A-R1-01）：仅 2 持受伤技，反击 4 伤致 0 濒死并由 1 救回，必须恢复 2 的原 SkillConfirm 并再补刀清栈。
	{
		FHeroKillBattle Battle;
		FString Err;
		TestTrue(TEXT("场景 14 开局"), Battle.TryStart(MakeReq(28707ULL, 0, 2), Err));
		TestTrue(TEXT("进入出牌阶段"), EnterPlay(Battle, Err));

		const int32 StrikeId = MoveToHand(Battle, TEXT("CARD_STRIKE"), 0, Err);
		const int32 Peach1 = MoveToHand(Battle, TEXT("CARD_PEACH"), 1, Err);
		TestTrue(TEXT("0 攻击 2"), FHeroKillBattleTestAccessor::TryBeginStrikeForTest(Battle, StrikeId, 2, 1, { TEXT("CARD_DODGE") }, 1, Err));
		TestTrue(TEXT("2 放弃防御实扣至 3 血"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		TestNotNull(TEXT("场景 14：停在 2 的 SkillConfirm"), Battle.GetOpenRequest());
		if (Battle.GetOpenRequest() == nullptr) { return false; }
		const uint64 OrigSourceEventId = Battle.GetOpenRequest()->SourceEventId;
		const uint64 OrigConfirmSeq = Battle.GetOpenRequest()->RequestSeq;

		TestTrue(TEXT("场景 14：插入反击 2→0 造成 4 伤"), FHeroKillBattleTestAccessor::TryBeginNestedStrikeForTest(Battle, 2, 0, 4, { TEXT("CARD_DODGE") }, 0ULL, false, Err));
		TestTrue(TEXT("场景 14：0 放弃防御进濒死"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		TestTrue(TEXT("场景 14：0 放弃自救"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		TestTrue(TEXT("场景 14：1 给桃救回 0"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Rescue"), Peach1), Err));
		TestFalse(TEXT("场景 14：已脱离濒死"), Battle.IsDying());
		TestEqual(TEXT("场景 14：0 回到 1 血"), Battle.FindPlayer(0)->CurrentHp, 1);
		TestEqual(TEXT("场景 14：2 仍为 3 血"), Battle.FindPlayer(2)->CurrentHp, 3);
		TestNotNull(TEXT("场景 14：恢复 2 的原 SkillConfirm"), Battle.GetOpenRequest());
		if (Battle.GetOpenRequest() == nullptr) { return false; }
		TestEqual(TEXT("场景 14：SourceEventId 不变"), Battle.GetOpenRequest()->SourceEventId, OrigSourceEventId);
		TestTrue(TEXT("场景 14：重签新 RequestSeq"), Battle.GetOpenRequest()->RequestSeq > OrigConfirmSeq);
		TestEqual(TEXT("场景 14：恢复响应者为 2"), Battle.GetOpenRequest()->ResponderSeat, 2);

		FHeroKillResponse Stale = MakeResp(Battle, TEXT("Decline"));
		Stale.RequestSeq = OrigConfirmSeq;
		TestFalse(TEXT("场景 14：拒绝旧序号"), Battle.TrySubmitResponse(Stale, Err));

		FHeroKillBattleTestAccessor::ScheduleStrikeFollowupForTest(Battle, TEXT("CARD_STRIKE"));
		TestTrue(TEXT("场景 14：放弃 2 的受伤技触发补刀"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Decline")), Err));
		TestTrue(TEXT("场景 14：2 放弃补刀降至 2 血"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		TestEqual(TEXT("场景 14：2 血量为 2"), Battle.FindPlayer(2)->CurrentHp, 2);
		if (Battle.GetOpenRequest() != nullptr && Battle.GetOpenRequest()->Kind == EHeroKillRequestKind::SkillConfirm)
		{
			TestTrue(TEXT("场景 14：放弃补刀后的受伤技"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Decline")), Err));
		}
		TestNull(TEXT("场景 14：无残留请求"), Battle.GetOpenRequest());
		TestEqual(TEXT("场景 14：栈彻底清空"), Battle.GetEventStackDepth(), 0);
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS28AR3FollowupB274B76B289B132Test,
	"HeroKill.S28A.ReviewR3.FollowupChildB274B76B289AndB132",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS28AR3FollowupB274B76B289B132Test::RunTest(const FString& Parameters)
{
	using namespace HeroKillS28AR3ProbeInternal;

	// K19：单张杀 0→{1,1} 首刀登记追击并被闪；追击结算后底牌仍保留并继续第 2 刀，最终 1 掉 2 血剩 2、底牌只弃一次。
	{
		FHeroKillBattle Battle;
		FString Err;
		TestTrue(TEXT("K19 开局"), Battle.TryStart(MakeReq(28710ULL, 0), Err));
		TestTrue(TEXT("进入出牌阶段"), EnterPlay(Battle, Err));

		const int32 StrikeId = MoveToHand(Battle, TEXT("CARD_STRIKE"), 0, Err);
		const int32 Dodge1 = MoveToHand(Battle, TEXT("CARD_DODGE"), 1, Err);
		const int32 DiscardBefore = Battle.GetZones().GetDiscardPile().Num();

		TestTrue(TEXT("单张杀 0→{1,1}"), FHeroKillBattleTestAccessor::TryBeginMultiTargetStrikeForTest(
			Battle, StrikeId, { 1, 1 }, 1, { TEXT("CARD_DODGE") }, 1, false, Err));
		FHeroKillBattleTestAccessor::ScheduleStrikeFollowupForTest(Battle, TEXT("CARD_STRIKE"));
		TestTrue(TEXT("首刀 1 出闪触发追击"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Defend"), Dodge1), Err));
		TestNotNull(TEXT("追击请求打开"), Battle.GetOpenRequest());
		TestEqual(TEXT("追击目标为 1"), Battle.GetOpenRequest()->ResponderSeat, 1);
		TestFalse(TEXT("K19：追击期间父底牌未提前弃置"), Battle.GetZones().GetDiscardPile().Contains(StrikeId));

		TestTrue(TEXT("追击 1 放弃扣 1 血"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		TestEqual(TEXT("追击后 1 剩 3 血"), Battle.FindPlayer(1)->CurrentHp, 3);
		TestFalse(TEXT("K19：追击后进入第 2 刀前底牌仍在结算区"), Battle.GetZones().GetDiscardPile().Contains(StrikeId));
		TestNotNull(TEXT("K19：第 2 刀正常打开"), Battle.GetOpenRequest());
		TestEqual(TEXT("第 2 刀目标为 1"), Battle.GetOpenRequest()->ResponderSeat, 1);

		TestTrue(TEXT("第 2 刀 1 放弃再扣 1 血"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		TestEqual(TEXT("K19：1 累计两次受伤剩 2 血"), Battle.FindPlayer(1)->CurrentHp, 2);
		TestEqual(TEXT("K19：弃牌堆仅增闪+杀共 2 张（底牌一次）"), Battle.GetZones().GetDiscardPile().Num(), DiscardBefore + 2);
		TestEqual(TEXT("K19：栈清空"), Battle.GetEventStackDepth(), 0);
	}

	// K21：外层 0→2，反击 2→0 登记追击并被 0 闪；必须先结清追击子链，再恢复外层 0→2（绝无“已有未完成的决策请求”故障）。
	{
		FHeroKillBattle Battle;
		FString Err;
		TestTrue(TEXT("K21 开局"), Battle.TryStart(MakeReq(28711ULL, 0), Err));
		TestTrue(TEXT("进入出牌阶段"), EnterPlay(Battle, Err));

		const int32 StrikeId = MoveToHand(Battle, TEXT("CARD_STRIKE"), 0, Err);
		const int32 Dodge0 = MoveToHand(Battle, TEXT("CARD_DODGE"), 0, Err);
		TestTrue(TEXT("外层 0→2"), FHeroKillBattleTestAccessor::TryBeginStrikeForTest(Battle, StrikeId, 2, 1, { TEXT("CARD_DODGE") }, 1, Err));
		const uint64 OuterOldSeq = Battle.GetOpenRequest()->RequestSeq;

		TestTrue(TEXT("嵌套反击 2→0"), FHeroKillBattleTestAccessor::TryBeginNestedStrikeForTest(Battle, 2, 0, 1, { TEXT("CARD_DODGE") }, 0ULL, false, Err));
		FHeroKillBattleTestAccessor::ScheduleStrikeFollowupForTest(Battle, TEXT("CARD_STRIKE"));
		TestTrue(TEXT("K21：0 出闪反击无故障"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Defend"), Dodge0), Err));
		TestFalse(TEXT("K21：未进入内部故障"), Battle.IsInternalFaulted());
		TestNotNull(TEXT("K21：追击子链先打开"), Battle.GetOpenRequest());
		TestEqual(TEXT("K21：追击目标为 0"), Battle.GetOpenRequest()->ResponderSeat, 0);

		TestTrue(TEXT("0 放弃追击扣 1 血"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		TestEqual(TEXT("0 血量降为 3"), Battle.FindPlayer(0)->CurrentHp, 3);
		TestNotNull(TEXT("K21：追击结束后恢复外层 0→2"), Battle.GetOpenRequest());
		TestEqual(TEXT("K21：外层响应方为 2"), Battle.GetOpenRequest()->ResponderSeat, 2);
		TestTrue(TEXT("K21：外层重签新序号"), Battle.GetOpenRequest()->RequestSeq > OuterOldSeq);
		TestTrue(TEXT("外层 2 放弃扣 1 血"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		TestEqual(TEXT("2 血量降为 3"), Battle.FindPlayer(2)->CurrentHp, 3);
		TestEqual(TEXT("K21：栈清空"), Battle.GetEventStackDepth(), 0);
	}

	// K20 + B274/B76 真实掉血后反击杀死回合归属者：停第 2 刀、栈空、B132 自动移交至下一活席 1 Start（无末奖）。
	{
		FHeroKillBattle Battle;
		FString Err;
		FHeroKillBattleStartRequest Req = MakeReq(28712ULL, 2, 1);
		Req.Seats[2].Faction = EHeroKillBattleFaction::Ally;
		Req.Seats[1].Faction = EHeroKillBattleFaction::Enemy;
		TestTrue(TEXT("K20 开局"), Battle.TryStart(Req, Err));
		TestTrue(TEXT("进入出牌阶段"), EnterPlay(Battle, Err));

		const int32 StrikeId = MoveToHand(Battle, TEXT("CARD_STRIKE"), 0, Err);
		TestTrue(TEXT("给回合归属者 0 加回合末状态"), FHeroKillBattleTestAccessor::TryAddSeatStatus(Battle, 0, TEXT("ST_K20_END"), 1, true, Err));
		FHeroKillBattleTestAccessor::GetPhaseHookConfigMutableForTest(Battle).bEnableEndWindow = true;
		const int32 Hand1Before = Battle.GetZones().GetHandCards(1).Num();
		const int32 RoundBefore = Battle.GetRoundCount();

		TestTrue(TEXT("0 发起重叠两刀 {1,1}"), FHeroKillBattleTestAccessor::TryBeginMultiTargetStrikeForTest(
			Battle, StrikeId, { 1, 1 }, 1, { TEXT("CARD_DODGE") }, 1, false, Err));
		TestTrue(TEXT("首刀命中 1 实扣 1 血"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		TestEqual(TEXT("B274：首刀已实际扣血至 3"), Battle.FindPlayer(1)->CurrentHp, 3);
		TestNotNull(TEXT("停在 1 的 AfterTakeDamage"), Battle.GetOpenRequest());
		if (Battle.GetOpenRequest() == nullptr) { return false; }
		TestEqual(TEXT("K20：暂停于 SkillConfirm"), static_cast<uint8>(Battle.GetOpenRequest()->Kind), static_cast<uint8>(EHeroKillRequestKind::SkillConfirm));
		TestEqual(TEXT("停在 1 的 AfterTakeDamage"), Battle.GetOpenRequest()->ResponderSeat, 1);

		TestTrue(TEXT("1 掉血后反击 0 致命 4 伤"), FHeroKillBattleTestAccessor::TryBeginNestedStrikeForTest(Battle, 1, 0, 4, { TEXT("CARD_DODGE") }, 0ULL, false, Err));
		TestTrue(TEXT("0 放弃防御进濒死"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		TestTrue(TEXT("友方 0 让过"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		TestTrue(TEXT("真人友方 2 让过"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		TestFalse(TEXT("0 已非终局阵亡"), Battle.FindPlayer(0)->bAlive);
		TestTrue(TEXT("放弃受伤反应技收尾首刀"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Decline")), Err));

		TestEqual(TEXT("K20：B76 停第 2 刀，1 仍为 3 血"), Battle.FindPlayer(1)->CurrentHp, 3);
		TestNull(TEXT("K20：无残留请求"), Battle.GetOpenRequest());
		TestEqual(TEXT("K20：栈彻底清空"), Battle.GetEventStackDepth(), 0);
		TestEqual(TEXT("K20：B132 自动移交下一活席 1"), Battle.GetActiveSeat(), 1);
		TestEqual(TEXT("K20：新席 1 处于 Start"), static_cast<uint8>(Battle.GetPhase()), static_cast<uint8>(EHeroKillTurnPhase::Start));
		TestEqual(TEXT("K20：仅移交一次"), Battle.GetRoundCount(), RoundBefore + 1);
		TestEqual(TEXT("K20：回合末到期状态已清理"), Battle.FindPlayer(0)->OngoingStatuses.Num(), 0);
		TestEqual(TEXT("K20：无普通末奖摸牌"), Battle.GetZones().GetHandCards(1).Num(), Hand1Before);
		TestTrue(TEXT("K20：底牌已弃置一次"), Battle.GetZones().GetDiscardPile().Contains(StrikeId));
	}

	// B289 隔离夹具：1 血自减体力触发濒死后的独立技能伤害（救活 / 非终局死 / 终局 / 普通无豁免）。
	{
		// A. 救活后目标仍掉 1 血。
		FHeroKillBattle Battle;
		FString Err;
		FHeroKillBattleStartRequest Req = MakeReq(28713ULL, 2);
		Req.Seats[2].Faction = EHeroKillBattleFaction::Ally;
		Req.Seats[1].Faction = EHeroKillBattleFaction::Enemy;
		TestTrue(TEXT("B289-A 开局"), Battle.TryStart(Req, Err));
		TestTrue(TEXT("进入出牌阶段"), EnterPlay(Battle, Err));
		TestTrue(TEXT("0 压至 1 血"), FHeroKillBattleTestAccessor::TrySetSeatHp(Battle, 0, 1, Err));
		const int32 Peach2 = MoveToHand(Battle, TEXT("CARD_PEACH"), 2, Err);
		TestTrue(TEXT("B289-A 自减 1 血打敌 1"), FHeroKillBattleTestAccessor::TrySelfLossThenSkillDamageForTest(Battle, 0, 1, 1, 1, true, Err));
		TestTrue(TEXT("0 让过"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		TestTrue(TEXT("2 给桃救活 0"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Rescue"), Peach2), Err));
		TestEqual(TEXT("B289-A：0 被救活至 1 血"), Battle.FindPlayer(0)->CurrentHp, 1);
		TestEqual(TEXT("B289-A：敌 1 掉 1 血至 3"), Battle.FindPlayer(1)->CurrentHp, 3);
		TestEqual(TEXT("B289-A：栈清空"), Battle.GetEventStackDepth(), 0);
	}
	{
		// B. 非终局阵亡后目标仍掉 1 血并 B132 移交。
		FHeroKillBattle Battle;
		FString Err;
		FHeroKillBattleStartRequest Req = MakeReq(28714ULL, 2);
		Req.Seats[2].Faction = EHeroKillBattleFaction::Ally;
		Req.Seats[1].Faction = EHeroKillBattleFaction::Enemy;
		TestTrue(TEXT("B289-B 开局"), Battle.TryStart(Req, Err));
		TestTrue(TEXT("进入出牌阶段"), EnterPlay(Battle, Err));
		TestTrue(TEXT("0 压至 1 血"), FHeroKillBattleTestAccessor::TrySetSeatHp(Battle, 0, 1, Err));
		TestTrue(TEXT("B289-B 自减 1 血打敌 1"), FHeroKillBattleTestAccessor::TrySelfLossThenSkillDamageForTest(Battle, 0, 1, 1, 1, true, Err));
		TestTrue(TEXT("0 让过"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		TestTrue(TEXT("2 让过"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		TestFalse(TEXT("B289-B：0 非终局阵亡"), Battle.FindPlayer(0)->bAlive);
		TestEqual(TEXT("B289-B：敌 1 仍掉 1 血至 3"), Battle.FindPlayer(1)->CurrentHp, 3);
		TestEqual(TEXT("B289-B：B132 移交下一活席 1"), Battle.GetActiveSeat(), 1);
		TestEqual(TEXT("B289-B：栈清空"), Battle.GetEventStackDepth(), 0);
	}
	{
		// C. 真人 0 自减死亡触发终局：中断后续独立技能伤害，不移交。
		FHeroKillBattle Battle;
		FString Err;
		TestTrue(TEXT("B289-C 开局"), Battle.TryStart(MakeReq(28715ULL, 0), Err));
		TestTrue(TEXT("进入出牌阶段"), EnterPlay(Battle, Err));
		TestTrue(TEXT("真人 0 压至 1 血"), FHeroKillBattleTestAccessor::TrySetSeatHp(Battle, 0, 1, Err));
		TestTrue(TEXT("B289-C 自减 1 血打敌 2"), FHeroKillBattleTestAccessor::TrySelfLossThenSkillDamageForTest(Battle, 0, 1, 2, 1, true, Err));
		TestTrue(TEXT("0 让过"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		TestTrue(TEXT("1 让过"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		TestEqual(TEXT("B289-C：判 EnemyWin"), static_cast<uint8>(Battle.GetMatchOutcome()), static_cast<uint8>(EHeroKillMatchOutcome::EnemyWin));
		TestEqual(TEXT("B289-C：终局中断技能伤害，敌 2 仍为 4 血"), Battle.FindPlayer(2)->CurrentHp, 4);
		TestEqual(TEXT("B289-C：终局不移交"), Battle.GetActiveSeat(), 0);
		TestEqual(TEXT("B289-C：栈清空"), Battle.GetEventStackDepth(), 0);
	}
	{
		// D. 非豁免（bContinueAfterActorDeath=false）：发起者非终局死则按 B76 停止后续伤害。
		FHeroKillBattle Battle;
		FString Err;
		FHeroKillBattleStartRequest Req = MakeReq(28716ULL, 2);
		Req.Seats[2].Faction = EHeroKillBattleFaction::Ally;
		Req.Seats[1].Faction = EHeroKillBattleFaction::Enemy;
		TestTrue(TEXT("B289-D 开局"), Battle.TryStart(Req, Err));
		TestTrue(TEXT("进入出牌阶段"), EnterPlay(Battle, Err));
		TestTrue(TEXT("0 压至 1 血"), FHeroKillBattleTestAccessor::TrySetSeatHp(Battle, 0, 1, Err));
		TestTrue(TEXT("B289-D 非豁免自减 1 血"), FHeroKillBattleTestAccessor::TrySelfLossThenSkillDamageForTest(Battle, 0, 1, 1, 1, false, Err));
		TestTrue(TEXT("0 让过"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		TestTrue(TEXT("2 让过"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		TestEqual(TEXT("B289-D：无豁免受 B76 限制，敌 1 仍为 4 血"), Battle.FindPlayer(1)->CurrentHp, 4);
		TestEqual(TEXT("B289-D：B132 移交 1"), Battle.GetActiveSeat(), 1);
		TestEqual(TEXT("B289-D：栈清空"), Battle.GetEventStackDepth(), 0);
	}
	{
		// 第 4 轮场景 15（S28A-R1-03 / B289）：自减者 0 与目标敌 1 均带普通 AfterTakeDamage 监听技。
		// 0 自减救回属于体力流失，不得向 0 派发受伤技；随后对 1 造成的独立技能伤害必须正常触发 1 的受伤技。
		FHeroKillBattle Battle;
		FString Err;
		FHeroKillBattleStartRequest Req = MakeReq(28717ULL, 2, 0, { 1 });
		Req.Seats[2].Faction = EHeroKillBattleFaction::Ally;
		Req.Seats[1].Faction = EHeroKillBattleFaction::Enemy;
		TestTrue(TEXT("场景 15 开局"), Battle.TryStart(Req, Err));
		TestTrue(TEXT("进入出牌阶段"), EnterPlay(Battle, Err));
		TestTrue(TEXT("0 压至 1 血"), FHeroKillBattleTestAccessor::TrySetSeatHp(Battle, 0, 1, Err));
		const int32 Peach2 = MoveToHand(Battle, TEXT("CARD_PEACH"), 2, Err);
		TestTrue(TEXT("场景 15 自减 1 血打敌 1"), FHeroKillBattleTestAccessor::TrySelfLossThenSkillDamageForTest(Battle, 0, 1, 1, 1, true, Err));
		TestTrue(TEXT("0 让过"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Pass")), Err));
		TestTrue(TEXT("2 给桃救活 0"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Rescue"), Peach2), Err));
		TestEqual(TEXT("场景 15：0 救活至 1 血"), Battle.FindPlayer(0)->CurrentHp, 1);
		TestEqual(TEXT("场景 15：敌 1 被独立技能伤打至 3 血"), Battle.FindPlayer(1)->CurrentHp, 3);
		TestNotNull(TEXT("场景 15：独立技能伤正常触发敌 1 受伤技"), Battle.GetOpenRequest());
		if (Battle.GetOpenRequest() == nullptr) { return false; }
		TestEqual(TEXT("场景 15：请求类型为 SkillConfirm"), static_cast<uint8>(Battle.GetOpenRequest()->Kind), static_cast<uint8>(EHeroKillRequestKind::SkillConfirm));
		TestEqual(TEXT("场景 15：绝不派发给自减者 0，响应方应为敌 1"), Battle.GetOpenRequest()->ResponderSeat, 1);
		TestTrue(TEXT("场景 15：放弃敌 1 的受伤技"), Battle.TrySubmitResponse(MakeResp(Battle, TEXT("Decline")), Err));
		TestNull(TEXT("场景 15：无残留请求"), Battle.GetOpenRequest());
		TestEqual(TEXT("场景 15：栈清空"), Battle.GetEventStackDepth(), 0);
	}

	return true;
}
