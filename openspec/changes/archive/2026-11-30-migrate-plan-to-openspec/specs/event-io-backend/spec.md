## ADDED Requirements

### Requirement: 编译期后端二选一

事件后端 SHALL 在编译期按平台二选一：Apple / OpenBSD 走 kqueue（`stlib/st_kqueue.h`），其余（含 Linux、Android）走 epoll（`stlib/st_epoll.h`），由 `src/st_poll.h` 按 `ST_POLL_*` 宏选择。

#### Scenario: 平台自动选择

- **WHEN** 在 macOS 或 Linux 上执行 `make lib`
- **THEN** 分别只有 kqueue 或 epoll 后端参与编译，另一条路径不产生代码

### Requirement: 双后端公开接口一致

`StIOState` 在 epoll 与 kqueue 两条路径上的公开接口 SHALL 完全一致，平台分支不得渗透到业务层。

#### Scenario: 同一用例双平台通过

- **WHEN** 同一套 `make -C tests run` 用例分别在 macOS 与 Linux 上运行
- **THEN** 行为一致，测试结果相同

### Requirement: 兴趣掩码替换语义

`StIOState::AddEvent` SHALL 以替换而非按位或的方式设置兴趣掩码，kqueue 与 epoll 语义保持一致。

#### Scenario: 重复注册同一 fd

- **WHEN** 同一 fd 先后注册读写、再只注册读
- **THEN** 最终兴趣集合为最后一次注册的掩码，不残留旧事件且无 `ENOENT` 错误日志

### Requirement: 事件循环空闲零占用

空闲状态下 daemon 事件循环 SHALL 阻塞等待事件，不忙轮询。

#### Scenario: 空闲服务端 CPU

- **WHEN** `st_dnsserver` 启动后无任何请求
- **THEN** 进程 CPU 占用接近 0（改前忙轮询约为 100%）
