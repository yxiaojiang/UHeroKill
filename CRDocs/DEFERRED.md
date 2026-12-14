# 延期项与待实机验证清单（DEFERRED）

> 仅保留仍然有效的延期项与验收条件；已关闭或仅属于历史任务的条目随任务归档。

## S19B-D01　主印来源技能实时绑定校验（`DEFERRED`，归 Step 23～24）

- **来源**　Step 19B 第 2 轮独立复审（`S19B-R1-03` 恢复条件约定）。当前 `IsSourceAnchoredAndPresent` 对 `MainSeal` 来源直接放行，独立探针实测零费用主印实例在无主印系统时重验通过。[主印分支](../Source/HeroKillCore/Private/Skills/HeroKillSkillRegistry.cpp#L128) · [复审记录](REVIEW.md#step-19b-第-2-轮独立复审)
- **验收条件**　主印装配与绑定接入后，主印来源技能在出队与确认两点按持有者当前主槽的实际主印及其授予技能实时校验。补回归：卸下或更换主印后确认重验以“来源已不在位”跳过且零消耗，其他持有者或其他主槽的同名授予不得误放行。
