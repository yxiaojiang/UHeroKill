// 版权与工程归属：HeroKill
// 职责：实现 13 族 164 项原子时刻唯一目录表、完整性与引用校验以及旧时机字符串集中映射。
// 依赖：HKAtomicCatalog.h 与 HeroKillSkillCapabilityQuery.h。
// 生命周期边界：静态只读数据构造后不可变，零 UObject、零浮点、零 I/O。

#include "Kernel/HKAtomicCatalog.h"
#include "Skills/HeroKillSkillCapabilityQuery.h"

namespace HKAtomicCatalogInternal
{
	FHKAtomicMomentDescriptor MakeEntry(
		EHKAtomicMoment Moment,
		EHKAtomicFamily Family,
		EHKAtomicCategory Category,
		const TCHAR* Code,
		const TCHAR* Semantic,
		const TCHAR* Unit,
		const TCHAR* WritePointOwner,
		const TCHAR* FirstVerifyMilestone,
		const TCHAR* FormalReverifyStep,
		bool bFixtureOnly = false)
	{
		FHKAtomicMomentDescriptor Desc;
		Desc.Moment = Moment;
		Desc.Family = Family;
		Desc.Category = Category;
		Desc.Code = Code;
		Desc.Semantic = Semantic;
		Desc.Unit = Unit;
		Desc.WritePointOwner = WritePointOwner;
		Desc.FirstVerifyMilestone = FirstVerifyMilestone;
		Desc.FormalReverifyStep = FormalReverifyStep;
		Desc.bFixtureOnly = bFixtureOnly;
		if (bFixtureOnly)
		{
			Desc.WritePointStatus = EHKWritePointStatus::FixtureOnly;
		}
		else if (Desc.FirstVerifyMilestone == TEXT("M2"))
		{
			Desc.WritePointStatus = EHKWritePointStatus::ImplementedInKernel;
		}
		else if (Desc.FirstVerifyMilestone == TEXT("M3"))
		{
			Desc.WritePointStatus = EHKWritePointStatus::PlannedForM3;
		}
		else if (Desc.FirstVerifyMilestone == TEXT("M4"))
		{
			Desc.WritePointStatus = EHKWritePointStatus::PlannedForM4;
		}
		else
		{
			Desc.WritePointStatus = EHKWritePointStatus::PlannedForM5;
		}
		return Desc;
	}

