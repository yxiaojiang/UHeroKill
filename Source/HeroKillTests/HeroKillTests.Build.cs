// 版权与工程归属：HeroKill
// 职责：配置 Editor 专属自动化测试模块 HeroKillTests 的构建依赖。
// 依赖：Core、Json、HeroKillCore、HeroKillData，以及仅供压测读取 GUObjectArray 的 CoreUObject。
// 生命周期边界：仅在 Editor 目标下参与编译与加载，绝不进入正式客户端发布包。CoreUObject 不得渗入 HeroKillCore。

using UnrealBuildTool;

/// <summary>
/// HeroKillTests Editor 专属自动化测试模块构建规则。
/// </summary>
public class HeroKillTests : ModuleRules
{
	/// <summary>
	/// 构造测试模块依赖。CoreUObject 只给 Step 08 压测读取 GUObjectArray，不进入 HeroKillCore。
	/// </summary>
	/// <param name="Target">UBT 传入的只读目标信息。</param>
	public HeroKillTests(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Json",
			"SQLiteCore",
			"HeroKillCore",
			"HeroKillData"
		});
	}
}
