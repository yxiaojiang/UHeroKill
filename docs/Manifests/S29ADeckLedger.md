# Step 29A 逐牌底账

[清单](CardsManifest.md) · [TRACE 逐牌对照](../../PlanDocs/HK-CORE-005/TRACE.md#L77) · [执行证据](../../CRDocs/IMPLEMENTATION.md)

30 种均已装载并展开。下表列出待补的玩法断言，正式结算及独立验收均待后续。每件装备另验手牌入槽、替换、旧来源失效和非法区域拒绝。各步复验 29B 适用行，29L 对账全部场景及 28A/B，Step 38 终验。实体号按 InitializeFromDeck 展开顺序分配，洗牌只改变顺序。

| CardId | 名称与份数 | 实体号 | 合法待验 | 非法待验 | 特例待验 | 正式复验 |
| --- | --- | --- | --- | --- | --- | --- |
| CARD_STRIKE | 杀 × 30 | 1～30 | 距离内命中 | 超距或超次数 | 多目标只计一次，转化见 F | 29C、29F、29I、29L |
| CARD_DODGE | 闪 × 15 | 31～45 | 窗内抵消 | 出牌阶段主动使用 | 连续响应分次 | 29C、29L |
| CARD_PEACH | 药 × 8 | 46～53 | 受伤回复或救援 | 满血自用 | 负体力多轮 | 29C、29L |
| CARD_DISMANTLE | 釜底抽薪 × 6 | 54～59 | 三区各弃一例 | 三区空 | 暗牌令牌过期 | 29C、29L |
| CARD_SNATCH | 探囊取物 × 5 | 60～64 | 距离一取判定牌 | 距离超限 | 解除延时绑定 | 29C、29L |
| CARD_EX_NIHILO | 无中生有 × 4 | 65～68 | 反制后摸二 | 伪造额外目标 | 剩一张无回收 | 29C、29B、29L |
| CARD_NULLIFY | 无懈可击 × 4 | 69～72 | 替第三方反制 | 无请求使用 | 多层重开，见 B | 29C、29B、29L |
| CARD_DUEL | 决斗 × 3 | 73～75 | 轮流交杀 | 选自己或无效杀名单 | 双响应交一即停 | 29G、29F、29L |
| CARD_IMPRISON | 画地为牢 × 3 | 76～78 | 非红桃跳出牌 | 同名再挂 | 取消留置 | 29D、29L |
| CARD_BEACON_FIRE | 烽火狼烟 × 3 | 79～81 | 逐人交杀 | 无合法他人 | 整牌增强后单人抵消 | 29E、29L |
| CARD_BORROW_KNIFE | 借刀杀人 × 2 | 82～83 | 持械者攻击 | 无武器或初始超距 | 放弃夺武器 | 29G、29H、29I、31F、29L |
| CARD_HARVEST | 五谷丰登 × 2 | 84～85 | 选一张亮牌 | 提交池外实体 | 剩牌及来源死亡 | 29E、32D、32E、32F、29L |
| CARD_LIGHTNING | 手捧雷 × 2 | 86～87 | 黑桃边界炸三 | 同名自挂 | 绕场无接收者 | 29D、32F、29L |
| CARD_ARROW_BARRAGE | 万箭齐发 × 1 | 88 | 逐人交闪 | 伪造防具来源 | 无实体的合法国色 | 29E、29H、31D、29L |
| CARD_RECUPERATE | 休养生息 × 1 | 89 | 各伤者回一 | 全满血 | 满血蝶魂 | 29E、32E、29L |
| CARD_EQUIP_TIGER_TALLY | 虎符 × 2 | 90～91 | 范围 1，连续杀 | 失去唯一虎符后越次 | 第二把替换 | 29H、29L |
| CARD_EQUIP_YUCHANG_SWORD | 鱼肠剑 × 1 | 94 | 范围 2，忽略防具 | 伪造无视盾 | 手牌闪仍合法 | 29H、31D、29L |
| CARD_EQUIP_DRAGON_BLADE | 龙鳞刀 × 1 | 95 | 范围 2，免伤改弃 | 三区空 | 含判定区，补牌后重查，弃满二或结清后无牌，禁取消 | 29K、30C～E、32C、32J、29L |
| CARD_EQUIP_PANLONG_STAFF | 盘龙棍 × 1 | 96 | 范围 3，完全闪避追杀 | 追加目标 | 追杀底牌 | 29J、32F、29L |
| CARD_EQUIP_BOLANG_HAMMER | 博浪锤 × 1 | 97 | 范围 3，弃二强命 | 支付自身 | 保留增伤 | 29J、29L |
| CARD_EQUIP_WOLF_MACE | 狼牙棒 × 1 | 98 | 范围 4，空手锁三人 | 重复或四目标 | 补牌不解锁 | 29I、29L |
| CARD_EQUIP_OVERLORD_BOW | 霸王弓 × 1 | 99 | 范围 5，双马选一 | 拆虚拟马 | 先杀之卸 | 29K、30E、29L |
| CARD_EQUIP_REED_SPEAR | 芦叶枪 × 1 | 100 | 范围 3，两手牌转杀 | 底牌重复 | 混色无色 | 29I、29G、31F、29L |
| CARD_EQUIP_JADE_RUYI | 玉如意 × 2 | 92～93 | 红判供闪 | 同一请求重判 | 双闪各一次 | 29H、31D、29L |
| CARD_EQUIP_HORSE_CHITU | 赤兔 × 1 | 101 | 本人看他人减一 | 非持有者提交装备 | 同槽换汗血宝马，异槽保留 | 29H、29L |
| CARD_EQUIP_HORSE_HANXUE | 汗血宝马 × 1 | 102 | 本人看他人减一 | 非持有者提交装备 | 同槽换乌骓，异槽保留 | 29H、29L |
| CARD_EQUIP_HORSE_WUZHUI | 乌骓 × 1 | 103 | 本人看他人减一 | 非持有者提交装备 | 同槽换赤兔，异槽保留 | 29H、29L |
| CARD_EQUIP_HORSE_DILU | 的卢 × 1 | 104 | 他人看本人加一 | 非持有者提交装备 | 同槽换绝影，异槽保留 | 29H、29L |
| CARD_EQUIP_HORSE_JUEYING | 绝影 × 1 | 105 | 他人看本人加一 | 非持有者提交装备 | 同槽换爪黄飞电，异槽保留 | 29H、29L |
| CARD_EQUIP_HORSE_ZHAOHUANG | 爪黄飞电 × 1 | 106 | 他人看本人加一 | 非持有者提交装备 | 同槽换的卢，异槽保留 | 29H、29L |


## 106 张实体映射

明细下标从 0 开始。点数按 1～13 记录，11、12、13 对应 J、Q、K。

| 实体号 | 明细下标 | CardId | 花色 | 点数 |
| --- | --- | --- | --- | --- |
| 1 | 0 | CARD_STRIKE | ♠ | 7 |
| 2 | 1 | CARD_STRIKE | ♠ | 8 |
| 3 | 1 | CARD_STRIKE | ♠ | 8 |
| 4 | 2 | CARD_STRIKE | ♠ | 9 |
| 5 | 2 | CARD_STRIKE | ♠ | 9 |
| 6 | 3 | CARD_STRIKE | ♠ | 10 |
| 7 | 3 | CARD_STRIKE | ♠ | 10 |
| 8 | 4 | CARD_STRIKE | ♣ | 2 |
| 9 | 5 | CARD_STRIKE | ♣ | 3 |
| 10 | 6 | CARD_STRIKE | ♣ | 4 |
| 11 | 7 | CARD_STRIKE | ♣ | 5 |
| 12 | 8 | CARD_STRIKE | ♣ | 6 |
| 13 | 9 | CARD_STRIKE | ♣ | 7 |
| 14 | 10 | CARD_STRIKE | ♣ | 8 |
| 15 | 10 | CARD_STRIKE | ♣ | 8 |
| 16 | 11 | CARD_STRIKE | ♣ | 9 |
| 17 | 11 | CARD_STRIKE | ♣ | 9 |
| 18 | 12 | CARD_STRIKE | ♣ | 10 |
| 19 | 12 | CARD_STRIKE | ♣ | 10 |
| 20 | 13 | CARD_STRIKE | ♣ | 11 |
| 21 | 13 | CARD_STRIKE | ♣ | 11 |
| 22 | 14 | CARD_STRIKE | ♥ | 10 |
| 23 | 14 | CARD_STRIKE | ♥ | 10 |
| 24 | 15 | CARD_STRIKE | ♥ | 11 |
| 25 | 16 | CARD_STRIKE | ♦ | 6 |
| 26 | 17 | CARD_STRIKE | ♦ | 7 |
| 27 | 18 | CARD_STRIKE | ♦ | 8 |
| 28 | 19 | CARD_STRIKE | ♦ | 9 |
| 29 | 20 | CARD_STRIKE | ♦ | 10 |
| 30 | 21 | CARD_STRIKE | ♦ | 13 |
| 31 | 22 | CARD_DODGE | ♥ | 2 |
| 32 | 22 | CARD_DODGE | ♥ | 2 |
| 33 | 23 | CARD_DODGE | ♥ | 13 |
| 34 | 24 | CARD_DODGE | ♦ | 2 |
| 35 | 24 | CARD_DODGE | ♦ | 2 |
| 36 | 25 | CARD_DODGE | ♦ | 3 |
| 37 | 26 | CARD_DODGE | ♦ | 4 |
| 38 | 27 | CARD_DODGE | ♦ | 5 |
| 39 | 28 | CARD_DODGE | ♦ | 6 |
| 40 | 29 | CARD_DODGE | ♦ | 7 |
| 41 | 30 | CARD_DODGE | ♦ | 8 |
| 42 | 31 | CARD_DODGE | ♦ | 9 |
| 43 | 32 | CARD_DODGE | ♦ | 10 |
| 44 | 33 | CARD_DODGE | ♦ | 11 |
| 45 | 33 | CARD_DODGE | ♦ | 11 |
| 46 | 34 | CARD_PEACH | ♥ | 3 |
| 47 | 35 | CARD_PEACH | ♥ | 4 |
| 48 | 36 | CARD_PEACH | ♥ | 6 |
| 49 | 37 | CARD_PEACH | ♥ | 7 |
| 50 | 38 | CARD_PEACH | ♥ | 8 |
| 51 | 39 | CARD_PEACH | ♥ | 9 |
| 52 | 40 | CARD_PEACH | ♥ | 12 |
| 53 | 41 | CARD_PEACH | ♦ | 12 |
| 54 | 42 | CARD_DISMANTLE | ♠ | 3 |
| 55 | 43 | CARD_DISMANTLE | ♠ | 4 |
| 56 | 44 | CARD_DISMANTLE | ♠ | 12 |
| 57 | 45 | CARD_DISMANTLE | ♣ | 3 |
| 58 | 46 | CARD_DISMANTLE | ♣ | 4 |
| 59 | 47 | CARD_DISMANTLE | ♥ | 12 |
| 60 | 48 | CARD_SNATCH | ♠ | 3 |
| 61 | 49 | CARD_SNATCH | ♠ | 4 |
| 62 | 50 | CARD_SNATCH | ♠ | 11 |
| 63 | 51 | CARD_SNATCH | ♦ | 3 |
| 64 | 52 | CARD_SNATCH | ♦ | 4 |
| 65 | 53 | CARD_EX_NIHILO | ♥ | 7 |
| 66 | 54 | CARD_EX_NIHILO | ♥ | 8 |
| 67 | 55 | CARD_EX_NIHILO | ♥ | 9 |
| 68 | 56 | CARD_EX_NIHILO | ♥ | 11 |
| 69 | 57 | CARD_NULLIFY | ♠ | 11 |
| 70 | 58 | CARD_NULLIFY | ♣ | 12 |
| 71 | 59 | CARD_NULLIFY | ♣ | 13 |
| 72 | 60 | CARD_NULLIFY | ♦ | 12 |
| 73 | 61 | CARD_DUEL | ♠ | 1 |
| 74 | 62 | CARD_DUEL | ♣ | 1 |
| 75 | 63 | CARD_DUEL | ♦ | 1 |
| 76 | 64 | CARD_IMPRISON | ♠ | 6 |
| 77 | 65 | CARD_IMPRISON | ♣ | 6 |
| 78 | 66 | CARD_IMPRISON | ♥ | 6 |
| 79 | 67 | CARD_BEACON_FIRE | ♠ | 7 |
| 80 | 68 | CARD_BEACON_FIRE | ♠ | 13 |
| 81 | 69 | CARD_BEACON_FIRE | ♣ | 7 |
| 82 | 70 | CARD_BORROW_KNIFE | ♣ | 12 |
| 83 | 71 | CARD_BORROW_KNIFE | ♣ | 13 |
| 84 | 72 | CARD_HARVEST | ♥ | 3 |
| 85 | 73 | CARD_HARVEST | ♥ | 4 |
| 86 | 74 | CARD_LIGHTNING | ♠ | 1 |
| 87 | 75 | CARD_LIGHTNING | ♥ | 12 |
| 88 | 76 | CARD_ARROW_BARRAGE | ♥ | 1 |
| 89 | 77 | CARD_RECUPERATE | ♥ | 1 |
| 90 | 78 | CARD_EQUIP_TIGER_TALLY | ♣ | 1 |
| 91 | 79 | CARD_EQUIP_TIGER_TALLY | ♦ | 1 |
| 92 | 80 | CARD_EQUIP_JADE_RUYI | ♠ | 2 |
| 93 | 81 | CARD_EQUIP_JADE_RUYI | ♣ | 2 |
| 94 | 82 | CARD_EQUIP_YUCHANG_SWORD | ♠ | 6 |
| 95 | 83 | CARD_EQUIP_DRAGON_BLADE | ♠ | 2 |
| 96 | 84 | CARD_EQUIP_PANLONG_STAFF | ♠ | 5 |
| 97 | 85 | CARD_EQUIP_BOLANG_HAMMER | ♦ | 5 |
| 98 | 86 | CARD_EQUIP_WOLF_MACE | ♦ | 12 |
| 99 | 87 | CARD_EQUIP_OVERLORD_BOW | ♥ | 5 |
| 100 | 88 | CARD_EQUIP_REED_SPEAR | ♠ | 12 |
| 101 | 89 | CARD_EQUIP_HORSE_CHITU | ♥ | 5 |
| 102 | 90 | CARD_EQUIP_HORSE_HANXUE | ♠ | 13 |
| 103 | 91 | CARD_EQUIP_HORSE_WUZHUI | ♦ | 13 |
| 104 | 92 | CARD_EQUIP_HORSE_DILU | ♣ | 5 |
| 105 | 93 | CARD_EQUIP_HORSE_JUEYING | ♠ | 5 |
| 106 | 94 | CARD_EQUIP_HORSE_ZHAOHUANG | ♥ | 13 |
