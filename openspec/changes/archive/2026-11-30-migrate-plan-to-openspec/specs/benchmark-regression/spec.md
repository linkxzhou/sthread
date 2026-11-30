## ADDED Requirements

### Requirement: 压测闭环可复现

HTTP 与 DNS 压测 SHALL 通过 `make bench-http` / `make bench-dns` 复现：脚本负责起停 server（PID 管理），结果写入 `reports/`，默认 `BENCH_PROFILE=smoke`。

#### Scenario: smoke 压测

- **WHEN** 执行 `BENCH_PROFILE=smoke make bench-http` 与 `make bench-dns`
- **THEN** 输出 SUMMARY 且进程正常退出，报告落盘 `reports/`

### Requirement: 冻结基线不受噪声覆盖

`reports/baseline-*.md` 为冻结基线（Linux smoke、短连接、单 OS 线程），SHALL 不被后续常规压测报告覆盖；QPS 数字 SHALL 不进 CI 门禁（同机噪声约 ±15%）。

#### Scenario: 基线保全

- **WHEN** 新一轮性能优化跑 `make bench-curve` 并落盘报告
- **THEN** `baseline-*` 文件不变，新报告独立命名

### Requirement: 回归清单口径

回归验证 SHALL 以三件套为准：`make lib`、`make test`（stlib）、`make -C tests run`；已知失败项（如 Linux `st_context_unittest` SIGABRT、同进程连续 UDP 仅 Linux 待复现）SHALL 显式记录为 known-failure，不静默跳过。

#### Scenario: 回归执行

- **WHEN** 在 macOS arm64 执行三件套
- **THEN** 全部通过；Linux 上 known-failure 单独列出且不被掩盖

### Requirement: 样例冒烟本地化

六个新样例（echo / portscan / httpproxy / redisclient / chat / hookdemo）的冒烟 SHALL 通过 `make smoke-*` 在本地执行，不进 CI；库级单测 SHALL 进 `make -C tests run`。

#### Scenario: 样例冒烟

- **WHEN** 本地执行 `make smoke-echo` 等六个冒烟目标
- **THEN** 各自通过且不依赖外网服务（redis 用 `scripts/redis_stub.py` 桩）

### Requirement: UDP 连续请求限制口径

同进程同协程连续多次 `udp_sendrecv` 的历史 Linux 故障 SHALL 保持「待复现」口径：macOS arm64 4 次 loopback 已通过，DNS 压测矩阵使用 `-n == -c`（每协程一次查询）规避，直至根因修复。

#### Scenario: DNS 压测矩阵

- **WHEN** 执行 `make bench-dns`
- **THEN** 默认矩阵为每协程一次查询，结果无挂起