	TArray<FHKAtomicMomentDescriptor> BuildCatalog()
	{
		TArray<FHKAtomicMomentDescriptor> List;
		List.Reserve(FHKAtomicCatalog::ExpectedCatalogCount);

		using M = EHKAtomicMoment;
		using F = EHKAtomicFamily;
		using C = EHKAtomicCategory;

		// G 族：开局与局轮 (8)
		List.Add(MakeEntry(M::G01, F::G, C::Record, TEXT("G01"), TEXT("初始化完成"), TEXT("每局"), TEXT("FHKCombatKernel::TryStart"), TEXT("M2"), TEXT("Common")));
		List.Add(MakeEntry(M::G02, F::G, C::Before, TEXT("G02"), TEXT("初始发牌前"), TEXT("每局"), TEXT("HKTurnPhaseFrames::RunOpeningDeal"), TEXT("M3"), TEXT("Common")));
		List.Add(MakeEntry(M::G03, F::G, C::After,  TEXT("G03"), TEXT("初始发牌完成"), TEXT("每局"), TEXT("HKCardMoveWritePoint::CommitOpeningDeal"), TEXT("M3"), TEXT("Common")));
		List.Add(MakeEntry(M::G04, F::G, C::After,  TEXT("G04"), TEXT("游戏开始"), TEXT("每局"), TEXT("HKTurnPhaseFrames::EmitGameStart"), TEXT("M3"), TEXT("Common")));
		List.Add(MakeEntry(M::G05, F::G, C::After,  TEXT("G05"), TEXT("轮开始"), TEXT("每轮"), TEXT("HKTurnPhaseFrames::BeginRound"), TEXT("M3"), TEXT("Common")));
		List.Add(MakeEntry(M::G06, F::G, C::After,  TEXT("G06"), TEXT("轮末"), TEXT("每轮"), TEXT("HKTurnPhaseFrames::EndRound"), TEXT("M3"), TEXT("Common")));
		List.Add(MakeEntry(M::G07, F::G, C::Record, TEXT("G07"), TEXT("胜负确定"), TEXT("每局"), TEXT("FHKCombatKernel::ExecuteTerminalAbortClean"), TEXT("M2"), TEXT("Common")));
		List.Add(MakeEntry(M::G08, F::G, C::Record, TEXT("G08"), TEXT("对局结束"), TEXT("每局"), TEXT("FHKCombatKernel::ExecuteTerminalAbortClean"), TEXT("M2"), TEXT("Common")));

		// T 族：回合与六阶段 (14)
		List.Add(MakeEntry(M::T01, F::T, C::Before, TEXT("T01"), TEXT("回合到点"), TEXT("每席"), TEXT("HKTurnPhaseFrames::ArriveTurn"), TEXT("M3"), TEXT("31H")));
		List.Add(MakeEntry(M::T02, F::T, C::After,  TEXT("T02"), TEXT("回合开始"), TEXT("每回合"), TEXT("HKTurnPhaseFrames::BeginTurn"), TEXT("M3"), TEXT("Common")));
		List.Add(MakeEntry(M::T03, F::T, C::Before, TEXT("T03"), TEXT("阶段进入前"), TEXT("每阶段"), TEXT("HKTurnPhaseFrames::BeforePhaseEnter"), TEXT("M3"), TEXT("Common")));
		List.Add(MakeEntry(M::T04, F::T, C::After,  TEXT("T04"), TEXT("阶段开始"), TEXT("每实际进入"), TEXT("HKTurnPhaseFrames::EnterPhase"), TEXT("M3"), TEXT("31G")));
		List.Add(MakeEntry(M::T05, F::T, C::Before, TEXT("T05"), TEXT("阶段结束前"), TEXT("每实际阶段"), TEXT("HKTurnPhaseFrames::BeforePhaseExit"), TEXT("M3"), TEXT("Common")));
		List.Add(MakeEntry(M::T06, F::T, C::After,  TEXT("T06"), TEXT("阶段结束"), TEXT("每已结束阶段"), TEXT("HKTurnPhaseFrames::ExitPhase"), TEXT("M3"), TEXT("Common")));
		List.Add(MakeEntry(M::T07, F::T, C::After,  TEXT("T07"), TEXT("阶段跳过"), TEXT("每跳过"), TEXT("HKTurnPhaseFrames::SkipPhase"), TEXT("M3"), TEXT("29D")));
		List.Add(MakeEntry(M::T08, F::T, C::Before, TEXT("T08"), TEXT("回合结束前"), TEXT("每正常回合"), TEXT("HKTurnPhaseFrames::BeforeTurnEnd"), TEXT("M3"), TEXT("Common")));
		List.Add(MakeEntry(M::T09, F::T, C::After,  TEXT("T09"), TEXT("回合结束"), TEXT("每正常回合"), TEXT("HKTurnPhaseFrames::EndTurn"), TEXT("M3"), TEXT("31B")));
		List.Add(MakeEntry(M::T10, F::T, C::After,  TEXT("T10"), TEXT("整回合跳过"), TEXT("每到点"), TEXT("HKTurnPhaseFrames::SkipFullTurn"), TEXT("M3"), TEXT("32G")));
		List.Add(MakeEntry(M::T11, F::T, C::After,  TEXT("T11"), TEXT("回合中断"), TEXT("每次"), TEXT("HKTurnPhaseFrames::InterruptTurnByDeath"), TEXT("M3"), TEXT("Common")));
		List.Add(MakeEntry(M::T12, F::T, C::Query,  TEXT("T12"), TEXT("手牌上限"), TEXT("每持有者"), TEXT("HKTurnPhaseFrames::QueryHandLimit"), TEXT("M3"), TEXT("31B")));
		List.Add(MakeEntry(M::T13, F::T, C::Before, TEXT("T13"), TEXT("弃牌阶段选牌"), TEXT("每弃牌要求"), TEXT("HKTurnPhaseFrames::AskDiscardPhaseCards"), TEXT("M3"), TEXT("Common")));
		List.Add(MakeEntry(M::T14, F::T, C::After,  TEXT("T14"), TEXT("正常弃牌完成"), TEXT("每批"), TEXT("HKCardMoveWritePoint::CommitPhaseDiscard"), TEXT("M3"), TEXT("32A")));

		// D 族：摸牌与回收 (8)
		List.Add(MakeEntry(M::D01, F::D, C::Before, TEXT("D01"), TEXT("正常摸牌替代"), TEXT("每正常阶段"), TEXT("HKTurnPhaseFrames::AskDrawReplace"), TEXT("M3"), TEXT("32C")));
		List.Add(MakeEntry(M::D02, F::D, C::After,  TEXT("D02"), TEXT("替代成立"), TEXT("每阶段"), TEXT("HKTurnPhaseFrames::CommitDrawReplace"), TEXT("M3"), TEXT("32C")));
		List.Add(MakeEntry(M::D03, F::D, C::Before, TEXT("D03"), TEXT("正常摸数修正"), TEXT("每未替代阶段"), TEXT("HKTurnPhaseFrames::ComputeNormalDrawCount"), TEXT("M3"), TEXT("31B")));
		List.Add(MakeEntry(M::D04, F::D, C::Before, TEXT("D04"), TEXT("摸牌请求"), TEXT("每次"), TEXT("HKCardMoveWritePoint::PrepareDraw"), TEXT("M3"), TEXT("29C")));
		List.Add(MakeEntry(M::D05, F::D, C::After,  TEXT("D05"), TEXT("摸牌完成"), TEXT("每次"), TEXT("HKCardMoveWritePoint::CommitDraw"), TEXT("M3"), TEXT("29C")));
		List.Add(MakeEntry(M::D06, F::D, C::After,  TEXT("D06"), TEXT("摸牌堆耗尽"), TEXT("每次转空"), TEXT("HKCardMoveWritePoint::CommitDraw"), TEXT("M3"), TEXT("Common")));
		List.Add(MakeEntry(M::D07, F::D, C::After,  TEXT("D07"), TEXT("回收重洗完成"), TEXT("每次"), TEXT("HKCardMoveWritePoint::CommitRecycle"), TEXT("M3"), TEXT("Common")));
		List.Add(MakeEntry(M::D08, F::D, C::Record, TEXT("D08"), TEXT("牌不足"), TEXT("每请求"), TEXT("HKCardMoveWritePoint::CommitDraw"), TEXT("M3"), TEXT("Common")));

		// M 族：移牌与归属 (19)
		List.Add(MakeEntry(M::M01, F::M, C::Query,  TEXT("M01"), TEXT("拟移牌"), TEXT("每批"), TEXT("HKPrecheckService::ValidateMoveBatch"), TEXT("M3"), TEXT("32D")));
		List.Add(MakeEntry(M::M02, F::M, C::After,  TEXT("M02"), TEXT("整批提交"), TEXT("每批"), TEXT("HKCardMoveWritePoint::CommitMoveBatch"), TEXT("M2"), TEXT("29I")));
		List.Add(MakeEntry(M::M03, F::M, C::After,  TEXT("M03"), TEXT("离开区域"), TEXT("每实体"), TEXT("HKCardMoveWritePoint::CommitMoveBatch"), TEXT("M3"), TEXT("Common")));
		List.Add(MakeEntry(M::M04, F::M, C::After,  TEXT("M04"), TEXT("进入区域"), TEXT("每实体"), TEXT("HKCardMoveWritePoint::CommitMoveBatch"), TEXT("M3"), TEXT("Common")));
		List.Add(MakeEntry(M::M05, F::M, C::After,  TEXT("M05"), TEXT("失去牌"), TEXT("每实体"), TEXT("HKCardMoveWritePoint::CommitMoveBatch"), TEXT("M3"), TEXT("Common")));
		List.Add(MakeEntry(M::M06, F::M, C::After,  TEXT("M06"), TEXT("手牌数变化"), TEXT("每席每批"), TEXT("HKCardMoveWritePoint::CommitMoveBatch"), TEXT("M3"), TEXT("Common")));
		List.Add(MakeEntry(M::M07, F::M, C::After,  TEXT("M07"), TEXT("正变零"), TEXT("每席每批"), TEXT("HKCardMoveWritePoint::CommitMoveBatch"), TEXT("M2"), TEXT("29I")));
		List.Add(MakeEntry(M::M08, F::M, C::After,  TEXT("M08"), TEXT("弃置"), TEXT("每实体"), TEXT("HKCardMoveWritePoint::CommitMoveBatch"), TEXT("M2"), TEXT("29K")));
		List.Add(MakeEntry(M::M09, F::M, C::After,  TEXT("M09"), TEXT("被取走"), TEXT("每实体"), TEXT("HKCardMoveWritePoint::CommitMoveBatch"), TEXT("M3"), TEXT("29C")));
		List.Add(MakeEntry(M::M10, F::M, C::After,  TEXT("M10"), TEXT("赠送"), TEXT("每次"), TEXT("HKCardMoveWritePoint::CommitMoveBatch"), TEXT("M3"), TEXT("32B")));
		List.Add(MakeEntry(M::M11, F::M, C::After,  TEXT("M11"), TEXT("获得牌"), TEXT("每实体"), TEXT("HKCardMoveWritePoint::CommitMoveBatch"), TEXT("M3"), TEXT("29C")));
		List.Add(MakeEntry(M::M12, F::M, C::After,  TEXT("M12"), TEXT("批次获得"), TEXT("每受益席每业务批"), TEXT("HKCardMoveWritePoint::CommitMoveBatch"), TEXT("M3"), TEXT("Common")));
		List.Add(MakeEntry(M::M13, F::M, C::After,  TEXT("M13"), TEXT("失去装备"), TEXT("每件"), TEXT("HKCardMoveWritePoint::CommitEquipmentMove"), TEXT("M3"), TEXT("29H")));
		List.Add(MakeEntry(M::M14, F::M, C::After,  TEXT("M14"), TEXT("装备入槽"), TEXT("每件"), TEXT("HKCardMoveWritePoint::CommitEquipmentMove"), TEXT("M3"), TEXT("29H")));
		List.Add(MakeEntry(M::M15, F::M, C::After,  TEXT("M15"), TEXT("装备替换完成"), TEXT("每槽"), TEXT("HKCardMoveWritePoint::CommitEquipmentReplace"), TEXT("M3"), TEXT("29H")));
		List.Add(MakeEntry(M::M16, F::M, C::After,  TEXT("M16"), TEXT("延时入区"), TEXT("每实体"), TEXT("HKCardMoveWritePoint::CommitDelayedMove"), TEXT("M4"), TEXT("29D")));
		List.Add(MakeEntry(M::M17, F::M, C::After,  TEXT("M17"), TEXT("延时离区"), TEXT("每实体"), TEXT("HKCardMoveWritePoint::CommitDelayedMove"), TEXT("M4"), TEXT("29D")));
		List.Add(MakeEntry(M::M18, F::M, C::After,  TEXT("M18"), TEXT("结算区暂存"), TEXT("每实体"), TEXT("HKCardMoveWritePoint::CommitSettlementStage"), TEXT("M3"), TEXT("32E")));
		List.Add(MakeEntry(M::M19, F::M, C::After,  TEXT("M19"), TEXT("整批交换"), TEXT("每次"), TEXT("HKCardMoveWritePoint::CommitBatchSwap"), TEXT("M3"), TEXT("32A")));

		// C 族：出牌与响应 (15)
		List.Add(MakeEntry(M::C01, F::C, C::Query,  TEXT("C01"), TEXT("使用资格"), TEXT("每意图"), TEXT("HKPrecheckService::CheckUseEligibility"), TEXT("M3"), TEXT("31B")));
		List.Add(MakeEntry(M::C02, F::C, C::Before, TEXT("C02"), TEXT("使用即将提交"), TEXT("每次合法使用"), TEXT("HKCardPlayFrames::BeforeCommitUse"), TEXT("M3"), TEXT("Common")));
		List.Add(MakeEntry(M::C03, F::C, C::After,  TEXT("C03"), TEXT("使用已提交"), TEXT("每逻辑牌"), TEXT("HKCardPlayFrames::CommitUse"), TEXT("M3"), TEXT("29C")));
		List.Add(MakeEntry(M::C04, F::C, C::Before, TEXT("C04"), TEXT("响应机会"), TEXT("每请求"), TEXT("HKCardPlayFrames::OpenResponseWindow"), TEXT("M4"), TEXT("29F")));
		List.Add(MakeEntry(M::C05, F::C, C::After,  TEXT("C05"), TEXT("响应打出"), TEXT("每次合法打出"), TEXT("HKCardPlayFrames::CommitResponse"), TEXT("M4"), TEXT("29F")));
		List.Add(MakeEntry(M::C06, F::C, C::After,  TEXT("C06"), TEXT("提供完成"), TEXT("每次"), TEXT("HKCardPlayFrames::CommitProvision"), TEXT("M4"), TEXT("Common")));
		List.Add(MakeEntry(M::C07, F::C, C::After,  TEXT("C07"), TEXT("转化成立"), TEXT("每逻辑牌"), TEXT("HKCardPlayFrames::CommitConversion"), TEXT("M4"), TEXT("29I")));
		List.Add(MakeEntry(M::C08, F::C, C::After,  TEXT("C08"), TEXT("仿用成立"), TEXT("每新事件"), TEXT("HKCardPlayFrames::CommitImitation"), TEXT("M4"), TEXT("31E")));
		List.Add(MakeEntry(M::C09, F::C, C::After,  TEXT("C09"), TEXT("费用支付"), TEXT("每笔"), TEXT("HKCardMoveWritePoint::CommitCostPayment"), TEXT("M3"), TEXT("29J")));
		List.Add(MakeEntry(M::C10, F::C, C::After,  TEXT("C10"), TEXT("单目标开始"), TEXT("每目标项"), TEXT("HKCardPlayFrames::BeginTargetItem"), TEXT("M4"), TEXT("Common")));
		List.Add(MakeEntry(M::C11, F::C, C::After,  TEXT("C11"), TEXT("单目标完成"), TEXT("每目标项"), TEXT("HKCardPlayFrames::FinishTargetItem"), TEXT("M4"), TEXT("Common")));
		List.Add(MakeEntry(M::C12, F::C, C::After,  TEXT("C12"), TEXT("牌被抵消"), TEXT("每项"), TEXT("HKStrikeAndTrickFrames::CommitNullified"), TEXT("M4"), TEXT("29B")));
		List.Add(MakeEntry(M::C13, F::C, C::After,  TEXT("C13"), TEXT("牌结算结束"), TEXT("每逻辑牌"), TEXT("HKCardPlayFrames::ExitCleanCardPlay"), TEXT("M4"), TEXT("31E")));
		List.Add(MakeEntry(M::C14, F::C, C::After,  TEXT("C14"), TEXT("响应放弃"), TEXT("每请求"), TEXT("HKCardPlayFrames::CommitResponseDeclined"), TEXT("M4"), TEXT("Common")));
		List.Add(MakeEntry(M::C15, F::C, C::Query,  TEXT("C15"), TEXT("有效属性"), TEXT("每用途"), TEXT("HKPrecheckService::QueryEffectiveSuitAndRank"), TEXT("M4"), TEXT("29I")));

		// A 族：指定与攻防 (19)
		List.Add(MakeEntry(M::A01, F::A, C::Query,  TEXT("A01"), TEXT("距离范围及次数"), TEXT("每意图或重验"), TEXT("HKPrecheckService::QueryDistanceRangeQuota"), TEXT("M3"), TEXT("29H")));
		List.Add(MakeEntry(M::A02, F::A, C::After,  TEXT("A02"), TEXT("目标列表锁定"), TEXT("每张"), TEXT("HKStrikeAndTrickFrames::LockStrikeTargets"), TEXT("M4"), TEXT("29I")));
		List.Add(MakeEntry(M::A03, F::A, C::Before, TEXT("A03"), TEXT("被指定或接管"), TEXT("每目标项"), TEXT("HKStrikeAndTrickFrames::BeforeTargetSpecified"), TEXT("M4"), TEXT("31H")));
		List.Add(MakeEntry(M::A04, F::A, C::Before, TEXT("A04"), TEXT("防御前转移"), TEXT("每链项"), TEXT("HKStrikeAndTrickFrames::BeforeTargetTransfer"), TEXT("M4"), TEXT("31G")));
		List.Add(MakeEntry(M::A05, F::A, C::After,  TEXT("A05"), TEXT("目标改变"), TEXT("每次"), TEXT("HKStrikeAndTrickFrames::CommitTargetChanged"), TEXT("M4"), TEXT("31G")));
		List.Add(MakeEntry(M::A06, F::A, C::After,  TEXT("A06"), TEXT("最终目标确定"), TEXT("每目标项"), TEXT("HKStrikeAndTrickFrames::CommitFinalTarget"), TEXT("M4"), TEXT("31C")));
		List.Add(MakeEntry(M::A07, F::A, C::After,  TEXT("A07"), TEXT("攻击开始"), TEXT("每攻击"), TEXT("HKStrikeAndTrickFrames::BeginStrike"), TEXT("M4"), TEXT("29C")));
		List.Add(MakeEntry(M::A08, F::A, C::Before, TEXT("A08"), TEXT("强命检查"), TEXT("每目标项"), TEXT("HKStrikeAndTrickFrames::EvaluateUnblockable"), TEXT("M4"), TEXT("30B")));
		List.Add(MakeEntry(M::A09, F::A, C::Before, TEXT("A09"), TEXT("免杀检查"), TEXT("每目标项"), TEXT("HKStrikeAndTrickFrames::EvaluateStrikeShield"), TEXT("M4"), TEXT("30B")));
		List.Add(MakeEntry(M::A10, F::A, C::After,  TEXT("A10"), TEXT("整杀免除"), TEXT("每目标项"), TEXT("HKStrikeAndTrickFrames::CommitStrikeExempt"), TEXT("M4"), TEXT("30B")));
		List.Add(MakeEntry(M::A11, F::A, C::Before, TEXT("A11"), TEXT("需要一闪"), TEXT("每独立闪需"), TEXT("HKStrikeAndTrickFrames::AskSingleDodge"), TEXT("M4"), TEXT("29H")));
		List.Add(MakeEntry(M::A12, F::A, C::After,  TEXT("A12"), TEXT("闪提供成功"), TEXT("每闪"), TEXT("HKStrikeAndTrickFrames::CommitSingleDodge"), TEXT("M4"), TEXT("29C")));
		List.Add(MakeEntry(M::A13, F::A, C::After,  TEXT("A13"), TEXT("闪不足"), TEXT("每次失败"), TEXT("HKStrikeAndTrickFrames::CommitDodgeFailed"), TEXT("M4"), TEXT("Common")));
		List.Add(MakeEntry(M::A14, F::A, C::After,  TEXT("A14"), TEXT("完全闪避"), TEXT("每目标项"), TEXT("HKStrikeAndTrickFrames::CommitFullyDodged"), TEXT("M4"), TEXT("29J")));
		List.Add(MakeEntry(M::A15, F::A, C::After,  TEXT("A15"), TEXT("攻击命中"), TEXT("每目标项"), TEXT("HKStrikeAndTrickFrames::CommitStrikeHit"), TEXT("M4"), TEXT("29J")));
		List.Add(MakeEntry(M::A16, F::A, C::Before, TEXT("A16"), TEXT("杀伤替换"), TEXT("每命中"), TEXT("HKStrikeAndTrickFrames::AskStrikeDamageReplace"), TEXT("M2"), TEXT("29K")));
		List.Add(MakeEntry(M::A17, F::A, C::After,  TEXT("A17"), TEXT("攻击完成"), TEXT("每攻击"), TEXT("HKStrikeAndTrickFrames::FinishStrike"), TEXT("M4"), TEXT("29C")));
		List.Add(MakeEntry(M::A18, F::A, C::Before, TEXT("A18"), TEXT("防御前宣告"), TEXT("每张"), TEXT("HKStrikeAndTrickFrames::BeforeDefenseDeclare"), TEXT("M4"), TEXT("32D")));
		List.Add(MakeEntry(M::A19, F::A, C::After,  TEXT("A19"), TEXT("额外攻击机会"), TEXT("每触发来源"), TEXT("HKStrikeAndTrickFrames::EmitExtraAttackOpportunity"), TEXT("M4"), TEXT("29J")));

		// H 族：伤害与体力 (17)
		List.Add(MakeEntry(M::H01, F::H, C::Before, TEXT("H01"), TEXT("伤害创建"), TEXT("每笔"), TEXT("HKDamageDyingFrames::CreateDamage"), TEXT("M4"), TEXT("29D")));
		List.Add(MakeEntry(M::H02, F::H, C::Before, TEXT("H02"), TEXT("伤害修正"), TEXT("每笔"), TEXT("HKDamageDyingFrames::ModifyDamage"), TEXT("M4"), TEXT("30C")));
		List.Add(MakeEntry(M::H03, F::H, C::Before, TEXT("H03"), TEXT("即将实伤"), TEXT("每受击项"), TEXT("HKDamageDyingFrames::BeforeApplyDamage"), TEXT("M4"), TEXT("32F")));
		List.Add(MakeEntry(M::H04, F::H, C::After,  TEXT("H04"), TEXT("伤害转移"), TEXT("每次"), TEXT("HKDamageDyingFrames::CommitDamageTransfer"), TEXT("M4"), TEXT("32F")));
		List.Add(MakeEntry(M::H05, F::H, C::After,  TEXT("H05"), TEXT("伤害防止"), TEXT("每笔"), TEXT("HKDamageDyingFrames::CommitDamagePrevented"), TEXT("M2"), TEXT("29K")));
		List.Add(MakeEntry(M::H06, F::H, C::Before, TEXT("H06"), TEXT("最终伤害确定"), TEXT("每笔"), TEXT("HKDamageDyingFrames::LockFinalDamage"), TEXT("M4"), TEXT("Common")));
		List.Add(MakeEntry(M::H07, F::H, C::After,  TEXT("H07"), TEXT("实伤成立"), TEXT("每笔"), TEXT("HKVitalityWritePoint::CommitDamage"), TEXT("M2"), TEXT("Common")));
		List.Add(MakeEntry(M::H08, F::H, C::After,  TEXT("H08"), TEXT("来源造成伤害"), TEXT("每笔"), TEXT("HKVitalityWritePoint::CommitDamage"), TEXT("M4"), TEXT("30C")));
		List.Add(MakeEntry(M::H09, F::H, C::After,  TEXT("H09"), TEXT("目标受到伤害"), TEXT("每笔"), TEXT("HKVitalityWritePoint::CommitDamage"), TEXT("M2"), TEXT("30E")));
		List.Add(MakeEntry(M::H10, F::H, C::After,  TEXT("H10"), TEXT("旁观角色见伤"), TEXT("每笔"), TEXT("HKVitalityWritePoint::CommitDamage"), TEXT("M4"), TEXT("31H")));
		List.Add(MakeEntry(M::H11, F::H, C::After,  TEXT("H11"), TEXT("体力直接流失"), TEXT("每笔"), TEXT("HKVitalityWritePoint::CommitLoseHp"), TEXT("M4"), TEXT("31I")));
		List.Add(MakeEntry(M::H12, F::H, C::After,  TEXT("H12"), TEXT("支付体力"), TEXT("每笔"), TEXT("HKVitalityWritePoint::CommitPayHp"), TEXT("M4"), TEXT("Common")));
		List.Add(MakeEntry(M::H13, F::H, C::After,  TEXT("H13"), TEXT("体力减少"), TEXT("每笔附点序"), TEXT("HKVitalityWritePoint::CommitHpReduced"), TEXT("M4"), TEXT("32E")));
		List.Add(MakeEntry(M::H14, F::H, C::Before, TEXT("H14"), TEXT("回复尝试"), TEXT("每次"), TEXT("HKVitalityWritePoint::PrepareRecover"), TEXT("M4"), TEXT("30D")));
		List.Add(MakeEntry(M::H15, F::H, C::After,  TEXT("H15"), TEXT("实际回血"), TEXT("每笔"), TEXT("HKVitalityWritePoint::CommitRecover"), TEXT("M2"), TEXT("29C")));
		List.Add(MakeEntry(M::H16, F::H, C::After,  TEXT("H16"), TEXT("上限变化"), TEXT("每次"), TEXT("HKVitalityWritePoint::CommitMaxHpChanged"), TEXT("M4"), TEXT("Fixture"), true));
		List.Add(MakeEntry(M::H17, F::H, C::After,  TEXT("H17"), TEXT("伤害结束"), TEXT("每笔"), TEXT("HKDamageDyingFrames::FinishDamage"), TEXT("M4"), TEXT("32F")));

		// L 族：濒死死亡与复活 (12)
		List.Add(MakeEntry(M::L01, F::L, C::After,  TEXT("L01"), TEXT("进入濒死"), TEXT("每濒死过程"), TEXT("HKDamageDyingFrames::EnterDying"), TEXT("M4"), TEXT("Common")));
		List.Add(MakeEntry(M::L02, F::L, C::Before, TEXT("L02"), TEXT("求药开始前"), TEXT("每过程"), TEXT("HKDamageDyingFrames::BeforeRescueStart"), TEXT("M4"), TEXT("32B")));
		List.Add(MakeEntry(M::L03, F::L, C::After,  TEXT("L03"), TEXT("救援轮开始"), TEXT("每轮"), TEXT("HKDamageDyingFrames::BeginRescueRound"), TEXT("M4"), TEXT("Common")));
		List.Add(MakeEntry(M::L04, F::L, C::Before, TEXT("L04"), TEXT("轮到救援者"), TEXT("每席机会"), TEXT("HKDamageDyingFrames::AskRescuer"), TEXT("M4"), TEXT("31I")));
		List.Add(MakeEntry(M::L05, F::L, C::After,  TEXT("L05"), TEXT("救援实际生效"), TEXT("每张或技能"), TEXT("HKDamageDyingFrames::CommitRescueEffect"), TEXT("M4"), TEXT("Common")));
		List.Add(MakeEntry(M::L06, F::L, C::After,  TEXT("L06"), TEXT("救援轮结束"), TEXT("每轮"), TEXT("HKDamageDyingFrames::EndRescueRound"), TEXT("M4"), TEXT("Common")));
		List.Add(MakeEntry(M::L07, F::L, C::After,  TEXT("L07"), TEXT("脱离濒死"), TEXT("每过程"), TEXT("HKDamageDyingFrames::ExitDyingAlive"), TEXT("M4"), TEXT("31I")));
		List.Add(MakeEntry(M::L08, F::L, C::After,  TEXT("L08"), TEXT("求药失败或被截断"), TEXT("每过程"), TEXT("HKDamageDyingFrames::AbortOrFailRescue"), TEXT("M4"), TEXT("32B")));
		List.Add(MakeEntry(M::L09, F::L, C::After,  TEXT("L09"), TEXT("死亡确认"), TEXT("每次"), TEXT("HKVitalityWritePoint::CommitDeath"), TEXT("M4"), TEXT("31H")));
		List.Add(MakeEntry(M::L10, F::L, C::Before, TEXT("L10"), TEXT("死亡特殊移交"), TEXT("每死亡"), TEXT("HKDamageDyingFrames::BeforeDeathClear"), TEXT("M4"), TEXT("32B")));
		List.Add(MakeEntry(M::L11, F::L, C::After,  TEXT("L11"), TEXT("死亡清理完成"), TEXT("每死亡"), TEXT("HKCardMoveWritePoint::CommitDeathZoneClear"), TEXT("M4"), TEXT("Common")));
		List.Add(MakeEntry(M::L12, F::L, C::After,  TEXT("L12"), TEXT("复活"), TEXT("每死转活"), TEXT("HKVitalityWritePoint::CommitReviveFixture"), TEXT("M4"), TEXT("Fixture"), true));

		// J 族：判定及延时 (11)
		List.Add(MakeEntry(M::J01, F::J, C::Before, TEXT("J01"), TEXT("判定请求"), TEXT("每次"), TEXT("HKJudgmentFrames::OpenJudgment"), TEXT("M4"), TEXT("Common")));
		List.Add(MakeEntry(M::J02, F::J, C::Before, TEXT("J02"), TEXT("翻前干预"), TEXT("每请求"), TEXT("HKJudgmentFrames::AskBeforeFlipCancel"), TEXT("M4"), TEXT("31D")));
		List.Add(MakeEntry(M::J03, F::J, C::After,  TEXT("J03"), TEXT("判定取消"), TEXT("每次"), TEXT("HKJudgmentFrames::CommitJudgmentCancelled"), TEXT("M4"), TEXT("31D")));
		List.Add(MakeEntry(M::J04, F::J, C::After,  TEXT("J04"), TEXT("判定翻牌"), TEXT("每实体"), TEXT("HKJudgmentFrames::CommitFlipCard"), TEXT("M4"), TEXT("Common")));
		List.Add(MakeEntry(M::J05, F::J, C::Before, TEXT("J05"), TEXT("改判机会"), TEXT("每顺位"), TEXT("HKJudgmentFrames::AskModifyJudgment"), TEXT("M4"), TEXT("32H")));
		List.Add(MakeEntry(M::J06, F::J, C::After,  TEXT("J06"), TEXT("改判成功"), TEXT("每替换"), TEXT("HKJudgmentFrames::CommitModifyJudgment"), TEXT("M4"), TEXT("32H")));
		List.Add(MakeEntry(M::J07, F::J, C::After,  TEXT("J07"), TEXT("最终判定"), TEXT("每请求"), TEXT("HKJudgmentFrames::CommitFinalJudgment"), TEXT("M4"), TEXT("29D")));
		List.Add(MakeEntry(M::J08, F::J, C::After,  TEXT("J08"), TEXT("判定牌处置"), TEXT("每请求"), TEXT("HKJudgmentFrames::CommitJudgmentCardDisposition"), TEXT("M4"), TEXT("32C")));
		List.Add(MakeEntry(M::J09, F::J, C::Before, TEXT("J09"), TEXT("延时待生效"), TEXT("每项"), TEXT("HKDelayedCardFrames::BeginDelayedItem"), TEXT("M4"), TEXT("29D")));
		List.Add(MakeEntry(M::J10, F::J, C::After,  TEXT("J10"), TEXT("延时生效或失效"), TEXT("每项"), TEXT("HKDelayedCardFrames::ResolveDelayedItem"), TEXT("M4"), TEXT("29D")));
		List.Add(MakeEntry(M::J11, F::J, C::After,  TEXT("J11"), TEXT("延时传递完成"), TEXT("每次"), TEXT("HKDelayedCardFrames::CommitDelayedTransfer"), TEXT("M4"), TEXT("29D")));

		// N 族：锦囊与反制 (15)
		List.Add(MakeEntry(M::N01, F::N, C::Before, TEXT("N01"), TEXT("锦囊目标审查"), TEXT("每项"), TEXT("HKStrikeAndTrickFrames::ReviewTrickTarget"), TEXT("M4"), TEXT("29C")));
		List.Add(MakeEntry(M::N02, F::N, C::Before, TEXT("N02"), TEXT("无懈询问"), TEXT("每席每层"), TEXT("HKStrikeAndTrickFrames::AskNullify"), TEXT("M4"), TEXT("29B")));
		List.Add(MakeEntry(M::N03, F::N, C::After,  TEXT("N03"), TEXT("无懈提交"), TEXT("每张"), TEXT("HKStrikeAndTrickFrames::CommitNullify"), TEXT("M4"), TEXT("29B")));
		List.Add(MakeEntry(M::N04, F::N, C::After,  TEXT("N04"), TEXT("反制链关闭"), TEXT("每窗口"), TEXT("HKStrikeAndTrickFrames::CloseNullifyChain"), TEXT("M4"), TEXT("29B")));
		List.Add(MakeEntry(M::N05, F::N, C::Before, TEXT("N05"), TEXT("群锦囊威力"), TEXT("每逻辑牌"), TEXT("HKStrikeAndTrickFrames::LockGroupTrickPower"), TEXT("M4"), TEXT("30F")));
		List.Add(MakeEntry(M::N06, F::N, C::Before, TEXT("N06"), TEXT("群体目标受效"), TEXT("每项"), TEXT("HKStrikeAndTrickFrames::BeforeGroupTargetEffect"), TEXT("M4"), TEXT("29E")));
		List.Add(MakeEntry(M::N07, F::N, C::Before, TEXT("N07"), TEXT("群攻响应"), TEXT("每项"), TEXT("HKStrikeAndTrickFrames::AskGroupAttackRespond"), TEXT("M4"), TEXT("29E")));
		List.Add(MakeEntry(M::N08, F::N, C::Before, TEXT("N08"), TEXT("决斗换边"), TEXT("每轮"), TEXT("HKStrikeAndTrickFrames::AdvanceDuelTurn"), TEXT("M4"), TEXT("29G")));
		List.Add(MakeEntry(M::N09, F::N, C::After,  TEXT("N09"), TEXT("决斗失败"), TEXT("每次"), TEXT("HKStrikeAndTrickFrames::CommitDuelLoss"), TEXT("M4"), TEXT("29G")));
		List.Add(MakeEntry(M::N10, F::N, C::Before, TEXT("N10"), TEXT("借刀指令"), TEXT("每次"), TEXT("HKStrikeAndTrickFrames::OpenBorrowKnife"), TEXT("M4"), TEXT("29G")));
		List.Add(MakeEntry(M::N11, F::N, C::After,  TEXT("N11"), TEXT("借刀结果"), TEXT("每次"), TEXT("HKStrikeAndTrickFrames::FinishBorrowKnife"), TEXT("M4"), TEXT("29G")));
		List.Add(MakeEntry(M::N12, F::N, C::After,  TEXT("N12"), TEXT("五谷亮牌"), TEXT("每池"), TEXT("HKStrikeAndTrickFrames::RevealHarvestPool"), TEXT("M4"), TEXT("29E")));
		List.Add(MakeEntry(M::N13, F::N, C::Before, TEXT("N13"), TEXT("五谷选牌"), TEXT("每受益者"), TEXT("HKStrikeAndTrickFrames::AskHarvestPick"), TEXT("M4"), TEXT("29E")));
		List.Add(MakeEntry(M::N14, F::N, C::After,  TEXT("N14"), TEXT("五谷收尾"), TEXT("每池"), TEXT("HKStrikeAndTrickFrames::FinishHarvestPool"), TEXT("M4"), TEXT("29E")));
		List.Add(MakeEntry(M::N15, F::N, C::After,  TEXT("N15"), TEXT("锦囊改写"), TEXT("每项"), TEXT("HKStrikeAndTrickFrames::CommitTrickRewrite"), TEXT("M4"), TEXT("31F")));

		// S 族：技能、交互与状态 (17)
		List.Add(MakeEntry(M::S01, F::S, C::After,  TEXT("S01"), TEXT("来源生效"), TEXT("每实例"), TEXT("FHKSourceRegistry::TryRegisterSource"), TEXT("M2"), TEXT("Common")));
		List.Add(MakeEntry(M::S02, F::S, C::After,  TEXT("S02"), TEXT("来源失效"), TEXT("每实例"), TEXT("FHKSourceRegistry::TryDeactivateSource"), TEXT("M2"), TEXT("Common")));
		List.Add(MakeEntry(M::S03, F::S, C::After,  TEXT("S03"), TEXT("禁用或恢复"), TEXT("每实际变化"), TEXT("FHKSourceRegistry::TrySetDisableToken"), TEXT("M2"), TEXT("31D")));
		List.Add(MakeEntry(M::S04, F::S, C::After,  TEXT("S04"), TEXT("状态施加或更新"), TEXT("每状态"), TEXT("FHKSourceRegistry::TryUpsertStatus"), TEXT("M2"), TEXT("31B")));
		List.Add(MakeEntry(M::S05, F::S, C::After,  TEXT("S05"), TEXT("状态消失"), TEXT("每实际移除"), TEXT("FHKSourceRegistry::TryRemoveStatus"), TEXT("M2"), TEXT("31I")));
		List.Add(MakeEntry(M::S06, F::S, C::Before, TEXT("S06"), TEXT("主动技发动"), TEXT("每合法意图"), TEXT("FHKWindowScheduler::PrepareActiveSkill"), TEXT("M2"), TEXT("31C")));
		List.Add(MakeEntry(M::S07, F::S, C::After,  TEXT("S07"), TEXT("技能发动成立"), TEXT("每发动"), TEXT("FHKWindowScheduler::CommitSkillActivated"), TEXT("M2"), TEXT("Common")));
		List.Add(MakeEntry(M::S08, F::S, C::After,  TEXT("S08"), TEXT("技能结清"), TEXT("每发动"), TEXT("FHKWindowScheduler::CommitSkillSettled"), TEXT("M2"), TEXT("Common")));
		List.Add(MakeEntry(M::S09, F::S, C::After,  TEXT("S09"), TEXT("额度消耗或重置"), TEXT("每变化"), TEXT("FHKSourceRegistry::CommitQuotaChange"), TEXT("M2"), TEXT("31I")));
		List.Add(MakeEntry(M::S10, F::S, C::Record, TEXT("S10"), TEXT("等待选择"), TEXT("每请求"), TEXT("FHKCombatKernel::OpenDecisionRequest"), TEXT("M2"), TEXT("Common")));
		List.Add(MakeEntry(M::S11, F::S, C::Record, TEXT("S11"), TEXT("选择结束"), TEXT("每请求"), TEXT("FHKCombatKernel::SubmitDecision"), TEXT("M2"), TEXT("Common")));
		List.Add(MakeEntry(M::S12, F::S, C::After,  TEXT("S12"), TEXT("拼点暗付完成"), TEXT("每双方"), TEXT("HKInteractionFrames::CommitPindianSealed"), TEXT("M5"), TEXT("31C")));
		List.Add(MakeEntry(M::S13, F::S, C::After,  TEXT("S13"), TEXT("拼点结果"), TEXT("每次"), TEXT("HKInteractionFrames::CommitPindianResult"), TEXT("M5"), TEXT("31C")));
		List.Add(MakeEntry(M::S14, F::S, C::After,  TEXT("S14"), TEXT("猜花色确定"), TEXT("每次"), TEXT("HKInteractionFrames::CommitGongxinGuess"), TEXT("M5"), TEXT("32E")));
		List.Add(MakeEntry(M::S15, F::S, C::After,  TEXT("S15"), TEXT("攻心揭示"), TEXT("每次"), TEXT("HKInteractionFrames::CommitGongxinReveal"), TEXT("M5"), TEXT("32E")));
		List.Add(MakeEntry(M::S16, F::S, C::Before, TEXT("S16"), TEXT("分配选择"), TEXT("每次"), TEXT("HKInteractionFrames::AskSheshenAssign"), TEXT("M5"), TEXT("32E")));
		List.Add(MakeEntry(M::S17, F::S, C::After,  TEXT("S17"), TEXT("分配完成"), TEXT("每批"), TEXT("HKInteractionFrames::CommitSheshenAssign"), TEXT("M5"), TEXT("32E")));

		// P 族：概率与统计 (4)
		List.Add(MakeEntry(M::P01, F::P, C::Query,  TEXT("P01"), TEXT("概率资格"), TEXT("每候选"), TEXT("FHeroKillProbPipeline::QueryEligibility"), TEXT("M5"), TEXT("Common")));
		List.Add(MakeEntry(M::P02, F::P, C::Record, TEXT("P02"), TEXT("跳过判定"), TEXT("每机会"), TEXT("FHeroKillProbPipeline::RecordSkipped"), TEXT("M5"), TEXT("Common")));
		List.Add(MakeEntry(M::P03, F::P, C::Record, TEXT("P03"), TEXT("概率已判"), TEXT("每有效单位"), TEXT("FHeroKillProbPipeline::TryEvaluate"), TEXT("M5"), TEXT("Common")));
		List.Add(MakeEntry(M::P04, F::P, C::Record, TEXT("P04"), TEXT("效果完成入账"), TEXT("每单位"), TEXT("FHeroKillFunnel::Record"), TEXT("M5"), TEXT("Common")));

		// Q 族：调度控制 (5)
		List.Add(MakeEntry(M::Q01, F::Q, C::Record, TEXT("Q01"), TEXT("根操作开启"), TEXT("每合法根"), TEXT("FHKCombatKernel::SubmitAction"), TEXT("M2"), TEXT("Common")));
		List.Add(MakeEntry(M::Q02, F::Q, C::Record, TEXT("Q02"), TEXT("子事件入栈"), TEXT("每子"), TEXT("FHKCombatKernel::TryPushFrame"), TEXT("M2"), TEXT("Common")));
		List.Add(MakeEntry(M::Q03, F::Q, C::Record, TEXT("Q03"), TEXT("子事件退出"), TEXT("每子"), TEXT("FHKCombatKernel::Advance"), TEXT("M2"), TEXT("Common")));
		List.Add(MakeEntry(M::Q04, F::Q, C::Record, TEXT("Q04"), TEXT("根操作完成"), TEXT("每根"), TEXT("FHKCombatKernel::Advance"), TEXT("M2"), TEXT("Common")));
		List.Add(MakeEntry(M::Q05, F::Q, C::Record, TEXT("Q05"), TEXT("异常暂停"), TEXT("每故障"), TEXT("FHKCombatKernel::SealFault"), TEXT("M2"), TEXT("Common")));

		return List;
	}
}

