// 版权与工程归属：HeroKill
// 职责：为 Step 27 测试提供共用隔离目录、标准夹具快照（含正式 4/5 星辅印与禁用印）与完整有效经济 JSON 生成器。
// 依赖：HeroKillCore 对局与印定义、HeroKillData 养成配置与存储服务。
// 生命周期边界：仅限 HeroKillTests 自动化用例使用，全部存储均落在 Saved/TempS27Tests 隔离目录。

#pragma once

#include "CoreMinimal.h"
#include "Battle/HeroKillBattle.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformFileManager.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"
#include "StaticData/HeroKillProgressionConfig.h"
#include "Storage/HeroKillStorageService.h"

namespace HeroKillS27TestInternal
{
	struct FScopedS27TempDir
	{
		FString DirPath;
		explicit FScopedS27TempDir(const TCHAR* Prefix)
		{
			DirPath = FPaths::Combine(
				FPaths::ProjectSavedDir(),
				TEXT("TempS27Tests"),
				FString::Printf(TEXT("%s_%s"), Prefix, *FGuid::NewGuid().ToString(EGuidFormats::Digits)));
			IFileManager::Get().MakeDirectory(*DirPath, true);
		}
		~FScopedS27TempDir()
		{
			TArray<FString> Files;
			IFileManager::Get().FindFilesRecursive(Files, *DirPath, TEXT("*"), true, false);
			IPlatformFile& PlatformFile = FPlatformFileManager::Get().GetPlatformFile();
			for (const FString& File : Files)
			{
				PlatformFile.SetReadOnly(*File, false);
			}
			IFileManager::Get().DeleteDirectory(*DirPath, false, true);
		}
	};

	inline FHeroKillStorageOptions MakeS27Options(const FString& RootDir)
	{
		FHeroKillStorageOptions Opts;
		Opts.StorageRootDir = RootDir;
		Opts.LockRetryCount = 2;
		Opts.LockRetryBaseDelayMs = 10;
		Opts.bAutoBackupOnWrite = true;
		return Opts;
	}

