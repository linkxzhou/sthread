# archive-plan-performance-optimization

归档原 `plan/12-performance-optimization.md`：短连接曲线在并发 ~10 就变平的瓶颈分析与优化。状态：**本轮已落地**（P1/P2/P3 + 栈默认值，`a67127f` 一带）；O4–O9、P8 延期。

## Why

`make bench-curve` 显示短连接 QPS 在并发 10 附近进入平台期。实测证据（`reports/perf-analysis-20261008.md`）指向：兴趣掩码按位或导致的残留事件、每请求一次多余的 `EPOLL_CTL_DEL`（ENOENT + 两行错误日志）、每请求一块新协程栈（mmap 2000 次/2000 请求）、256KB 默认栈放大内存压力。

## What Changes

- **P1/O1** `StIOState::AddEvent` 改替换兴趣掩码（不再 `|=` 旧掩码；kqueue 本来就是替换）
- **P2/O2** 去掉每请求打到 ENOENT 的第二次 `EPOLL_CTL_DEL` 及两行 `LOG_ERROR`
- **P3/O3** 协程跑完回调回池挂起，下次 `CreateThread` 复用同一块栈
- **栈默认值** `STACK` 260096 → **131072**（128KB，取代 D6「保持原值」）
- 验收：空闲 `st_dnsserver` CPU 100%→0；5 万请求 VmSize 增量 +5060KB（<64MB）；mmap 2000→30；QPS 落在原噪声带（±15%），不进 CI

## Capabilities

- **New Capabilities**: 无（不变式并入 `coroutine-scheduling`/`event-io-backend` 基线）
- **Modified Capabilities**: 无

## Impact

- `stlib/st_epoll.h`、`stlib/st_kqueue.h`、`src/st_thread.{h,cc}`、`stlib/st_context.h`（STACK）、`tests/st_http_server_unittest.cpp`（VmSize 校验）
- 冻结基线 `reports/baseline-curve.*` 不被本轮覆盖（D7）
