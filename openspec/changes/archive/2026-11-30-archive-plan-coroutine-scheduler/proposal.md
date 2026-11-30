# archive-plan-coroutine-scheduler

归档原 `plan/02-coroutine-scheduler.md`：ucontext 上下文切换、`StThreadItem`/`StThread`、`StThreadSchedule`、堆与定时器的可编译恢复。状态：**已实现**（PR #4）。

## Why

`src/st_thread.cc` 编译不过：旧名（`Thread` / `ThreadSchedule` / `Stack` / `eThreadType`）无定义，上下文切换封装（`context_switch` / `context_exit` / `Stack` / `STACK`）在 ucontext 更新提交中被摘丢。这是 readme 承诺的唯一交付物来源，必须最先恢复。

## What Changes

- D3(A) 命名统一到新名：`StThread` / `StThreadSchedule` / `StEventItem` / `Global*Schedule()` / `LOG_ASSERT`；不加 namespace 包装、不加 typedef 兼容层
- D3(B) `StSysSchedule` 通过 getter 别名 daemon/primo；`StThreadSchedule::Startup` 转发 `StSysSchedule::StartUp`；析构不 delete
- 恢复 `stlib/st_context.h` / `st_context.cc`（`context_init` / `context_switch` / `context_exit`，源自历史 `stlib/st_ucontext.cc`），`STACK` 恢复 `260096`（历史值，后于 plan/12 改 131072）
- `src/st_poll.h`：补 `st_public.h` + `st_context.h`，`StEventItem` 调到 `StThreadItem` 之前，删孤儿 `m_type_`
- `st_epoll.h` / `st_kqueue.h`：删非法 `memset(m_file_.data, …)`
- `app/thread.h` 改为转发 `src/st_thread.h`；`ActiveThreadStartUp` NULL 检查早退
- flag/state：列表成员用 `SetFlag`/`UnsetFlag`/`HasFlag`，生命周期用 `SetState`

## Capabilities

- **New Capabilities**: `coroutine-scheduling`（调度模型与命名不变式）
- **Modified Capabilities**: 无

## Impact

- `src/st_thread.{h,cc}`、`src/st_poll.h`、`stlib/st_context.{h,cc}`、`stlib/st_epoll.h`、`stlib/st_kqueue.h`、`app/thread.h`、`stlib/makefile`、`src/makefile`
- 当时尚未做：arm64 汇编（03 用 stub 过渡，后续真机落地）、D4 符号拆分（03）、协程回收（遗留）
