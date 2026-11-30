# archive-plan-apps-bench-dnsserver · 设计与落地记录

## 落地（2026-09-16，Linux x86_64 agent VM，g++ 13.3）

| Phase | 提交 | 结果 |
| --- | --- | --- |
| 0–3 | `ea5d8f5` | `st_dnsserver`、`st_dns` CLI/退出、`st_wrk` SUMMARY/`--json`、`scripts/bench_*.sh`、根 `make bench-*`、docs |
| 修 g++13/测试 | `959ac78` | `_release_conn`、harvest 去 `st_kqueue.h`、loopback TCP 先于 UDP、app 二进制依赖 `libmthread.a`、bench 强制 `TRACE=0` |
| 修压测可跑 | `2ed314b` | `StConnection::Reset` 归还后再取 buffer、`LOG_TRACE` 编译期控制、dnsserver UDP 只听 IN、DNS 矩阵 `-n == -c` |
| 4 冻结 | 本提交 | `reports/baseline-http.md` / `baseline-dns.md` |

## 验证（冻结跑，`2ed314b`，`TRACE=0 DEBUG=1`）

| 命令 | 结果 |
| --- | --- |
| `make lib` | 绿 |
| `make -C stlib/tests run` | 绿 ALL STLIB TESTS PASSED |
| `make apps` | 绿（dns/memcache/wrk/httpserver/dnsserver；`ldd` 仅系统库） |
| `BENCH_PROFILE=smoke make bench-http` | 绿：complete=10 requests=10 req_per_s=2590.67 errors=0 |
| `BENCH_PROFILE=smoke make bench-dns` | 绿：success=10 fail=0 qps=1000.00 |
| curl 5× `GET /` | 全过（`hello from sthread`） |
| `make -C tests run` | 未全绿（见偏差 5） |

## 偏差（相对计划原文）

1. **DNS 矩阵 `-n == -c`**：同进程一条协程连续多次 `udp_sendrecv` 只有第一次成功（epoll/item 残留，Linux 待复现）；已写进 README/bench 脚本/baseline。
2. **bench 强制 `TRACE=0`**：否则 PVERB 淹没 SUMMARY、dnsserver 打 GB 级日志。
3. **`StConnection::Reset` 补取 buffer**：plan/07 B12 池化缺口，短连接 `errors=0` 的前提。
4. **`st_wrk -d` 仍是时长标签**：每 worker 一批就退出，smoke 2590 req/s 来自 ~4ms 内 10 连接，非稳态。
5. **Linux `make -C tests run`**：`st_context_unittest` SIGABRT（64KiB makecontext 栈，suite `set -e` 停）；`st_sys_api_unittest` UDP `st_recvfrom==4` FAIL（与偏差 1 同类）。未改 `STACK`/`MEM_PAGE_SIZE`。
6. **g++13**：two-phase lookup include 修复、http_parser designated initializer 顺序。
7. keepalive HTTP 矩阵未做（D4=a）；未发明 LICENSE（D8）。

## 未改（不变式守住）

`src/`/`stlib` 调度模型、`STACK` 260096（当时）、`MEM_PAGE_SIZE` 2048、枚举数值、`Instance<T>()` TLS。
