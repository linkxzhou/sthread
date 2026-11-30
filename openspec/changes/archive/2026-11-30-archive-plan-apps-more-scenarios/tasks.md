# archive-plan-apps-more-scenarios · 任务（已完成）

## 1. hook 修复

- [x] 1.1 `sys_socket` 不强打非阻塞标志；缺项自登记不挂兴趣（验证：`st_hook_unittest` 8 项）
- [x] 1.2 `sys_close` 只释放自己的项（验证：同上）

## 2. 通知原语

- [x] 2.1 `st_notify`/`st_notify_wait`/`st_wait`；粘滞走 `poll(0)`（验证：`st_notify_unittest` 9 项）

## 3. 六样例

- [x] 3.1 echo：`st_echoserver`/`st_echoclient`（验证：`make smoke-echo`）
- [x] 3.2 hookdemo：`blocking_client` + `st_hookdemo`（验证：`make smoke-hook`）
- [x] 3.3 portscan：`Create` 失败保存 errno（验证：`make smoke-portscan` + `st_connect_errno_unittest`）
- [x] 3.4 redis：RESP 子集 + `scripts/redis_stub.py`（验证：`st_redis_resp_unittest` + `make smoke-redis`）
- [x] 3.5 proxy：槽位样例内；头溢出 400（验证：`make smoke-proxy`）
- [x] 3.6 chat：先入邮箱再通知（验证：`make smoke-chat`）

## 4. 工程收尾

- [x] 4.1 `FORMAT_SRC` 扩充；二进制入 `.gitignore`/clean（验证：`make format-check` 绿；clean 后无残留）

## 遗留 / 延期

- D4 SO_ERROR（macOS 拒绝误判成功场景）→ 仅在 CI 暴露时补
- 冒烟不进 CI（口径见 benchmark-regression 基线）
