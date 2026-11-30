# benchmark-regression Specification

## Purpose

定义性能与回归验证口径：压测闭环（`make bench-*`）可复现、冻结基线不被噪声覆盖、QPS 不进 CI、三件套回归与 known-failure 显式记录、样例冒烟本地化。任何性能相关改动与回归判定以本能力为准。

## Requirements

### Requirement: keepalive 枚举语义正确

连接类型枚举 SHALL 用按位或组合：`eTCP_KEEPLIVE_CONN = 0x11`（`eTCP_CONN | IS_KEEPLIVE`），`Keeplive()` SHALL 返回 `IS_KEEPLIVE` 判定；keepalive 与短连接可正确区分。

#### Scenario: keepalive 单测

- **WHEN** 运行 `st_keepalive_unittest`（枚举 0x11/0x21 组合）
- **THEN** 测试通过，keepalive 连接被正确识别

### Requirement: 测试断言失败可判定

`stlib/st_test.h` 的断言失败 SHALL 以 `exit(1)`（非零）结束进程，使 CI 能凭退出码判定失败。

#### Scenario: 失败断言退出码

- **WHEN** 测试中触发一个失败断言
- **THEN** 进程退出码为 1

### Requirement: 三 app 编译回归

`app/st_dns`、`app/st_memcacheclient`、`app/st_wrk` SHALL 编译通过并链接 `libmthread.a`；DNS 与 HTTP 示例可跑。

#### Scenario: apps 构建

- **WHEN** 执行三个目录的 `make`
- **THEN** 全部产出二进制，`ldd`/`otool -L` 仅系统库

### Requirement: 示例兼容层

示例 app SHALL 通过 `app/st_frame.h` 的 `Frame` 与 `st_init_frame()` 获得调度入口，`st_action` 精简版 SHALL 以 `tcp_sendrecv`/`udp_sendrecv` 为唯一收发路径。

#### Scenario: 示例运行

- **WHEN** 运行 `st_dns`（合成域名冒烟）与 `st_wrk`（`-n 3 -c 3 -d 2s` 本机压测）
- **THEN** 协程创建、IO wait、收发路径可用（arm64 真实 ucontext + L4 之后成立）

### Requirement: 测试套件可运行

`make -C tests run` SHALL 编译并运行全部框架单测；历史测试名经 `tests/st_test_compat.h` 映射到现行 API。

#### Scenario: 回归运行

- **WHEN** 执行 `make -C tests run`
- **THEN** singleton/base/thread/manager/connection/session/keepalive/main 等 unittest 通过或编译通过（含外网依赖项仅编译不强跑）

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