const TArray<FHKAtomicMomentDescriptor>& FHKAtomicCatalog::GetAllEntries()
{
	static const TArray<FHKAtomicMomentDescriptor> Catalog = HKAtomicCatalogInternal::BuildCatalog();
	return Catalog;
}

const FHKAtomicMomentDescriptor* FHKAtomicCatalog::FindByMoment(EHKAtomicMoment Moment)
{
	if (!IsBusinessMoment(Moment))
	{
		return nullptr;
	}
	const TArray<FHKAtomicMomentDescriptor>& Entries = GetAllEntries();
	for (const FHKAtomicMomentDescriptor& Entry : Entries)
	{
		if (Entry.Moment == Moment)
		{
			return &Entry;
		}
	}
	return nullptr;
}

const FHKAtomicMomentDescriptor* FHKAtomicCatalog::FindByCode(const FString& Code)
{
	const TArray<FHKAtomicMomentDescriptor>& Entries = GetAllEntries();
	for (const FHKAtomicMomentDescriptor& Entry : Entries)
	{
		if (Entry.Code == Code)
		{
			return &Entry;
		}
	}
	return nullptr;
}

bool FHKAtomicCatalog::IsBusinessMoment(EHKAtomicMoment Moment)
{
	const uint16 Raw = static_cast<uint16>(Moment);
	return Raw >= static_cast<uint16>(EHKAtomicMoment::G01)
		&& Raw <= static_cast<uint16>(EHKAtomicMoment::Q05);
}

