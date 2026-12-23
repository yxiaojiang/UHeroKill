# HK-CORE-007 采纳收口状态

- **Status**　`ADOPTED`
- **Topic**　`HK-CORE-007`
- **Round**　3（终轮采纳）
- **Review Tier**　`L2`
- **Adopted at**　2026-12-23
- **Adopted by**　用户明确采纳第 3 轮定稿与独立终审调整后的顺序，并确认 M1 建议性能阈值
- **Worktree / Branch**　`D:\TEmp\HeroKill-ArchitectureEval`／`codex/architecture-eval`
- **Baseline**　`b5e5d3805c3e684ae2baa880d3d44325e5c8c9f2`

## 定稿与归档索引

- **最终定稿与审核**：[第 3 轮定稿提案](PROPOSAL.md) · [第 3 轮 L2 独立终审](REVIEW.md) · [已采纳决定](../DECISIONS.md)
- **配套设计文档**：[内核设计与 123 迁移蓝图](KERNEL_DESIGN.md) · [源码研究](RESEARCH.md) · [需求与 732 行承接](REQUIREMENTS.md) · [验证与成本门禁](VALIDATION.md) · [174 项既有测试逐名迁移台账](TEST_MIGRATION_REGISTER.md)
- **三轮完整快照**：[第 1 轮归档](Round-01/REVIEW.md) · [第 2 轮归档](Round-02/REVIEW.md) · [第 3 轮归档](Round-03/REVIEW.md)

## 采纳要点

1. 采纳 **路线 B-Clean（留 79 文件 / 16,007 行底座、参考 `123` 六大核心战斗机制与 YGOPro/XMage 架构思想、以 HeroKill 已采纳规则实现原生 C++ 战斗内核）**，以 `M0` + `M1～M6` 替代原 `28C-01～12`；732 行正式验收（006 159 行 + 005 573 行）与 174 项既有批准测试名及有效断言零削减。
2. 按终审 `007-R3-01` 调整后的顺序执行：跨阶段真实业务测试在首次具备全部前提的里程碑完整核销（`M2/M3` 禁止用受控事实充抵 `M4/M5` 才具备的攻防/无懈/判定/生命/多来源断言），落实备注 `N1～N4`。
3. 确认 M1 量化性能建议阈值（可比场景 `<= 1.25x` 基线或 `< 5 ms`；KP-01 B437 `< 5 ms`、峰值帧深 `<= 16`、单根操作峰值预算 `<= 64/256`、热路径零 `UObject`）。
4. 先完成 **M0 基线确认**（归档并移出 R1 原型、重编目标、取得逐名 174/174 全绿与 `StaticGuard` 0 错 0 警），再开启 **M1 1 周（5～8 有效人日）最小骨架试点**；M1 独立 L2 达标并获用户 Go 裁定后再启动 M2。
5. `D:\TEmp\HeroKill-28C01` 第 4 轮候选与原工作树 `Step 29` 继续只读保全，保留回退最新批准 M0 快照 / `b5e5d38` 及路线 A/28C 的出口。
