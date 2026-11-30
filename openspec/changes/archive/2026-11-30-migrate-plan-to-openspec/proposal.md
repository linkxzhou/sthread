# migrate-plan-to-openspec

将 `plan/` 目录的 13 份改进计划文档迁移为 OpenSpec 归档变更，建立 `openspec/specs/` 现状基线，并把治理规则写入 `AGENTS.md`。

## Why

`plan/` 是一次性的分阶段计划目录（01～12 全部落地或明确延期，09 收尾），继续用它承载新计划会无限膨胀且无治理流程。OpenSpec 提供 `proposal → specs → design → tasks → archive` 的生命周期，可让已完成计划归档、在制计划受跟踪、现状约束成为可校验的 spec 基线。

## What Changes

- 新增 `openspec/`（`openspec init`，schema: spec-driven），归档以下 13 份 plan（每份对应一个 archived change，含 proposal / specs / design / tasks 完整四件套，内容提炼自原文并保留落地记录索引）：
  - `archive-plan-foundation-build` ← `plan/01-foundation-build-style.md`（✅ 已完成）
  - `archive-plan-coroutine-scheduler` ← `plan/02-coroutine-scheduler.md`（✅ 已完成）
  - `archive-plan-io-multiplexing-net` ← `plan/03-io-multiplexing-net.md`（✅ 已完成）
  - `archive-plan-apps-tests-compat` ← `plan/04-apps-tests-compat.md` + `plan/04-regression-checklist.md`（✅ 已完成；清单并入归档）
  - `archive-plan-docs-agents-readme` ← `plan/05-docs-agents-readme.md` + `plan/05-landing-notes.md`（✅ 已完成；备注并入归档）
  - `archive-plan-stlib-refactor` ← `plan/06-stlib-refactor-cleanup.md`（✅ 已完成）
  - `archive-plan-src-refactor` ← `plan/07-src-refactor-optimize.md`（✅ 已完成）
  - `archive-plan-apps-bench-dnsserver` ← `plan/08-apps-bench-dnsserver.md`（✅ 已完成）
  - `archive-plan-main-bugfix-cleanup` ← `plan/09-main-bugfix-cleanup.md`（⏳ 收尾中 → 保持为**活跃** change，不全量归档）
  - `archive-plan-cross-platform-android` ← `plan/10-cross-platform-android-httpclient.md`（✅ 已完成；Windows 延期）
  - `archive-plan-apps-more-scenarios` ← `plan/11-apps-more-scenarios.md`（✅ 已落地）
  - `archive-plan-performance-optimization` ← `plan/12-performance-optimization.md`（✅ P1/P2/P3+栈默认值已落地；O4–O9、P8 延期）
  - `README.md`（总索引、硬约束、验收总清单、决策点 D1–D6）→ 并入本变更与 specs 基线
- 新增 `openspec/specs/` 现状基线：把 plan/README 的六条硬约束与 AGENTS.md 九条约定提炼为能力 spec（`coroutine-scheduling`、`event-io-backend`、`client-api`、`build-artifacts`、`benchmark-regression`），归档 delta 时合并生成。
- `AGENTS.md` 新增「计划与变更（OpenSpec）」治理准则，并把指向 `plan/` 的引用改为 `openspec/changes/archive/` 对应路径。
- 仓库其余文档（`readme.md`、`readme_en.md`、`stlib/README.md`、app README、`reports/`、`tests/`、脚本注释）中 `plan/xx` 形式的引用改为指向归档路径。
- **删除 `plan/` 目录**。

## Capabilities

- **New Capabilities**（现状基线，从 plan/README 六条硬约束 + AGENTS.md 九条约定提炼）：
  - `coroutine-scheduling`：协程调度模型（ucontext、栈、同步 API 内部异步、调度语义不变式）
  - `event-io-backend`：epoll/kqueue 双后端一致性与平台分支边界
  - `client-api`：对外 API 形状（`st_*` 超时约定、`tcp/udp_sendrecv` 状态码、hook 层契约）
  - `build-artifacts`：构建产物与零第三方运行时依赖、C++98、双平台编译
  - `benchmark-regression`：压测闭环、冻结基线、回归清单与已知问题口径
- **Modified Capabilities**：无（`openspec/specs/` 当前为空）。

## Impact

- 文档与治理流程变更，**不改任何功能代码**。
- 原 `plan/` 的所有读者（AGENTS.md、readme、各 README、reports、tests 注释）需改指向归档目录。
- 后续新计划一律走 `openspec new change`，`plan/` 不再存在。
