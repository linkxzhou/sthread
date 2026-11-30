## ADDED Requirements

### Requirement: hook 不破坏非协程 fd

`sys_socket` SHALL NOT 对 fd 强打协程非阻塞标志（`sock_flag` 只记录状态）；hook 登记项默认不挂 epoll/kqueue 兴趣，协程真正等待时再打开；`sys_close` 只释放自己登记的项。

#### Scenario: hook 单测

- **WHEN** 运行 `st_hook_unittest`（8 项：登记/关闭/普通 fd/等待路径）
- **THEN** 全部通过，daemon 不空转

### Requirement: 通知原语不占 fd

同线程协程通知 SHALL 由 `st_notify` / `st_notify_wait` / `st_wait` 提供且不占用 fd；发现粘滞位时用 `poll(timeout=0)` 探测，不进入无超时阻塞。

#### Scenario: 通知单测

- **WHEN** 运行 `st_notify_unittest`（9 项：先通知后等、先等后通知、粘滞、超时）
- **THEN** 全部通过

### Requirement: 六样例各自冒烟

六个样例 SHALL 各有 `make smoke-*` 本地冒烟且不依赖外网（Redis 用桩服务）：echo 回显一致、portscan 对本机端口分类正确、httpproxy 反代 200/400、redisclient 走 RESP 子集、chat 双客户端消息可达、hookdemo 阻塞代码在协程下并发。

#### Scenario: 冒烟目标

- **WHEN** 本地依次执行 `make smoke-echo/-hook/-portscan/-redis/-proxy/-chat`
- **THEN** 各自通过（本地结果不作为 CI 绿灯）

### Requirement: 连接失败 errno 保真

`StConnection::Create` 失败路径 SHALL 保存失败时刻的 errno 再清理（Linux 实测：连接拒绝为 `ECONNREFUSED`，超时后清理不得把 errno 改成 `ENOENT`）；不引入 `SO_ERROR` 查询。

#### Scenario: 拒绝与超时分类

- **WHEN** `st_connect_errno_unittest` 对监听中/未监听/不可达地址分类
- **THEN** 拒绝=`ECONNREFUSED` 返回 −1；超时返回 −2 且 errno 保持 `ETIME`
