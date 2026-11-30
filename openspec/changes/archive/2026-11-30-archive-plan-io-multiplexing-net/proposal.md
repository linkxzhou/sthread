# archive-plan-io-multiplexing-net

归档原 `plan/03-io-multiplexing-net.md`：epoll·kqueue / `StEventSchedule` / `StConnection`·`StServer` / syscall hook / TCP·UDP 的打通，`libmthread.a`/`.so` 首次产出。状态：**已实现**（PR #5）。

## Why

`src/` 恢复可编译后，readme 承诺的交付物（`libmthread.a`/`.so`）仍无法产出：两套同名 `extern "C" __*` 符号（带 timeout 的框架 API vs POSIX 形状的 hook）签名冲突，`st_epoll.h` 有硬错误，`StEventSchedule` 构造未初始化成员。

## What Changes

- **D4 符号拆分**：框架内部带超时 API 改 `st_*` 前缀（`src/st_sys.*`），syscall hook 改 `sys_*` 前缀（`app/st_sys.*`）；恢复 HOOK 宏/syscall 表/`sock_flag`；`app/st_c.h` 对外 API 名保持不变
- `st_epoll.h`：`m_file_events_` → `m_file_`，独立 include guard，补 `<fcntl.h>`；`st_kqueue.h` 同步 guard/include
- `StEventSchedule::m_thread_schedule_` 构造初始化为 NULL；新增 `Reset()` 供 Init 失败路径
- `src/st_manager.h` 转发到 `st_sys.h`
- `libmthread.a` / `libmthread.so` 首次在本机（Apple Silicon）产出；arm64 以 `ucontext_stub_arm64.c` 过渡（协程切换未实现，仅保证可链接；真实 asm 后续落地）

## Capabilities

- **New Capabilities**: `event-io-backend`（双后端骨架）、`client-api`（`st_*` 与 `sys_*` 两层契约）
- **Modified Capabilities**: 无

## Impact

- `src/st_sys.{h,cc}`（9 函数改名）、`app/st_sys.{h,cc}`（17 函数改名）、`src/st_connection.{h,cc}`、`src/st_server.h`、`app/st_c.{h,cc}`、`src/makefile`、`stlib/st_{epoll,kqueue}.h`
- 波及约 15 个调用点文件（随 04 继续）