bool FHKAtomicCatalog::ValidateCatalogEntries(
	const TArray<FHKAtomicMomentDescriptor>& Entries,
	TArray<FString>& OutErrors)
{
	OutErrors.Reset();
	TMap<FString, FString> SeenCodeToUnit;
	TSet<EHKAtomicMoment> SeenMoments;

	for (int32 Idx = 0; Idx < Entries.Num(); ++Idx)
	{
		const FHKAtomicMomentDescriptor& Entry = Entries[Idx];
		if (!IsBusinessMoment(Entry.Moment))
		{
			OutErrors.Add(FString::Printf(TEXT("目录项[%d] 含有非法或非业务枚举值 %u"), Idx, static_cast<uint32>(Entry.Moment)));
		}
		if (Entry.Code.TrimStartAndEnd().IsEmpty())
		{
			OutErrors.Add(FString::Printf(TEXT("目录项[%d] 缺少编号"), Idx));
			continue;
		}
		if (Entry.Unit.TrimStartAndEnd().IsEmpty())
		{
			OutErrors.Add(FString::Printf(TEXT("目录项 %s 判定单位为空"), *Entry.Code));
		}
		if (Entry.WritePointOwner.TrimStartAndEnd().IsEmpty())
		{
			OutErrors.Add(FString::Printf(TEXT("目录项 %s 缺少唯一写点归属"), *Entry.Code));
		}
		if (const FString* ExistingUnit = SeenCodeToUnit.Find(Entry.Code))
		{
			OutErrors.Add(FString::Printf(
				TEXT("目录存在重复编号 %s（既有单位=%s，冲突单位=%s），禁止后写覆盖"),
				*Entry.Code,
				**ExistingUnit,
				*Entry.Unit));
		}
		else
		{
			SeenCodeToUnit.Add(Entry.Code, Entry.Unit);
		}
		if (SeenMoments.Contains(Entry.Moment))
		{
			OutErrors.Add(FString::Printf(TEXT("目录存在重复枚举项 %s"), *Entry.Code));
		}
		else
		{
			SeenMoments.Add(Entry.Moment);
		}
	}

	const TArray<FHKAtomicMomentDescriptor>& Reference = GetAllEntries();
	TMap<FString, const FHKAtomicMomentDescriptor*> RefByCode;
	for (const FHKAtomicMomentDescriptor& Expected : Reference)
	{
		RefByCode.Add(Expected.Code, &Expected);
	}

	for (int32 Idx = 0; Idx < Entries.Num(); ++Idx)
	{
		const FHKAtomicMomentDescriptor& Entry = Entries[Idx];
		if (const FHKAtomicMomentDescriptor* const* RefPtr = RefByCode.Find(Entry.Code))
		{
			const FHKAtomicMomentDescriptor& Ref = **RefPtr;
			if (Entry.Moment != Ref.Moment)
			{
				OutErrors.Add(FString::Printf(TEXT("目录项 %s 枚举值与冻结基准不符（禁止编号与枚举互换）"), *Entry.Code));
			}
			if (Entry.Family != Ref.Family)
			{
				OutErrors.Add(FString::Printf(TEXT("目录项 %s 所属族与冻结基准不符"), *Entry.Code));
			}
			if (Entry.Category != Ref.Category)
			{
				OutErrors.Add(FString::Printf(TEXT("目录项 %s 分类(前/后/查/记)与冻结基准不符"), *Entry.Code));
			}
			if (Entry.Unit != Ref.Unit)
			{
				OutErrors.Add(FString::Printf(TEXT("目录项 %s 判定单位与冻结基准不符（期望=%s，实际=%s）"), *Entry.Code, *Ref.Unit, *Entry.Unit));
			}
			if (Entry.WritePointOwner != Ref.WritePointOwner)
			{
				OutErrors.Add(FString::Printf(TEXT("目录项 %s 唯一写点归属与冻结基准不符"), *Entry.Code));
			}
		}
		else if (!Entry.Code.TrimStartAndEnd().IsEmpty())
		{
			OutErrors.Add(FString::Printf(TEXT("目录项[%d] 含有未在 164 项基准注册的编号 %s"), Idx, *Entry.Code));
		}
	}

	for (const FHKAtomicMomentDescriptor& Expected : Reference)
	{
		if (!SeenCodeToUnit.Contains(Expected.Code))
		{
			OutErrors.Add(FString::Printf(TEXT("目录缺失必需原子时刻编号 %s"), *Expected.Code));
		}
	}

	if (Entries.Num() != ExpectedCatalogCount && OutErrors.IsEmpty())
	{
		OutErrors.Add(FString::Printf(TEXT("目录总数异常：期望 %d，实际 %d"), ExpectedCatalogCount, Entries.Num()));
	}
	return OutErrors.IsEmpty();
}

