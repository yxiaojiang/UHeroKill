// 版权与工程归属：HeroKill
// 职责：声明 HeroKillTests 自动化测试模块入口。
// 依赖：UE Core（Modules/ModuleInterface.h）。
// 生命周期边界：仅在 HeroKillEditor / UnrealEditor-Cmd 环境中加载与卸载。

#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleInterface.h"

/**
 * HeroKillTests 自动化测试模块接口。
 * 职责：承载所有无头自动化测试用例的模块挂载。
 */
class FHeroKillTestsModule final : public IModuleInterface
{
public:
	/** 测试模块启动回调。 */
	virtual void StartupModule() override;

	/** 测试模块卸载回调。 */
	virtual void ShutdownModule() override;
};
