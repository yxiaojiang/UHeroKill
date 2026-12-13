// 版权与工程归属：HeroKill
// 职责：实现 HeroKillCore 最小纯 C++ 健康检查逻辑。
// 依赖：HeroKillCoreHealth.h、HeroKillCoreModule.h 与 UE Core ModuleManager。
// 生命周期边界：纯同步只读查询，不修改任何全局游戏状态。

#include "HeroKillCoreHealth.h"
#include "HeroKillCoreModule.h"
#include "Modules/ModuleManager.h"

FHeroKillCoreHealthInfo FHeroKillCoreHealth::CheckHealth()
{
	FHeroKillCoreHealthInfo Info;
	Info.CoreVersion = 1;

	// 通过 ModuleManager 校验 HeroKillCore 模块确实已加载并完成了 StartupModule
	const FHeroKillCoreModule* Module = FModuleManager::GetModulePtr<FHeroKillCoreModule>(TEXT("HeroKillCore"));
	if (Module != nullptr && Module->IsStarted())
	{
		Info.bHealthy = true;
		Info.DiagnosticTag = TEXT("HeroKillCore.PureCpp.Ready");
	}
	else
	{
		Info.bHealthy = false;
		Info.DiagnosticTag = TEXT("HeroKillCore.ModuleNotStarted");
	}

	return Info;
}
