// 版权与工程归属：HeroKill
// 职责：提供不依赖虚构双人局的单将双模式（正式/演示）配装校验与绑定诊断统一入口。
// 依赖：UE Core、英雄定义、主辅印定义与印槽诊断模型。
// 生命周期边界：纯函数无状态校验器，预览、开局、电脑虚拟配装与 Data 写入共用同一规则结论。

#pragma once

#include "CoreMinimal.h"
#include "Heroes/HeroKillHeroDefinition.h"
#include "Seals/HeroKillSealLoadout.h"
#include "Skills/HeroKillSkillDefinition.h"

/** 单将配装校验模式。 */
enum class EHeroKillLoadoutMode : uint8
{
	/** 演示兼容模式：保留旧品质等级表、DuplicatePolicy、允许的同印双槽与孤儿诊断。 */
	Demo = 0,
	/** 正式养成模式：星级解锁槽位、等级上限、主印固定星级禁专属/禁重自带技能、辅印跨星级禁同种叠装。 */
	Official
};

/** 单将配装统一校验输入（不构造虚构双人局）。 */
struct HEROKILLCORE_API FHeroKillSingleHeroLoadoutInput
{
	EHeroKillLoadoutMode Mode = EHeroKillLoadoutMode::Demo;
	const FHeroKillHeroDefinition* Hero = nullptr;
	FString HeroIdForDiagnostic;
	/** 正式模式英雄星级（1..5）；演示模式可忽略。 */
	int32 HeroStar = 1;
	/** 正式模式英雄等级（1..50）；演示模式可忽略。 */
	int32 HeroLevel = 1;
	/** 待校验的印槽列表。 */
	TArray<FHeroKillSealSlot> Slots;
	/** 静态定义表指针（仅读取）。 */
	const TMap<FString, FHeroKillCardDefinition>* CardsById = nullptr;
	const TMap<FString, FHeroKillSkillDefinition>* SkillsById = nullptr;
	const TMap<FString, FHeroKillMainSealDefinition>* MainSealsById = nullptr;
	const TMap<FString, FHeroKillSupportSealDefinition>* SupportSealsById = nullptr;
	/** 是否输出绑定诊断（如孤儿辅印 Inactive: TargetSkillMissing）。 */
	bool bIncludeBindingDiagnostics = true;
};

/** 单将配装单槽校验问题。 */
struct HEROKILLCORE_API FHeroKillSingleHeroSlotIssue
{
	FHeroKillSealSlot Slot;
	TOptional<FHeroKillSealSlot> ConflictingSlot;
	FString IssueCode;
	FString Reason;
};

/** 单将配装统一校验结果。 */
struct HEROKILLCORE_API FHeroKillSingleHeroLoadoutResult
{
	bool bValid = false;
	bool bHeroValid = false;
	FString HeroIssueCode;
	FString HeroIssueReason;
	int32 AllowedMainSlots = 0;
	int32 AllowedSupportSlots = 0;
	/** 通过校验后实际生效的正式/演示主印与辅印数量。 */
	int32 ActiveMainSealCount = 0;
	int32 ActiveSupportSealCount = 0;
	/** 无主印时仍然成功激活的辅印修正数（正式独立辅印校验）。 */
	int32 ActiveSupportModifierCount = 0;
	TArray<FHeroKillSingleHeroSlotIssue> SlotIssues;
	TArray<FHeroKillSealBindingDiagnostic> BindingDiagnostics;
};

/** 单将双模式配装统一校验器。 */
class HEROKILLCORE_API FHeroKillSingleHeroLoadoutValidator
{
public:
	/**
	 * 校验单个英雄的配装方案（纯内存，不创建虚构对局）。
	 * 参数：Input - 单将模式、英雄、星级/等级、槽位及只读静态定义表。
	 * 返回值：统一的结构化校验结论与绑定诊断。
	 */
	static FHeroKillSingleHeroLoadoutResult Validate(const FHeroKillSingleHeroLoadoutInput& Input);
};
