# archive-plan-performance-optimization · 设计与落地记录

## 2026-10-08 拍板

| 项 | 决定 |
| --- | --- |
| P1/O1 掩码替换 | **做**（kqueue 本来就是替换，保持 macOS 正确） |
| P2/O2 去 ENOENT DEL | **做** |
| P3/O3 栈复用 | **做**（5 万请求 VmSize < 64MB） |
| 栈默认值 | **做**：`STACK` 260096 → 131072（取代 D6「保持原值」） |
| O7 默认 -O2 / O5 accept 非阻塞 / O4 keepalive 曲线 / O6 兴趣保持 / O9 时钟·NODELAY·dynamic_cast·backlog / O8 Linux libtask asm / P8 SO_REUSEPORT | **全部延期** |

## 本轮落地（`a67127f` 一带）

| 验收 | 结果 |
| --- | --- |
| 空闲 DNS CPU | 1 秒 0 tick（改前约 100%） |
| 5 万请求 VmSize | `-c 32`：12732 → 17792 KB，**+5060 KB** |
| `mmap` / 2000 请求 | 30（约等于并发；改前 2000） |
| 失败的 `epoll_ctl` 与错误日志 | 0 |
| 短连接 QPS | 落在改前同一条噪声带（±15%），未吃到计划估计的 +15%～+35%（客户端握手仍在路径上） |
| `STACK=131072` | 三件套 + `make apps TRACE=1` + 一次 `curl` 全过，无溢出 |

## 口径

- 数字见 `reports/perf-p1-p3-20261008.md`；证据链（系统调用、VmSize、perf）见 `reports/perf-analysis-20261008.md`（不可手改）
- 冻结基线 `reports/baseline-curve.*` 不用本轮覆盖（D7）
- QPS 不进 CI；测量当时没有改库（先测后改）