	inline FHeroKillGameDataSnapshot MakeS27Snapshot()
	{
		FHeroKillGameDataSnapshot Snap;
		Snap.RuleSetId = TEXT("S27_RULES");
		Snap.ContentVersion = TEXT("0.2.0");

		FHeroKillHeroDefinition Hero;
		Hero.HeroId = TEXT("HERO_S27_A");
		Hero.Name = TEXT("测试将甲");
		Hero.Faction = TEXT("君");
		Hero.Gender = EHeroKillGender::Male;
		Hero.InitialHp = 4;
		Hero.MaxHp = 4;
		Hero.MainSealSlotCount = 2;
		Hero.SupportSealSlotCount = 2;
		Hero.InnateSkillIds = { TEXT("SKILL_INNATE_A") };
		Hero.bEnabled = true;
		Snap.HeroesById.Add(Hero.HeroId, Hero);

		FHeroKillHeroDefinition HeroB = Hero;
		HeroB.HeroId = TEXT("HERO_S27_B");
		HeroB.Name = TEXT("测试将乙");
		HeroB.Faction = TEXT("臣");
		Snap.HeroesById.Add(HeroB.HeroId, HeroB);

		FHeroKillHeroDefinition HeroC = Hero;
		HeroC.HeroId = TEXT("HERO_S27_C");
		HeroC.Name = TEXT("测试将丙");
		HeroC.Faction = TEXT("君");
		Snap.HeroesById.Add(HeroC.HeroId, HeroC);

		FHeroKillSkillDefinition InnateSkill;
		InnateSkill.SkillId = TEXT("SKILL_INNATE_A");
		InnateSkill.Name = TEXT("测试自带技");
		InnateSkill.TriggerMode = EHeroKillSkillTriggerMode::OptionalTrigger;
		InnateSkill.ListenTiming = TEXT("OnS27OfficialTest");
		InnateSkill.TargetRule = TEXT("Self");
		InnateSkill.bAskBeforeRoll = true;
		InnateSkill.BaseProbBp = 1000;
		InnateSkill.bEnabled = true;
		FHeroKillEffectSpec DrawEff;
		DrawEff.HandlerId = TEXT("EFF_DRAW_CARDS");
		DrawEff.Params.Add(TEXT("DrawCount"), FHeroKillEffectParamValue::MakeInt(1));
		InnateSkill.Effects.Add(DrawEff);
		Snap.SkillsById.Add(InnateSkill.SkillId, InnateSkill);

		FHeroKillSkillDefinition MainSkill;
		MainSkill.SkillId = TEXT("SKILL_MAIN_B");
		MainSkill.SourceCategory = EHeroKillSkillDefSource::MainSeal;
		MainSkill.bEnabled = true;
		Snap.SkillsById.Add(MainSkill.SkillId, MainSkill);

		FHeroKillMainSealDefinition MainNormal;
		MainNormal.SealId = TEXT("MSEAL_B");
		MainNormal.Name = TEXT("普通主印");
		MainNormal.Star = 3;
		MainNormal.MaxLevel = 3;
		MainNormal.GrantedSkillIds = { TEXT("SKILL_MAIN_B") };
		MainNormal.DuplicatePolicy = EHeroKillSameNameConflictPolicy::Independent;
		MainNormal.Levels.Add({ 1 });
		Snap.MainSealsById.Add(MainNormal.SealId, MainNormal);

		FHeroKillMainSealDefinition MainExclusive = MainNormal;
		MainExclusive.SealId = TEXT("MSEAL_EX");
		MainExclusive.bInnateExclusive = true;
		Snap.MainSealsById.Add(MainExclusive.SealId, MainExclusive);

		FHeroKillMainSealDefinition MainDupInnate = MainNormal;
		MainDupInnate.SealId = TEXT("MSEAL_DUP_INNATE");
		MainDupInnate.GrantedSkillIds = { TEXT("SKILL_INNATE_A") };
		Snap.MainSealsById.Add(MainDupInnate.SealId, MainDupInnate);

		FHeroKillSupportSealDefinition SupStar1;
		SupStar1.SealId = TEXT("SSEAL_GREED_1");
		SupStar1.Name = TEXT("杀之贪一星");
		SupStar1.Star = 1;
		SupStar1.SupportGroupId = TEXT("SUP_GREED");
		SupStar1.MaxLevel = 3;
		SupStar1.DuplicatePolicy = EHeroKillSameNameConflictPolicy::Independent;
		SupStar1.Levels.Add({ 1 });
		SupStar1.Modifiers.AddDefaulted();
		SupStar1.Modifiers[0].ModifierId = TEXT("MOD_GREED");
		SupStar1.Modifiers[0].Scope = EHeroKillSealBindingScope::Target;
		SupStar1.Modifiers[0].TargetSkillId = TEXT("SKILL_MAIN_B");
		Snap.SupportSealsById.Add(SupStar1.SealId, SupStar1);

		FHeroKillSupportSealDefinition SupStar2 = SupStar1;
		SupStar2.SealId = TEXT("SSEAL_GREED_2");
		SupStar2.Star = 2;
		Snap.SupportSealsById.Add(SupStar2.SealId, SupStar2);

		FHeroKillSupportSealDefinition SupFourStar = SupStar1;
		SupFourStar.SealId = TEXT("SSEAL_FOUR_STAR");
		SupFourStar.Name = TEXT("正式四星辅印");
		SupFourStar.Star = 4;
		SupFourStar.SupportGroupId = TEXT("SUP_FOUR_STAR");
		Snap.SupportSealsById.Add(SupFourStar.SealId, SupFourStar);

		FHeroKillSupportSealDefinition SupOfficialAct = SupStar1;
		SupOfficialAct.SealId = TEXT("SSEAL_OFFICIAL_ACT");
		SupOfficialAct.Name = TEXT("正式五星独立辅印");
		SupOfficialAct.Star = 5;
		SupOfficialAct.SupportGroupId = TEXT("SUP_OFF_ACT");
		SupOfficialAct.Modifiers[0].ModifierId = TEXT("MOD_OFF_ACT_PROB");
		SupOfficialAct.Modifiers[0].Scope = EHeroKillSealBindingScope::Owner;
		SupOfficialAct.Modifiers[0].TargetSkillId = TEXT("SKILL_INNATE_A");
		SupOfficialAct.Modifiers[0].Kind = EHeroKillSealModifierKind::Probability;
		SupOfficialAct.Modifiers[0].Op = EHeroKillSealModifierOp::AddBp;
		SupOfficialAct.Modifiers[0].Parameter = TEXT("BaseProbBp");
		SupOfficialAct.Modifiers[0].Value = FHeroKillSealModifierValue::MakeInt(100);
		Snap.SupportSealsById.Add(SupOfficialAct.SealId, SupOfficialAct);

		FHeroKillSupportSealDefinition SupOrphan = SupStar1;
		SupOrphan.SealId = TEXT("SSEAL_ORPHAN");
		SupOrphan.SupportGroupId = TEXT("SUP_ORPHAN");
		SupOrphan.Modifiers[0].Scope = EHeroKillSealBindingScope::Owner;
		SupOrphan.Modifiers[0].TargetSkillId = TEXT("SKILL_MAIN_B");
		Snap.SupportSealsById.Add(SupOrphan.SealId, SupOrphan);

		FHeroKillSupportSealDefinition SupDisabled = SupStar1;
		SupDisabled.SealId = TEXT("SSEAL_DISABLED");
		SupDisabled.SupportGroupId = TEXT("SUP_DISABLED");
		SupDisabled.bEnabled = false;
		Snap.SupportSealsById.Add(SupDisabled.SealId, SupDisabled);

		return Snap;
	}

