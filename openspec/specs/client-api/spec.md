# client-api Specification

## Purpose

定义 libmthread 对外可观测的 API 契约：`app/st_c.h` 契约 API 的形状与稳定性、`st_*` 超时包装与 `tcp/udp_sendrecv` 两套错误码体系、`sys_*` POSIX hook 的 libc 形状，以及 keepalive、连接失败 errno 等关键语义。使用方与框架以这些契约对接，任何变更须先对照本能力。

## Requirements

### Requirement: 双层符号命名空间

框架内部带超时 API SHALL 用 `st_` 前缀（`src/st_sys.h`，如 `st_read`/`st_sendto` 带 timeout 参数）；syscall hook SHALL 用 `sys_` 前缀（`app/st_sys.h`，POSIX 形状）；两套 `extern "C"` 符号 SHALL 无同名冲突，`__` 前缀保留标识符不再自用。

#### Scenario: 同链不冲突

- **WHEN** 同一程序同时使用 `st_*` 框架 API 与 `sys_*` hook 并链接 `libmthread.so`
- **THEN** 链接零符号冲突（`nm` 检查无重复定义）

#### Scenario: 头实现自洽

- **WHEN** 对照 `src/st_sys.h` 声明与 `src/st_sys.cc` 定义
- **THEN** 函数名一一对应（历史 `_recvfrom`/`__sendto` 混杂已消除）

### Requirement: 对外 API 名不变

`app/st_c.h` 暴露的 `udp_sendrecv` / `tcp_sendrecv` / `st_set_hook_flag` / `st_set_private` / `st_get_private` SHALL 保持名称与签名不变。

#### Scenario: 使用方零改动升级

- **WHEN** 仅重链新库重编译既有使用方
- **THEN** 无 API 名/签名变化引起的编译错误

### Requirement: 产物首次落地

`make -C src`（后统一为根 `make lib`）SHALL 产出 `libmthread.a` 与 `libmthread.so`，`otool -L` / `ldd` 仅见系统库。

#### Scenario: 库产出验证

- **WHEN** 执行 `make -C src`（历史命令口径）
- **THEN** 两产物存在且依赖仅系统库

### Requirement: 事件调度初始化安全

`StEventSchedule` 的成员 SHALL 在构造时完成初始化（`m_thread_schedule_` 初始化为 NULL），Init 失败路径可通过 `Reset()` 复原。

#### Scenario: Init 失败不悬挂

- **WHEN** `StEventSchedule::Init` 失败
- **THEN** 可安全析构/重试，无未初始化成员读取

### Requirement: epoll 头自洽

`stlib/st_epoll.h` SHALL 编译通过：成员名统一 `m_file_`（无 `m_file_events_` 幽灵成员）、独立 include guard、显式 `<fcntl.h>`；kqueue 同步。

#### Scenario: epoll 单独语法检查

- **WHEN** 对 include `st_epoll.h` 的翻译单元做语法检查
- **THEN** 零 error

### Requirement: st_* 返回值与 errno 契约

`src/st_sys.h` 的 8 个 `st_*` 包装 SHALL 遵守统一契约：成功返回正数（`n==0` 表示句柄/对端关闭）；超时 `-1` 且 `errno=ETIME`；`-2` 仅表示无事件项（`errno=EINVAL`）；`-3` 仅表示 `Schedule`/`Add` 失败。公共前置：未开 hook → `-1`/`ENOSYS`；非法 fd → `-1`/`EINVAL`；`EINTR` 重试；`EAGAIN`/`EWOULDBLOCK`（connect 含 `EINPROGRESS`）挂起再试。

#### Scenario: 契约对照表回归

- **WHEN** 运行 `st_sys_api_unittest` 覆盖读/写/收/发/connect/accept 各错误分支
- **THEN** 返回值与 errno 组合符合契约表（2026-10 更正口径：等待唤醒无 IO 事件返回 `-1` 不再 `-3`）

### Requirement: 内部等待统一实现

`src/st_sys.cc` 的全部 `st_*` SHALL 共用内部 `WaitFdReady` 等待函数，不各自重复挂起/重试逻辑。

#### Scenario: 单点维护

- **WHEN** 修改等待重试策略
- **THEN** 只改 `WaitFdReady` 一处，全部 `st_*` 行为同步

### Requirement: 连接缓冲池化归还

`StConnection` 的收发缓冲 SHALL 来自池并按生命周期归还：`Reset()` 先归还旧缓冲再取新缓冲，重复 accept 不因 `recvbuf==NULL` 失败。

#### Scenario: 短连接重复 accept

- **WHEN** 同一 server 连续 accept 多个短连接各收发一次
- **THEN** 无 `recvbuf==NULL` 断言，无缓冲泄漏（ASan 验证）

### Requirement: 事件表容量与限流

fd 事件表容量 SHALL 取 `min(rlim_cur, 65535)`；`setrlimit` 失败仅告警不阻断。

#### Scenario: 低 ulimit 环境

- **WHEN** 在 `RLIMIT_NOFILE` 较小的环境启动框架
- **THEN** 按上限截断容量并告警，进程正常运行

### Requirement: 服务端头依赖收敛

`src/st_server.h` SHALL NOT include `app/st_c.h`；业务渗透到 `src/` 的 `st_kqueue.h` 直接 include SHALL 被移除（经 `st_poll.h` 统一）。

#### Scenario: include 检查

- **WHEN** 对 `src/` 做 include 依赖扫描
- **THEN** 无 `app/st_c.h` 反向依赖、无平台头直连（仅 `st_poll.h`）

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
