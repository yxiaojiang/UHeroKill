// 版权与工程归属：HeroKill
// 职责：定义正式客户端运行目标（Game），仅包含 Runtime 模块，严禁将 Editor 测试模块编入正式包。
// 依赖：UnrealBuildTool。
// 生命周期边界：仅在 UBT 构建生成阶段被加载解析。

using UnrealBuildTool;
using System.Collections.Generic;

/// <summary>
/// HeroKill 正式客户端构建目标。
/// </summary>
public class HeroKillTarget : TargetRules
{
	/// <summary>
	/// 构造正式客户端目标规则，锁定 UE 5.4 构建配置与纯运行时模块列表。
	/// </summary>
	/// <param name="Target">UBT 传入的目标上下文信息。</param>
	public HeroKillTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.V5;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_4;

		// 仅装配运行时模块；HeroKillTests 为 Editor 专属，严禁进入正式客户端目标
		ExtraModuleNames.AddRange(new string[]
		{
			"HeroKillCore",
			"HeroKillData",
			"HeroKill"
		});
	}
}
