// 版权与工程归属：HeroKill
// 职责：从 JSON 对象读取可选的万分比字段。字段不存在时保持通过，写了就越界拒绝。
// 依赖：HeroKillCore 的整数校验。不改原有整批加载器。
// 生命周期边界：只检查文本，不持有对局。

#pragma once

#include "CoreMinimal.h"

/**
 * 万分比配置读取。
 * 职责：识别基础概率、下限、上限和覆盖值。旧文件没写这些字段时不算错误。
 * 依赖：FHeroKillPermyriad::TryAccept。
 * 生命周期边界：静态入口。
 */
class HEROKILLDATA_API FHeroKillPermyriadJson
{
public:
	/**
	 * 检查一个 JSON 对象文本里的可选万分比字段。
	 * 参数：JsonText - 单个对象；OutError - 字段存在但不合法时的原因。
	 * 返回值：缺字段或字段都在 0..10000 时返回 true。
	 */
	static bool TryValidateObject(const FString& JsonText, FString& OutError);

	/**
	 * 检查技能清单里每个技能对象的可选万分比字段。
	 * 参数：JsonText - 含 skills 数组的文件文本；OutSkillCount - 读到的技能数；OutError - 越界原因。
	 * 返回值：全部技能的已出现字段都合法时返回 true。没有 min、max 或 override 不算失败。
	 */
	static bool TryValidateSkillList(const FString& JsonText, int32& OutSkillCount, FString& OutError);
};
