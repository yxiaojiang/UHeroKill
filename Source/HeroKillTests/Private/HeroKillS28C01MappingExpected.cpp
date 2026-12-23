// 版权与工程归属：HeroKill
// 职责：冻结 39 英雄、60 技能、11 辅印组、30 牌定义及对象时刻反查的独立期望。
// 依赖：HeroKillS28C01Expected.h。
// 生命周期边界：测试只读静态表，不读取未审正式 JSON，不从运行期快照自证。

#include "HeroKillS28C01Expected.h"

const TArray<FHeroKillS28C01HeroSkillExpect>& HeroKillS28C01_ExpectedHeroSkills()
{
	static TArray<FHeroKillS28C01HeroSkillExpect> Table;
	if (Table.Num() == 0)
	{
		Table.Add({TEXT("时迁"), TEXT("轻敏"), true, TEXT("31B")});
		Table.Add({TEXT("时迁"), TEXT("飞贼"), true, TEXT("31B")});
		Table.Add({TEXT("时迁"), TEXT("神偷"), true, TEXT("31B")});
		Table.Add({TEXT("武松"), TEXT("醉酒"), true, TEXT("31B")});
		Table.Add({TEXT("李世民"), TEXT("控局"), true, TEXT("31B")});
		Table.Add({TEXT("铁木真"), TEXT("骑射"), true, TEXT("31B")});
		Table.Add({TEXT("铁木真"), TEXT("强征"), true, TEXT("31B")});
		Table.Add({TEXT("林冲"), TEXT("豹头"), true, TEXT("31C")});
		Table.Add({TEXT("任桓之"), TEXT("侠胆"), true, TEXT("31C")});
		Table.Add({TEXT("小乔"), TEXT("天香"), true, TEXT("31D")});
		Table.Add({TEXT("小乔"), TEXT("国色"), true, TEXT("31D")});
		Table.Add({TEXT("李逵"), TEXT("复仇"), true, TEXT("31D")});
		Table.Add({TEXT("曹操"), TEXT("奸雄"), true, TEXT("31E")});
		Table.Add({TEXT("褒姒"), TEXT("烽火"), true, TEXT("31E")});
		Table.Add({TEXT("褒姒"), TEXT("治愈"), true, TEXT("31E")});
		Table.Add({TEXT("赵匡胤"), TEXT("释权"), true, TEXT("31E")});
		Table.Add({TEXT("岳飞"), TEXT("武穆"), true, TEXT("31F")});
		Table.Add({TEXT("项羽"), TEXT("霸王"), true, TEXT("31F")});
		Table.Add({TEXT("李自成"), TEXT("鲁莽"), true, TEXT("31F")});
		Table.Add({TEXT("李自成"), TEXT("勇闯"), true, TEXT("31F")});
		Table.Add({TEXT("西施"), TEXT("魅惑"), true, TEXT("31G")});
		Table.Add({TEXT("西施"), TEXT("沉鱼"), true, TEXT("31G")});
		Table.Add({TEXT("陈圆圆"), TEXT("红颜"), true, TEXT("31G")});
		Table.Add({TEXT("陈圆圆"), TEXT("楚楚"), true, TEXT("31G")});
		Table.Add({TEXT("秦琼"), TEXT("反击"), true, TEXT("31H")});
		Table.Add({TEXT("秦琼"), TEXT("门神"), false, TEXT("31H")});
		Table.Add({TEXT("关羽"), TEXT("单骑"), true, TEXT("31H")});
		Table.Add({TEXT("关羽"), TEXT("补刀"), true, TEXT("31H")});
		Table.Add({TEXT("荆轲"), TEXT("刺秦"), true, TEXT("31I")});
		Table.Add({TEXT("荆轲"), TEXT("绝击"), true, TEXT("31I")});
		Table.Add({TEXT("李白"), TEXT("妙笔"), true, TEXT("31I")});
		Table.Add({TEXT("李白"), TEXT("谪仙"), false, TEXT("31I")});
		Table.Add({TEXT("张飞"), TEXT("斗神"), true, TEXT("32B")});
		Table.Add({TEXT("澹台名"), TEXT("傲剑"), true, TEXT("32B")});
		Table.Add({TEXT("杨延昭"), TEXT("天狼"), true, TEXT("32B")});
		Table.Add({TEXT("朱元璋"), TEXT("强运"), true, TEXT("32C")});
		Table.Add({TEXT("宋江"), TEXT("疏财"), true, TEXT("32C")});
		Table.Add({TEXT("刘邦"), TEXT("驭人"), true, TEXT("32C")});
		Table.Add({TEXT("刘彻"), TEXT("威强"), true, TEXT("32D")});
		Table.Add({TEXT("刘彻"), TEXT("睿德"), true, TEXT("32D")});
		Table.Add({TEXT("陈胜"), TEXT("起义"), true, TEXT("32D")});
		Table.Add({TEXT("韩信"), TEXT("兵仙"), true, TEXT("32D")});
		Table.Add({TEXT("韩信"), TEXT("攻心"), true, TEXT("32D")});
		Table.Add({TEXT("程咬金"), TEXT("三板斧"), true, TEXT("32E")});
		Table.Add({TEXT("勾践"), TEXT("隐忍"), true, TEXT("32E")});
		Table.Add({TEXT("勾践"), TEXT("图强"), true, TEXT("32E")});
		Table.Add({TEXT("慕容"), TEXT("蝶魂"), true, TEXT("32E")});
		Table.Add({TEXT("嬴政"), TEXT("集权"), true, TEXT("32F")});
		Table.Add({TEXT("商鞅"), TEXT("变法"), false, TEXT("32F")});
		Table.Add({TEXT("商鞅"), TEXT("法家"), true, TEXT("32F")});
		Table.Add({TEXT("诸葛亮"), TEXT("妙计"), true, TEXT("32F")});
		Table.Add({TEXT("诸葛亮"), TEXT("洞察"), true, TEXT("32F")});
		Table.Add({TEXT("李师师"), TEXT("曼舞"), true, TEXT("32G")});
		Table.Add({TEXT("李师师"), TEXT("红妆"), true, TEXT("32G")});
		Table.Add({TEXT("吕雉"), TEXT("鸩杀"), false, TEXT("32H")});
		Table.Add({TEXT("吕雉"), TEXT("蓄谋"), true, TEXT("32H")});
		Table.Add({TEXT("扁鹊"), TEXT("回春"), true, TEXT("32H")});
		Table.Add({TEXT("扁鹊"), TEXT("疗伤"), true, TEXT("32H")});
		Table.Add({TEXT("虞姬"), TEXT("舍身"), true, TEXT("32I")});
		Table.Add({TEXT("虞姬"), TEXT("诀别"), false, TEXT("32I")});
	}
	return Table;
}

