# archive-plan-docs-agents-readme

归档原 `plan/05-docs-agents-readme.md` 与 `plan/05-landing-notes.md`：`readme.md` 重写、关键类三件套注释、`AGENTS.md` 生效。状态：**已实现**（分支 `impl-plan-05-docs`）。

## Why

`readme.md` 通篇是已不存在的旧 API（`mt_init_frame` / `Frame` / `IMtAction` / `make event`），照做必然失败；关键类缺用途/线程模型/所有权说明；AGENTS.md 未反映 01～04 完成后的真实仓库状态。

## What Changes

- 重写 `readme.md`：环境要求、真实 `make` 目标、核心概念、架构图、API 参考、旧名→新名对照、性能公式、已知限制、风格与许可证说明
- 重写 `AGENTS.md`：反映 01～04 完成后的仓库状态与九条约定
- 关键类三件套注释（用途/线程模型/所有权）：`StThreadSchedule`、`StEventSchedule`、`StThread`、`StThreadItem`、`StEventItem`、`StConnection`、`StClientConnection`、`StConnectionManager`、`StSysSchedule`、`StServer`、`Singleton`、`UtilPtrPool`、`StHeapTimer`、`StIOState`、`StBuffer`/`StBufferPool`、`StClosure`
- 来源说明：`app/st_memcacheclient/README.md`、`app/st_wrk/THIRD_PARTY.md`、`stlib/tests/ucontext/README.sthread.md`
- D1 措辞统一为「本仓库 style（LLVM 基线 + `m_x_`）」；D6 不代选本仓库 `LICENSE`，README 写明待维护者决定

## Capabilities

- **New Capabilities**: 无（纯文档变更，`.openspec.yaml` 已设 `skip_specs: true`）
- **Modified Capabilities**: 无

## Impact

- `readme.md`、`AGENTS.md`、上述关键类头文件注释、三个来源说明文件
- 注释-only 改动后 `make lib` 仍通过
