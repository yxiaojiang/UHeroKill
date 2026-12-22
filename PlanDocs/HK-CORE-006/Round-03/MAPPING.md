# 从玩法反查时刻

[索引](README.md) · [时刻目录](CATALOG.md) · [项目裁定](../../../.claude/contexts/requirements-2026-12-18.md) · [005 对象表](../../HK-CORE-005/TRACE.md)

按首版范围逐项反推需要读取、拦截或产生的关键时刻。每行读作一条最小可区分路径，时刻列包括条件与结果，不能把列出的每项都注册成触发器，也不表示列举顺序。实际先后看 [调度契约](GUIDE.md) 与专项步骤。主动技统一从 S06 进入，技能执行共用 S07～08、限次 S09，等待共用 S10～11，实体变动共用 M，所有概率共用 P。正式复验列链接未来交付点，28C 先验通用表达和真实既有入口。

## 英雄与主印

39 人 60 项。★ 行同时指定原生和同名主印，按 B41～50 在另一名合法持有者身上重跑同一正、反例，体力上限、距离、回合、性别和费用从当前持有者及实际对象读，不能连带授予同英雄其他技能。逐项验不同来源标识、同名拒绝、下一局卸印失效。55 项开放按表中单一星级，不乘五。5 项禁授仍验原生，另验装配和商品拒绝。星级与分步沿用 005 提案，尚非正式数据验收。