const TArray<FHeroKillS28C01SupportSealExpect>& HeroKillS28C01_ExpectedSupportSeals()
{
	static TArray<FHeroKillS28C01SupportSealExpect> Table;
	if (Table.Num() == 0)
	{
		Table.Add({TEXT("精准"), TEXT("PRECISION"), TEXT("30B")});
		Table.Add({TEXT("红杀盾"), TEXT("RED_SHIELD"), TEXT("30B")});
		Table.Add({TEXT("黑杀盾"), TEXT("BLACK_SHIELD"), TEXT("30B")});
		Table.Add({TEXT("强化"), TEXT("ENHANCE"), TEXT("30C")});
		Table.Add({TEXT("杀之贪"), TEXT("STRIKE_DRAW"), TEXT("30C")});
		Table.Add({TEXT("吸血"), TEXT("LIFESTEAL"), TEXT("30D")});
		Table.Add({TEXT("杀之卸"), TEXT("STRIKE_DISARM"), TEXT("30E")});
		Table.Add({TEXT("伤之仇"), TEXT("RETALIATE"), TEXT("30E")});
		Table.Add({TEXT("伤之卸"), TEXT("HURT_DISARM"), TEXT("30E")});
		Table.Add({TEXT("狼烟"), TEXT("BEACON"), TEXT("30F")});
		Table.Add({TEXT("万箭"), TEXT("ARROWS"), TEXT("30F")});
	}
	return Table;
}

