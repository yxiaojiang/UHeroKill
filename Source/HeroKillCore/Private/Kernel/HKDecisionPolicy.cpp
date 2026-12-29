// 职责：按请求种类校验决策字段及来源组合，依赖战斗请求类型，仅在提交写入前只读执行。
#include "Kernel/HKBattleFlowKernel.h"

bool FHKBattleFlowKernel::HasExplicitSourceFields(const FHKFlowDecisionSubmission& Sub, bool bIgnoreActionKey)
{
	return (!bIgnoreActionKey && !Sub.ChosenActionKey.IsEmpty())
		|| Sub.ChosenSourceInstanceId != 0ULL
		|| Sub.ChosenSourceGeneration != 0U;
}

namespace HKDecisionPolicyInternal
{
	/** 按请求种类登记的决策提交来源声明策略；未登记种类默认按最严格纯原生策略拦截。 */
	struct FHKDecisionSourcePolicy
	{
		bool bAllowVirtualConvert = false;
		bool bAllowZeroBackingSource = false;
		bool bActionKeyIsModeSelector = false;
	};

	static FHKDecisionSourcePolicy ResolvePolicy(EHKFlowRequestKind Kind)
	{
		switch (Kind)
		{
		case EHKFlowRequestKind::StrikeDodge:
		case EHKFlowRequestKind::DuelResponseSlash:
		case EHKFlowRequestKind::GroupTrickRespond:
			return { true, false, false };
		case EHKFlowRequestKind::DyingRescue:
		case EHKFlowRequestKind::CollateralStrikeOrYield:
			return { true, true, false };
		case EHKFlowRequestKind::StrikeAfterDodgeChoice:
			return { true, true, true };
		case EHKFlowRequestKind::DamageRevengeChoice:
			return { false, false, true };
		default:
			return { false, false, false };
		}
	}
}

