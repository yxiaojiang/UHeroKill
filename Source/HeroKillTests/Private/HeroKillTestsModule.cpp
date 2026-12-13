// 版权与工程归属：HeroKill
// 职责：实现 HeroKillTests 自动化测试模块入口。
// 依赖：HeroKillTestsModule.h 与 UE Core ModuleManager。
// 生命周期边界：仅在 Editor 环境下启停。

#include "HeroKillTestsModule.h"
#include "Modules/ModuleManager.h"

void FHeroKillTestsModule::StartupModule()
{
}

void FHeroKillTestsModule::ShutdownModule()
{
}

IMPLEMENT_MODULE(FHeroKillTestsModule, HeroKillTests)
