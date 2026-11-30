# archive-plan-performance-optimization · 任务（已完成）

## 1. 落地四项

- [x] 1.1 P1：`AddEvent` 掩码替换语义（验证：无残留虚假就绪）
- [x] 1.2 P2：去多余 `EPOLL_CTL_DEL` 与两行 LOG_ERROR（验证：失败计数 0）
- [x] 1.3 P3：协程栈池化复用（验证：5 万请求 VmSize +5060KB < 64MB；mmap 30 次）
- [x] 1.4 `STACK` → 131072（验证：三件套 + apps + curl 全绿）

## 2. 验收

- [x] 2.1 空闲 `st_dnsserver` CPU 0 tick（验证：1 秒采样）
- [x] 2.2 报告落盘且不覆盖冻结基线（验证：`reports/perf-p1-p3-20261008.md` 存在；`baseline-curve.*` 未变）

## 遗留 / 延期

- O4 keepalive 曲线 / O5 / O6 / O7 / O8 / O9 / P8 → 延期（列表见 design.md 拍板表）
- QPS 不进 CI（口径不变）
