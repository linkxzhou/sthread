# archive-plan-apps-bench-dnsserver

归档原 `plan/08-apps-bench-dnsserver.md`：HTTP/DNS 压测闭环 + `st_dnsserver` + apps 结构整理。状态：**已完成**（基线冻结于 Linux agent VM，g++ 13.3）。

## Why

仓库缺端到端性能证据：httpserver 无压测闭环、无 DNS 服务端样例、apps 目录结构未整理。需要可复现的 `make bench-*` 与冻结基线来守住回归。

## What Changes

- `st_dnsserver` 新样例（默认监听 5353，D5=a）；`st_dns` 补 CLI 与退出码；`st_wrk` 补 SUMMARY/`--json` 输出
- `scripts/bench_http.sh` / `bench_dns.sh`：脚本起停 server（PID），报告写 `reports/`
- 根 `make bench-http` / `bench-dns` / `bench`（默认 `BENCH_PROFILE=smoke`，强制 `TRACE=0`）
- 结构整理：apps makefile 统一、`LOG_TRACE` 受 `#ifdef TRACE` 控制、app 二进制依赖 `libmthread.a`
- 冻结基线 `reports/baseline-http.md` / `baseline-dns.md`（commit `2ed314b` 口径）
- 顺手修：`StConnection::Reset` 归还后再取 buffer（plan/07 B12 池化缺口）；dnsserver UDP fd 只听 IN；DNS 矩阵 `-n == -c`

## Capabilities

- **New Capabilities**: `benchmark-regression`（压测闭环与冻结基线口径）
- **Modified Capabilities**: 无

## Impact

- `app/st_dnsserver`、`app/st_dns`、`app/st_wrk`、`scripts/`、根 `makefile`、`make.inc`、`reports/`
- 决策：D4=a（短连接主路径）、D5=a（5353）、D6（`-d` 为时长标签）、D8（不发明 LICENSE）
