// 版权与工程归属：HeroKill
// 职责：实现 Step 01 无头自动化回归用例 HeroKill.S01.CoreLoads，校验核心模块加载与纯 C++ 接口可用性。
// 依赖：UE Core AutomationTest 框架、ModuleManager 与 HeroKillCoreHealth。
// 生命周期边界：仅在 Editor / UnrealEditor-Cmd 无头测试运行期注册与执行。

#include "CoreMinimal.h"
#include "HeroKillCoreHealth.h"
#include "Misc/AutomationTest.h"
#include "Modules/ModuleManager.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS01CoreLoadsTest,
	"HeroKill.S01.CoreLoads",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 验证 HeroKillCore 模块已正常加载且纯 C++ 健康检查接口返回预期基线数据。
 * 参数：Parameters 为框架传入的可选测试参数（本用例不使用）。
 * 返回值：全部断言通过返回 true，否则返回 false。
 */
bool FHeroKillS01CoreLoadsTest::RunTest(const FString& Parameters)
{
	// 确认 HeroKillCore 模块已在当前无头编辑器进程中成功加载
	const bool bLoaded = FModuleManager::Get().IsModuleLoaded(TEXT("HeroKillCore"));
	TestTrue(TEXT("HeroKillCore 模块应已加载"), bLoaded);

	// 调用纯 C++ 导出接口并核验健康标志、基线版本号与诊断标识
	const FHeroKillCoreHealthInfo HealthInfo = FHeroKillCoreHealth::CheckHealth();
	TestTrue(TEXT("HeroKillCore 健康检查应返回就绪"), HealthInfo.bHealthy);
	TestEqual(TEXT("HeroKillCore 基线版本号应为 1"), HealthInfo.CoreVersion, 1);
	TestEqual(
		TEXT("HeroKillCore 诊断标识应匹配纯 C++ 就绪标签"),
		HealthInfo.DiagnosticTag,
		FString(TEXT("HeroKillCore.PureCpp.Ready")));

	return !HasAnyErrors();
}
