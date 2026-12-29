// 版权与工程归属：HeroKill
// 职责：Step 19A R4/R5 白名单边界字符（逗号、引号、反斜杠）与嵌入 U+0000 零碰撞诊断编码测试（M6 已等价切流至 FHKBattleFlowKernel）。
// 依赖：AutomationTest、Kernel/HKBattleFlowKernel.h。
// 生命周期边界：纯内存无头回归，原名与有效断言全量保留。

#include "CoreMinimal.h"
#include "Kernel/HKBattleFlowKernel.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

// 与 M4 的真实响应、预算及诊断对照共用原例。
bool RunS19AWhitelistCases(FAutomationTestBase& Test, bool bEmbeddedZero);

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS19AR4WhitelistBoundaryTest,
	"HeroKill.S19A.R4.WhitelistBoundaryDiagnostics",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS19AR4WhitelistBoundaryTest::RunTest(const FString& Parameters)
{
	const FString A = FHKBattleFlowKernel::EncodeWhitelistForDiagnostic(TEXT("Resp"), { TEXT("A,B"), TEXT("C") });
	const FString B = FHKBattleFlowKernel::EncodeWhitelistForDiagnostic(TEXT("Resp"), { TEXT("A"), TEXT("B,C") });
	TestNotEqual(TEXT("含逗号白名单编码绝不碰撞"), A, B);
	const FString Q1 = FHKBattleFlowKernel::EncodeWhitelistForDiagnostic(TEXT("Resp"), { TEXT("A\"B\\C") });
	const FString Q2 = FHKBattleFlowKernel::EncodeWhitelistForDiagnostic(TEXT("Resp"), { TEXT("A\\\"B\\\\C") });
	TestNotEqual(TEXT("含引号与反斜杠编码绝不碰撞"), Q1, Q2);
	return RunS19AWhitelistCases(*this, false);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS19AR5WhitelistEmbeddedZeroTest,
	"HeroKill.S19A.R5.WhitelistEmbeddedZeroDiagnostics",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHeroKillS19AR5WhitelistEmbeddedZeroTest::RunTest(const FString& Parameters)
{
	FString WithNulA = TEXT("AB"); WithNulA.AppendChar(TEXT('\0')); WithNulA += TEXT("1");
	FString WithNulB = TEXT("AB"); WithNulB.AppendChar(TEXT('\0')); WithNulB += TEXT("2");
	const FString EncA = FHKBattleFlowKernel::EncodeWhitelistForDiagnostic(TEXT("Resp"), { WithNulA });
	const FString EncB = FHKBattleFlowKernel::EncodeWhitelistForDiagnostic(TEXT("Resp"), { WithNulB });
	const FString EncPlain = FHKBattleFlowKernel::EncodeWhitelistForDiagnostic(TEXT("Resp"), { TEXT("AB") });
	TestNotEqual(TEXT("嵌入 U+0000 后续不同内容编码绝不截断碰撞"), EncA, EncB);
	TestNotEqual(TEXT("含 U+0000 与截断前缀编码绝不碰撞"), EncA, EncPlain);
	return RunS19AWhitelistCases(*this, true);
}

#endif // WITH_DEV_AUTOMATION_TESTS
