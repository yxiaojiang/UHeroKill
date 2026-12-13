// 版权与工程归属：HeroKill
// 职责：实现 Step 02 无头自动化回归用例 HeroKill.S02.*，核验四类跟踪清单文档、NonUFS 打包配置以及
//       Content/GameData/ 下全部最小基准演示 JSON 的顶层 Schema、必填字段与类型、嵌套参数与跨文件引用一致性。
// 依赖：UE Core、UE Json（仅 Editor 测试模块使用）。
// 生命周期边界：仅在 Editor / UnrealEditor-Cmd 无头测试运行期注册与执行，不进入正式客户端发布包。

#include "CoreMinimal.h"
#include "Dom/JsonObject.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace HeroKillS02TestInternal
{
	/**
	 * 严格校验 JSON 对象中指定字段为字符串类型（可选要求非空），失败时精确定位条目与字段名。
	 * 参数：
	 *   Test - 当前自动化测试实例；
	 *   Obj - 待校验的 JSON 对象；
	 *   FieldName - 目标字段名；
	 *   Context - 条目定位标识（如“卡牌 CARD_DEMO_STRIKE”）；
	 *   OutValue - 输出读取到的字符串值；
	 *   bAllowEmpty - 是否允许空字符串（默认不允许）。
	 * 返回值：字段存在、类型为字符串且满足非空约束时返回 true。
	 */
	bool RequireStringField(
		FAutomationTestBase& Test,
		const TSharedPtr<FJsonObject>& Obj,
		const TCHAR* FieldName,
		const FString& Context,
		FString& OutValue,
		bool bAllowEmpty = false)
	{
		const TSharedPtr<FJsonValue> FieldVal = Obj.IsValid() ? Obj->TryGetField(FieldName) : nullptr;
		const bool bIsString = FieldVal.IsValid() && FieldVal->Type == EJson::String && FieldVal->TryGetString(OutValue);
		if (!Test.TestTrue(FString::Printf(TEXT("%s 必填字段 %s 应为字符串"), *Context, FieldName), bIsString))
		{
			return false;
		}
		if (!bAllowEmpty)
		{
			return Test.TestFalse(FString::Printf(TEXT("%s 必填字段 %s 不得为空"), *Context, FieldName), OutValue.IsEmpty());
		}
		return true;
	}

	/**
	 * 严格校验 JSON 对象中指定字段为整数数值（避免字符串/布尔隐式转换），失败时定位条目与字段名。
	 */
	bool RequireIntField(
		FAutomationTestBase& Test,
		const TSharedPtr<FJsonObject>& Obj,
		const TCHAR* FieldName,
		const FString& Context,
		int32& OutValue)
	{
		const TSharedPtr<FJsonValue> FieldVal = Obj.IsValid() ? Obj->TryGetField(FieldName) : nullptr;
		double RawNumber = 0.0;
		const bool bIsNumber = FieldVal.IsValid() && FieldVal->Type == EJson::Number && FieldVal->TryGetNumber(RawNumber);
		const bool bIsIntegral = bIsNumber && FMath::IsNearlyEqual(RawNumber, FMath::RoundToDouble(RawNumber));
		if (!Test.TestTrue(FString::Printf(TEXT("%s 必填字段 %s 应为整数"), *Context, FieldName), bIsIntegral))
		{
			return false;
		}
		OutValue = static_cast<int32>(FMath::RoundToInt64(RawNumber));
		return true;
	}

	/**
	 * 严格校验 JSON 对象中指定字段为布尔类型。
	 */
	bool RequireBoolField(
		FAutomationTestBase& Test,
		const TSharedPtr<FJsonObject>& Obj,
		const TCHAR* FieldName,
		const FString& Context,
		bool& OutValue)
	{
		const TSharedPtr<FJsonValue> FieldVal = Obj.IsValid() ? Obj->TryGetField(FieldName) : nullptr;
		const bool bIsBool = FieldVal.IsValid() && FieldVal->Type == EJson::Boolean && FieldVal->TryGetBool(OutValue);
		return Test.TestTrue(FString::Printf(TEXT("%s 必填字段 %s 应为布尔值"), *Context, FieldName), bIsBool);
	}

	/**
	 * 严格校验 JSON 对象中指定字段为嵌套 JSON 对象。
	 */
	bool RequireObjectField(
		FAutomationTestBase& Test,
		const TSharedPtr<FJsonObject>& Obj,
		const TCHAR* FieldName,
		const FString& Context,
		const TSharedPtr<FJsonObject>*& OutObject)
	{
		const TSharedPtr<FJsonValue> FieldVal = Obj.IsValid() ? Obj->TryGetField(FieldName) : nullptr;
		const bool bIsObject = FieldVal.IsValid() && FieldVal->Type == EJson::Object && FieldVal->TryGetObject(OutObject) && OutObject != nullptr && (*OutObject).IsValid();
		return Test.TestTrue(FString::Printf(TEXT("%s 必填字段 %s 应为对象"), *Context, FieldName), bIsObject);
	}

	/**
	 * 严格校验 JSON 对象中指定字段为数组（可选要求非空）。
	 */
	bool RequireArrayField(
		FAutomationTestBase& Test,
		const TSharedPtr<FJsonObject>& Obj,
		const TCHAR* FieldName,
		const FString& Context,
		const TArray<TSharedPtr<FJsonValue>>*& OutArray,
		bool bRequireNonEmpty = false)
	{
		const TSharedPtr<FJsonValue> FieldVal = Obj.IsValid() ? Obj->TryGetField(FieldName) : nullptr;
		const bool bIsArray = FieldVal.IsValid() && FieldVal->Type == EJson::Array && FieldVal->TryGetArray(OutArray) && OutArray != nullptr;
		if (!Test.TestTrue(FString::Printf(TEXT("%s 必填字段 %s 应为数组"), *Context, FieldName), bIsArray))
		{
			return false;
		}
		if (bRequireNonEmpty)
		{
			return Test.TestTrue(FString::Printf(TEXT("%s 字段 %s 不得为空数组"), *Context, FieldName), OutArray->Num() > 0);
		}
		return true;
	}

	/**
	 * 从指定绝对路径读取并反序列化 JSON 根对象，同时校验 Step 02 冻结的顶层元数据字段。
	 */
	bool LoadAndValidateHeader(
		FAutomationTestBase& Test,
		const FString& FilePath,
		TSharedPtr<FJsonObject>& OutRoot)
	{
		FString RawText;
		if (!Test.TestTrue(FString::Printf(TEXT("应成功读取 JSON 文件：%s"), *FilePath), FFileHelper::LoadFileToString(RawText, *FilePath)))
		{
			return false;
		}

		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(RawText);
		if (!Test.TestTrue(FString::Printf(TEXT("JSON 语法应合法：%s"), *FilePath), FJsonSerializer::Deserialize(Reader, OutRoot) && OutRoot.IsValid()))
		{
			return false;
		}

		int32 FormatVersion = 0;
		FString ContentVersion;
		FString DataScope;
		if (RequireIntField(Test, OutRoot, TEXT("formatVersion"), FilePath, FormatVersion))
		{
			Test.TestEqual(FString::Printf(TEXT("formatVersion 应为 1：%s"), *FilePath), FormatVersion, 1);
		}
		RequireStringField(Test, OutRoot, TEXT("contentVersion"), FilePath, ContentVersion);
		if (RequireStringField(Test, OutRoot, TEXT("dataScope"), FilePath, DataScope))
		{
			Test.TestEqual(FString::Printf(TEXT("演示夹具 dataScope 应为 DEMO：%s"), *FilePath), DataScope, FString(TEXT("DEMO")));
		}

		return !Test.HasAnyErrors();
	}

	/**
	 * 向集合插入唯一稳定 ID，若为空或重复则立刻记为测试失败。
	 */
	bool AddUniqueId(
		FAutomationTestBase& Test,
		TSet<FString>& IdSet,
		const FString& Id,
		const TCHAR* ContextLabel)
	{
		if (!Test.TestFalse(FString::Printf(TEXT("%s ID 不得为空"), ContextLabel), Id.IsEmpty()))
		{
			return false;
		}
		bool bAlreadyExists = false;
		IdSet.Add(Id, &bAlreadyExists);
		Test.TestFalse(FString::Printf(TEXT("%s 存在重复 ID：%s"), ContextLabel, *Id), bAlreadyExists);
		return !bAlreadyExists;
	}

	/**
	 * 校验效果对象（handlerId + params）及参数内嵌套的跨文件引用（如 VirtualCardId、FollowupCardId、SafeSuit、DrawCount）。
	 */
	void ValidateEffectEntry(
		FAutomationTestBase& Test,
		const TSharedPtr<FJsonObject>& EffObj,
		const FString& EffectContext,
		const TSet<FString>& RegisteredHandlers,
		const TSet<FString>& CardIds,
		const TSet<FString>& ValidSuits)
	{
		FString HandlerId;
		if (RequireStringField(Test, EffObj, TEXT("handlerId"), EffectContext, HandlerId))
		{
			Test.TestTrue(
				FString::Printf(TEXT("%s 引用的处理器 %s 必须已注册"), *EffectContext, *HandlerId),
				RegisteredHandlers.Contains(HandlerId));
		}

		const TSharedPtr<FJsonObject>* ParamsObj = nullptr;
		if (!RequireObjectField(Test, EffObj, TEXT("params"), EffectContext, ParamsObj))
		{
			return;
		}

		const FString ParamsContext = FString::Printf(TEXT("%s.params"), *EffectContext);

		// 核验转化牌与追击牌的跨文件卡牌引用，防止悬空 cardId 绕过门禁
		if (HandlerId == TEXT("EFF_VIRTUAL_CARD_CONVERT") || (*ParamsObj)->HasField(TEXT("VirtualCardId")))
		{
			FString VirtualCardId;
			if (RequireStringField(Test, *ParamsObj, TEXT("VirtualCardId"), ParamsContext, VirtualCardId))
			{
				Test.TestTrue(
					FString::Printf(TEXT("%s.VirtualCardId 引用的卡牌 %s 必须存在"), *ParamsContext, *VirtualCardId),
					CardIds.Contains(VirtualCardId));
			}
		}

		if (HandlerId == TEXT("EFF_FOLLOWUP_STRIKE") || (*ParamsObj)->HasField(TEXT("FollowupCardId")))
		{
			FString FollowupCardId;
			if (RequireStringField(Test, *ParamsObj, TEXT("FollowupCardId"), ParamsContext, FollowupCardId))
			{
				Test.TestTrue(
					FString::Printf(TEXT("%s.FollowupCardId 引用的卡牌 %s 必须存在"), *ParamsContext, *FollowupCardId),
					CardIds.Contains(FollowupCardId));
			}
		}

		// 核验摸牌处理器的 DrawCount 必填且为正整数
		if (HandlerId == TEXT("EFF_DRAW_CARDS"))
		{
			int32 DrawCount = 0;
			if (RequireIntField(Test, *ParamsObj, TEXT("DrawCount"), ParamsContext, DrawCount))
			{
				Test.TestTrue(FString::Printf(TEXT("%s.DrawCount 应大于 0"), *ParamsContext), DrawCount > 0);
			}
		}

		// 核验延时判定参数中的花色引用合法
		if ((*ParamsObj)->HasField(TEXT("SafeSuit")))
		{
			FString SafeSuit;
			if (RequireStringField(Test, *ParamsObj, TEXT("SafeSuit"), ParamsContext, SafeSuit))
			{
				Test.TestTrue(
					FString::Printf(TEXT("%s.SafeSuit 引用的花色 %s 必须合法"), *ParamsContext, *SafeSuit),
					ValidSuits.Contains(SafeSuit));
			}
		}
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS02ManifestAndPackagingConfigTest,
	"HeroKill.S02.ManifestAndPackagingConfig",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 核验 docs/ 四类跟踪清单骨架文件存在且非空，并验证 Config/DefaultGame.ini 已配置 GameData NonUFS 暂存。
 */
bool FHeroKillS02ManifestAndPackagingConfigTest::RunTest(const FString& Parameters)
{
	const FString ProjectDir = FPaths::ProjectDir();
	const TArray<FString> RequiredDocs = {
		TEXT("docs/ManifestSchema.md"),
		TEXT("docs/Manifests/CardsManifest.md"),
		TEXT("docs/Manifests/HeroesManifest.md"),
		TEXT("docs/Manifests/SkillsManifest.md"),
		TEXT("docs/Manifests/SealsManifest.md")
	};

	for (const FString& RelPath : RequiredDocs)
	{
		const FString FullPath = FPaths::Combine(ProjectDir, RelPath);
		FString Content;
		TestTrue(FString::Printf(TEXT("清单文档应存在且可读：%s"), *RelPath), FFileHelper::LoadFileToString(Content, *FullPath));
		TestTrue(FString::Printf(TEXT("清单文档内容不得为空：%s"), *RelPath), Content.Len() > 32);
	}

	const FString DefaultGameIniPath = FPaths::Combine(ProjectDir, TEXT("Config/DefaultGame.ini"));
	FString DefaultGameIniText;
	TestTrue(TEXT("应成功读取 Config/DefaultGame.ini"), FFileHelper::LoadFileToString(DefaultGameIniText, *DefaultGameIniPath));
	TestTrue(
		TEXT("Config/DefaultGame.ini 应包含 ProjectPackagingSettings 配置节"),
		DefaultGameIniText.Contains(TEXT("[/Script/UnrealEd.ProjectPackagingSettings]")));
	TestTrue(
		TEXT("Config/DefaultGame.ini 应配置 GameData 为 NonUFS 暂存目录"),
		DefaultGameIniText.Contains(TEXT("+DirectoriesToAlwaysStageAsNonUFS=(Path=\"GameData\")")));

	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FHeroKillS02DemoGameDataSchemaAndRefsTest,
	"HeroKill.S02.DemoGameDataSchemaAndRefs",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/**
 * 读取并校验 Content/GameData/ 下全部七类最小演示 JSON，确保必填字段与类型完备、覆盖约定样例且跨文件引用零悬空。
 */
bool FHeroKillS02DemoGameDataSchemaAndRefsTest::RunTest(const FString& Parameters)
{
	using namespace HeroKillS02TestInternal;

	const FString GameDataDir = FPaths::Combine(FPaths::ProjectContentDir(), TEXT("GameData"));

	// 1. 加载七类基准 JSON 并校验顶层 Schema 版本与作用域
	TSharedPtr<FJsonObject> RulesRoot;
	TSharedPtr<FJsonObject> CardsRoot;
	TSharedPtr<FJsonObject> DecksRoot;
	TSharedPtr<FJsonObject> SkillsRoot;
	TSharedPtr<FJsonObject> HeroesRoot;
	TSharedPtr<FJsonObject> MainSealsRoot;
	TSharedPtr<FJsonObject> SupportSealsRoot;

	if (!LoadAndValidateHeader(*this, FPaths::Combine(GameDataDir, TEXT("Rules/demo_rules.json")), RulesRoot) ||
		!LoadAndValidateHeader(*this, FPaths::Combine(GameDataDir, TEXT("Cards/demo_cards.json")), CardsRoot) ||
		!LoadAndValidateHeader(*this, FPaths::Combine(GameDataDir, TEXT("Decks/demo_deck.json")), DecksRoot) ||
		!LoadAndValidateHeader(*this, FPaths::Combine(GameDataDir, TEXT("Skills/demo_skills.json")), SkillsRoot) ||
		!LoadAndValidateHeader(*this, FPaths::Combine(GameDataDir, TEXT("Heroes/demo_heroes.json")), HeroesRoot) ||
		!LoadAndValidateHeader(*this, FPaths::Combine(GameDataDir, TEXT("Seals/Main/demo_main_seals.json")), MainSealsRoot) ||
		!LoadAndValidateHeader(*this, FPaths::Combine(GameDataDir, TEXT("Seals/Support/demo_support_seals.json")), SupportSealsRoot))
	{
		return false;
	}

	// 2. 校验规则基线全量必填字段，并收集花色与效果处理器注册表
	const FString RulesCtx = TEXT("Rules(demo_rules.json)");
	FString RuleSetId, RelativeModifierMode;
	int32 MaxRounds = 0, EventStackBudget = 0, InitialHandSize = 0, DrawPerTurn = 0, ProbabilityScale = 0;
	bool bRulesAllowDiscardRecycle = false;

	RequireStringField(*this, RulesRoot, TEXT("ruleSetId"), RulesCtx, RuleSetId);
	if (RequireIntField(*this, RulesRoot, TEXT("maxRounds"), RulesCtx, MaxRounds))
	{
		TestTrue(TEXT("Rules.maxRounds 应大于 0"), MaxRounds > 0);
	}
	if (RequireIntField(*this, RulesRoot, TEXT("eventStackBudget"), RulesCtx, EventStackBudget))
	{
		TestTrue(TEXT("Rules.eventStackBudget 应大于 0"), EventStackBudget > 0);
	}
	if (RequireIntField(*this, RulesRoot, TEXT("initialHandSize"), RulesCtx, InitialHandSize))
	{
		TestTrue(TEXT("Rules.initialHandSize 应大于 0"), InitialHandSize > 0);
	}
	if (RequireIntField(*this, RulesRoot, TEXT("drawPerTurn"), RulesCtx, DrawPerTurn))
	{
		TestTrue(TEXT("Rules.drawPerTurn 应大于 0"), DrawPerTurn > 0);
	}
	if (RequireIntField(*this, RulesRoot, TEXT("probabilityScale"), RulesCtx, ProbabilityScale))
	{
		TestEqual(TEXT("Rules.probabilityScale 应固定为 10000"), ProbabilityScale, 10000);
	}
	if (RequireStringField(*this, RulesRoot, TEXT("relativeModifierMode"), RulesCtx, RelativeModifierMode))
	{
		TestEqual(TEXT("Rules.relativeModifierMode 应为 AdditiveSum"), RelativeModifierMode, FString(TEXT("AdditiveSum")));
	}
	RequireBoolField(*this, RulesRoot, TEXT("allowDiscardRecycle"), RulesCtx, bRulesAllowDiscardRecycle);

	const TArray<TSharedPtr<FJsonValue>>* ValidRanksArray = nullptr;
	if (RequireArrayField(*this, RulesRoot, TEXT("validRanks"), RulesCtx, ValidRanksArray))
	{
		TestEqual(TEXT("Rules.validRanks 应包含起止两个整数"), ValidRanksArray->Num(), 2);
		if (ValidRanksArray->Num() == 2)
		{
			double MinRank = 0.0, MaxRank = 0.0;
			const bool bRanksOk = (*ValidRanksArray)[0].IsValid() && (*ValidRanksArray)[0]->Type == EJson::Number && (*ValidRanksArray)[0]->TryGetNumber(MinRank) &&
				(*ValidRanksArray)[1].IsValid() && (*ValidRanksArray)[1]->Type == EJson::Number && (*ValidRanksArray)[1]->TryGetNumber(MaxRank);
			TestTrue(TEXT("Rules.validRanks 应为 [1, 13]"), bRanksOk && FMath::IsNearlyEqual(MinRank, 1.0) && FMath::IsNearlyEqual(MaxRank, 13.0));
		}
	}

	TSet<FString> ValidSuits;
	const TArray<TSharedPtr<FJsonValue>>* SuitsArray = nullptr;
	if (RequireArrayField(*this, RulesRoot, TEXT("suits"), RulesCtx, SuitsArray, true))
	{
		for (int32 Idx = 0; Idx < SuitsArray->Num(); ++Idx)
		{
			const TSharedPtr<FJsonValue>& Val = (*SuitsArray)[Idx];
			FString SuitName;
			const bool bSuitOk = Val.IsValid() && Val->Type == EJson::String && Val->TryGetString(SuitName) && !SuitName.IsEmpty();
			if (TestTrue(FString::Printf(TEXT("Rules.suits[%d] 应为非空字符串"), Idx), bSuitOk))
			{
				ValidSuits.Add(SuitName);
			}
		}
	}
	TestEqual(TEXT("合法实体花色数应为 4"), ValidSuits.Num(), 4);

	TSet<FString> RegisteredHandlers;
	const TArray<TSharedPtr<FJsonValue>>* HandlersArray = nullptr;
	if (RequireArrayField(*this, RulesRoot, TEXT("effectHandlers"), RulesCtx, HandlersArray, true))
	{
		for (int32 Idx = 0; Idx < HandlersArray->Num(); ++Idx)
		{
			const TSharedPtr<FJsonValue>& Val = (*HandlersArray)[Idx];
			const TSharedPtr<FJsonObject>* Obj = nullptr;
			if (!TestTrue(FString::Printf(TEXT("Rules.effectHandlers[%d] 应为对象"), Idx), Val.IsValid() && Val->Type == EJson::Object && Val->TryGetObject(Obj)))
			{
				continue;
			}
			FString HandlerId, Category, Description;
			const FString EntryCtx = FString::Printf(TEXT("效果处理器[%d]"), Idx);
			if (RequireStringField(*this, *Obj, TEXT("handlerId"), EntryCtx, HandlerId))
			{
				AddUniqueId(*this, RegisteredHandlers, HandlerId, TEXT("效果处理器"));
			}
			const FString NamedCtx = HandlerId.IsEmpty() ? EntryCtx : FString::Printf(TEXT("效果处理器 %s"), *HandlerId);
			RequireStringField(*this, *Obj, TEXT("category"), NamedCtx, Category);
			RequireStringField(*this, *Obj, TEXT("description"), NamedCtx, Description);
		}
	}

	// 3. 第一遍预收集全部 skillId 与 cardId，确保技能与卡牌双向跨文件引用校验不依赖遍历顺序
	TSet<FString> SkillIds;
	const TArray<TSharedPtr<FJsonValue>>* SkillsArray = nullptr;
	if (RequireArrayField(*this, SkillsRoot, TEXT("skills"), TEXT("Skills(demo_skills.json)"), SkillsArray, true))
	{
		for (int32 Idx = 0; Idx < SkillsArray->Num(); ++Idx)
		{
			const TSharedPtr<FJsonValue>& Val = (*SkillsArray)[Idx];
			const TSharedPtr<FJsonObject>* Obj = nullptr;
			if (TestTrue(FString::Printf(TEXT("skills[%d] 应为对象"), Idx), Val.IsValid() && Val->Type == EJson::Object && Val->TryGetObject(Obj)))
			{
				FString SkillId;
				if (RequireStringField(*this, *Obj, TEXT("skillId"), FString::Printf(TEXT("技能[%d]"), Idx), SkillId))
				{
					AddUniqueId(*this, SkillIds, SkillId, TEXT("技能"));
				}
			}
		}
	}

	TSet<FString> CardIds;
	const TArray<TSharedPtr<FJsonValue>>* CardsArray = nullptr;
	if (RequireArrayField(*this, CardsRoot, TEXT("cards"), TEXT("Cards(demo_cards.json)"), CardsArray, true))
	{
		for (int32 Idx = 0; Idx < CardsArray->Num(); ++Idx)
		{
			const TSharedPtr<FJsonValue>& Val = (*CardsArray)[Idx];
			const TSharedPtr<FJsonObject>* Obj = nullptr;
			if (TestTrue(FString::Printf(TEXT("cards[%d] 应为对象"), Idx), Val.IsValid() && Val->Type == EJson::Object && Val->TryGetObject(Obj)))
			{
				FString CardId;
				if (RequireStringField(*this, *Obj, TEXT("cardId"), FString::Printf(TEXT("卡牌[%d]"), Idx), CardId))
				{
					AddUniqueId(*this, CardIds, CardId, TEXT("卡牌"));
				}
			}
		}
	}

	// 4. 校验技能全量必填字段、枚举域与嵌套跨文件引用（含 VirtualCardId / FollowupCardId）
	const TSet<FString> ValidSkillSources = { TEXT("Innate"), TEXT("MainSeal"), TEXT("Equipment") };
	const TSet<FString> ValidTriggerModes = { TEXT("Active"), TEXT("OptionalTrigger"), TEXT("MandatoryTrigger"), TEXT("Passive") };
	if (SkillsArray != nullptr)
	{
		for (int32 Idx = 0; Idx < SkillsArray->Num(); ++Idx)
		{
			const TSharedPtr<FJsonObject>* Obj = nullptr;
			if (!(*SkillsArray)[Idx].IsValid() || !(*SkillsArray)[Idx]->TryGetObject(Obj))
			{
				continue;
			}
			FString SkillId, Name, SourceCategory, TriggerMode;
			(*Obj)->TryGetStringField(TEXT("skillId"), SkillId);
			const FString Ctx = FString::Printf(TEXT("技能 %s"), SkillId.IsEmpty() ? *FString::FromInt(Idx) : *SkillId);

			RequireStringField(*this, *Obj, TEXT("name"), Ctx, Name);
			if (RequireStringField(*this, *Obj, TEXT("sourceCategory"), Ctx, SourceCategory))
			{
				TestTrue(FString::Printf(TEXT("%s.sourceCategory(%s) 应属于合法枚举"), *Ctx, *SourceCategory), ValidSkillSources.Contains(SourceCategory));
			}
			if (RequireStringField(*this, *Obj, TEXT("triggerMode"), Ctx, TriggerMode))
			{
				TestTrue(FString::Printf(TEXT("%s.triggerMode(%s) 应属于合法枚举"), *Ctx, *TriggerMode), ValidTriggerModes.Contains(TriggerMode));
			}

			bool bAskBeforeRoll = false, bEnabled = false;
			int32 BaseProbBp = -1, LimitPerTurn = -1;
			RequireBoolField(*this, *Obj, TEXT("askBeforeRoll"), Ctx, bAskBeforeRoll);
			if (RequireIntField(*this, *Obj, TEXT("baseProbBp"), Ctx, BaseProbBp))
			{
				TestTrue(FString::Printf(TEXT("%s.baseProbBp(%d) 应在 [0, 10000] 内"), *Ctx, BaseProbBp), BaseProbBp >= 0 && BaseProbBp <= 10000);
			}
			if (RequireIntField(*this, *Obj, TEXT("limitPerTurn"), Ctx, LimitPerTurn))
			{
				TestTrue(FString::Printf(TEXT("%s.limitPerTurn(%d) 应 >= 0"), *Ctx, LimitPerTurn), LimitPerTurn >= 0);
			}

			const TSharedPtr<FJsonObject>* CostObj = nullptr;
			RequireObjectField(*this, *Obj, TEXT("cost"), Ctx, CostObj);
			RequireBoolField(*this, *Obj, TEXT("enabled"), Ctx, bEnabled);

			const TArray<TSharedPtr<FJsonValue>>* Effects = nullptr;
			if (RequireArrayField(*this, *Obj, TEXT("effects"), Ctx, Effects, true))
			{
				for (int32 EffIdx = 0; EffIdx < Effects->Num(); ++EffIdx)
				{
					const TSharedPtr<FJsonObject>* EffObj = nullptr;
					const FString EffCtx = FString::Printf(TEXT("%s.effects[%d]"), *Ctx, EffIdx);
					if (TestTrue(FString::Printf(TEXT("%s 应为对象"), *EffCtx), (*Effects)[EffIdx].IsValid() && (*Effects)[EffIdx]->Type == EJson::Object && (*Effects)[EffIdx]->TryGetObject(EffObj)))
					{
						ValidateEffectEntry(*this, *EffObj, EffCtx, RegisteredHandlers, CardIds, ValidSuits);
					}
				}
			}
		}
	}

	// 5. 校验卡牌全量必填字段、枚举域、四类子类型覆盖与跨文件引用
	const TSet<FString> ValidCardCategories = { TEXT("Basic"), TEXT("Trick"), TEXT("Equipment") };
	TSet<FString> CardSubCategories;
	if (CardsArray != nullptr)
	{
		for (int32 Idx = 0; Idx < CardsArray->Num(); ++Idx)
		{
			const TSharedPtr<FJsonObject>* Obj = nullptr;
			if (!(*CardsArray)[Idx].IsValid() || !(*CardsArray)[Idx]->TryGetObject(Obj))
			{
				continue;
			}
			FString CardId, Name, Category, SubCategory, Timing, GrantedSkillId;
			(*Obj)->TryGetStringField(TEXT("cardId"), CardId);
			const FString Ctx = FString::Printf(TEXT("卡牌 %s"), CardId.IsEmpty() ? *FString::FromInt(Idx) : *CardId);

			RequireStringField(*this, *Obj, TEXT("name"), Ctx, Name);
			if (RequireStringField(*this, *Obj, TEXT("category"), Ctx, Category))
			{
				TestTrue(FString::Printf(TEXT("%s.category(%s) 应属于合法枚举"), *Ctx, *Category), ValidCardCategories.Contains(Category));
			}
			if (RequireStringField(*this, *Obj, TEXT("subCategory"), Ctx, SubCategory))
			{
				CardSubCategories.Add(SubCategory);
			}
			RequireStringField(*this, *Obj, TEXT("timing"), Ctx, Timing);

			int32 MinTargets = -1, MaxTargets = -1, BaseDistance = -1, LimitPerTurn = -1;
			bool bEnabled = false;
			if (RequireIntField(*this, *Obj, TEXT("minTargets"), Ctx, MinTargets))
			{
				TestTrue(FString::Printf(TEXT("%s.minTargets 应 >= 0"), *Ctx), MinTargets >= 0);
			}
			if (RequireIntField(*this, *Obj, TEXT("maxTargets"), Ctx, MaxTargets))
			{
				TestTrue(FString::Printf(TEXT("%s.maxTargets 应 >= minTargets"), *Ctx), MaxTargets >= MinTargets);
			}
			if (RequireIntField(*this, *Obj, TEXT("baseDistance"), Ctx, BaseDistance))
			{
				TestTrue(FString::Printf(TEXT("%s.baseDistance 应 >= 0"), *Ctx), BaseDistance >= 0);
			}
			if (RequireIntField(*this, *Obj, TEXT("limitPerTurn"), Ctx, LimitPerTurn))
			{
				TestTrue(FString::Printf(TEXT("%s.limitPerTurn 应 >= 0"), *Ctx), LimitPerTurn >= 0);
			}
			RequireBoolField(*this, *Obj, TEXT("enabled"), Ctx, bEnabled);

			const TArray<TSharedPtr<FJsonValue>>* ResponseCards = nullptr;
			if (RequireArrayField(*this, *Obj, TEXT("responseCardIds"), Ctx, ResponseCards))
			{
				for (int32 RespIdx = 0; RespIdx < ResponseCards->Num(); ++RespIdx)
				{
					FString RespId;
					const TSharedPtr<FJsonValue>& RespVal = (*ResponseCards)[RespIdx];
					const bool bRespOk = RespVal.IsValid() && RespVal->Type == EJson::String && RespVal->TryGetString(RespId) && !RespId.IsEmpty();
					if (TestTrue(FString::Printf(TEXT("%s.responseCardIds[%d] 应为非空字符串"), *Ctx, RespIdx), bRespOk))
					{
						TestTrue(FString::Printf(TEXT("%s 引用的响应牌 %s 必须存在"), *Ctx, *RespId), CardIds.Contains(RespId));
					}
				}
			}

			const TArray<TSharedPtr<FJsonValue>>* Effects = nullptr;
			if (RequireArrayField(*this, *Obj, TEXT("effects"), Ctx, Effects, true))
			{
				for (int32 EffIdx = 0; EffIdx < Effects->Num(); ++EffIdx)
				{
					const TSharedPtr<FJsonObject>* EffObj = nullptr;
					const FString EffCtx = FString::Printf(TEXT("%s.effects[%d]"), *Ctx, EffIdx);
					if (TestTrue(FString::Printf(TEXT("%s 应为对象"), *EffCtx), (*Effects)[EffIdx].IsValid() && (*Effects)[EffIdx]->Type == EJson::Object && (*Effects)[EffIdx]->TryGetObject(EffObj)))
					{
						ValidateEffectEntry(*this, *EffObj, EffCtx, RegisteredHandlers, CardIds, ValidSuits);
					}
				}
			}

			// grantedSkillId 选填但若出现必须为字符串；非空时必须指向已定义技能
			if ((*Obj)->HasField(TEXT("grantedSkillId")))
			{
				if (RequireStringField(*this, *Obj, TEXT("grantedSkillId"), Ctx, GrantedSkillId, true) && !GrantedSkillId.IsEmpty())
				{
					TestTrue(FString::Printf(TEXT("装备牌 %s 引用的技能 %s 必须存在"), *CardId, *GrantedSkillId), SkillIds.Contains(GrantedSkillId));
				}
			}
		}
	}
	TestTrue(TEXT("演武牌集应覆盖延时判定牌"), CardSubCategories.Contains(TEXT("DelayedJudgment")));
	TestTrue(TEXT("演武牌集应覆盖普通判定牌"), CardSubCategories.Contains(TEXT("ImmediateJudgment")));
	TestTrue(TEXT("演武牌集应覆盖纯属性装备"), CardSubCategories.Contains(TEXT("OffensiveMount")));
	TestTrue(TEXT("演武牌集应覆盖触发型武器装备"), CardSubCategories.Contains(TEXT("Weapon")));

	// 6. 校验牌表全量必填字段、卡牌引用、花色、点数 1..13、份数 > 0 以及总牌数核对
	TSet<FString> DeckIds;
	const TArray<TSharedPtr<FJsonValue>>* DecksArray = nullptr;
	if (RequireArrayField(*this, DecksRoot, TEXT("decks"), TEXT("Decks(demo_deck.json)"), DecksArray, true))
	{
		for (int32 Idx = 0; Idx < DecksArray->Num(); ++Idx)
		{
			const TSharedPtr<FJsonObject>* Obj = nullptr;
			if (!TestTrue(FString::Printf(TEXT("decks[%d] 应为对象"), Idx), (*DecksArray)[Idx].IsValid() && (*DecksArray)[Idx]->Type == EJson::Object && (*DecksArray)[Idx]->TryGetObject(Obj)))
			{
				continue;
			}
			FString DeckId, Name, Version;
			bool bShuffle = false, bAllowRecycle = false;
			int32 ExpectedTotal = 0;
			if (RequireStringField(*this, *Obj, TEXT("deckId"), FString::Printf(TEXT("牌表[%d]"), Idx), DeckId))
			{
				AddUniqueId(*this, DeckIds, DeckId, TEXT("牌表"));
			}
			const FString Ctx = FString::Printf(TEXT("牌表 %s"), DeckId.IsEmpty() ? *FString::FromInt(Idx) : *DeckId);
			RequireStringField(*this, *Obj, TEXT("name"), Ctx, Name);
			RequireStringField(*this, *Obj, TEXT("version"), Ctx, Version);
			RequireBoolField(*this, *Obj, TEXT("shuffle"), Ctx, bShuffle);
			RequireBoolField(*this, *Obj, TEXT("allowDiscardRecycle"), Ctx, bAllowRecycle);
			if (RequireIntField(*this, *Obj, TEXT("expectedTotalCount"), Ctx, ExpectedTotal))
			{
				TestTrue(FString::Printf(TEXT("%s.expectedTotalCount 应大于 0"), *Ctx), ExpectedTotal > 0);
			}

			int32 ActualTotal = 0;
			const TArray<TSharedPtr<FJsonValue>>* Entries = nullptr;
			if (RequireArrayField(*this, *Obj, TEXT("entries"), Ctx, Entries, true))
			{
				for (int32 EntryIdx = 0; EntryIdx < Entries->Num(); ++EntryIdx)
				{
					const TSharedPtr<FJsonObject>* EntryObj = nullptr;
					const FString EntryCtx = FString::Printf(TEXT("%s.entries[%d]"), *Ctx, EntryIdx);
					if (!TestTrue(FString::Printf(TEXT("%s 应为对象"), *EntryCtx), (*Entries)[EntryIdx].IsValid() && (*Entries)[EntryIdx]->Type == EJson::Object && (*Entries)[EntryIdx]->TryGetObject(EntryObj)))
					{
						continue;
					}
					FString EntryCardId, Suit;
					int32 Rank = 0, Count = 0;
					if (RequireStringField(*this, *EntryObj, TEXT("cardId"), EntryCtx, EntryCardId))
					{
						TestTrue(FString::Printf(TEXT("%s 引用的卡牌 %s 必须存在"), *EntryCtx, *EntryCardId), CardIds.Contains(EntryCardId));
					}
					if (RequireStringField(*this, *EntryObj, TEXT("suit"), EntryCtx, Suit))
					{
						TestTrue(FString::Printf(TEXT("%s 的花色 %s 必须合法"), *EntryCtx, *Suit), ValidSuits.Contains(Suit));
					}
					if (RequireIntField(*this, *EntryObj, TEXT("rank"), EntryCtx, Rank))
					{
						TestTrue(FString::Printf(TEXT("%s 的点数 %d 应在 1..13 内"), *EntryCtx, Rank), Rank >= 1 && Rank <= 13);
					}
					if (RequireIntField(*this, *EntryObj, TEXT("count"), EntryCtx, Count))
					{
						TestTrue(FString::Printf(TEXT("%s 的份数 %d 应大于 0"), *EntryCtx, Count), Count > 0);
						ActualTotal += Count;
					}
				}
			}
			TestEqual(FString::Printf(TEXT("%s 展开总牌数应与 expectedTotalCount 一致"), *Ctx), ActualTotal, ExpectedTotal);
		}
	}

	// 7. 校验英雄全量必填字段、体力边界与技能引用
	TSet<FString> HeroIds;
	const TArray<TSharedPtr<FJsonValue>>* HeroesArray = nullptr;
	if (RequireArrayField(*this, HeroesRoot, TEXT("heroes"), TEXT("Heroes(demo_heroes.json)"), HeroesArray, true))
	{
		for (int32 Idx = 0; Idx < HeroesArray->Num(); ++Idx)
		{
			const TSharedPtr<FJsonObject>* Obj = nullptr;
			if (!TestTrue(FString::Printf(TEXT("heroes[%d] 应为对象"), Idx), (*HeroesArray)[Idx].IsValid() && (*HeroesArray)[Idx]->Type == EJson::Object && (*HeroesArray)[Idx]->TryGetObject(Obj)))
			{
				continue;
			}
			FString HeroId, Name;
			int32 MaxHp = 0, InitialHp = 0;
			bool bEnabled = false;
			if (RequireStringField(*this, *Obj, TEXT("heroId"), FString::Printf(TEXT("英雄[%d]"), Idx), HeroId))
			{
				AddUniqueId(*this, HeroIds, HeroId, TEXT("英雄"));
			}
			const FString Ctx = FString::Printf(TEXT("英雄 %s"), HeroId.IsEmpty() ? *FString::FromInt(Idx) : *HeroId);
			RequireStringField(*this, *Obj, TEXT("name"), Ctx, Name);
			if (RequireIntField(*this, *Obj, TEXT("maxHp"), Ctx, MaxHp))
			{
				TestTrue(FString::Printf(TEXT("%s.maxHp 应大于 0"), *Ctx), MaxHp > 0);
			}
			if (RequireIntField(*this, *Obj, TEXT("initialHp"), Ctx, InitialHp))
			{
				TestTrue(FString::Printf(TEXT("%s.initialHp 应在 1..maxHp 内"), *Ctx), InitialHp >= 1 && InitialHp <= MaxHp);
			}
			RequireBoolField(*this, *Obj, TEXT("enabled"), Ctx, bEnabled);

			const TArray<TSharedPtr<FJsonValue>>* InnateSkills = nullptr;
			if (RequireArrayField(*this, *Obj, TEXT("innateSkillIds"), Ctx, InnateSkills))
			{
				for (int32 SkillIdx = 0; SkillIdx < InnateSkills->Num(); ++SkillIdx)
				{
					FString RefSkillId;
					const TSharedPtr<FJsonValue>& SkillVal = (*InnateSkills)[SkillIdx];
					const bool bSkillOk = SkillVal.IsValid() && SkillVal->Type == EJson::String && SkillVal->TryGetString(RefSkillId) && !RefSkillId.IsEmpty();
					if (TestTrue(FString::Printf(TEXT("%s.innateSkillIds[%d] 应为非空字符串"), *Ctx, SkillIdx), bSkillOk))
					{
						TestTrue(FString::Printf(TEXT("%s 引用的技能 %s 必须存在"), *Ctx, *RefSkillId), SkillIds.Contains(RefSkillId));
					}
				}
			}
		}
	}

	// 8. 校验主印全量必填字段、等级边界、同名策略与授予技能引用
	const TSet<FString> ValidDuplicatePolicies = { TEXT("Reject"), TEXT("Merge"), TEXT("Independent") };
	TSet<FString> MainSealIds;
	const TArray<TSharedPtr<FJsonValue>>* MainSealsArray = nullptr;
	if (RequireArrayField(*this, MainSealsRoot, TEXT("mainSeals"), TEXT("MainSeals(demo_main_seals.json)"), MainSealsArray, true))
	{
		for (int32 Idx = 0; Idx < MainSealsArray->Num(); ++Idx)
		{
			const TSharedPtr<FJsonObject>* Obj = nullptr;
			if (!TestTrue(FString::Printf(TEXT("mainSeals[%d] 应为对象"), Idx), (*MainSealsArray)[Idx].IsValid() && (*MainSealsArray)[Idx]->Type == EJson::Object && (*MainSealsArray)[Idx]->TryGetObject(Obj)))
			{
				continue;
			}
			FString SealId, Name, DuplicatePolicy, ExclusiveGroup;
			int32 Level = 0, MaxLevel = 0;
			bool bEnabled = false;
			if (RequireStringField(*this, *Obj, TEXT("sealId"), FString::Printf(TEXT("主印[%d]"), Idx), SealId))
			{
				AddUniqueId(*this, MainSealIds, SealId, TEXT("主印"));
			}
			const FString Ctx = FString::Printf(TEXT("主印 %s"), SealId.IsEmpty() ? *FString::FromInt(Idx) : *SealId);
			RequireStringField(*this, *Obj, TEXT("name"), Ctx, Name);
			if (RequireIntField(*this, *Obj, TEXT("level"), Ctx, Level))
			{
				TestTrue(FString::Printf(TEXT("%s.level 应 >= 1"), *Ctx), Level >= 1);
			}
			if (RequireIntField(*this, *Obj, TEXT("maxLevel"), Ctx, MaxLevel))
			{
				TestTrue(FString::Printf(TEXT("%s.maxLevel 应 >= level"), *Ctx), MaxLevel >= Level);
			}
			if (RequireStringField(*this, *Obj, TEXT("duplicatePolicy"), Ctx, DuplicatePolicy))
			{
				TestTrue(FString::Printf(TEXT("%s.duplicatePolicy(%s) 应属于合法枚举"), *Ctx, *DuplicatePolicy), ValidDuplicatePolicies.Contains(DuplicatePolicy));
			}
			RequireStringField(*this, *Obj, TEXT("exclusiveGroup"), Ctx, ExclusiveGroup, true);
			RequireBoolField(*this, *Obj, TEXT("enabled"), Ctx, bEnabled);

			const TArray<TSharedPtr<FJsonValue>>* GrantedSkills = nullptr;
			if (RequireArrayField(*this, *Obj, TEXT("grantedSkillIds"), Ctx, GrantedSkills, true))
			{
				for (int32 SkillIdx = 0; SkillIdx < GrantedSkills->Num(); ++SkillIdx)
				{
					FString RefSkillId;
					const TSharedPtr<FJsonValue>& SkillVal = (*GrantedSkills)[SkillIdx];
					const bool bSkillOk = SkillVal.IsValid() && SkillVal->Type == EJson::String && SkillVal->TryGetString(RefSkillId) && !RefSkillId.IsEmpty();
					if (TestTrue(FString::Printf(TEXT("%s.grantedSkillIds[%d] 应为非空字符串"), *Ctx, SkillIdx), bSkillOk))
					{
						TestTrue(FString::Printf(TEXT("%s 授予的技能 %s 必须存在"), *Ctx, *RefSkillId), SkillIds.Contains(RefSkillId));
					}
				}
			}
		}
	}

	// 9. 校验辅印全量必填字段与四类八字段修正契约（与 Step 23 命名对齐）
	const TSet<FString> ValidModifierKinds = {
		TEXT("Probability"),
		TEXT("NumericParam"),
		TEXT("QuotaCostCondition"),
		TEXT("AppendedSubEffect")
	};
	TSet<FString> SupportSealIds;
	TSet<FString> ModifierIds;
	TSet<FString> CoveredModifierKinds;
	bool bVerifiedShieldDrawOne = false;

	const TArray<TSharedPtr<FJsonValue>>* SupportSealsArray = nullptr;
	if (RequireArrayField(*this, SupportSealsRoot, TEXT("supportSeals"), TEXT("SupportSeals(demo_support_seals.json)"), SupportSealsArray, true))
	{
		for (int32 Idx = 0; Idx < SupportSealsArray->Num(); ++Idx)
		{
			const TSharedPtr<FJsonObject>* Obj = nullptr;
			if (!TestTrue(FString::Printf(TEXT("supportSeals[%d] 应为对象"), Idx), (*SupportSealsArray)[Idx].IsValid() && (*SupportSealsArray)[Idx]->Type == EJson::Object && (*SupportSealsArray)[Idx]->TryGetObject(Obj)))
			{
				continue;
			}
			FString SealId, Name, ExclusiveGroup;
			int32 Level = 0, MaxLevel = 0;
			bool bEnabled = false;
			if (RequireStringField(*this, *Obj, TEXT("sealId"), FString::Printf(TEXT("辅印[%d]"), Idx), SealId))
			{
				AddUniqueId(*this, SupportSealIds, SealId, TEXT("辅印"));
			}
			const FString Ctx = FString::Printf(TEXT("辅印 %s"), SealId.IsEmpty() ? *FString::FromInt(Idx) : *SealId);
			RequireStringField(*this, *Obj, TEXT("name"), Ctx, Name);
			if (RequireIntField(*this, *Obj, TEXT("level"), Ctx, Level))
			{
				TestTrue(FString::Printf(TEXT("%s.level 应 >= 1"), *Ctx), Level >= 1);
			}
			if (RequireIntField(*this, *Obj, TEXT("maxLevel"), Ctx, MaxLevel))
			{
				TestTrue(FString::Printf(TEXT("%s.maxLevel 应 >= level"), *Ctx), MaxLevel >= Level);
			}
			RequireStringField(*this, *Obj, TEXT("exclusiveGroup"), Ctx, ExclusiveGroup, true);
			RequireBoolField(*this, *Obj, TEXT("enabled"), Ctx, bEnabled);

			const TArray<TSharedPtr<FJsonValue>>* Modifiers = nullptr;
			if (RequireArrayField(*this, *Obj, TEXT("modifiers"), Ctx, Modifiers, true))
			{
				for (int32 ModIdx = 0; ModIdx < Modifiers->Num(); ++ModIdx)
				{
					const TSharedPtr<FJsonObject>* ModObj = nullptr;
					const FString ModIndexCtx = FString::Printf(TEXT("%s.modifiers[%d]"), *Ctx, ModIdx);
					if (!TestTrue(FString::Printf(TEXT("%s 应为对象"), *ModIndexCtx), (*Modifiers)[ModIdx].IsValid() && (*Modifiers)[ModIdx]->Type == EJson::Object && (*Modifiers)[ModIdx]->TryGetObject(ModObj)))
					{
						continue;
					}

					// 保留辅印八字段外层结构，确保无缺项也无随意增殖的外层键
					TestEqual(FString::Printf(TEXT("%s 外层字段数应严格为 8"), *ModIndexCtx), (*ModObj)->Values.Num(), 8);

					FString ModifierId, Scope, Target, Kind, Parameter, Op;
					int32 Priority = 0;
					if (RequireStringField(*this, *ModObj, TEXT("modifierId"), ModIndexCtx, ModifierId))
					{
						AddUniqueId(*this, ModifierIds, ModifierId, TEXT("辅印修正"));
					}
					const FString ModCtx = ModifierId.IsEmpty() ? ModIndexCtx : FString::Printf(TEXT("辅印修正 %s"), *ModifierId);

					RequireStringField(*this, *ModObj, TEXT("scope"), ModCtx, Scope);
					if (RequireStringField(*this, *ModObj, TEXT("target"), ModCtx, Target))
					{
						TestTrue(FString::Printf(TEXT("%s 引用的目标技能 %s 必须存在"), *ModCtx, *Target), SkillIds.Contains(Target));
					}
					if (RequireStringField(*this, *ModObj, TEXT("kind"), ModCtx, Kind))
					{
						TestTrue(FString::Printf(TEXT("%s.kind(%s) 应属于合法四类修正枚举"), *ModCtx, *Kind), ValidModifierKinds.Contains(Kind));
						CoveredModifierKinds.Add(Kind);
					}
					RequireStringField(*this, *ModObj, TEXT("parameter"), ModCtx, Parameter);
					RequireStringField(*this, *ModObj, TEXT("op"), ModCtx, Op);
					RequireIntField(*this, *ModObj, TEXT("priority"), ModCtx, Priority);

					if (Kind == TEXT("AppendedSubEffect"))
					{
						const TSharedPtr<FJsonObject>* SubEffectVal = nullptr;
						if (RequireObjectField(*this, *ModObj, TEXT("value"), ModCtx, SubEffectVal))
						{
							const FString SubCtx = FString::Printf(TEXT("%s.value"), *ModCtx);
							FString TriggerTiming, SubHandlerId;
							RequireStringField(*this, *SubEffectVal, TEXT("triggerTiming"), SubCtx, TriggerTiming);
							ValidateEffectEntry(*this, *SubEffectVal, SubCtx, RegisteredHandlers, CardIds, ValidSuits);

							if (ModifierId == TEXT("MOD_DEMO_ON_SHIELD_DRAW"))
							{
								(*SubEffectVal)->TryGetStringField(TEXT("handlerId"), SubHandlerId);
								const TSharedPtr<FJsonObject>* SubParams = nullptr;
								int32 DrawCount = 0;
								const bool bParamsOk = (*SubEffectVal)->TryGetObjectField(TEXT("params"), SubParams) &&
									SubParams != nullptr && (*SubParams).IsValid() &&
									RequireIntField(*this, *SubParams, TEXT("DrawCount"), SubCtx, DrawCount);
								TestEqual(TEXT("追摸辅印触发时点应为 OnSuccess"), TriggerTiming, FString(TEXT("OnSuccess")));
								TestEqual(TEXT("追摸辅印处理器应为 EFF_DRAW_CARDS"), SubHandlerId, FString(TEXT("EFF_DRAW_CARDS")));
								TestTrue(TEXT("追摸辅印必须明确表达追加摸 1 张牌（DrawCount == 1）"), bParamsOk && DrawCount == 1);
								bVerifiedShieldDrawOne = bParamsOk && TriggerTiming == TEXT("OnSuccess") && SubHandlerId == TEXT("EFF_DRAW_CARDS") && DrawCount == 1;
							}
						}
					}
					else if (!Kind.IsEmpty())
					{
						int32 NumericValue = 0;
						RequireIntField(*this, *ModObj, TEXT("value"), ModCtx, NumericValue);
					}
				}
			}
		}
	}
	TestTrue(TEXT("演武辅印应覆盖概率修正（Probability）"), CoveredModifierKinds.Contains(TEXT("Probability")));
	TestTrue(TEXT("演武辅印应覆盖数值参数修正（NumericParam）"), CoveredModifierKinds.Contains(TEXT("NumericParam")));
	TestTrue(TEXT("演武辅印应覆盖限次/费用/条件修正（QuotaCostCondition）"), CoveredModifierKinds.Contains(TEXT("QuotaCostCondition")));
	TestTrue(TEXT("演武辅印应覆盖追加子效果修正（AppendedSubEffect）"), CoveredModifierKinds.Contains(TEXT("AppendedSubEffect")));
	TestTrue(TEXT("应存在并验证追摸辅印 MOD_DEMO_ON_SHIELD_DRAW 的摸 1 张牌契约"), bVerifiedShieldDrawOne);

	return !HasAnyErrors();
}
