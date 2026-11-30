## ADDED Requirements

### Requirement: 协程栈复用

协程执行完回调后 SHALL 回到池中挂起，下一次创建 SHALL 复用同一块栈；5 万短连接请求后服务端 VmSize 增量 SHALL 小于 64MB。

#### Scenario: VmSize 回归

- **WHEN** 运行 `st_http_server_unittest`（5 万短连接）
- **THEN** 服务端 VmSize 增量 < 64MB（实测 `-c 32`：+5060KB）

### Requirement: 掩码替换不残留

事件兴趣注册 SHALL 以替换语义设置掩码（不与旧掩码按位或），同 fd 后续注册不残留已注销的兴趣。

#### Scenario: 无残留事件

- **WHEN** 短连接压测中反复注册/注销同一 fd 的兴趣
- **THEN** 无因掩码残留导致的虚假就绪

### Requirement: 无多余删除调用

每个连接生命周期的 epoll/kqueue 注销 SHALL 只含必要调用，不得出现必然 ENOENT 的第二次 `EPOLL_CTL_DEL` 及其错误日志。

#### Scenario: 零失败控制调用

- **WHEN** 压测中统计 `epoll_ctl` 失败次数
- **THEN** 为 0，日志无对应 `LOG_ERROR`

### Requirement: 默认栈 128KB

默认 `STACK` SHALL 为 **131072**（128KB）；变更后 `make -C tests run`、`make -C stlib/tests run`、`make apps TRACE=1` 与一次 `curl` 冒烟 SHALL 全部通过无栈溢出。

#### Scenario: 全量回归换栈

- **WHEN** 以 `STACK=131072` 跑三件套与 apps
- **THEN** 全绿（已实测）

### Requirement: 空闲事件循环零 CPU

空闲 daemon 事件循环 SHALL 阻塞等待而非忙轮询；空闲 `st_dnsserver` CPU SHALL 接近 0。

#### Scenario: 空闲 CPU

- **WHEN** `st_dnsserver` 空转 1 秒
- **THEN** CPU tick 为 0（改前约 100%）