const TArray<FHeroKillS28C01CardExpect>& HeroKillS28C01_ExpectedCards()
{
	static TArray<FHeroKillS28C01CardExpect> Table;
	if (Table.Num() == 0)
	{
		Table.Add({TEXT("CARD_STRIKE"), TEXT("杀"), 30, false, false, TEXT("29F")});
		Table.Add({TEXT("CARD_DODGE"), TEXT("闪"), 15, false, false, TEXT("29C")});
		Table.Add({TEXT("CARD_PEACH"), TEXT("药"), 8, false, false, TEXT("29C")});
		Table.Add({TEXT("CARD_DISMANTLE"), TEXT("釜底抽薪"), 6, false, false, TEXT("29C")});
		Table.Add({TEXT("CARD_SNATCH"), TEXT("探囊取物"), 5, false, false, TEXT("29C")});
		Table.Add({TEXT("CARD_EX_NIHILO"), TEXT("无中生有"), 4, false, false, TEXT("29C")});
		Table.Add({TEXT("CARD_NULLIFY"), TEXT("无懈可击"), 4, false, false, TEXT("29B")});
		Table.Add({TEXT("CARD_DUEL"), TEXT("决斗"), 3, false, false, TEXT("29G")});
		Table.Add({TEXT("CARD_IMPRISON"), TEXT("画地为牢"), 3, false, false, TEXT("29D")});
		Table.Add({TEXT("CARD_BEACON_FIRE"), TEXT("烽火狼烟"), 3, false, false, TEXT("29E")});
		Table.Add({TEXT("CARD_BORROW_KNIFE"), TEXT("借刀杀人"), 2, false, false, TEXT("29G")});
		Table.Add({TEXT("CARD_HARVEST"), TEXT("五谷丰登"), 2, false, false, TEXT("29E")});
		Table.Add({TEXT("CARD_LIGHTNING"), TEXT("手捧雷"), 2, false, false, TEXT("29D")});
		Table.Add({TEXT("CARD_ARROW_BARRAGE"), TEXT("万箭齐发"), 1, false, false, TEXT("29E")});
		Table.Add({TEXT("CARD_RECUPERATE"), TEXT("休养生息"), 1, false, false, TEXT("29E")});
		Table.Add({TEXT("CARD_EQUIP_TIGER_TALLY"), TEXT("虎符"), 2, true, false, TEXT("29H")});
		Table.Add({TEXT("CARD_EQUIP_YUCHANG_SWORD"), TEXT("鱼肠剑"), 1, true, true, TEXT("29H")});
		Table.Add({TEXT("CARD_EQUIP_DRAGON_BLADE"), TEXT("龙鳞刀"), 1, true, true, TEXT("29K")});
		Table.Add({TEXT("CARD_EQUIP_PANLONG_STAFF"), TEXT("盘龙棍"), 1, true, true, TEXT("29J")});
		Table.Add({TEXT("CARD_EQUIP_BOLANG_HAMMER"), TEXT("博浪锤"), 1, true, true, TEXT("29J")});
		Table.Add({TEXT("CARD_EQUIP_WOLF_MACE"), TEXT("狼牙棒"), 1, true, false, TEXT("29I")});
		Table.Add({TEXT("CARD_EQUIP_OVERLORD_BOW"), TEXT("霸王弓"), 1, true, true, TEXT("29K")});
		Table.Add({TEXT("CARD_EQUIP_REED_SPEAR"), TEXT("芦叶枪"), 1, true, true, TEXT("29I")});
		Table.Add({TEXT("CARD_EQUIP_JADE_RUYI"), TEXT("玉如意"), 2, true, true, TEXT("29H")});
		Table.Add({TEXT("CARD_EQUIP_HORSE_CHITU"), TEXT("赤兔"), 1, true, false, TEXT("29H")});
		Table.Add({TEXT("CARD_EQUIP_HORSE_HANXUE"), TEXT("汗血宝马"), 1, true, false, TEXT("29H")});
		Table.Add({TEXT("CARD_EQUIP_HORSE_WUZHUI"), TEXT("乌骓"), 1, true, false, TEXT("29H")});
		Table.Add({TEXT("CARD_EQUIP_HORSE_DILU"), TEXT("的卢"), 1, true, false, TEXT("29H")});
		Table.Add({TEXT("CARD_EQUIP_HORSE_JUEYING"), TEXT("绝影"), 1, true, false, TEXT("29H")});
		Table.Add({TEXT("CARD_EQUIP_HORSE_ZHAOHUANG"), TEXT("爪黄飞电"), 1, true, false, TEXT("29H")});
	}
	return Table;
}