bool FHKBattleFlowKernel::ValidateDecisionSubmissionPolicy(const FHKFlowDecisionSubmission& Sub, FString& OutError, bool bAllowExplicitJudgeSource)
{
	const HKDecisionPolicyInternal::FHKDecisionSourcePolicy Policy = HKDecisionPolicyInternal::ResolvePolicy(Sub.Kind);
	const bool bHasSingleCard = (Sub.ChosenEntityCardId != FHeroKillEntityCard::InvalidEntityCardId);
	const bool bHasCardArray = (Sub.ChosenEntityCardIds.Num() > 0);
	const bool bHasEntityCard = bHasSingleCard || bHasCardArray;
	const bool bHasSource = HasExplicitSourceFields(Sub, Policy.bActionKeyIsModeSelector);

	const bool bGuess = Sub.Kind == EHKFlowRequestKind::GongxinGuessSuit;
	const bool bAssign = Sub.Kind == EHKFlowRequestKind::DirectAssignSelect;
	const bool bSelect = Sub.Kind == EHKFlowRequestKind::LoadoutEffectTargetSelect;
	if (bGuess ? (!Sub.bAccept || !FHeroKillCardAttributeRules::IsConcreteSuit(Sub.ChosenSuit))
		: Sub.ChosenSuit != EHeroKillCardSuit::None)
	{
		OutError = TEXT("仅攻心猜测可以且必须提交四种实体花色之一，保留原请求");
		return false;
	}
	if ((bGuess || bAssign || bSelect) && (bHasEntityCard || Sub.ChosenToken != 0ULL
		|| !Sub.OrderedTokens.IsEmpty() || !Sub.OrderedInstanceIds.IsEmpty()
		|| (bGuess && Sub.ChosenTargetSeat != INDEX_NONE)))
	{
		OutError = TEXT("选择请求混入无关牌、令牌或目标，保留原请求");
		return false;
	}

	if (bHasSingleCard && bHasCardArray)
	{
		OutError = TEXT("禁止同时提交单牌字段与多底牌数组字段，保留原请求");
		return false;
	}
	if (bHasCardArray)
	{
		for (int32 CardId : Sub.ChosenEntityCardIds)
		{
			if (CardId == FHeroKillEntityCard::InvalidEntityCardId)
			{
				OutError = TEXT("多底牌数组包含非法实体牌编号，保留原请求");
				return false;
			}
		}
		const bool bAllowsNonConvertCostArray = (Sub.Kind == EHKFlowRequestKind::DamageRevengeChoice)
			|| (Sub.Kind == EHKFlowRequestKind::WindowSkillConfirm);
		if (!Sub.bUseVirtualConvert && !bAllowsNonConvertCostArray)
		{
			OutError = TEXT("非转化响应禁止提交多底牌数组，保留原请求");
			return false;
		}
	}

	if (Sub.OrderedTokens.Num() > 0 && Sub.OrderedInstanceIds.Num() > 0)
	{
		OutError = TEXT("禁止同时提交令牌序列与裸实例序列，保留原请求");
		return false;
	}
	if (Sub.Kind == EHKFlowRequestKind::StrikeAfterDodgeChoice && Sub.ChosenTargetSeat != INDEX_NONE)
	{
		OutError = TEXT("闪避后分支选择请求禁止夹带无关目标席位，保留原请求");
		return false;
	}
	if (Sub.ChosenTargetSeat != INDEX_NONE && Sub.ChosenTargetSeats.Num() > 0)
	{
		OutError = TEXT("禁止同时提交单目标字段与多目标数组字段，保留原请求");
		return false;
	}
	if (Sub.ChosenTargetSeats.Num() > 0 && Sub.Kind != EHKFlowRequestKind::DirectAssignSelect)
	{
		OutError = TEXT("仅直接分配选择请求允许提交多目标数组，保留原请求");
		return false;
	}

	if (!Sub.bAccept)
	{
		if (Sub.bUseVirtualConvert || Sub.bUseArmorZeroBacking || Sub.bIsLvZhiPoisonKill || bHasSource
			|| bHasEntityCard || Sub.ChosenToken != 0ULL || Sub.ChosenTargetSeat != INDEX_NONE
			|| Sub.ChosenTargetSeats.Num() > 0 || !Sub.OrderedTokens.IsEmpty() || !Sub.OrderedInstanceIds.IsEmpty())
		{
			OutError = TEXT("放弃或取消决策禁止携带牌、令牌、目标、转化、特化或显式来源字段，保留原请求");
			return false;
		}
		return true;
	}

	if (Sub.bUseArmorZeroBacking)
	{
		if (Sub.Kind != EHKFlowRequestKind::StrikeDodge
			|| bHasEntityCard || Sub.ChosenToken != 0ULL
			|| Sub.bUseVirtualConvert || HasExplicitSourceFields(Sub))
		{
			OutError = TEXT("防具零底牌判定禁止跨请求使用或混带实体牌、令牌、转化与来源字段，保留原请求");
			return false;
		}
		return true;
	}

	if (Sub.bIsLvZhiPoisonKill)
	{
		if (Sub.Kind != EHKFlowRequestKind::DyingRescue
			|| Sub.bUseVirtualConvert || HasExplicitSourceFields(Sub))
		{
			OutError = TEXT("鸩杀仅收原生实体药，禁止跨请求使用、声明转化或携带显式来源字段，保留原请求");
			return false;
		}
		return true;
	}

	if (Sub.bUseVirtualConvert)
	{
		if (!Policy.bAllowVirtualConvert)
		{
			OutError = TEXT("当前请求不支持转化声明，保留原请求");
			return false;
		}
		if (!bHasEntityCard)
		{
			OutError = TEXT("零底牌响应禁止声明转化标志，保留原请求");
			return false;
		}
		return true;
	}

	if (bHasEntityCard)
	{
		if (bHasSource && !(bAllowExplicitJudgeSource && Sub.Kind == EHKFlowRequestKind::JudgeModifyCard))
		{
			OutError = TEXT("原生实体响应禁止携带显式来源字段，保留原请求");
			return false;
		}
	}
	else if (bHasSource && !Policy.bAllowZeroBackingSource)
	{
		OutError = TEXT("当前请求无底牌路径不支持显式来源字段，保留原请求");
		return false;
	}

	return true;
}
