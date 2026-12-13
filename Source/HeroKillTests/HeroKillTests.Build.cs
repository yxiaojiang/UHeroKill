// 版权与工程归属：HeroKill
// 职责：配置 Editor 专属自动化测试模块 HeroKillTests 的构建依赖。
// 依赖：仅依赖 UE Core 与 HeroKillCore，确保无头回归测试轻量化运行。
// 生命周期边界：仅在 Editor 目标下参与编译与加载，绝不进入正式客户端发布包。

using UnrealBuildTool;

/// <summary>
/// HeroKillTests Editor 专属自动化测试模块构建规则。
/// </summary>
public class HeroKillTests : ModuleRules
{
	/// <summary>
	/// 构造测试模块依赖（最小引入 Core 与 HeroKillCore）。
	/// </summary>
	/// <param name="Target">UBT 传入的只读目标信息。</param>
	public HeroKillTests(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"Json",
			"HeroKillCore",
			"HeroKillData"
		});
	}
}