const TArray<FHeroKillS28C01MomentRef>& HeroKillS28C01_ExpectedMomentRefs()
{
	static TArray<FHeroKillS28C01MomentRef> Table;
	if (Table.Num() == 0)
	{
		{
			FHeroKillS28C01MomentRef Item;
			Item.ObjectName = TEXT("轻敏");
			Item.MomentIds.Add(TEXT("C01"));
			Item.MomentIds.Add(TEXT("N01"));
			Table.Add(MoveTemp(Item));
		}
		{
			FHeroKillS28C01MomentRef Item;
			Item.ObjectName = TEXT("飞贼");
			Item.MomentIds.Add(TEXT("C01"));
			Item.MomentIds.Add(TEXT("A01"));
			Table.Add(MoveTemp(Item));
		}
		{
			FHeroKillS28C01MomentRef Item;
			Item.ObjectName = TEXT("神偷");
			Item.MomentIds.Add(TEXT("C01"));
			Item.MomentIds.Add(TEXT("C07"));
			Item.MomentIds.Add(TEXT("C03"));
			Item.MomentIds.Add(TEXT("M09"));
			Table.Add(MoveTemp(Item));
		}
		{
			FHeroKillS28C01MomentRef Item;
			Item.ObjectName = TEXT("醉酒");
			Item.MomentIds.Add(TEXT("D03"));
			Item.MomentIds.Add(TEXT("S04"));
			Item.MomentIds.Add(TEXT("H02"));
			Item.MomentIds.Add(TEXT("T09"));
			Table.Add(MoveTemp(Item));
		}
		{
			FHeroKillS28C01MomentRef Item;
			Item.ObjectName = TEXT("控局");
			Item.MomentIds.Add(TEXT("T12"));
			Item.MomentIds.Add(TEXT("C01"));
			Item.MomentIds.Add(TEXT("N01"));
			Table.Add(MoveTemp(Item));
		}
		{
			FHeroKillS28C01MomentRef Item;
			Item.ObjectName = TEXT("骑射");
			Item.MomentIds.Add(TEXT("A01"));
			Item.MomentIds.Add(TEXT("M14"));
			Item.MomentIds.Add(TEXT("M13"));
			Table.Add(MoveTemp(Item));
		}
		{
			FHeroKillS28C01MomentRef Item;
			Item.ObjectName = TEXT("强征");
			Item.MomentIds.Add(TEXT("A14"));
			Item.MomentIds.Add(TEXT("J07"));
			Item.MomentIds.Add(TEXT("M09"));
			Table.Add(MoveTemp(Item));
		}
		{
			FHeroKillS28C01MomentRef Item;
			Item.ObjectName = TEXT("豹头");
			Item.MomentIds.Add(TEXT("A06"));
			Item.MomentIds.Add(TEXT("A08"));
			Item.MomentIds.Add(TEXT("A05"));
			Table.Add(MoveTemp(Item));
		}
		{
			FHeroKillS28C01MomentRef Item;
			Item.ObjectName = TEXT("侠胆");
			Item.MomentIds.Add(TEXT("S06"));
			Item.MomentIds.Add(TEXT("S12"));
			Item.MomentIds.Add(TEXT("S13"));
			Item.MomentIds.Add(TEXT("S04"));
			Item.MomentIds.Add(TEXT("A01"));
			Item.MomentIds.Add(TEXT("A02"));
			Table.Add(MoveTemp(Item));
		}
		{
			FHeroKillS28C01MomentRef Item;
			Item.ObjectName = TEXT("天香");
			Item.MomentIds.Add(TEXT("J02"));
			Item.MomentIds.Add(TEXT("C09"));
			Item.MomentIds.Add(TEXT("J03"));
			Item.MomentIds.Add(TEXT("S03"));
			Table.Add(MoveTemp(Item));
		}
		{
			FHeroKillS28C01MomentRef Item;
			Item.ObjectName = TEXT("国色");
			Item.MomentIds.Add(TEXT("A11"));
			Item.MomentIds.Add(TEXT("J07"));
			Item.MomentIds.Add(TEXT("A12"));
			Item.MomentIds.Add(TEXT("M13"));
			Table.Add(MoveTemp(Item));
		}
		{
			FHeroKillS28C01MomentRef Item;
			Item.ObjectName = TEXT("复仇");
			Item.MomentIds.Add(TEXT("H09"));
			Item.MomentIds.Add(TEXT("J07"));
			Item.MomentIds.Add(TEXT("H01"));
			Item.MomentIds.Add(TEXT("M08"));
			Table.Add(MoveTemp(Item));
		}
		{
			FHeroKillS28C01MomentRef Item;
			Item.ObjectName = TEXT("奸雄");
			Item.MomentIds.Add(TEXT("C13"));
			Item.MomentIds.Add(TEXT("C08"));
			Item.MomentIds.Add(TEXT("C03"));
			Item.MomentIds.Add(TEXT("C15"));
			Table.Add(MoveTemp(Item));
		}
		{
			FHeroKillS28C01MomentRef Item;
			Item.ObjectName = TEXT("烽火");
			Item.MomentIds.Add(TEXT("C07"));
			Item.MomentIds.Add(TEXT("M13"));
			Item.MomentIds.Add(TEXT("N05"));
			Item.MomentIds.Add(TEXT("N07"));
			Table.Add(MoveTemp(Item));
		}
		{
			FHeroKillS28C01MomentRef Item;
			Item.ObjectName = TEXT("治愈");
			Item.MomentIds.Add(TEXT("S06"));
			Item.MomentIds.Add(TEXT("C09"));
			Item.MomentIds.Add(TEXT("H14"));
			Item.MomentIds.Add(TEXT("H15"));
			Table.Add(MoveTemp(Item));
		}
		{
			FHeroKillS28C01MomentRef Item;
			Item.ObjectName = TEXT("释权");
			Item.MomentIds.Add(TEXT("C15"));
			Item.MomentIds.Add(TEXT("C07"));
			Item.MomentIds.Add(TEXT("M08"));
			Table.Add(MoveTemp(Item));
		}
		{
			FHeroKillS28C01MomentRef Item;
			Item.ObjectName = TEXT("武穆");
			Item.MomentIds.Add(TEXT("C04"));
			Item.MomentIds.Add(TEXT("C07"));
			Item.MomentIds.Add(TEXT("C05"));
			Item.MomentIds.Add(TEXT("A12"));
			Table.Add(MoveTemp(Item));
		}
		{
			FHeroKillS28C01MomentRef Item;
			Item.ObjectName = TEXT("霸王");
			Item.MomentIds.Add(TEXT("A11"));
			Item.MomentIds.Add(TEXT("A12"));
			Item.MomentIds.Add(TEXT("A14"));
			Item.MomentIds.Add(TEXT("N08"));
			Table.Add(MoveTemp(Item));
		}
		{
			FHeroKillS28C01MomentRef Item;
			Item.ObjectName = TEXT("鲁莽");
			Item.MomentIds.Add(TEXT("N01"));
			Item.MomentIds.Add(TEXT("N15"));
			Item.MomentIds.Add(TEXT("N08"));
			Table.Add(MoveTemp(Item));
		}
		{
			FHeroKillS28C01MomentRef Item;
			Item.ObjectName = TEXT("勇闯");
			Item.MomentIds.Add(TEXT("N08"));
			Item.MomentIds.Add(TEXT("C04"));
			Item.MomentIds.Add(TEXT("C07"));
			Item.MomentIds.Add(TEXT("C05"));
			Table.Add(MoveTemp(Item));
		}
		{
			FHeroKillS28C01MomentRef Item;
			Item.ObjectName = TEXT("魅惑");
			Item.MomentIds.Add(TEXT("C07"));
			Item.MomentIds.Add(TEXT("M16"));
			Item.MomentIds.Add(TEXT("C15"));
			Table.Add(MoveTemp(Item));
		}
		{
			FHeroKillS28C01MomentRef Item;
			Item.ObjectName = TEXT("沉鱼");
			Item.MomentIds.Add(TEXT("A04"));
			Item.MomentIds.Add(TEXT("C09"));
			Item.MomentIds.Add(TEXT("A05"));
			Item.MomentIds.Add(TEXT("A06"));
			Table.Add(MoveTemp(Item));
		}
		{
			FHeroKillS28C01MomentRef Item;
			Item.ObjectName = TEXT("红颜");
			Item.MomentIds.Add(TEXT("S06"));
			Item.MomentIds.Add(TEXT("C09"));
			Item.MomentIds.Add(TEXT("A03"));
			Item.MomentIds.Add(TEXT("N08"));
			Table.Add(MoveTemp(Item));
		}
		{
			FHeroKillS28C01MomentRef Item;
			Item.ObjectName = TEXT("楚楚");
			Item.MomentIds.Add(TEXT("T04"));
			Item.MomentIds.Add(TEXT("D04"));
			Item.MomentIds.Add(TEXT("D05"));
			Table.Add(MoveTemp(Item));
		}
		{
			FHeroKillS28C01MomentRef Item;
			Item.ObjectName = TEXT("反击");
			Item.MomentIds.Add(TEXT("H09"));
			Item.MomentIds.Add(TEXT("A19"));
			Item.MomentIds.Add(TEXT("A07"));
			Item.MomentIds.Add(TEXT("A08"));
			Table.Add(MoveTemp(Item));
		}
		{
			FHeroKillS28C01MomentRef Item;
			Item.ObjectName = TEXT("门神");
			Item.MomentIds.Add(TEXT("T04"));
			Item.MomentIds.Add(TEXT("S04"));
			Item.MomentIds.Add(TEXT("A03"));
			Item.MomentIds.Add(TEXT("A05"));
			Item.MomentIds.Add(TEXT("T01"));
			Item.MomentIds.Add(TEXT("L09"));
			Table.Add(MoveTemp(Item));
		}
		{
			FHeroKillS28C01MomentRef Item;
			Item.ObjectName = TEXT("单骑");
			Item.MomentIds.Add(TEXT("A01"));
			Item.MomentIds.Add(TEXT("M14"));
			Item.MomentIds.Add(TEXT("M13"));
			Table.Add(MoveTemp(Item));
		}
		{
			FHeroKillS28C01MomentRef Item;
			Item.ObjectName = TEXT("补刀");
			Item.MomentIds.Add(TEXT("H10"));
			Item.MomentIds.Add(TEXT("A19"));
			Item.MomentIds.Add(TEXT("A07"));
			Table.Add(MoveTemp(Item));
		}
		{
			FHeroKillS28C01MomentRef Item;
			Item.ObjectName = TEXT("刺秦");
			Item.MomentIds.Add(TEXT("A08"));
			Item.MomentIds.Add(TEXT("J07"));
			Item.MomentIds.Add(TEXT("H08"));
			Item.MomentIds.Add(TEXT("M08"));
			Table.Add(MoveTemp(Item));
		}
		{
			FHeroKillS28C01MomentRef Item;
			Item.ObjectName = TEXT("绝击");
			Item.MomentIds.Add(TEXT("S06"));
			Item.MomentIds.Add(TEXT("M13"));
			Item.MomentIds.Add(TEXT("H11"));
			Item.MomentIds.Add(TEXT("H01"));
			Item.MomentIds.Add(TEXT("L09"));
			Table.Add(MoveTemp(Item));
		}
		{
			FHeroKillS28C01MomentRef Item;
			Item.ObjectName = TEXT("妙笔");
			Item.MomentIds.Add(TEXT("C15"));
			Item.MomentIds.Add(TEXT("C07"));
			Item.MomentIds.Add(TEXT("N12"));
			Item.MomentIds.Add(TEXT("S09"));
			Table.Add(MoveTemp(Item));
		}
		{
			FHeroKillS28C01MomentRef Item;
			Item.ObjectName = TEXT("谪仙");
			Item.MomentIds.Add(TEXT("L04"));
			Item.MomentIds.Add(TEXT("M08"));
			Item.MomentIds.Add(TEXT("S05"));
			Item.MomentIds.Add(TEXT("D05"));
			Item.MomentIds.Add(TEXT("H15"));
			Item.MomentIds.Add(TEXT("L07"));
			Table.Add(MoveTemp(Item));
		}
		{
			FHeroKillS28C01MomentRef Item;
			Item.ObjectName = TEXT("斗神");
			Item.MomentIds.Add(TEXT("D01"));
			Item.MomentIds.Add(TEXT("D02"));
			Item.MomentIds.Add(TEXT("J03"));
			Item.MomentIds.Add(TEXT("J07"));
			Item.MomentIds.Add(TEXT("J08"));
			Item.MomentIds.Add(TEXT("C07"));
			Table.Add(MoveTemp(Item));
		}
		{
			FHeroKillS28C01MomentRef Item;
			Item.ObjectName = TEXT("傲剑");
			Item.MomentIds.Add(TEXT("C15"));
			Item.MomentIds.Add(TEXT("C07"));
			Item.MomentIds.Add(TEXT("M01"));
			Item.MomentIds.Add(TEXT("A01"));
			Table.Add(MoveTemp(Item));
		}
		{
			FHeroKillS28C01MomentRef Item;
			Item.ObjectName = TEXT("天狼");
			Item.MomentIds.Add(TEXT("A01"));
			Item.MomentIds.Add(TEXT("S09"));
			Table.Add(MoveTemp(Item));
		}
		{
			FHeroKillS28C01MomentRef Item;
			Item.ObjectName = TEXT("强运");
			Item.MomentIds.Add(TEXT("M07"));
			Item.MomentIds.Add(TEXT("D04"));
			Item.MomentIds.Add(TEXT("D05"));
			Table.Add(MoveTemp(Item));
		}
		{
			FHeroKillS28C01MomentRef Item;
			Item.ObjectName = TEXT("疏财");
			Item.MomentIds.Add(TEXT("S06"));
			Item.MomentIds.Add(TEXT("M10"));
			Item.MomentIds.Add(TEXT("M07"));
			Item.MomentIds.Add(TEXT("H14"));
			Item.MomentIds.Add(TEXT("S09"));
			Table.Add(MoveTemp(Item));
		}
		{
			FHeroKillS28C01MomentRef Item;
			Item.ObjectName = TEXT("驭人");
			Item.MomentIds.Add(TEXT("S06"));
			Item.MomentIds.Add(TEXT("M08"));
			Item.MomentIds.Add(TEXT("M07"));
			Item.MomentIds.Add(TEXT("D04"));
			Table.Add(MoveTemp(Item));
		}
		{
			FHeroKillS28C01MomentRef Item;
			Item.ObjectName = TEXT("威强");
			Item.MomentIds.Add(TEXT("N12"));
			Item.MomentIds.Add(TEXT("N13"));
			Item.MomentIds.Add(TEXT("N02"));
			Table.Add(MoveTemp(Item));
		}
		{
			FHeroKillS28C01MomentRef Item;
			Item.ObjectName = TEXT("睿德");
			Item.MomentIds.Add(TEXT("T14"));
			Item.MomentIds.Add(TEXT("M19"));
			Item.MomentIds.Add(TEXT("S04"));
			Item.MomentIds.Add(TEXT("T01"));
			Item.MomentIds.Add(TEXT("N01"));
			Item.MomentIds.Add(TEXT("J11"));
			Table.Add(MoveTemp(Item));
		}
		{
			FHeroKillS28C01MomentRef Item;
			Item.ObjectName = TEXT("起义");
			Item.MomentIds.Add(TEXT("D01"));
			Item.MomentIds.Add(TEXT("D02"));
			Item.MomentIds.Add(TEXT("M09"));
			Item.MomentIds.Add(TEXT("M11"));
			Table.Add(MoveTemp(Item));
		}
		{
			FHeroKillS28C01MomentRef Item;
			Item.ObjectName = TEXT("兵仙");
			Item.MomentIds.Add(TEXT("D03"));
			Item.MomentIds.Add(TEXT("D05"));
			Table.Add(MoveTemp(Item));
		}
		{
			FHeroKillS28C01MomentRef Item;
			Item.ObjectName = TEXT("攻心");
			Item.MomentIds.Add(TEXT("S14"));
			Item.MomentIds.Add(TEXT("S15"));
			Item.MomentIds.Add(TEXT("M18"));
			Item.MomentIds.Add(TEXT("H01"));
			Item.MomentIds.Add(TEXT("M11"));
			Table.Add(MoveTemp(Item));
		}
		{
			FHeroKillS28C01MomentRef Item;
			Item.ObjectName = TEXT("三板斧");
			Item.MomentIds.Add(TEXT("A18"));
			Item.MomentIds.Add(TEXT("A10"));
			Item.MomentIds.Add(TEXT("A12"));
			Item.MomentIds.Add(TEXT("A15"));
			Item.MomentIds.Add(TEXT("H11"));
			Item.MomentIds.Add(TEXT("M08"));
			Table.Add(MoveTemp(Item));
		}
		{
			FHeroKillS28C01MomentRef Item;
			Item.ObjectName = TEXT("隐忍");
			Item.MomentIds.Add(TEXT("C03"));
			Item.MomentIds.Add(TEXT("T12"));
			Item.MomentIds.Add(TEXT("S04"));
			Table.Add(MoveTemp(Item));
		}
		{
			FHeroKillS28C01MomentRef Item;
			Item.ObjectName = TEXT("图强");
			Item.MomentIds.Add(TEXT("A12"));
			Item.MomentIds.Add(TEXT("D05"));
			Table.Add(MoveTemp(Item));
		}
		{
			FHeroKillS28C01MomentRef Item;
			Item.ObjectName = TEXT("蝶魂");
			Item.MomentIds.Add(TEXT("N06"));
			Item.MomentIds.Add(TEXT("D04"));
			Item.MomentIds.Add(TEXT("N14"));
			Table.Add(MoveTemp(Item));
		}
		{
			FHeroKillS28C01MomentRef Item;
			Item.ObjectName = TEXT("集权");
			Item.MomentIds.Add(TEXT("H09"));
			Item.MomentIds.Add(TEXT("M18"));
			Item.MomentIds.Add(TEXT("M11"));
			Item.MomentIds.Add(TEXT("L07"));
			Table.Add(MoveTemp(Item));
		}
		{
			FHeroKillS28C01MomentRef Item;
			Item.ObjectName = TEXT("变法");
			Item.MomentIds.Add(TEXT("J05"));
			Item.MomentIds.Add(TEXT("J06"));
			Item.MomentIds.Add(TEXT("C09"));
			Item.MomentIds.Add(TEXT("J07"));
			Table.Add(MoveTemp(Item));
		}
		{
			FHeroKillS28C01MomentRef Item;
			Item.ObjectName = TEXT("法家");
			Item.MomentIds.Add(TEXT("H09"));
			Item.MomentIds.Add(TEXT("M09"));
			Item.MomentIds.Add(TEXT("M11"));
			Table.Add(MoveTemp(Item));
		}
		{
			FHeroKillS28C01MomentRef Item;
			Item.ObjectName = TEXT("妙计");
			Item.MomentIds.Add(TEXT("C03"));
			Item.MomentIds.Add(TEXT("N03"));
			Item.MomentIds.Add(TEXT("C08"));
			Item.MomentIds.Add(TEXT("D04"));
			Table.Add(MoveTemp(Item));
		}
		{
			FHeroKillS28C01MomentRef Item;
			Item.ObjectName = TEXT("洞察");
			Item.MomentIds.Add(TEXT("C15"));
			Item.MomentIds.Add(TEXT("N01"));
			Item.MomentIds.Add(TEXT("J11"));
			Table.Add(MoveTemp(Item));
		}
		{
			FHeroKillS28C01MomentRef Item;
			Item.ObjectName = TEXT("曼舞");
			Item.MomentIds.Add(TEXT("H03"));
			Item.MomentIds.Add(TEXT("C09"));
			Item.MomentIds.Add(TEXT("H04"));
			Item.MomentIds.Add(TEXT("H09"));
			Item.MomentIds.Add(TEXT("H17"));
			Item.MomentIds.Add(TEXT("D04"));
			Table.Add(MoveTemp(Item));
		}
		{
			FHeroKillS28C01MomentRef Item;
			Item.ObjectName = TEXT("红妆");
			Item.MomentIds.Add(TEXT("C15"));
			Item.MomentIds.Add(TEXT("J07"));
			Table.Add(MoveTemp(Item));
		}
		{
			FHeroKillS28C01MomentRef Item;
			Item.ObjectName = TEXT("鸩杀");
			Item.MomentIds.Add(TEXT("L04"));
			Item.MomentIds.Add(TEXT("A01"));
			Item.MomentIds.Add(TEXT("C09"));
			Item.MomentIds.Add(TEXT("L08"));
			Item.MomentIds.Add(TEXT("L09"));
			Table.Add(MoveTemp(Item));
		}
		{
			FHeroKillS28C01MomentRef Item;
			Item.ObjectName = TEXT("蓄谋");
			Item.MomentIds.Add(TEXT("T04"));
			Item.MomentIds.Add(TEXT("D05"));
			Item.MomentIds.Add(TEXT("S04"));
			Item.MomentIds.Add(TEXT("T10"));
			Table.Add(MoveTemp(Item));
		}
		{
			FHeroKillS28C01MomentRef Item;
			Item.ObjectName = TEXT("回春");
			Item.MomentIds.Add(TEXT("L04"));
			Item.MomentIds.Add(TEXT("C07"));
			Item.MomentIds.Add(TEXT("H14"));
			Table.Add(MoveTemp(Item));
		}
		{
			FHeroKillS28C01MomentRef Item;
			Item.ObjectName = TEXT("疗伤");
			Item.MomentIds.Add(TEXT("S06"));
			Item.MomentIds.Add(TEXT("C09"));
			Item.MomentIds.Add(TEXT("H14"));
			Item.MomentIds.Add(TEXT("S09"));
			Table.Add(MoveTemp(Item));
		}
		{
			FHeroKillS28C01MomentRef Item;
			Item.ObjectName = TEXT("舍身");
			Item.MomentIds.Add(TEXT("H13"));
			Item.MomentIds.Add(TEXT("L07"));
			Item.MomentIds.Add(TEXT("D04"));
			Item.MomentIds.Add(TEXT("S16"));
			Item.MomentIds.Add(TEXT("S17"));
			Table.Add(MoveTemp(Item));
		}
		{
			FHeroKillS28C01MomentRef Item;
			Item.ObjectName = TEXT("诀别");
			Item.MomentIds.Add(TEXT("L02"));
			Item.MomentIds.Add(TEXT("L08"));
			Item.MomentIds.Add(TEXT("L10"));
			Item.MomentIds.Add(TEXT("M16"));
			Table.Add(MoveTemp(Item));
		}
	}
	return Table;
}
