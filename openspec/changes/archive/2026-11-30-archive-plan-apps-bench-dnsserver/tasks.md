# archive-plan-apps-bench-dnsserver · 任务（已完成）

## 1. st_dnsserver

- [x] 1.1 新样例：监听 5353（D5=a），空 ANSWER+NOERROR 处理区外 A（D2=b）（验证：`make apps` 绿）

## 2. 压测闭环

- [x] 2.1 `st_dns` CLI/退出码；`st_wrk` SUMMARY/`--json`（验证：脚本解析成功）
- [x] 2.2 `scripts/bench_{http,dns}.sh` + 根 `make bench-*`（验证：smoke 全绿退出）
- [x] 2.3 bench 强制 `TRACE=0`；`LOG_TRACE` 编译期控制（验证：无 GB 级日志）

## 3. 结构整理

- [x] 3.1 `StConnection::Reset` 归还后再取 buffer（验证：短连接 errors=0）
- [x] 3.2 app 二进制依赖 `libmthread.a`；makefile 统一（验证：`make apps` 全绿）

## 4. 冻结基线

- [x] 4.1 `reports/baseline-http.md` / `baseline-dns.md` 落盘（验证：文件存在且数据与冻结跑一致）
- [x] 4.2 报告口径写明：短连接、单 OS 线程、`-d` 时长标签（验证：文档一致）

## 遗留 / 延期

- 同进程连续 UDP Linux 故障 → 09 待复现
- Linux `st_context_unittest` SIGABRT → 09 记录
- keepalive HTTP 矩阵（D4=a 短连接）→ 不做
