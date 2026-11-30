## ADDED Requirements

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
