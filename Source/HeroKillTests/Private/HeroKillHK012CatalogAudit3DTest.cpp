// 版权与工程归属：HeroKill
// 职责：HK-CORE-012 3D 专项（E 项：164 项原子时刻真实归属全表独立期望守门、012-R3-N5 多分支集合核查、篡改负例与 C06 未完成边界登记）。
// 依赖：AutomationTest、Kernel/HKAtomicCatalog.h。
// 生命周期边界：纯只读静态目录校验，零 UObject、零 I/O。

#include "CoreMinimal.h"
#include "Kernel/HKAtomicCatalog.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace HK012CatalogAudit3DTests
{
	static constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	/** 独立审定的目录归属期望行：代表符号必须唯一、含完整 F 类名前缀，且属于 BranchesCsv 分支集合。 */
	struct FExpectedOwnerRow
	{
		const TCHAR* Code;
		const TCHAR* RepresentativeOwner;
		const TCHAR* BranchesCsv;
		bool bFixtureOnly = false;
	};

	static const FExpectedOwnerRow ExpectedCatalogOwners[] = {
		// G 族：开局与局轮 (8)
		{ TEXT("G01"), TEXT("FHKBattleFlowKernel::TryStart"), TEXT("FHKBattleFlowKernel::TryStart,FHKBattleFlowKernel::PrepareOpeningStateAndFacts") },
		{ TEXT("G02"), TEXT("FHKBattleFlowKernel::PrepareOpeningStateAndFacts"), TEXT("FHKBattleFlowKernel::PrepareOpeningStateAndFacts") },
		{ TEXT("G03"), TEXT("FHKCardMoveWritePoint::CommitOpeningDeal"), TEXT("FHKCardMoveWritePoint::CommitOpeningDeal") },
		{ TEXT("G04"), TEXT("FHKBattleFlowKernel::PrepareOpeningStateAndFacts"), TEXT("FHKBattleFlowKernel::PrepareOpeningStateAndFacts") },
		{ TEXT("G05"), TEXT("FHKBattleFlowKernel::PumpTurnLifecycle"), TEXT("FHKBattleFlowKernel::PrepareOpeningStateAndFacts,FHKBattleFlowKernel::PumpTurnLifecycle") },
		{ TEXT("G06"), TEXT("FHKBattleFlowKernel::RotateToNextAliveTurnOwner"), TEXT("FHKBattleFlowKernel::RotateToNextAliveTurnOwner") },
		{ TEXT("G07"), TEXT("FHKBattleFlowKernel::CheckAndTriggerImmediateTerminal"), TEXT("FHKBattleFlowKernel::CheckAndTriggerImmediateTerminal,FHKBattleFlowKernel::PumpTurnLifecycle") },
		{ TEXT("G08"), TEXT("FHKBattleFlowKernel::CheckAndTriggerImmediateTerminal"), TEXT("FHKBattleFlowKernel::CheckAndTriggerImmediateTerminal,FHKBattleFlowKernel::PumpTurnLifecycle") },

		// T 族：回合与六阶段 (14)
		{ TEXT("T01"), TEXT("FHKBattleFlowKernel::PumpTurnLifecycle"), TEXT("FHKBattleFlowKernel::PumpTurnLifecycle,FHKBattleFlowKernel::RotateToNextAliveTurnOwner") },
		{ TEXT("T02"), TEXT("FHKBattleFlowKernel::PumpTurnLifecycle"), TEXT("FHKBattleFlowKernel::PumpTurnLifecycle") },
		{ TEXT("T03"), TEXT("FHKBattleFlowKernel::PumpTurnLifecycle"), TEXT("FHKBattleFlowKernel::PumpTurnLifecycle") },
		{ TEXT("T04"), TEXT("FHKBattleFlowKernel::PumpTurnLifecycle"), TEXT("FHKBattleFlowKernel::PumpTurnLifecycle") },
		{ TEXT("T05"), TEXT("FHKBattleFlowKernel::BeginPhaseExit"), TEXT("FHKBattleFlowKernel::BeginPhaseExit") },
		{ TEXT("T06"), TEXT("FHKBattleFlowKernel::PumpTurnLifecycle"), TEXT("FHKBattleFlowKernel::PumpTurnLifecycle") },
		{ TEXT("T07"), TEXT("FHKBattleFlowKernel::PumpTurnLifecycle"), TEXT("FHKBattleFlowKernel::PumpTurnLifecycle") },
		{ TEXT("T08"), TEXT("FHKBattleFlowKernel::PumpTurnLifecycle"), TEXT("FHKBattleFlowKernel::PumpTurnLifecycle") },
		{ TEXT("T09"), TEXT("FHKBattleFlowKernel::PumpTurnLifecycle"), TEXT("FHKBattleFlowKernel::PumpTurnLifecycle") },
		{ TEXT("T10"), TEXT("FHKBattleFlowKernel::PumpTurnLifecycle"), TEXT("FHKBattleFlowKernel::PumpTurnLifecycle") },
		{ TEXT("T11"), TEXT("FHKBattleFlowKernel::FinishInterruptedTurnIfIdle"), TEXT("FHKBattleFlowKernel::FinishInterruptedTurnIfIdle") },
		{ TEXT("T12"), TEXT("FHKBattleFlowKernel::GetHandLimit"), TEXT("FHKBattleFlowKernel::GetHandLimit") },
		{ TEXT("T13"), TEXT("FHKBattleFlowKernel::PumpTurnLifecycle"), TEXT("FHKBattleFlowKernel::PumpTurnLifecycle") },
		{ TEXT("T14"), TEXT("FHKCardMoveWritePoint::CommitMoveBatch"), TEXT("FHKCardMoveWritePoint::CommitMoveBatch") },

		// D 族：摸牌与回收 (8)
		{ TEXT("D01"), TEXT("FHKBattleFlowKernel::PumpTurnLifecycle"), TEXT("FHKBattleFlowKernel::PumpTurnLifecycle") },
		{ TEXT("D02"), TEXT("FHKBattleFlowKernel::PumpTurnLifecycle"), TEXT("FHKBattleFlowKernel::PumpTurnLifecycle") },
		{ TEXT("D03"), TEXT("FHKBattleFlowKernel::PumpTurnLifecycle"), TEXT("FHKBattleFlowKernel::PumpTurnLifecycle") },
		{ TEXT("D04"), TEXT("FHKBattleFlowKernel::BeginSuspendableDraw"), TEXT("FHKBattleFlowKernel::BeginSuspendableDraw") },
		{ TEXT("D05"), TEXT("FHKCardMoveWritePoint::CommitDraw"), TEXT("FHKCardMoveWritePoint::CommitDraw") },
		{ TEXT("D06"), TEXT("FHKCardMoveWritePoint::CommitDraw"), TEXT("FHKCardMoveWritePoint::CommitDraw") },
		{ TEXT("D07"), TEXT("FHKCardMoveWritePoint::CommitDraw"), TEXT("FHKCardMoveWritePoint::CommitDraw,FHKCardMoveWritePoint::CommitMoveBatch") },
		{ TEXT("D08"), TEXT("FHKCardMoveWritePoint::CommitDraw"), TEXT("FHKCardMoveWritePoint::CommitDraw") },

		// M 族：移牌与归属 (19)
		{ TEXT("M01"), TEXT("FHKPrecheckService::ValidateMoveBatch"), TEXT("FHKPrecheckService::ValidateMoveBatch") },
		{ TEXT("M02"), TEXT("FHKCardMoveWritePoint::CommitMoveBatch"), TEXT("FHKCardMoveWritePoint::CommitMoveBatch") },
		{ TEXT("M03"), TEXT("FHKCardMoveWritePoint::CommitMoveBatch"), TEXT("FHKCardMoveWritePoint::CommitMoveBatch,FHKCardMoveWritePoint::CommitDraw") },
		{ TEXT("M04"), TEXT("FHKCardMoveWritePoint::CommitMoveBatch"), TEXT("FHKCardMoveWritePoint::CommitMoveBatch,FHKCardMoveWritePoint::CommitDraw") },
		{ TEXT("M05"), TEXT("FHKCardMoveWritePoint::CommitMoveBatch"), TEXT("FHKCardMoveWritePoint::CommitMoveBatch") },
		{ TEXT("M06"), TEXT("FHKCardMoveWritePoint::CommitMoveBatch"), TEXT("FHKCardMoveWritePoint::CommitMoveBatch,FHKCardMoveWritePoint::CommitDraw") },
		{ TEXT("M07"), TEXT("FHKCardMoveWritePoint::CommitMoveBatch"), TEXT("FHKCardMoveWritePoint::CommitMoveBatch") },
		{ TEXT("M08"), TEXT("FHKCardMoveWritePoint::CommitMoveBatch"), TEXT("FHKCardMoveWritePoint::CommitMoveBatch") },
		{ TEXT("M09"), TEXT("FHKCardMoveWritePoint::CommitMoveBatch"), TEXT("FHKCardMoveWritePoint::CommitMoveBatch") },
		{ TEXT("M10"), TEXT("FHKCardMoveWritePoint::CommitMoveBatch"), TEXT("FHKCardMoveWritePoint::CommitMoveBatch") },
		{ TEXT("M11"), TEXT("FHKCardMoveWritePoint::CommitMoveBatch"), TEXT("FHKCardMoveWritePoint::CommitMoveBatch,FHKCardMoveWritePoint::CommitDraw") },
		{ TEXT("M12"), TEXT("FHKCardMoveWritePoint::CommitMoveBatch"), TEXT("FHKCardMoveWritePoint::CommitMoveBatch,FHKCardMoveWritePoint::CommitDraw") },
		{ TEXT("M13"), TEXT("FHKCardMoveWritePoint::CommitMoveBatch"), TEXT("FHKCardMoveWritePoint::CommitMoveBatch") },
		{ TEXT("M14"), TEXT("FHKCardMoveWritePoint::CommitMoveBatch"), TEXT("FHKCardMoveWritePoint::CommitMoveBatch") },
		{ TEXT("M15"), TEXT("FHKCardMoveWritePoint::CommitMoveBatch"), TEXT("FHKCardMoveWritePoint::CommitMoveBatch") },
		{ TEXT("M16"), TEXT("FHKCardMoveWritePoint::CommitMoveBatch"), TEXT("FHKCardMoveWritePoint::CommitMoveBatch") },
		{ TEXT("M17"), TEXT("FHKCardMoveWritePoint::CommitMoveBatch"), TEXT("FHKCardMoveWritePoint::CommitMoveBatch") },
		{ TEXT("M18"), TEXT("FHKCardMoveWritePoint::CommitMoveBatch"), TEXT("FHKCardMoveWritePoint::CommitMoveBatch,FHKCardMoveWritePoint::CommitDraw") },
		{ TEXT("M19"), TEXT("FHKCardMoveWritePoint::CommitMoveBatch"), TEXT("FHKCardMoveWritePoint::CommitMoveBatch") },

		// C 族：出牌与响应 (15)
		// C06 说明：CommitMoveBatch 已实现 C06 投影分支，但统一核现有两处 ProvideCard（拼点/攻心）均缺 LogicalCard 与独立受益席，
		// 当前仍列为“未完成”，严禁虚构提供动作或靠改字符串核销。
		{ TEXT("C01"), TEXT("FHKBattleFlowKernel::PreviewStrikeEligibility"), TEXT("FHKBattleFlowKernel::PreviewStrikeEligibility") },
		{ TEXT("C02"), TEXT("FHKBattleFlowKernel::PublishActionPreflight"), TEXT("FHKBattleFlowKernel::PublishActionPreflight") },
		{ TEXT("C03"), TEXT("FHKCardMoveWritePoint::CommitMoveBatch"), TEXT("FHKCardMoveWritePoint::CommitMoveBatch") },
		{ TEXT("C04"), TEXT("FHKBattleFlowKernel::OpenResponseRequest"), TEXT("FHKBattleFlowKernel::OpenResponseRequest") },
		{ TEXT("C05"), TEXT("FHKCardMoveWritePoint::CommitMoveBatch"), TEXT("FHKCardMoveWritePoint::CommitMoveBatch") },
		{ TEXT("C06"), TEXT("FHKCardMoveWritePoint::CommitMoveBatch"), TEXT("FHKCardMoveWritePoint::CommitMoveBatch") },
		{ TEXT("C07"), TEXT("FHKCardMoveWritePoint::CommitMoveBatch"), TEXT("FHKCardMoveWritePoint::CommitMoveBatch") },
		{ TEXT("C08"), TEXT("FHKCardMoveWritePoint::CommitMoveBatch"), TEXT("FHKCardMoveWritePoint::CommitMoveBatch") },
		{ TEXT("C09"), TEXT("FHKCardMoveWritePoint::CommitMoveBatch"), TEXT("FHKCardMoveWritePoint::CommitMoveBatch") },
		{ TEXT("C10"), TEXT("FHKBattleFlowKernel::StepStrikeFrame"), TEXT("FHKBattleFlowKernel::StepStrikeFrame,FHKBattleFlowKernel::StepTrickFrame") },
		{ TEXT("C11"), TEXT("FHKBattleFlowKernel::StepStrikeFrame"), TEXT("FHKBattleFlowKernel::StepStrikeFrame,FHKBattleFlowKernel::StepTrickFrame") },
		{ TEXT("C12"), TEXT("FHKBattleFlowKernel::StepStrikeFrame"), TEXT("FHKBattleFlowKernel::StepStrikeFrame,FHKBattleFlowKernel::StepTrickFrame") },
		{ TEXT("C13"), TEXT("FHKBattleFlowKernel::StepStrikeFrame"), TEXT("FHKBattleFlowKernel::StepStrikeFrame,FHKBattleFlowKernel::StepTrickFrame") },
		{ TEXT("C14"), TEXT("FHKBattleFlowKernel::SubmitDecision"), TEXT("FHKBattleFlowKernel::SubmitDecision") },
		{ TEXT("C15"), TEXT("FHKBattleFlowKernel::QueryEffectiveSuit"), TEXT("FHKBattleFlowKernel::QueryEffectiveSuit") },

		// A 族：指定与攻防 (19)
		{ TEXT("A01"), TEXT("FHKPrecheckService::QueryAttackRangeAndStrikeQuota"), TEXT("FHKPrecheckService::QueryAttackRangeAndStrikeQuota") },
		{ TEXT("A02"), TEXT("FHKBattleFlowKernel::StepStrikeFrame"), TEXT("FHKBattleFlowKernel::StepStrikeFrame") },
		{ TEXT("A03"), TEXT("FHKBattleFlowKernel::StepStrikeFrame"), TEXT("FHKBattleFlowKernel::StepStrikeFrame") },
		{ TEXT("A04"), TEXT("FHKBattleFlowKernel::StepStrikeFrame"), TEXT("FHKBattleFlowKernel::StepStrikeFrame") },
		{ TEXT("A05"), TEXT("FHKBattleFlowKernel::StepStrikeFrame"), TEXT("FHKBattleFlowKernel::StepStrikeFrame") },
		{ TEXT("A06"), TEXT("FHKBattleFlowKernel::StepStrikeFrame"), TEXT("FHKBattleFlowKernel::StepStrikeFrame") },
		{ TEXT("A07"), TEXT("FHKBattleFlowKernel::StepStrikeFrame"), TEXT("FHKBattleFlowKernel::StepStrikeFrame") },
		{ TEXT("A08"), TEXT("FHKBattleFlowKernel::StepStrikeFrame"), TEXT("FHKBattleFlowKernel::StepStrikeFrame") },
		{ TEXT("A09"), TEXT("FHKBattleFlowKernel::StepStrikeFrame"), TEXT("FHKBattleFlowKernel::StepStrikeFrame") },
		{ TEXT("A10"), TEXT("FHKBattleFlowKernel::StepStrikeFrame"), TEXT("FHKBattleFlowKernel::StepStrikeFrame") },
		{ TEXT("A11"), TEXT("FHKBattleFlowKernel::StepStrikeFrame"), TEXT("FHKBattleFlowKernel::StepStrikeFrame") },
		{ TEXT("A12"), TEXT("FHKBattleFlowKernel::StepStrikeFrame"), TEXT("FHKBattleFlowKernel::StepStrikeFrame") },
		{ TEXT("A13"), TEXT("FHKBattleFlowKernel::StepStrikeFrame"), TEXT("FHKBattleFlowKernel::StepStrikeFrame") },
		{ TEXT("A14"), TEXT("FHKBattleFlowKernel::StepStrikeFrame"), TEXT("FHKBattleFlowKernel::StepStrikeFrame") },
		{ TEXT("A15"), TEXT("FHKBattleFlowKernel::StepStrikeFrame"), TEXT("FHKBattleFlowKernel::StepStrikeFrame") },
		{ TEXT("A16"), TEXT("FHKBattleFlowKernel::StepStrikeFrame"), TEXT("FHKBattleFlowKernel::StepStrikeFrame") },
		{ TEXT("A17"), TEXT("FHKBattleFlowKernel::StepStrikeFrame"), TEXT("FHKBattleFlowKernel::StepStrikeFrame") },
		{ TEXT("A18"), TEXT("FHKBattleFlowKernel::StepStrikeFrame"), TEXT("FHKBattleFlowKernel::StepStrikeFrame") },
		{ TEXT("A19"), TEXT("FHKBattleFlowKernel::BeginStrikeInternal"), TEXT("FHKBattleFlowKernel::BeginStrikeInternal") },

		// H 族：伤害与体力 (17)
		{ TEXT("H01"), TEXT("FHKBattleFlowKernel::StepDamageFrame"), TEXT("FHKBattleFlowKernel::StepDamageFrame") },
		{ TEXT("H02"), TEXT("FHKBattleFlowKernel::StepDamageFrame"), TEXT("FHKBattleFlowKernel::StepDamageFrame") },
		{ TEXT("H03"), TEXT("FHKBattleFlowKernel::StepDamageFrame"), TEXT("FHKBattleFlowKernel::StepDamageFrame") },
		{ TEXT("H04"), TEXT("FHKBattleFlowKernel::HandleDamageDecision"), TEXT("FHKBattleFlowKernel::HandleDamageDecision") },
		{ TEXT("H05"), TEXT("FHKBattleFlowKernel::StepDamageFrame"), TEXT("FHKBattleFlowKernel::StepDamageFrame") },
		{ TEXT("H06"), TEXT("FHKBattleFlowKernel::StepDamageFrame"), TEXT("FHKBattleFlowKernel::StepDamageFrame") },
		{ TEXT("H07"), TEXT("FHKBattleFlowKernel::StepDamageFrame"), TEXT("FHKBattleFlowKernel::StepDamageFrame") },
		{ TEXT("H08"), TEXT("FHKBattleFlowKernel::StepDamageFrame"), TEXT("FHKBattleFlowKernel::StepDamageFrame") },
		{ TEXT("H09"), TEXT("FHKBattleFlowKernel::StepDamageFrame"), TEXT("FHKBattleFlowKernel::StepDamageFrame") },
		{ TEXT("H10"), TEXT("FHKBattleFlowKernel::StepDamageFrame"), TEXT("FHKBattleFlowKernel::StepDamageFrame") },
		{ TEXT("H11"), TEXT("FHKBattleFlowKernel::LoseHpInternal"), TEXT("FHKBattleFlowKernel::LoseHpInternal") },
		{ TEXT("H12"), TEXT("FHKBattleFlowKernel::TryPayHp"), TEXT("FHKBattleFlowKernel::TryPayHp") },
		{ TEXT("H13"), TEXT("FHKBattleFlowKernel::StepDamageFrame"), TEXT("FHKBattleFlowKernel::StepDamageFrame,FHKBattleFlowKernel::LoseHpInternal") },
		{ TEXT("H14"), TEXT("FHKBattleFlowKernel::ExecuteRecoverHpInCurrentRoot"), TEXT("FHKBattleFlowKernel::ExecuteRecoverHpInCurrentRoot") },
		{ TEXT("H15"), TEXT("FHKBattleFlowKernel::CommitRecovery"), TEXT("FHKBattleFlowKernel::CommitRecovery") },
		{ TEXT("H16"), TEXT("FHKBattleFlowKernel::TestOnly_ChangeMaxHp"), TEXT("FHKBattleFlowKernel::TestOnly_ChangeMaxHp"), true },
		{ TEXT("H17"), TEXT("FHKBattleFlowKernel::StepDamageFrame"), TEXT("FHKBattleFlowKernel::StepDamageFrame") },

		// L 族：濒死死亡与复活 (12)
		{ TEXT("L01"), TEXT("FHKBattleFlowKernel::StepDyingFrame"), TEXT("FHKBattleFlowKernel::StepDyingFrame") },
		{ TEXT("L02"), TEXT("FHKBattleFlowKernel::StepDyingFrame"), TEXT("FHKBattleFlowKernel::StepDyingFrame") },
		{ TEXT("L03"), TEXT("FHKBattleFlowKernel::StepDyingFrame"), TEXT("FHKBattleFlowKernel::StepDyingFrame") },
		{ TEXT("L04"), TEXT("FHKBattleFlowKernel::StepDyingFrame"), TEXT("FHKBattleFlowKernel::StepDyingFrame") },
		{ TEXT("L05"), TEXT("FHKBattleFlowKernel::StepDyingFrame"), TEXT("FHKBattleFlowKernel::StepDyingFrame") },
		{ TEXT("L06"), TEXT("FHKBattleFlowKernel::StepDyingFrame"), TEXT("FHKBattleFlowKernel::StepDyingFrame") },
		{ TEXT("L07"), TEXT("FHKBattleFlowKernel::StepDyingFrame"), TEXT("FHKBattleFlowKernel::StepDyingFrame") },
		{ TEXT("L08"), TEXT("FHKBattleFlowKernel::StepDyingFrame"), TEXT("FHKBattleFlowKernel::StepDyingFrame") },
		{ TEXT("L09"), TEXT("FHKBattleFlowKernel::StepDeathFrame"), TEXT("FHKBattleFlowKernel::StepDeathFrame") },
		{ TEXT("L10"), TEXT("FHKBattleFlowKernel::StepDeathFrame"), TEXT("FHKBattleFlowKernel::StepDeathFrame") },
		{ TEXT("L11"), TEXT("FHKBattleFlowKernel::StepDeathFrame"), TEXT("FHKBattleFlowKernel::StepDeathFrame") },
		{ TEXT("L12"), TEXT("FHKBattleFlowKernel::TestOnly_SetSeatAliveTransition"), TEXT("FHKBattleFlowKernel::TestOnly_SetSeatAliveTransition"), true },

		// J 族：判定及延时 (11)
		{ TEXT("J01"), TEXT("FHKBattleFlowKernel::StepJudgmentFrame"), TEXT("FHKBattleFlowKernel::StepJudgmentFrame") },
		{ TEXT("J02"), TEXT("FHKBattleFlowKernel::StepJudgmentFrame"), TEXT("FHKBattleFlowKernel::StepJudgmentFrame") },
		{ TEXT("J03"), TEXT("FHKBattleFlowKernel::StepJudgmentFrame"), TEXT("FHKBattleFlowKernel::StepJudgmentFrame") },
		{ TEXT("J04"), TEXT("FHKBattleFlowKernel::StepJudgmentFrame"), TEXT("FHKBattleFlowKernel::StepJudgmentFrame") },
		{ TEXT("J05"), TEXT("FHKBattleFlowKernel::StepJudgmentFrame"), TEXT("FHKBattleFlowKernel::StepJudgmentFrame") },
		{ TEXT("J06"), TEXT("FHKBattleFlowKernel::StepJudgmentFrame"), TEXT("FHKBattleFlowKernel::StepJudgmentFrame") },
		{ TEXT("J07"), TEXT("FHKBattleFlowKernel::StepJudgmentFrame"), TEXT("FHKBattleFlowKernel::StepJudgmentFrame") },
		{ TEXT("J08"), TEXT("FHKBattleFlowKernel::StepJudgmentFrame"), TEXT("FHKBattleFlowKernel::StepJudgmentFrame") },
		{ TEXT("J09"), TEXT("FHKBattleFlowKernel::PublishDelayedMoment"), TEXT("FHKBattleFlowKernel::PublishDelayedMoment,FHKBattleFlowKernel::StepDelayedSettleFrame") },
		{ TEXT("J10"), TEXT("FHKBattleFlowKernel::PublishDelayedMoment"), TEXT("FHKBattleFlowKernel::PublishDelayedMoment,FHKBattleFlowKernel::StepDelayedSettleFrame") },
		{ TEXT("J11"), TEXT("FHKBattleFlowKernel::StepDelayedSettleFrame"), TEXT("FHKBattleFlowKernel::StepDelayedSettleFrame") },

		// N 族：锦囊与反制 (15)
		{ TEXT("N01"), TEXT("FHKBattleFlowKernel::StepTrickFrame"), TEXT("FHKBattleFlowKernel::StepTrickFrame") },
		{ TEXT("N02"), TEXT("FHKBattleFlowKernel::StepNullifyFrame"), TEXT("FHKBattleFlowKernel::StepNullifyFrame") },
		{ TEXT("N03"), TEXT("FHKBattleFlowKernel::StepNullifyFrame"), TEXT("FHKBattleFlowKernel::StepNullifyFrame") },
		{ TEXT("N04"), TEXT("FHKBattleFlowKernel::StepNullifyFrame"), TEXT("FHKBattleFlowKernel::StepNullifyFrame") },
		{ TEXT("N05"), TEXT("FHKBattleFlowKernel::StepTrickFrame"), TEXT("FHKBattleFlowKernel::StepTrickFrame") },
		{ TEXT("N06"), TEXT("FHKBattleFlowKernel::StepTrickFrame"), TEXT("FHKBattleFlowKernel::StepTrickFrame") },
		{ TEXT("N07"), TEXT("FHKBattleFlowKernel::StepTrickFrame"), TEXT("FHKBattleFlowKernel::StepTrickFrame") },
		{ TEXT("N08"), TEXT("FHKBattleFlowKernel::StepTrickFrame"), TEXT("FHKBattleFlowKernel::StepTrickFrame") },
		{ TEXT("N09"), TEXT("FHKBattleFlowKernel::StepTrickFrame"), TEXT("FHKBattleFlowKernel::StepTrickFrame") },
		{ TEXT("N10"), TEXT("FHKBattleFlowKernel::StepTrickFrame"), TEXT("FHKBattleFlowKernel::StepTrickFrame") },
		{ TEXT("N11"), TEXT("FHKBattleFlowKernel::StepTrickFrame"), TEXT("FHKBattleFlowKernel::StepTrickFrame") },
		{ TEXT("N12"), TEXT("FHKBattleFlowKernel::StepTrickFrame"), TEXT("FHKBattleFlowKernel::StepTrickFrame") },
		{ TEXT("N13"), TEXT("FHKBattleFlowKernel::StepTrickFrame"), TEXT("FHKBattleFlowKernel::StepTrickFrame") },
		{ TEXT("N14"), TEXT("FHKBattleFlowKernel::StepTrickFrame"), TEXT("FHKBattleFlowKernel::StepTrickFrame") },
		{ TEXT("N15"), TEXT("FHKBattleFlowKernel::StepTrickFrame"), TEXT("FHKBattleFlowKernel::StepTrickFrame") },

		// S 族：技能、交互与状态 (17)
		{ TEXT("S01"), TEXT("FHKSourceRegistry::TryRegisterSource"), TEXT("FHKSourceRegistry::TryRegisterSource,FHKSourceRegistry::TryRegisterInternal") },
		{ TEXT("S02"), TEXT("FHKSourceRegistry::TryDeactivateSource"), TEXT("FHKSourceRegistry::TryDeactivateSource,FHKSourceRegistry::MarkOwnerDead,FHKSourceRegistry::TryRemoveContributor,FHKSourceRegistry::TryReplaceAnchorInternal") },
		{ TEXT("S03"), TEXT("FHKSourceRegistry::TryAddDisableToken"), TEXT("FHKSourceRegistry::TryAddDisableToken,FHKSourceRegistry::TryRemoveDisableToken") },
		{ TEXT("S04"), TEXT("FHKBattleFlowKernel::TryAddTurnStatus"), TEXT("FHKBattleFlowKernel::TryAddTurnStatus") },
		{ TEXT("S05"), TEXT("FHKBattleFlowKernel::PumpTurnLifecycle"), TEXT("FHKBattleFlowKernel::PumpTurnLifecycle") },
		{ TEXT("S06"), TEXT("FHKBattleFlowKernel::PublishActionPreflight"), TEXT("FHKBattleFlowKernel::PublishActionPreflight") },
		{ TEXT("S07"), TEXT("FHKBattleFlowKernel::PublishSkillMoment"), TEXT("FHKBattleFlowKernel::PublishSkillMoment") },
		{ TEXT("S08"), TEXT("FHKBattleFlowKernel::PublishSkillMoment"), TEXT("FHKBattleFlowKernel::PublishSkillMoment") },
		{ TEXT("S09"), TEXT("FHKBattleFlowKernel::TryConsumeSourceQuotaUnified"), TEXT("FHKBattleFlowKernel::TryConsumeSourceQuotaUnified,FHKSourceRegistry::TryConsumeQuotaWithPolicy,FHKSourceRegistry::ResetTurnQuotas,FHKBattleFlowKernel::PumpTurnLifecycle") },
		{ TEXT("S10"), TEXT("FHKBattleFlowKernel::OpenFlowRequest"), TEXT("FHKBattleFlowKernel::OpenFlowRequest") },
		{ TEXT("S11"), TEXT("FHKBattleFlowKernel::RecordRequestMoment"), TEXT("FHKBattleFlowKernel::RecordRequestMoment") },
		{ TEXT("S12"), TEXT("FHKBattleFlowKernel::StepSpecialInterFrame"), TEXT("FHKBattleFlowKernel::StepSpecialInterFrame") },
		{ TEXT("S13"), TEXT("FHKBattleFlowKernel::StepSpecialInterFrame"), TEXT("FHKBattleFlowKernel::StepSpecialInterFrame") },
		{ TEXT("S14"), TEXT("FHKBattleFlowKernel::StepSpecialInterFrame"), TEXT("FHKBattleFlowKernel::StepSpecialInterFrame") },
		{ TEXT("S15"), TEXT("FHKBattleFlowKernel::StepSpecialInterFrame"), TEXT("FHKBattleFlowKernel::StepSpecialInterFrame") },
		{ TEXT("S16"), TEXT("FHKBattleFlowKernel::StepSpecialInterFrame"), TEXT("FHKBattleFlowKernel::StepSpecialInterFrame") },
		{ TEXT("S17"), TEXT("FHKBattleFlowKernel::StepSpecialInterFrame"), TEXT("FHKBattleFlowKernel::StepSpecialInterFrame") },

		// P 族：概率与统计 (4)
		{ TEXT("P01"), TEXT("FHKProbabilityRuntime::CheckEligibility"), TEXT("FHKProbabilityRuntime::CheckEligibility") },
		{ TEXT("P02"), TEXT("FHKBattleFlowKernel::RecordLoadoutConfirmOutcome"), TEXT("FHKBattleFlowKernel::RecordLoadoutConfirmOutcome") },
		{ TEXT("P03"), TEXT("FHKProbabilityRuntime::EvaluateHookBatch"), TEXT("FHKProbabilityRuntime::EvaluateHookBatch") },
		{ TEXT("P04"), TEXT("FHKProbabilityRuntime::FinalizeDeferredEffect"), TEXT("FHKProbabilityRuntime::FinalizeDeferredEffect") },

		// Q 族：调度控制 (5)
		{ TEXT("Q01"), TEXT("FHKBattleFlowKernel::BeginFreshRootScope"), TEXT("FHKBattleFlowKernel::BeginFreshRootScope") },
		{ TEXT("Q02"), TEXT("FHKBattleFlowKernel::PushFrame"), TEXT("FHKBattleFlowKernel::PushFrame") },
		{ TEXT("Q03"), TEXT("FHKBattleFlowKernel::Advance"), TEXT("FHKBattleFlowKernel::Advance") },
		{ TEXT("Q04"), TEXT("FHKBattleFlowKernel::Advance"), TEXT("FHKBattleFlowKernel::Advance") },
		{ TEXT("Q05"), TEXT("FHKBattleFlowKernel::SealFault"), TEXT("FHKBattleFlowKernel::SealFault") },
	};

	static bool IsQualifiedWithLeadingF(const FString& Symbol)
	{
		int32 Sep = INDEX_NONE;
		if (!Symbol.FindChar(TEXT(':'), Sep) || !Symbol.Mid(Sep, 2).Equals(TEXT("::")) || Sep < 2)
		{
			return false;
		}
		const FString ClassName = Symbol.Left(Sep);
		const FString MethodName = Symbol.Mid(Sep + 2);
		return ClassName.StartsWith(TEXT("F")) && !MethodName.IsEmpty() && !MethodName.Contains(TEXT("::")) && !MethodName.Contains(TEXT(" "));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHeroKillHK012Catalog164AuditTest, "HeroKill.HK012.3D.Catalog164OwnersAndBranches", HK012CatalogAudit3DTests::Flags)
bool FHeroKillHK012Catalog164AuditTest::RunTest(const FString& Parameters)
{
	using namespace HK012CatalogAudit3DTests;
	const TArray<FHKAtomicMomentDescriptor>& All = FHKAtomicCatalog::GetAllEntries();
	const int32 ExpectedCount = static_cast<int32>(UE_ARRAY_COUNT(ExpectedCatalogOwners));
	TestEqual(TEXT("独立期望表精确 164 项"), ExpectedCount, 164);
	TestEqual(TEXT("目录实际精确 164 项"), All.Num(), 164);

	TMap<FString, const FExpectedOwnerRow*> ExpectedByCode;
	for (const FExpectedOwnerRow& Row : ExpectedCatalogOwners)
	{
		TestFalse(FString::Printf(TEXT("期望表编号唯一: %s"), Row.Code), ExpectedByCode.Contains(Row.Code));
		ExpectedByCode.Add(Row.Code, &Row);
		TArray<FString> Branches;
		FString(Row.BranchesCsv).ParseIntoArray(Branches, TEXT(","), true);
		TSet<FString> SeenBranches;
		for (const FString& Branch : Branches)
		{
			TestTrue(FString::Printf(TEXT("%s 分支符号必须含完整 F 前缀与限定名: %s"), Row.Code, *Branch), IsQualifiedWithLeadingF(Branch));
			TestFalse(FString::Printf(TEXT("%s 分支符号不得重复: %s"), Row.Code, *Branch), SeenBranches.Contains(Branch));
			SeenBranches.Add(Branch);
		}
		TestTrue(FString::Printf(TEXT("%s 代表符号必须属于分支集合"), Row.Code), Branches.Contains(Row.RepresentativeOwner));
		TestTrue(FString::Printf(TEXT("%s 期望代表符号必须含完整 F 前缀与限定名"), Row.Code), IsQualifiedWithLeadingF(Row.RepresentativeOwner));
	}

	TSet<FString> SeenCodes;
	TSet<EHKAtomicMoment> SeenMoments;
	int32 FixtureCount = 0;
	for (const FHKAtomicMomentDescriptor& Desc : All)
	{
		TestFalse(FString::Printf(TEXT("目录编号唯一: %s"), *Desc.Code), SeenCodes.Contains(Desc.Code));
		SeenCodes.Add(Desc.Code);
		TestFalse(FString::Printf(TEXT("目录枚举唯一: %s"), *Desc.Code), SeenMoments.Contains(Desc.Moment));
		SeenMoments.Add(Desc.Moment);
		TestTrue(FString::Printf(TEXT("%s 实际归属必须含完整 F 类名前缀与方法名: %s"), *Desc.Code, *Desc.WritePointOwner), IsQualifiedWithLeadingF(Desc.WritePointOwner));

		const FExpectedOwnerRow* const* ExpPtr = ExpectedByCode.Find(Desc.Code);
		if (!TestNotNull(FString::Printf(TEXT("目录编号 %s 存在独立期望"), *Desc.Code), ExpPtr))
		{
			continue;
		}
		const FExpectedOwnerRow& Exp = **ExpPtr;
		TestEqual(FString::Printf(TEXT("%s WritePointOwner 精确匹配独立审定代表"), *Desc.Code), Desc.WritePointOwner, FString(Exp.RepresentativeOwner));
		TestEqual(FString::Printf(TEXT("%s FixtureOnly 标注一致"), *Desc.Code), Desc.bFixtureOnly, Exp.bFixtureOnly);
		if (Desc.bFixtureOnly)
		{
			++FixtureCount;
		}
	}
	TestEqual(TEXT("仅 L12 与 H16 为 FixtureOnly"), FixtureCount, 2);

	// 负例守门：漏 F 前缀、改方法名、换成存在但无关的函数均必须被 ValidateCatalogEntries 检出
	{
		TArray<FHKAtomicMomentDescriptor> Mutated = All;
		TArray<FString> Errs;
		Mutated[2].WritePointOwner = TEXT("HKCardMoveWritePoint::CommitOpeningDeal");
		TestFalse(TEXT("漏 F 前缀必须检出"), FHKAtomicCatalog::ValidateCatalogEntries(Mutated, Errs));
		TestTrue(TEXT("漏 F 诊断非空"), Errs.Num() > 0);

		Mutated = All;
		Mutated[5].WritePointOwner = TEXT("FHKBattleFlowKernel::PumpTurnLifecycle");
		TestFalse(TEXT("错换成无关已定义函数必须检出"), FHKAtomicCatalog::ValidateCatalogEntries(Mutated, Errs));
		TestTrue(TEXT("错换诊断非空"), Errs.Num() > 0);

		Mutated = All;
		Mutated[62].WritePointOwner = TEXT("FHKBattleFlowKernel::RenamedMethod");
		TestFalse(TEXT("改名必须检出"), FHKAtomicCatalog::ValidateCatalogEntries(Mutated, Errs));
		TestTrue(TEXT("改名诊断非空"), Errs.Num() > 0);

		Mutated = All;
		Mutated.Pop();
		TestFalse(TEXT("缺失条目必须检出"), FHKAtomicCatalog::ValidateCatalogEntries(Mutated, Errs));

		Mutated = All;
		Mutated.Add(All[0]);
		TestFalse(TEXT("重复编号必须检出"), FHKAtomicCatalog::ValidateCatalogEntries(Mutated, Errs));
	}
	return true;
}

#endif
