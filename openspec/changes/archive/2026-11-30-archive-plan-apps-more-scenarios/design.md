# archive-plan-apps-more-scenarios · 设计与落地记录

## Phase 0 实测（Linux x86_64，2026-10-08，改代码前）

| 探针 | 结果 |
| --- | --- |
| `sys_socket` 后 fd 表 | `sock_flag=0x3`（INUSE\|UNBLOCK）但内核仍是 `O_NONBLOCK` —— G1 属实，修复非可选 |
| `st_connect` → listen 中 | 返回 0；残留 `EINPROGRESS` 但成功未被误判 |
| `st_connect` → 无人听 | `ECONNREFUSED`（111）返回 −1；非 EISCONN/ETIME |
| `Create` → 无人听 | −2，errno 保持 ECONNREFUSED |
| `Create` → 不可达超时 | −2；`ReleaseItem` 的 Delete 失败把 errno 改成 `ENOENT` —— 超时分类必须先存 errno |
| D4 `SO_ERROR` | Linux 拒绝未被判成功，不加；若 macOS CI 报假成功再补 |

## 实现偏差（相对正文）

1. `st_wait` 粘滞位用 `poll(timeout=0)` 看 fd，不调 `Schedule(0)`（`StEventSchedule::Wait(0)` 会 `Poll(NULL)` 无限阻塞）。
2. 反代头放不进 8192 时 `DoInput` 不返回 −1（`CallBack` 在 `RecvData<0` 时不会走 `DoOutput`，400 写不出去）；置 `overflow_` 返回正长度，再由 `DoProcess` 写 400。
3. 上游交换失败立刻把该后端 `alive` 置 0，不等探活周期。
4. 聊天室先等 `listening` 再起 B；B 读到 `-t` 不在 join 行提前退出。
5. hook 登记项不挂兴趣，`sys_read` 真等待时再打开。

## Phase 提交表

| Phase | 提交 | 结果 |
| --- | --- | --- |
| 0 实测 | `422c1eb` | 拒绝=ECONNREFUSED；超时 errno 被清实锤 |
| 1 hook | `220ffae` | `st_hook_unittest` 8 项通过 |
| 2 通知 | `1f84513` | `st_notify_unittest` 9 项通过 |
| 3 echo | `8affb97` | `make smoke-echo` 通过 |
| 4 hookdemo | `67f7b88` | `make smoke-hook` 通过 |
| 5 portscan | `750ff54` | `Create` 失败保存 errno；`make smoke-portscan` 通过 |
| 6 redis | `ae9a68f` | `st_redis_resp_unittest` 通过；`make smoke-redis` 通过 |
| 7 proxy | `592a2fe` | 槽位只在样例；头溢出走正长度；`make smoke-proxy` 通过 |
| 8 chat | `4023176` | 先入邮箱再通知；`make smoke-chat` 通过 |

## 工程约束

- `FORMAT_SRC` 白名单新增所有新 `.h/.cc/.cpp` 与三个新单测
- 新二进制全部入 `.gitignore` 并由各目录 `clean` 删除