| 英雄 | 原生技能 | 同名主印 | 裁定 | 关键时刻 | 正例与排除边界 | 复验 |
| --- | --- | --- | --- | --- | --- | --- |
| 时迁 | 轻敏 | ★1 | B133 | [C01](CATALOG.md#c01) [N01](CATALOG.md#n01) | 禁探囊指定，釜底仍可 | [31B](../../HK-CORE-005/Steps/31B.md) |
| 时迁 | 飞贼 | ★2 | B134 | [C01](CATALOG.md#c01) [A01](CATALOG.md#a01) | 仅探囊免距离，仍核禁选 | [31B](../../HK-CORE-005/Steps/31B.md) |
| 时迁 | 神偷 | ★3 | B135～138 | [C01](CATALOG.md#c01) [C07](CATALOG.md#c07) [C03](CATALOG.md#c03) [M09](CATALOG.md#m09) | 梅花手牌转探囊，不开妙计 | [31B](../../HK-CORE-005/Steps/31B.md) |
| 武松 | 醉酒 | ★4 | B235～242 | [D03](CATALOG.md#d03) [S04](CATALOG.md#s04) [H02](CATALOG.md#h02) [T09](CATALOG.md#t09) | 正常可少摸一，本回合对他人杀与决斗伤害加一，替摸不授予 | [31B](../../HK-CORE-005/Steps/31B.md) |
| 李世民 | 控局 | ★5 | B252～257 | [T12](CATALOG.md#t12) [C01](CATALOG.md#c01) [N01](CATALOG.md#n01) | 手牌小于自身上限防探釜，大于防画地，相等均可指定，旧延时照判 | [31B](../../HK-CORE-005/Steps/31B.md) |
| 铁木真 | 骑射 | ★1 | B318～324 | [A01](CATALOG.md#a01) [M14](CATALOG.md#m14) [M13](CATALOG.md#m13) | 虚进攻马参与距离，无实体可拆 | [31B](../../HK-CORE-005/Steps/31B.md) |
| 铁木真 | 强征 | ★3 | B318～324 | [A14](CATALOG.md#a14) [J07](CATALOG.md#j07) [M09](CATALOG.md#m09) | 完全闪避后黑判取三区一，免杀不算 | [31B](../../HK-CORE-005/Steps/31B.md) |
| 林冲 | 豹头 | ★4 | B139～148 | [A06](CATALOG.md#a06) [A08](CATALOG.md#a08) [A05](CATALOG.md#a05) | 目标手牌≥攻者体力或≤射程锁强命，换人重算，普通波动不重算 | [31C](../../HK-CORE-005/Steps/31C.md) |
| 任桓之 | 侠胆 | ★5 | B149～159 | [S06](CATALOG.md#s06) [S12](CATALOG.md#s12) [S13](CATALOG.md#s13) [S04](CATALOG.md#s04) [A01](CATALOG.md#a01) [A02](CATALOG.md#a02) | 暗拼严格大才赢，本回合无限攻击范围、每阶段两杀双目标，已用不清零，输平禁攻击杀 | [31C](../../HK-CORE-005/Steps/31C.md) |
| 小乔 | 天香 | ★5 | B183～192 | [J02](CATALOG.md#j02) [C09](CATALOG.md#c09) [J03](CATALOG.md#j03) [S03](CATALOG.md#s03) | 翻前弃一，延时留置，技能封至回合末，防具限本请求 | [31D](../../HK-CORE-005/Steps/31D.md) |
| 小乔 | 国色 | ★4 | B193～202 | [A11](CATALOG.md#a11) [J07](CATALOG.md#j07) [A12](CATALOG.md#a12) [M13](CATALOG.md#m13) | 无实体防具才用虚玉，红判给一虚闪，黑不重判 | [31D](../../HK-CORE-005/Steps/31D.md) |
| 李逵 | 复仇 | ★3 | B258～262 | [H09](CATALOG.md#h09) [J07](CATALOG.md#j07) [H01](CATALOG.md#h01) [M08](CATALOG.md#m08) | 实际受伤后存活（含救回），来源存活且非自伤，每笔可选判一次，非红桃由来源选择受持有者一点独立技能伤害或整批弃两张手牌，不限杀 | [31D](../../HK-CORE-005/Steps/31D.md) |
| 曹操 | 奸雄 | ★4 | B203～212 | [C13](CATALOG.md#c13) [C08](CATALOG.md#c08) [C03](CATALOG.md#c03) [C15](CATALOG.md#c15) | 仿本回合最近已结主动记录，新底重查，装备占位禁仿，妙计按B414 | [31E](../../HK-CORE-005/Steps/31E.md) |
| 褒姒 | 烽火 | ★4 | B163～175 | [C07](CATALOG.md#c07) [M13](CATALOG.md#m13) [N05](CATALOG.md#n05) [N07](CATALOG.md#n07) | 装备区一张转烽火，手中装备不行，先卸能力 | [31E](../../HK-CORE-005/Steps/31E.md) |
| 褒姒 | 治愈 | ★3 | B176～182 | [S06](CATALOG.md#s06) [C09](CATALOG.md#c09) [H14](CATALOG.md#h14) [H15](CATALOG.md#h15) | 两手牌整付，另一受伤男性与己各回一，按实回记 | [31E](../../HK-CORE-005/Steps/31E.md) |
| 赵匡胤 | 释权 | ★3 | B307～311 | [C15](CATALOG.md#c15) [C07](CATALOG.md#c07) [M08](CATALOG.md#m08) | 黑手牌转釜底，红妆改红后禁用 | [31E](../../HK-CORE-005/Steps/31E.md) |
| 岳飞 | 武穆 | ★3 | B312～317 | [C04](CATALOG.md#c04) [C07](CATALOG.md#c07) [C05](CATALOG.md#c05) [A12](CATALOG.md#a12) | 实体手杀闪互换，区分攻击与响应，禁止再次转化 | [31F](../../HK-CORE-005/Steps/31F.md) |
| 项羽 | 霸王 | ★3 | B277～282 | [A11](CATALOG.md#a11) [A12](CATALOG.md#a12) [A14](CATALOG.md#a14) [N08](CATALOG.md#n08) | 需独立双闪，决斗对方每轮双杀，盾不算一闪 | [31F](../../HK-CORE-005/Steps/31F.md) |
| 李自成 | 鲁莽 | ★3 | B299～306 | [N01](CATALOG.md#n01) [N15](CATALOG.md#n15) [N08](CATALOG.md#n08) | 探釜借主目标在无懈前改决斗，不二次门神 | [31F](../../HK-CORE-005/Steps/31F.md) |
| 李自成 | 勇闯 | ★2 | B299～306 | [N08](CATALOG.md#n08) [C04](CATALOG.md#c04) [C07](CATALOG.md#c07) [C05](CATALOG.md#c05) | 任意手牌作决斗响应杀，不能借此主动攻击 | [31F](../../HK-CORE-005/Steps/31F.md) |
| 西施 | 魅惑 | ★4 | B213～215 | [C07](CATALOG.md#c07) [M16](CATALOG.md#m16) [C15](CATALOG.md#c15) | 方块手装转画地，保留生效名，重名拒绝 | [31G](../../HK-CORE-005/Steps/31G.md) |
| 西施 | 沉鱼 | ★3 | B216～225 | [A04](CATALOG.md#a04) [C09](CATALOG.md#c09) [A05](CATALOG.md#a05) [A06](CATALOG.md#a06) | 弃一后模拟距离，禁止回链，重查新目标 | [31G](../../HK-CORE-005/Steps/31G.md) |
| 陈圆圆 | 红颜 | ★3 | B226～234 | [S06](CATALOG.md#s06) [C09](CATALOG.md#c09) [A03](CATALOG.md#a03) [N08](CATALOG.md#n08) | 弃一指定其他两男决斗，先选先交，不开无懈 | [31G](../../HK-CORE-005/Steps/31G.md) |
| 陈圆圆 | 楚楚 | ★3 | B226～234 | [T04](CATALOG.md#t04) [D04](CATALOG.md#d04) [D05](CATALOG.md#d05) | 结束阶段可摸一，整回合跳过不摸 | [31G](../../HK-CORE-005/Steps/31G.md) |
| 秦琼 | 反击 | ★4 | B267～271 | [H09](CATALOG.md#h09) [A19](CATALOG.md#a19) [A07](CATALOG.md#a07) [A08](CATALOG.md#a08) | 杀或决斗造成实伤且持有者存活（含救回）、来源存活且非自伤，每笔可选对来源无距反击，红杀强命；复仇、伤之仇等独立技能伤害、其他锦囊伤、无源伤及流失均不问 | [31H](../../HK-CORE-005/Steps/31H.md) |
| 秦琼 | 门神 | 禁授 | B272～276 | [T04](CATALOG.md#t04) [S04](CATALOG.md#s04) [A03](CATALOG.md#a03) [A05](CATALOG.md#a05) [T01](CATALOG.md#t01) [L09](CATALOG.md#l09) | 结束阶段护一，先于沉鱼，重叠分两项，自伤按B274，到点或死亡解除 | [31H](../../HK-CORE-005/Steps/31H.md) |
| 关羽 | 单骑 | ★1 | B243～251 | [A01](CATALOG.md#a01) [M14](CATALOG.md#m14) [M13](CATALOG.md#m13) | 虚拟进攻马只修正距离，不给拆马目标 | [31H](../../HK-CORE-005/Steps/31H.md) |
| 关羽 | 补刀 | ★4 | B243～251 | [H10](CATALOG.md#h10) [A19](CATALOG.md#a19) [A07](CATALOG.md#a07) | 回合外范围内他人受杀实伤，等反击树完再单目标补，可再生新机会 | [31H](../../HK-CORE-005/Steps/31H.md) |
| 荆轲 | 刺秦 | ★3 | B283～287 | [A08](CATALOG.md#a08) [J07](CATALOG.md#j07) [H08](CATALOG.md#h08) [M08](CATALOG.md#m08) | 判红锁强命，判黑须实伤才弃手装一 | [31I](../../HK-CORE-005/Steps/31I.md) |
| 荆轲 | 绝击 | ★4 | B288～291 | [S06](CATALOG.md#s06) [M13](CATALOG.md#m13) [H11](CATALOG.md#h11) [H01](CATALOG.md#h01) [L09](CATALOG.md#l09) | 弃武器或流失一，独立技能伤一，一血非终局按B289保留单项 | [31I](../../HK-CORE-005/Steps/31I.md) |
| 李白 | 妙笔 | ★3 | B292～298 | [C15](CATALOG.md#c15) [C07](CATALOG.md#c07) [N12](CATALOG.md#n12) [S09](CATALOG.md#s09) | 本人回合一次红桃手牌转五谷，不触发妙计 | [31I](../../HK-CORE-005/Steps/31I.md) |
| 李白 | 谪仙 | 禁授 | B292～298 | [L04](CATALOG.md#l04) [M08](CATALOG.md#m08) [S05](CATALOG.md#s05) [D05](CATALOG.md#d05) [H15](CATALOG.md#h15) [L07](CATALOG.md#l07) | 轮到自己才可每局一次清区清状态摸三，回至min(3,上限)，未死亡 | [31I](../../HK-CORE-005/Steps/31I.md) |
| 张飞 | 斗神 | ★4 | B325～331 | [D01](CATALOG.md#d01) [D02](CATALOG.md#d02) [J03](CATALOG.md#j03) [J07](CATALOG.md#j07) [J08](CATALOG.md#j08) [C07](CATALOG.md#c07) | 替摸取终判，本回合异色手牌转决斗，取消不补摸 | [32B](../../HK-CORE-005/Steps/32B.md) |
| 澹台名 | 傲剑 | ★5 | B395～398 | [C15](CATALOG.md#c15) [C07](CATALOG.md#c07) [M01](CATALOG.md#m01) [A01](CATALOG.md#a01) | 红手装转杀，移除虎符后超额拒绝 | [32B](../../HK-CORE-005/Steps/32B.md) |
| 杨延昭 | 天狼 | ★5 | B422～424 | [A01](CATALOG.md#a01) [S09](CATALOG.md#s09) | 解主动杀次数限制，仍核禁杀 | [32B](../../HK-CORE-005/Steps/32B.md) |
| 朱元璋 | 强运 | ★5 | B339～345 | [M07](CATALOG.md#m07) [D04](CATALOG.md#d04) [D05](CATALOG.md#d05) | 正变零立即摸二，排除正常弃牌阶段弃空、死亡离场、睿德交换和疏财送空 | [32C](../../HK-CORE-005/Steps/32C.md) |
| 宋江 | 疏财 | ★3 | B367～372 | [S06](CATALOG.md#s06) [M10](CATALOG.md#m10) [M07](CATALOG.md#m07) [H14](CATALOG.md#h14) [S09](CATALOG.md#s09) | 本人回合累计送满二首次回一，满血耗次，送空排强运 | [32C](../../HK-CORE-005/Steps/32C.md) |
| 刘邦 | 驭人 | ★5 | B399～402 | [S06](CATALOG.md#s06) [M08](CATALOG.md#m08) [M07](CATALOG.md#m07) [D04](CATALOG.md#d04) | 手牌装备先弃再等量摸，弃空先结强运 | [32C](../../HK-CORE-005/Steps/32C.md) |
| 刘彻 | 威强 | ★2 | B332～338 | [N12](CATALOG.md#n12) [N13](CATALOG.md#n13) [N02](CATALOG.md#n02) | 五谷优先结，仍过无懈，剩余席不重复 | [32D](../../HK-CORE-005/Steps/32D.md) |
| 刘彻 | 睿德 | ★4 | B332～338 | [T14](CATALOG.md#t14) [M19](CATALOG.md#m19) [S04](CATALOG.md#s04) [T01](CATALOG.md#t01) [N01](CATALOG.md#n01) [J11](CATALOG.md#j11) | 他人正常实弃K后等换一至K，按手牌及余牌限，防黑锦囊至该人下回合到点 | [32D](../../HK-CORE-005/Steps/32D.md) |
| 陈胜 | 起义 | ★4 | B361～366 | [D01](CATALOG.md#d01) [D02](CATALOG.md#d02) [M09](CATALOG.md#m09) [M11](CATALOG.md#m11) | 替摸逆时针盲取一至二人，首人空手树完才取下一人，不受控局限制 | [32D](../../HK-CORE-005/Steps/32D.md) |
| 韩信 | 兵仙 | ★3 | B385～389 | [D03](CATALOG.md#d03) [D05](CATALOG.md#d05) | 正常摸数加一，替摸和额外摸不加 | [32D](../../HK-CORE-005/Steps/32D.md) |
| 韩信 | 攻心 | ★3 | B385～389 | [S14](CATALOG.md#s14) [S15](CATALOG.md#s15) [M18](CATALOG.md#m18) [H01](CATALOG.md#h01) [M11](CATALOG.md#m11) | 对方猜后盲揭己牌，猜错独伤，暂存不可自救，活归对方死退回 | [32D](../../HK-CORE-005/Steps/32D.md) |
| 程咬金 | 三板斧 | ★3 | B346～353 | [A18](CATALOG.md#a18) [A10](CATALOG.md#a10) [A12](CATALOG.md#a12) [A15](CATALOG.md#a15) [H11](CATALOG.md#h11) [M08](CATALOG.md#m08) | 按张耗次，逐项零一二闪对应二一零伤，零闪弃一否则己流一，盾免无损 | [32E](../../HK-CORE-005/Steps/32E.md) |
| 勾践 | 隐忍 | ★3 | B379～384 | [C03](CATALOG.md#c03) [T12](CATALOG.md#t12) [S04](CATALOG.md#s04) | 主动杀或决斗破，响应不破，合格上限二十 | [32E](../../HK-CORE-005/Steps/32E.md) |
| 勾践 | 图强 | ★3 | B379～384 | [A12](CATALOG.md#a12) [D05](CATALOG.md#d05) | 每成功一闪摸一，含虚闪，空手先强运 | [32E](../../HK-CORE-005/Steps/32E.md) |
| 慕容 | 蝶魂 | ★5 | B373～378 | [N06](CATALOG.md#n06) [D04](CATALOG.md#d04) [N14](CATALOG.md#n14) | 四群锦囊逐项免效摸一，含满血休养，免疫未入列不问 | [32E](../../HK-CORE-005/Steps/32E.md) |
| 嬴政 | 集权 | ★4 | B354～360 | [H09](CATALOG.md#h09) [M18](CATALOG.md#m18) [M11](CATALOG.md#m11) [L07](CATALOG.md#l07) | 获仍在结算区的致伤底牌，含雷和双底，排费用和无底 | [32F](../../HK-CORE-005/Steps/32F.md) |
| 商鞅 | 变法 | 禁授 | B408～412 | [J05](CATALOG.md#j05) [J06](CATALOG.md#j06) [C09](CATALOG.md#c09) [J07](CATALOG.md#j07) | 按判定席起逆时针，每人限改一次，手装改判旧牌即入弃堆 | [32F](../../HK-CORE-005/Steps/32F.md) |
| 商鞅 | 法家 | ★5 | B408～412 | [H09](CATALOG.md#h09) [M09](CATALOG.md#m09) [M11](CATALOG.md#m11) | 实伤双方存活且非自伤，取来源手装，不取判定区 | [32F](../../HK-CORE-005/Steps/32F.md) |
| 诸葛亮 | 妙计 | ★5 | B413～416 | [C03](CATALOG.md#c03) [N03](CATALOG.md#n03) [C08](CATALOG.md#c08) [D04](CATALOG.md#d04) | 原生非延时含无懈及奸雄仿用特例摸一，仿用例外每回合限一次，普通转化不摸 | [32F](../../HK-CORE-005/Steps/32F.md) |
| 诸葛亮 | 洞察 | ★3 | B413～416 | [C15](CATALOG.md#c15) [N01](CATALOG.md#n01) [J11](CATALOG.md#j11) | 黑桃锦囊禁选并跳过传雷，不禁无懈 | [32F](../../HK-CORE-005/Steps/32F.md) |
| 李师师 | 曼舞 | ★4 | B403～407 | [H03](CATALOG.md#h03) [C09](CATALOG.md#c09) [H04](CATALOG.md#h04) [H09](CATALOG.md#h09) [H17](CATALOG.md#h17) [D04](CATALOG.md#d04) | 一红桃手牌整笔转，可再转，无闪，受伤技后存活按已损摸 | [32G](../../HK-CORE-005/Steps/32G.md) |
| 李师师 | 红妆 | ★4 | B403～407 | [C15](CATALOG.md#c15) [J07](CATALOG.md#j07) | 归属黑桃视红桃，判定按判定者，原数据和概率不变 | [32G](../../HK-CORE-005/Steps/32G.md) |
| 吕雉 | 鸩杀 | 禁授 | B390～394 | [L04](CATALOG.md#l04) [A01](CATALOG.md#a01) [C09](CATALOG.md#c09) [L08](CATALOG.md#l08) [L09](CATALOG.md#l09) | 射程内他人，原生药截断含谪仙，保留原伤源，禁止回春代付 | [32H](../../HK-CORE-005/Steps/32H.md) |
| 吕雉 | 蓄谋 | ★2 | B390～394 | [T04](CATALOG.md#t04) [D05](CATALOG.md#d05) [S04](CATALOG.md#s04) [T10](CATALOG.md#t10) | 结束阶段摸三，跳下个整回合，延时顺延，到期照清 | [32H](../../HK-CORE-005/Steps/32H.md) |
| 扁鹊 | 回春 | ★4 | B425～428 | [L04](CATALOG.md#l04) [C07](CATALOG.md#c07) [H14](CATALOG.md#h14) | 回合外红手装转药自友救，自己回合内禁用 | [32H](../../HK-CORE-005/Steps/32H.md) |
| 扁鹊 | 疗伤 | ★5 | B425～428 | [S06](CATALOG.md#s06) [C09](CATALOG.md#c09) [H14](CATALOG.md#h14) [S09](CATALOG.md#s09) | 本人回合一次弃手牌一，为任意伤者回一，不许用装备区 | [32H](../../HK-CORE-005/Steps/32H.md) |
| 虞姬 | 舍身 | ★5 | B417～421 | [H13](CATALOG.md#h13) [L07](CATALOG.md#l07) [D04](CATALOG.md#d04) [S16](CATALOG.md#s16) [S17](CATALOG.md#s17) | 伤害与流失逐点摸二直分，救后补，未入己手不造空手 | [32I](../../HK-CORE-005/Steps/32I.md) |
| 虞姬 | 诀别 | 禁授 | B417～421 | [L02](CATALOG.md#l02) [L08](CATALOG.md#l08) [L10](CATALOG.md#l10) [M16](CATALOG.md#m16) | 求药前指定他男并死亡，非终局移交手装及延时，重名弃置 | [32I](../../HK-CORE-005/Steps/32I.md) |

## 独立辅印

每行按组键逐一展开 S1、S2、S3、S4、S5 共 55 档，命名沿用 [005 约定](../../HK-CORE-005/GUIDE.md)。各档分别验来源、等级和概率，时机与单位共用本行。B434 全部独立，不要求依附主印。同组重复拒绝，异组互不吞判。B274 自伤排除伤之仇、伤之卸，攻方与盾仍按各自资格。跳过一律 P02，成功与失败均核 P03。

| 辅印 | 组键 | 裁定 | 关键时刻 | 判定单位与反例 | 复验 |
| --- | --- | --- | --- | --- | --- |
| 精准 | PRECISION | B160/429 | [A08](CATALOG.md#a08) [A09](CATALOG.md#a09) | 每攻击杀目标一次，已有强命跳过，成功不判盾 | [30B](../../HK-CORE-005/Steps/30B.md) |
| 红杀盾 | RED_SHIELD | B280/429 | [A09](CATALOG.md#a09) [A10](CATALOG.md#a10) | 红且未强命才判，免整杀，不计闪 | [30B](../../HK-CORE-005/Steps/30B.md) |
| 黑杀盾 | BLACK_SHIELD | B280/429 | [A09](CATALOG.md#a09) [A10](CATALOG.md#a10) | 黑且未强命才判，无色跳过 | [30B](../../HK-CORE-005/Steps/30B.md) |
| 强化 | ENHANCE | B162/430 | [A16](CATALOG.md#a16) [H02](CATALOG.md#h02) | 每有效命中目标一次，原笔加一，防伤替代跳过 | [30C](../../HK-CORE-005/Steps/30C.md) |
| 杀之贪 | STRIKE_DRAW | B161/430 | [H08](CATALOG.md#h08) [D04](CATALOG.md#d04) | 每杀每实际受伤目标一次摸一，多点不加次 | [30C](../../HK-CORE-005/Steps/30C.md) |
| 吸血 | LIFESTEAL | B431 | [H08](CATALOG.md#h08) [H14](CATALOG.md#h14) | 一次杀实伤回一，满血跳过 | [30D](../../HK-CORE-005/Steps/30D.md) |
| 杀之卸 | STRIKE_DISARM | B388/432 | [H08](CATALOG.md#h08) [M13](CATALOG.md#m13) [M08](CATALOG.md#m08) | 杀实伤目标存活有装备才弃一，先于霸王弓 | [30E](../../HK-CORE-005/Steps/30E.md) |
| 伤之仇 | RETALIATE | B263～266/388 | [H09](CATALOG.md#h09) [H01](CATALOG.md#h01) | 杀伤双方活且非自伤才反直伤一，不回触杀系 | [30E](../../HK-CORE-005/Steps/30E.md) |
| 伤之卸 | HURT_DISARM | B388/433 | [H09](CATALOG.md#h09) [M13](CATALOG.md#m13) [M08](CATALOG.md#m08) | 伤之仇后重验杀来源活且有装备，非自伤，先于可选受伤技 | [30E](../../HK-CORE-005/Steps/30E.md) |
| 狼烟 | BEACON | B169～172 | [N05](CATALOG.md#n05) [N07](CATALOG.md#n07) [H02](CATALOG.md#h02) | 烽火按张先判一次，威力加一，交一杀仍防，抵消不退 | [30F](../../HK-CORE-005/Steps/30F.md) |
| 万箭 | ARROWS | B200/434 | [N05](CATALOG.md#n05) [N07](CATALOG.md#n07) [H02](CATALOG.md#h02) | 万箭同按张锁威力，一闪仍防，逐人不重判 | [30F](../../HK-CORE-005/Steps/30F.md) |

## 基本牌、锦囊与全部装备

按 [工作树牌表](../../../Content/GameData/Cards/official_cards.json) 对 B435～439，共 30 个定义、106 张。以下列出差异路径。所有合法使用走 C，逐目标走 C10～11，反制走 N02～04。15 个装备定义共 17 件，均测 M13～15 联动 S01～02，换槽后重验能力。虎符、狼牙棒与六马查常驻规则，其余七种核授予技能与实例锚点。表内数量是牌库份数，不代表同时可装备数。

| CardId | 牌 | 份 | 关键时刻 | 专项分支 | 复验 |
| --- | --- | --- | --- | --- | --- |
| CARD_STRIKE | 杀 | 30 | [C03](CATALOG.md#c03) [C05](CATALOG.md#c05) [A07](CATALOG.md#a07) [A17](CATALOG.md#a17) | 攻击和响应分流，后者无攻击收益 | [29F](../../HK-CORE-005/Steps/29F.md) |
| CARD_DODGE | 闪 | 15 | [C04](CATALOG.md#c04) [A11](CATALOG.md#a11) [A12](CATALOG.md#a12) | 实交与虚闪各一次 | [29C](../../HK-CORE-005/Steps/29C.md) |
| CARD_PEACH | 药 | 8 | [C03](CATALOG.md#c03) [L04](CATALOG.md#l04) [H14](CATALOG.md#h14) | 主动与救援分用，满血无实回 | [29C](../../HK-CORE-005/Steps/29C.md) |
| CARD_DISMANTLE | 釜底抽薪 | 6 | [N01](CATALOG.md#n01) [M08](CATALOG.md#m08) | 三区弃一，盲明分区 | [29C](../../HK-CORE-005/Steps/29C.md) |
| CARD_SNATCH | 探囊取物 | 5 | [A01](CATALOG.md#a01) [M09](CATALOG.md#m09) [M11](CATALOG.md#m11) | 三区取一，非摸 | [29C](../../HK-CORE-005/Steps/29C.md) |
| CARD_EX_NIHILO | 无中生有 | 4 | [N04](CATALOG.md#n04) [D04](CATALOG.md#d04) [D05](CATALOG.md#d05) | 被抵消不摸 | [29C](../../HK-CORE-005/Steps/29C.md) |
| CARD_NULLIFY | 无懈可击 | 4 | [N02](CATALOG.md#n02) [N03](CATALOG.md#n03) [N04](CATALOG.md#n04) | 层层反制，奇偶结清 | [29B](../../HK-CORE-005/Steps/29B.md) |
| CARD_DUEL | 决斗 | 3 | [N08](CATALOG.md#n08) [N09](CATALOG.md#n09) [H01](CATALOG.md#h01) | 未交齐受伤，响应杀无攻印 | [29G](../../HK-CORE-005/Steps/29G.md) |
| CARD_IMPRISON | 画地为牢 | 3 | [M16](CATALOG.md#m16) [J09](CATALOG.md#j09) [J10](CATALOG.md#j10) [T07](CATALOG.md#t07) | 失败跳出牌，不跳结束 | [29D](../../HK-CORE-005/Steps/29D.md) |
| CARD_BEACON_FIRE | 烽火狼烟 | 3 | [N05](CATALOG.md#n05) [N06](CATALOG.md#n06) [N07](CATALOG.md#n07) [C05](CATALOG.md#c05) | 各交杀，不算攻击 | [29E](../../HK-CORE-005/Steps/29E.md) |
| CARD_BORROW_KNIFE | 借刀杀人 | 2 | [N10](CATALOG.md#n10) [A07](CATALOG.md#a07) [N11](CATALOG.md#n11) [M09](CATALOG.md#m09) | 不出移武器，内杀先完 | [29G](../../HK-CORE-005/Steps/29G.md) |
| CARD_HARVEST | 五谷丰登 | 2 | [N12](CATALOG.md#n12) [N13](CATALOG.md#n13) [M11](CATALOG.md#m11) [N14](CATALOG.md#n14) | 亮池到实际取得分开 | [29E](../../HK-CORE-005/Steps/29E.md) |
| CARD_LIGHTNING | 手捧雷 | 2 | [J07](CATALOG.md#j07) [J11](CATALOG.md#j11) [M17](CATALOG.md#m17) [H01](CATALOG.md#h01) | 黑桃2至9无源三伤，否则传递 | [29D](../../HK-CORE-005/Steps/29D.md) |
| CARD_ARROW_BARRAGE | 万箭齐发 | 1 | [N05](CATALOG.md#n05) [N06](CATALOG.md#n06) [N07](CATALOG.md#n07) [A11](CATALOG.md#a11) | 逐目标独立需闪 | [29E](../../HK-CORE-005/Steps/29E.md) |
| CARD_RECUPERATE | 休养生息 | 1 | [N06](CATALOG.md#n06) [H14](CATALOG.md#h14) [H15](CATALOG.md#h15) | 全满禁用，受伤者各回一 | [29E](../../HK-CORE-005/Steps/29E.md) |
| CARD_EQUIP_TIGER_TALLY | 虎符 | 2 | [A01](CATALOG.md#a01) [M13](CATALOG.md#m13) | 范围1，在槽无限，禁杀优先，自付先撤 | [29H](../../HK-CORE-005/Steps/29H.md) |
| CARD_EQUIP_YUCHANG_SWORD | 鱼肠剑 | 1 | [A06](CATALOG.md#a06) [A11](CATALOG.md#a11) | 范围2，无视实体虚玉，保留手闪与盾 | [29H](../../HK-CORE-005/Steps/29H.md) |
| CARD_EQUIP_DRAGON_BLADE | 龙鳞刀 | 1 | [A16](CATALOG.md#a16) [H05](CATALOG.md#h05) [M08](CATALOG.md#m08) [M07](CATALOG.md#m07) | 范围2，确认防伤锁定，每弃一结清再查三区 | [29K](../../HK-CORE-005/Steps/29K.md) |
| CARD_EQUIP_PANLONG_STAFF | 盘龙棍 | 1 | [A14](CATALOG.md#a14) [A19](CATALOG.md#a19) | 范围3，完全闪避才可单追，不占主动额度 | [29J](../../HK-CORE-005/Steps/29J.md) |
| CARD_EQUIP_BOLANG_HAMMER | 博浪锤 | 1 | [A14](CATALOG.md#a14) [C09](CATALOG.md#c09) [A15](CATALOG.md#a15) | 范围3，弃手装二排本锤，强行命中保留增伤 | [29J](../../HK-CORE-005/Steps/29J.md) |
| CARD_EQUIP_WOLF_MACE | 狼牙棒 | 1 | [A02](CATALOG.md#a02) [M07](CATALOG.md#m07) | 范围4，离手空时锁一至三人，与侠胆取大 | [29I](../../HK-CORE-005/Steps/29I.md) |
| CARD_EQUIP_OVERLORD_BOW | 霸王弓 | 1 | [H08](CATALOG.md#h08) [M13](CATALOG.md#m13) [M08](CATALOG.md#m08) | 范围5，杀之卸后重查实体马，双马选一 | [29K](../../HK-CORE-005/Steps/29K.md) |
| CARD_EQUIP_REED_SPEAR | 芦叶枪 | 1 | [C07](CATALOG.md#c07) [C15](CATALOG.md#c15) [M02](CATALOG.md#m02) | 范围3，双手牌整批，混色无色，支持响应 | [29I](../../HK-CORE-005/Steps/29I.md) |
| CARD_EQUIP_JADE_RUYI | 玉如意 | 2 | [A11](CATALOG.md#a11) [J07](CATALOG.md#j07) [A12](CATALOG.md#a12) | 每闪需最多一判，红供闪，黑可改手闪 | [29H](../../HK-CORE-005/Steps/29H.md) |
| CARD_EQUIP_HORSE_CHITU | 赤兔 | 1 | [A01](CATALOG.md#a01) [M15](CATALOG.md#m15) | 进攻马，自算他减一，同槽替换 | [29H](../../HK-CORE-005/Steps/29H.md) |
| CARD_EQUIP_HORSE_HANXUE | 汗血宝马 | 1 | [A01](CATALOG.md#a01) [M15](CATALOG.md#m15) | 进攻马，自算他减一，同槽替换 | [29H](../../HK-CORE-005/Steps/29H.md) |
| CARD_EQUIP_HORSE_WUZHUI | 乌骓 | 1 | [A01](CATALOG.md#a01) [M15](CATALOG.md#m15) | 进攻马，自算他减一，同槽替换 | [29H](../../HK-CORE-005/Steps/29H.md) |
| CARD_EQUIP_HORSE_DILU | 的卢 | 1 | [A01](CATALOG.md#a01) [M15](CATALOG.md#m15) | 防御马，他算己加一，与进攻马并存 | [29H](../../HK-CORE-005/Steps/29H.md) |
| CARD_EQUIP_HORSE_JUEYING | 绝影 | 1 | [A01](CATALOG.md#a01) [M15](CATALOG.md#m15) | 防御马，他算己加一，与进攻马并存 | [29H](../../HK-CORE-005/Steps/29H.md) |
| CARD_EQUIP_HORSE_ZHAOHUANG | 爪黄飞电 | 1 | [A01](CATALOG.md#a01) [M15](CATALOG.md#m15) | 防御马，他算己加一，与进攻马并存 | [29H](../../HK-CORE-005/Steps/29H.md) |
