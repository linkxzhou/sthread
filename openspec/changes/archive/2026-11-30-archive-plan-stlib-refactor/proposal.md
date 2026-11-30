# archive-plan-stlib-refactor

归档原 `plan/06-stlib-refactor-cleanup.md`：stlib 死代码清理、潜伏 bug 修复、堆 sift、去 st_test 依赖。状态：**已完成**（Phase 0–4，收尾 `cf62edd`）。

## Why

01～05 打通后 stlib 仍带着历史包袱：未使用宏、重复定义、潜伏 bug（线程安全、边界条件）、与 `st_test.h` 的耦合。作为库底座需要在不改行为的前提下打磨干净。

## What Changes

- **Phase 1 死代码**（D1–D7 拍板后执行）：删 `stlib/tiny/`；删 `stlib/ucontext/{uthread.c,uthread.h,ucontext_test.c,ucontext_stub_arm64.c}`（保留 `stlib/tests/ucontext/` 参考样例）；去 `ST_MAXTIME`/`ST_SQUARE`/`ST_VAR`/`ST_STDDEV`、`LOGA`/`Stacktrace`/`StringIndexOf`、空 `DECLARE_*_SINGLETON` 宏、BSD `TAILQ_*`、`ApiResize`、`StFiredEvent.data[]`
- **Phase 2 潜伏 bug**：`operator==` 端口赋值→比较；IPv6 `AF_INET6`+`inet_pton`；`IP`/`IPPort` 改 `__thread`；日志缓冲 `__thread`+`localtime_r`；构造全员初始化；`StHashList` 去哑元、`HashRemove` 返回摘除节点；`~StBufferPool` 重写；`GetUniqid` 加锁；timer 统一 `int64_t`；`epoll_create(size)`；kqueue `EV_ERROR|EV_EOF`→`ST_EVERR`
- **Phase 3 堆算法**：`HeapUp`/`HeapDown` sift 修复（bench N=1e5 push_us≈9479 pop_us≈43042）
- **Phase 4 去 st_test 依赖**：`st_test.o` 不进 `libmthread`（D6），测试宏文档化不改名
- A9 偏差：`time64_t` 仍被 `app/st_c.cc` 使用 → 迁 `stlib/st_def.h` 未删

## Capabilities

- **New Capabilities**: 无（清理不改对外行为；细节并入既有能力基线）
- **Modified Capabilities**: 无

## Impact

- `stlib/` 头文件与 `stlib/tests/`；`src/st_public.h` 去 `#include "stlib/st_test.h"`
- 产物瘦身：`libmthread.a` 1643152→1639776 B；`.so` 220112→219600 B；导出符号 618→615（只减不增）
