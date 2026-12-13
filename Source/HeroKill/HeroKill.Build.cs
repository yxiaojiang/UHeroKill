// 版权与工程归属：HeroKill
// 职责：配置主游戏模块 HeroKill 的构建依赖。
// 依赖：UE Core、CoreUObject、Engine 与本工程核心模块 HeroKillCore。
// 生命周期边界：仅在 UBT 构建生成阶段被加载解析。

using UnrealBuildTool;

/// <summary>
/// HeroKill 主游戏模块构建规则。
/// </summary>
public class HeroKill : ModuleRules
{
	/// <summary>
	/// 构造主模块依赖，最小引入引擎运行基础与 HeroKillCore。
	/// </summary>
	/// <param name="Target">UBT 传入的只读目标信息。</param>
	public HeroKill(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"HeroKillCore"
		});
	}
}