bool FHKAtomicCatalog::ValidateMomentReferences(
	const TArray<FString>& Codes,
	TArray<FString>& OutErrors)
{
	OutErrors.Reset();
	for (int32 Idx = 0; Idx < Codes.Num(); ++Idx)
	{
		if (FindByCode(Codes[Idx]) == nullptr)
		{
			OutErrors.Add(FString::Printf(TEXT("悬空原子时刻引用[%d]：%s"), Idx, *Codes[Idx]));
		}
	}
	return OutErrors.IsEmpty();
}

bool FHKAtomicCatalog::TryParseBusinessTiming(
	const FString& TimingText,
	EHKAtomicMoment& OutMoment,
	bool& bOutIsEmptyActive,
	FString& OutError)
{
	OutMoment = EHKAtomicMoment::None;
	bOutIsEmptyActive = false;
	OutError.Reset();

	const FString Trimmed = TimingText.TrimStartAndEnd();
	if (Trimmed.IsEmpty() || Trimmed == TEXT("ActivePlayPhase"))
	{
		bOutIsEmptyActive = true;
		return true;
	}
	if (FHeroKillSkillCapabilityQuery::IsReservedTestTiming(Trimmed))
	{
		OutError = FString::Printf(TEXT("业务时机解析拒绝测试保留时机 %s"), *Trimmed);
		return false;
	}
	if (const FHKAtomicMomentDescriptor* Direct = FindByCode(Trimmed))
	{
		OutMoment = Direct->Moment;
		return true;
	}

	// 旧演示与既有测试字符串时机集中兼容映射。
	static const TMap<FString, EHKAtomicMoment> LegacyMap = {
		{ TEXT("OnPhaseStart"),         EHKAtomicMoment::T04 },
		{ TEXT("OnPhaseEnd"),           EHKAtomicMoment::T06 },
		{ TEXT("OnTurnStart"),          EHKAtomicMoment::T02 },
		{ TEXT("OnTurnEnd"),            EHKAtomicMoment::T09 },
		{ TEXT("OnDraw"),               EHKAtomicMoment::D05 },
		{ TEXT("OnCardsMoved"),         EHKAtomicMoment::M02 },
		{ TEXT("OnHandEmpty"),          EHKAtomicMoment::M07 },
		{ TEXT("OnDiscard"),            EHKAtomicMoment::M08 },
		{ TEXT("OnCardUsed"),           EHKAtomicMoment::C03 },
		{ TEXT("OnStrikeHit"),          EHKAtomicMoment::A15 },
		{ TEXT("BeforeAttackHitDamage"),EHKAtomicMoment::A16 },
		{ TEXT("BeforeStrikeDamage"),   EHKAtomicMoment::H02 },
		{ TEXT("BeforeDamage"),         EHKAtomicMoment::H02 },
		{ TEXT("AfterStrikeDefended"),  EHKAtomicMoment::A14 },
		{ TEXT("OnStrikeDefended"),     EHKAtomicMoment::A14 },
		{ TEXT("OnStrikeDodged"),       EHKAtomicMoment::A14 },
		{ TEXT("OnDamageDealt"),        EHKAtomicMoment::H08 },
		{ TEXT("AfterDealDamage"),      EHKAtomicMoment::H08 },
		{ TEXT("AfterTakeDamage"),      EHKAtomicMoment::H09 },
		{ TEXT("OnDamageTaken"),        EHKAtomicMoment::H09 },
		{ TEXT("OnAfterDamage"),        EHKAtomicMoment::H09 },
		{ TEXT("AfterDamage"),          EHKAtomicMoment::H09 },
		{ TEXT("OnDamageFinished"),     EHKAtomicMoment::H17 },
		{ TEXT("BeforeRecover"),        EHKAtomicMoment::H14 },
		{ TEXT("OnRecover"),            EHKAtomicMoment::H15 },
		{ TEXT("OnAfterRecover"),       EHKAtomicMoment::H15 },
		{ TEXT("AfterRecover"),         EHKAtomicMoment::H15 },
		{ TEXT("OnDying"),              EHKAtomicMoment::L01 },
		{ TEXT("OnDeath"),              EHKAtomicMoment::L09 },
		{ TEXT("OnJudgmentFinal"),      EHKAtomicMoment::J07 },
		{ TEXT("OnSkillActivated"),     EHKAtomicMoment::S07 }
	};
	if (const EHKAtomicMoment* Found = LegacyMap.Find(Trimmed))
	{
		OutMoment = *Found;
		return true;
	}

	OutError = FString::Printf(TEXT("未知或非法的可执行时机名称 %s"), *Trimmed);
	return false;
}
