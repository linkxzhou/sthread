## ADDED Requirements

### Requirement: HTTP 压测闭环

`make bench-http` SHALL 以脚本起停 `st_httpserver`（PID 管理）、用 `st_wrk` 压测并将 SUMMARY 写入 `reports/`；主路径为 HTTP 短连接（`Connection: close`），默认 `BENCH_PROFILE=smoke` 并强制 `TRACE=0`。

#### Scenario: smoke 压测

- **WHEN** 执行 `BENCH_PROFILE=smoke make bench-http`
- **THEN** SUMMARY 输出（complete/requests/req_per_s/errors）且进程正常退出，报告落盘

### Requirement: DNS 压测闭环

`make bench-dns` SHALL 起停 `st_dnsserver`（默认端口 5353）并以 `st_dns` 客户端矩阵压测；矩阵 SHALL 使用 `-n == -c`（每协程一次查询）规避同进程连续 UDP 的历史限制。

#### Scenario: DNS smoke

- **WHEN** 执行 `BENCH_PROFILE=smoke make bench-dns`
- **THEN** SUMMARY（success/fail/qps）输出且退出码 0

### Requirement: 冻结基线

压测 SHALL 产出冻结基线 `reports/baseline-http.md` / `baseline-dns.md`（Linux smoke、短连接、单 OS 线程、`-d` 为时长标签），后续常规压测不得覆盖。

#### Scenario: 基线文件保全

- **WHEN** 再次执行任意 `make bench-*`
- **THEN** `baseline-*.md` 内容不变

### Requirement: wrk 输出结构化

`st_wrk` SHALL 提供 SUMMARY 行与 `--json` 输出，便于脚本解析；`-d` 语义为时长标签（每 worker 一批退出），help 文案如实说明。

#### Scenario: JSON 输出

- **WHEN** `st_wrk --json` 压测本地 httpserver
- **THEN** 输出合法 JSON 且字段与 SUMMARY 一致

### Requirement: 短连接主路径正确性

HTTP 短连接主路径 SHALL `errors=0`：`StConnection::Reset` 归还旧缓冲后重新取缓冲，重复 accept 不失败；无多余 `EPOLL_CTL_DEL` 错误日志。

#### Scenario: smoke 零错误

- **WHEN** 冻结跑（`TRACE=0 DEBUG=1`）`bench-http` smoke
- **THEN** `errors=0`（实测 complete=10 requests=10 errors=0）
