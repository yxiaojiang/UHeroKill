// 版权与工程归属：HeroKill
// 职责：实现 HeroKillCore 纯原生 C++ 模块生命周期与日志注册。
// 依赖：HeroKillCoreModule.h 与 UE Core ModuleManager。
// 生命周期边界：模块加载时执行 StartupModule，退出或热重载前执行 ShutdownModule。

#include "HeroKillCoreModule.h"
#include "Modules/ModuleManager.h"

DEFINE_LOG_CATEGORY(LogHeroKillCore);

void FHeroKillCoreModule::StartupModule()
{
	bStarted = true;
	UE_LOG(LogHeroKillCore, Log, TEXT("HeroKillCore 纯 C++ 核心模块已启动。"));
}

void FHeroKillCoreModule::ShutdownModule()
{
	UE_LOG(LogHeroKillCore, Log, TEXT("HeroKillCore 纯 C++ 核心模块已卸载。"));
	bStarted = false;
}

IMPLEMENT_MODULE(FHeroKillCoreModule, HeroKillCore)
