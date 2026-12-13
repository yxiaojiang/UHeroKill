// 版权与工程归属：HeroKill
// 职责：声明 HeroKill 主游戏模块入口与主日志类别。
// 依赖：UE Core（Modules/ModuleInterface.h）。
// 生命周期边界：作为主游戏模块随引擎启动加载，退出时卸载。

#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleInterface.h"

DECLARE_LOG_CATEGORY_EXTERN(LogHeroKill, Log, All);

/**
 * HeroKill 主游戏模块接口（Step 01 最小入口）。
 * 职责：承载主模块生命周期挂载，后续阶段扩展对局桥接子系统与界面入口。
 */
class FHeroKillModule final : public IModuleInterface
{
public:
	/** 主模块启动回调。 */
	virtual void StartupModule() override;

	/** 主模块卸载回调。 */
	virtual void ShutdownModule() override;
};
