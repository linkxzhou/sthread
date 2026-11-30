# archive-plan-apps-more-scenarios

归档原 `plan/11-apps-more-scenarios.md`：六个新样例 echo / 端口扫描 / HTTP 反代 / Redis / 聊天室 / POSIX hook。状态：**已落地**（Phase 0–8；冒烟只在本地跑）。

## Why

样例覆盖面不足：缺少 echo、端口扫描、反代、Redis 协议、聊天室、hook 演示这些常见场景。同时探针暴露了 hook 层的真实缺陷（`sys_socket` 强打非阻塞标志、缺事件项、`sys_close` 释放他人项），需要一并修复并用样例验证。

## What Changes

- **hook 修复**（Phase 1，`220ffae`）：`sys_socket` 不再强打 `ST_FD_FLG_UNBLOCK`；缺事件项时自己登记不挂兴趣（兴趣开着 owner 为 NULL 会致 daemon 空转）；`sys_close` 只释放自己的项；`tests/st_hook_unittest.cpp` 8 项
- **通知原语**（Phase 2，`1f84513`）：`st_notify` / `st_notify_wait` / `st_wait`；粘滞路径用 `poll(timeout=0)` 不走 `Schedule(0)`（后者会无限期阻塞）
- **六个样例**：`st_echo`（3，`8affb97`）、`st_hookdemo`+`blocking_client`（4，`67f7b88`）、`st_portscan`（5，`750ff54`，`Create` 失败保存 errno，不加 SO_ERROR）、`st_redisclient`（6，`ae9a68f`，RESP 子集 + `scripts/redis_stub.py`）、`st_httpproxy`（7，`592a2fe`，头溢出走正长度再写 400）、`st_chat`（8，`4023176`，先入邮箱再通知）
- `FORMAT_SRC` 白名单扩充；新二进制入 `.gitignore` 与 clean

## Capabilities

- **New Capabilities**: 无（行为并入 `client-api` hook/通知条目与 `benchmark-regression` 样例口径）
- **Modified Capabilities**: 无

## Impact

- `app/st_echo`、`app/st_portscan`、`app/st_httpproxy`、`app/st_redisclient`、`app/st_chat`、`app/st_hookdemo`、`src/st_sys.h`（st_wait 注释）、`src/st_connection.h`（D3 errno）、`tests/`、`scripts/redis_stub.py`、根 `makefile`（smoke-*）