	inline FHeroKillBattleStartRequest MakeS27BattleRequest(
		const FHeroKillGameDataSnapshot& Snap,
		EHeroKillLoadoutMode Mode,
		int32 Star,
		int32 Level,
		const TArray<FHeroKillSealSlot>& Seat0Slots)
	{
		FHeroKillBattleStartRequest Req;
		Req.BattleId = 1ULL;
		Req.BattleSeed = 12345ULL;
		Req.RuleSetId = Snap.RuleSetId;
		Req.ContentVersion = Snap.ContentVersion;
		Req.LoadoutMode = Mode;
		Req.OpeningCardsPerSeat = 1;
		Req.DrawPerTurn = 1;
		Req.SkillsById = Snap.SkillsById;
		Req.MainSealsById = Snap.MainSealsById;
		Req.SupportSealsById = Snap.SupportSealsById;
		Req.Seat0Hero = *Snap.HeroesById.Find(TEXT("HERO_S27_A"));
		Req.Seat1Hero = *Snap.HeroesById.Find(TEXT("HERO_S27_B"));
		Req.Seat0HeroStar = Star;
		Req.Seat0HeroLevel = Level;
		Req.Seat1HeroStar = Star;
		Req.Seat1HeroLevel = Level;
		Req.Seat0Seals = Seat0Slots;

		FHeroKillCardDefinition Dummy;
		Dummy.CardId = TEXT("__S27_DUMMY__");
		Dummy.Name = TEXT("占位牌");
		Dummy.Category = EHeroKillCardCategory::Basic;
		Dummy.bEnabled = true;
		Req.CardsById.Add(Dummy.CardId, Dummy);

		FHeroKillDeckEntry Entry;
		Entry.CardId = Dummy.CardId;
		Entry.Suit = EHeroKillCardSuit::Spade;
		FHeroKillCardRank::TryCreatePhysical(1, Entry.Rank);
		Entry.Count = 8;
		Req.Deck.DeckId = TEXT("__S27_DECK__");
		Req.Deck.Name = TEXT("占位牌表");
		Req.Deck.Version = Snap.ContentVersion;
		Req.Deck.Entries.Add(Entry);
		Req.Deck.ExpectedTotalCount = 8;
		Req.Deck.bShuffle = false;
		return Req;
	}

