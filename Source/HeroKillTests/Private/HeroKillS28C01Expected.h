// 版权与工程归属：HeroKill
// 职责：提供 Step 28C-01 原子时刻目录、对象映射、写点台账与旧 30 行归属的独立期望，以及只读校验入口。
// 依赖：仅 Core 容器与字符串。不读取运行期技能注册表，不把 Markdown 当作运行时输入。
// 生命周期边界：仅 Editor 自动化测试编译单元使用，不进入 HeroKillCore 或发布包。

#pragma once

#include "CoreMinimal.h"

/** 目录四类：前、后、查、记。 */
enum class EHeroKillS28C01Category : uint8
{
	Pre,
	Post,
	Query,
	Record
};

/** 一条冻结的原子时刻期望。 */
struct FHeroKillS28C01MomentExpect
{
	FString Id;
	FString Family;
	EHeroKillS28C01Category Category = EHeroKillS28C01Category::Record;
	FString Unit;
	FString RequiredFields;
	FString ProductionEntry;
	FString OldNotify;
	FString NextAction;
	FString FirstVerifyStep;
	FString FormalRetestStep;
	bool bFixtureOnly = false;
};

/** 英雄原生技能与同名主印授予期望。 */
struct FHeroKillS28C01HeroSkillExpect
{
	FString HeroName;
	FString SkillName;
	bool bGrantable = false;
	FString FormalRetestStep;
};

/** 独立辅印组期望。 */
struct FHeroKillS28C01SupportSealExpect
{
	FString SealName;
	FString GroupKey;
	FString FormalRetestStep;
};

/** 正式牌定义与份数期望。 */
struct FHeroKillS28C01CardExpect
{
	FString CardId;
	FString Name;
	int32 Copies = 0;
	bool bEquipment = false;
	bool bGrantsSkill = false;
	FString FormalRetestStep;
};

/** 批准基线上的写点、恢复点与旧通知。 */
struct FHeroKillS28C01WritePoint
{
	FString Id;
	FString PathKind;
	FString RelativePath;
	FString Symbol;
	FString CommitSymbol;
	FString OldNotify;
	bool bUniquePublisher = false;
	FString FactIds;
};

/** 旧 005 单页 28C 三十行的主责与再验点。 */
struct FHeroKillS28C01OldRequirement
{
	FString OldId;
	FString OwnerRow;
	FString RetestRow;
};

/** 对象反查中的时刻引用。 */
struct FHeroKillS28C01MomentRef
{
	FString ObjectName;
	TArray<FString> MomentIds;
};

/** 校验失败时给出可定位的编号或引用。 */
struct FHeroKillS28C01CheckResult
{
	bool bOk = true;
	FString ErrorId;
	FString Message;
};

/** 源码反搜观察到的一条（文件、调用方符号、被调提交入口）写点调用。 */
struct FHeroKillS28C01ObservedWriteCall
{
	FString RelativePath;
	FString CallerSymbol;
	FString CalleeToken;
	int32 LineNumber = 0;
};

/** 同次提交调用链上不得双重标成唯一发布者的（调用方ID、被调方ID、共享事实编号）约束对。 */
struct FHeroKillS28C01CallChainPair
{
	FString CallerId;
	FString CalleeId;
	FString SharedFactId;
};

const TArray<FHeroKillS28C01MomentExpect>& HeroKillS28C01_ExpectedCatalog();
const TArray<FHeroKillS28C01HeroSkillExpect>& HeroKillS28C01_ExpectedHeroSkills();
const TArray<FHeroKillS28C01SupportSealExpect>& HeroKillS28C01_ExpectedSupportSeals();
const TArray<FHeroKillS28C01CardExpect>& HeroKillS28C01_ExpectedCards();
const TArray<FHeroKillS28C01WritePoint>& HeroKillS28C01_ExpectedWritePoints();
const TArray<FHeroKillS28C01OldRequirement>& HeroKillS28C01_ExpectedOldRequirements();
const TArray<FHeroKillS28C01MomentRef>& HeroKillS28C01_ExpectedMomentRefs();
const TArray<FString>& HeroKillS28C01_Baseline174TestNames();

FString HeroKillS28C01_CategoryText(EHeroKillS28C01Category Category);
bool HeroKillS28C01_HasDispatchDuty(EHeroKillS28C01Category Category);
FHeroKillS28C01CheckResult HeroKillS28C01_ValidateCatalog(const TArray<FHeroKillS28C01MomentExpect>& Catalog);
FHeroKillS28C01CheckResult HeroKillS28C01_ValidateMomentRefs(
	const TArray<FHeroKillS28C01MomentExpect>& Catalog,
	const TArray<FHeroKillS28C01MomentRef>& Refs);
FHeroKillS28C01CheckResult HeroKillS28C01_ValidateObservedWriteCalls(
	const TArray<FHeroKillS28C01WritePoint>& RegisteredWrites,
	const TArray<FHeroKillS28C01ObservedWriteCall>& ObservedCalls);
FHeroKillS28C01CheckResult HeroKillS28C01_ValidateCallChainPublish(
	const TArray<FHeroKillS28C01WritePoint>& RegisteredWrites,
	const TArray<FHeroKillS28C01CallChainPair>& CallChainPairs);
