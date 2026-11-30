# migrate-plan-to-openspec · 设计

## 目标与非目标

**目标**

1. 13 份 plan 文档迁入 OpenSpec：已完成的 12 份归档为 archived change；`plan/09` 收尾中，迁为**活跃** change 并保留任务清单。
2. 建立 `openspec/specs/` 现状基线（5 个能力 spec），归档 delta 合并后成为后续变更的「先查再动手」基准。
3. `AGENTS.md` 增加 OpenSpec 治理准则；全仓库 `plan/` 引用改指向新路径；删除 `plan/`。

**非目标**

- 不改任何功能代码、构建脚本行为、测试语义。
- 不改写 plan 原文的论证内容——归档件保留提炼后的 proposal/specs/design/tasks，原始细节以「落地记录」摘要与 reports/ 为准（plan 原文随目录删除，git 历史仍可追溯）。
- 不处理 plan/09 未完成的 Linux 验收（那是 `fix-main-bugfix-cleanup` 活跃变更的事）。

## 架构决策

### A1. 一份 plan 一个 change，而非一个能力一个 change

plan 编号（01～12）承载的是**变更批次**而非能力边界，与 OpenSpec change 一一对应最保真：

| plan | change-id | 归属 |
| --- | --- | --- |
| 01 | `archive-plan-foundation-build` | archive |
| 02 | `archive-plan-coroutine-scheduler` | archive |
| 03 | `archive-plan-io-multiplexing-net` | archive |
| 04（含 regression-checklist） | `archive-plan-apps-tests-compat` | archive |
| 05（含 landing-notes） | `archive-plan-docs-agents-readme` | archive |
| 06 | `archive-plan-stlib-refactor` | archive |
| 07 | `archive-plan-src-refactor` | archive |
| 08 | `archive-plan-apps-bench-dnsserver` | archive |
| 09 | `fix-main-bugfix-cleanup` | **changes/（活跃）** |
| 10 | `archive-plan-cross-platform-android` | archive |
| 11 | `archive-plan-apps-more-scenarios` | archive |
| 12 | `archive-plan-performance-optimization` | archive |
| README | 并入本变更 proposal + specs 基线 | — |

change-id 采用用户准则要求的「动词开头 kebab-case」；`archive-` 前缀标识这批是历史迁移件。

### A2. specs 基线的粒度

OpenSpec 要求 spec 描述「可观测行为」而非实现。plan/README 的六条硬约束与 AGENTS.md 九条约定映射为 5 个能力：

- `coroutine-scheduling` ← 硬约束 6（同步写法内部异步）、约定 2/4/9（调度语义不变式）
- `event-io-backend` ← 硬约束 3（Linux epoll / macOS kqueue、分支不渗业务层）、约定 3
- `client-api` ← 约定 5/7（契约 API、错误码、hook 形状）、约定 8（C++98 对 API 的约束并入 build）
- `build-artifacts` ← 硬约束 1/2/4/5（API 兼容、C++98、LLVM+m_x_、零第三方）、约定 1/8
- `benchmark-regression` ← plan/04 清单与 plan/08 冻结基线口径（QPS 不进 CI、smoke 本地跑）

每个归档 change 的 specs delta 只写该批变更**当时引入**的需求；合并后基线即当前现状。历史 plan 里大量「修复 XX 笔误」属一次性事实，不上升为需求，只进 proposal/design 的落地记录摘要。

### A3. 归档件的内容来源与长度

每份归档 change 四件套的内容映射：

- `proposal.md`：plan 的「目标 / 做·不做 / 与用户需求对照」→ Why / What Changes / Capabilities / Impact
- `specs/**`：plan 的「验收清单」中可观测行为部分 → Requirement + Scenario
- `design.md`：plan 的「现状盘点 / 问题与风险 / 决策点」摘要 + 落地记录（§9/§10）要点
- `tasks.md`：plan 的分步步骤 → 全部勾选为 `[x]`（已完成项）；延期项以普通 bullet 列入「遗留 / 延期」小节

### A4. 引用替换规则

| 旧引用 | 新引用 |
| --- | --- |
| `plan/README.md` | `openspec/specs/`（基线）+ `openspec/changes/archive/` |
| `plan/09-main-bugfix-cleanup.md` | `openspec/changes/fix-main-bugfix-cleanup/` |
| `plan/04-regression-checklist.md` | `openspec/changes/archive/archive-plan-apps-tests-compat/` |
| `plan/NN-xxx.md`（已完成） | `openspec/changes/archive/archive-plan-xxx/` |
| 正文行内 `plan/NN D#` 决策引用 | 保留文案，路径改归档（如 `(archive-plan-apps-bench-dnsserver D4=a)`） |

reports/ 冻结基线文件本身是历史测量记录，仅改链接不改数据。

## 风险

1. **引用遗漏**：以 `grep -rn "plan/"` 收口，迁移后必须零残留（`.git` 除外）。
2. **语义漂移**：归档件是提炼不是搬运；落地记录数字（提交号、字节数）原样保留，不在提炼中篡改。
3. **openspec validate 兼容**：归档件须满足 schema 校验（Requirement 必须带 Scenario、`####` 四级标题）；批量生成后逐一 `openspec validate --strict`。

## 开放问题

无——迁移口径已按 proposal 拍板：09 活跃、12 份归档、README 并入基线。