	/** 构建满足全部严格校验规则的完整养成经济 JSON（含可选单变量篡改参数供负例测试）。 */
	inline FString BuildValidProgressionJson(
		bool bOmitMin4To5Recipe = false,
		int64 Jun1To2Shards = 20,
		bool bDuplicateJun1To2Mat = false,
		bool bWrongFactionInJun1To2 = false,
		bool bUseLegacySingleMatWrongFaction = false,
		const FString& Tier0CandidateDrop = TEXT("MSEAL_B"))
	{
		const TCHAR* Factions[3] = { TEXT("君"), TEXT("臣"), TEXT("民") };
		const TCHAR* Codes[3] = { TEXT("JUN"), TEXT("CHEN"), TEXT("MIN") };
		FString Json = TEXT("{\"contentVersion\":\"0.2.0-valid\",\"materials\":[");
		bool bFirst = true;
		for (int32 f = 0; f < 3; ++f)
		{
			for (int32 t = 1; t <= 3; ++t)
			{
				if (!bFirst) Json += TEXT(",");
				bFirst = false;
				Json += FString::Printf(TEXT("{\"materialId\":\"MAT_%s_T%d\",\"name\":\"材料%s%d\",\"faction\":\"%s\",\"tier\":%d}"),
					Codes[f], t, Factions[f], t, Factions[f], t);
			}
		}
		auto AppendCosts = [&Json](const TCHAR* Key)
		{
			Json += FString::Printf(TEXT("],\"%s\":["), Key);
			for (int32 lv = 2; lv <= 50; ++lv)
			{
				if (lv > 2) Json += TEXT(",");
				const TCHAR* Cur = (lv <= 35) ? TEXT("Gold") : TEXT("Ingot");
				Json += FString::Printf(TEXT("{\"targetLevel\":%d,\"currency\":\"%s\",\"amount\":%d}"), lv, Cur, lv * 10);
			}
		};
		AppendCosts(TEXT("heroLevelUpCosts"));
		AppendCosts(TEXT("supportLevelUpCosts"));
		Json += TEXT("],\"detachIngotFees\":[{\"star\":1,\"ingotFee\":10},{\"star\":2,\"ingotFee\":20},{\"star\":3,\"ingotFee\":40},{\"star\":4,\"ingotFee\":80},{\"star\":5,\"ingotFee\":150}],\"heroStarUpRules\":[");
		static const int64 Shards[4] = { 20, 50, 120, 250 };
		bFirst = true;
		for (int32 f = 0; f < 3; ++f)
		{
			for (int32 s = 1; s <= 4; ++s)
			{
				if (bOmitMin4To5Recipe && f == 2 && s == 4) continue;
				if (!bFirst) Json += TEXT(",");
				bFirst = false;
				const int64 RuleShards = (f == 0 && s == 1) ? Jun1To2Shards : Shards[s - 1];
				const FString MatId = (bWrongFactionInJun1To2 && f == 0 && s == 1)
					? FString(TEXT("MAT_CHEN_T1"))
					: FString::Printf(TEXT("MAT_%s_T1"), Codes[f]);
				if (bUseLegacySingleMatWrongFaction && f == 0 && s == 1)
				{
					Json += FString::Printf(TEXT("{\"faction\":\"%s\",\"fromStar\":%d,\"toStar\":%d,\"goldCost\":100,\"requiredHeroShards\":%lld,\"requiredMaterialId\":\"MAT_CHEN_T1\",\"requiredMaterialCount\":2}"),
						Factions[f], s, s + 1, RuleShards);
				}
				else if (bDuplicateJun1To2Mat && f == 0 && s == 1)
				{
					Json += FString::Printf(TEXT("{\"faction\":\"%s\",\"fromStar\":%d,\"toStar\":%d,\"goldCost\":100,\"requiredHeroShards\":%lld,\"requiredMaterials\":[{\"materialId\":\"%s\",\"count\":4},{\"materialId\":\"%s\",\"count\":4}]}"),
						Factions[f], s, s + 1, RuleShards, *MatId, *MatId);
				}
				else
				{
					Json += FString::Printf(TEXT("{\"faction\":\"%s\",\"fromStar\":%d,\"toStar\":%d,\"goldCost\":100,\"requiredHeroShards\":%lld,\"requiredMaterials\":[{\"materialId\":\"%s\",\"count\":2}]}"),
						Factions[f], s, s + 1, RuleShards, *MatId);
				}
			}
		}
		const FString DropJson = Tier0CandidateDrop.IsEmpty() ? TEXT("") : FString::Printf(TEXT("\"%s\""), *Tier0CandidateDrop);
		Json += FString::Printf(TEXT("],\"shopPrices\":[{\"itemId\":\"MSEAL_B\",\"itemType\":\"MainSeal\",\"star\":3,\"currency\":\"Gold\",\"price\":100}],\"powerDiffRewards\":[{\"minPowerDiff\":-100,\"maxPowerDiff\":100,\"goldReward\":50,\"ingotReward\":10,\"heroShardReward\":5,\"dropMaterialId\":\"MAT_JUN_T1\",\"dropMaterialCount\":1,\"candidateDropSealIds\":[%s]},{\"minPowerDiff\":101,\"maxPowerDiff\":1000,\"goldReward\":100,\"ingotReward\":20,\"heroShardReward\":10,\"dropMaterialId\":\"MAT_JUN_T2\",\"dropMaterialCount\":2,\"candidateDropSealIds\":[]}]}"), *DropJson);
		return Json;
	}
}
