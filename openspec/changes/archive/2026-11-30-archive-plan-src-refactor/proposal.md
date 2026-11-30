# archive-plan-src-refactor

归档原 `plan/07-src-refactor-optimize.md`：src 框架核心清理与优化（协程调度 / 事件分发 / 连接 / 服务端）。状态：**已完成**（Phase 0–4，收尾 `ae4a040`/`43bc36f`）。

## Why

`src/` 恢复可编译后仍带历史伤：死代码转发器、内存泄漏路径、`st_*` 骨架与头依赖混乱。作为框架核心需要在「不改行为」口径下清理，并统一 `st_*` 返回值/errno 契约。

## What Changes

- **P-A 死代码**：删 `StEventSchedule::BindItem`、`StSysSchedule::WaitEvents`、`StThreadSchedule::Startup` 转发器；daemon 回调改由 `StSysSchedule::Init` 绑定
- **P-B 泄漏修复**：`StConnection` buffer 池化归还路径；`FreePtr` 语义梳理（HashRemove 后入池）；`StConnection::Reset` 归还后再取 buffer（plan/08 落地补缺）
- **P-C 头依赖收敛**：`st_connection.h` include `st_sys.h`（g++13 two-phase lookup）；删 `st_kqueue.h` 业务渗透；C4 去掉 `StServer`→`app/st_c.h`
- **C1 `WaitFdReady` 统一**：`src/st_sys.cc` 内 8 个 `st_*` 共用内部等待函数；返回值/errno 契约成文（`-1` 超时 ETIME；`-2` 无事件项 EINVAL；`-3` Schedule/Add 失败）
- **D4 事件表容量**：`min(rlim_cur, 65535)`，`setrlimit` 失败仅告警
- **D1 keepalive 诚实注释**：不做真池复用，`FreePtr` 仍 HashRemove，注释明示

## Capabilities

- **New Capabilities**: 无（契约并入 `client-api` 基线）
- **Modified Capabilities**: 无

## Impact

- `src/st_thread.{h,cc}`、`src/st_sys.{h,cc}`、`src/st_connection.{h,cc}`、`src/st_server.h`、`src/st_poll.h`、`tests/`
- 符号快照：`nm -gU libmthread.so` 129 个全局已定义符号；`.a` 1435008 B / `.so` 216000 B（Phase 0 口径）
