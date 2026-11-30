## ADDED Requirements

### Requirement: 协程调度模型

系统 SHALL 提供基于 ucontext 的协作式协程调度：同一 OS 线程内多协程并发，业务层以同步写法调用，框架内部通过 Yield 与 daemon 多路复用实现异步等待。

#### Scenario: 协程创建与并发运行

- **WHEN** 使用方调用协程创建接口并启动调度框架
- **THEN** 多个协程在同一 OS 线程内交替执行，创建者无需编写回调或状态机

#### Scenario: 同步阻塞语义

- **WHEN** 协程内调用带超时的网络收发接口
- **THEN** 调用方观察到同步返回（成功字节数或错误码），等待期间其他协程继续运行

### Requirement: 调度语义不变式

对既有调度行为的任何变更 SHALL 保持以下不变式：枚举数值、`MEM_PAGE_SIZE`（2048）、默认栈尺寸（131072）、`Instance<T>()` 的线程局部语义、1:1 线程内调度（不引入 M:N 跨线程调度）。

#### Scenario: 升级不改行为

- **WHEN** 库经过重构或优化后使用方重新编译既有程序
- **THEN** 上述不变式的可观测值保持不变，既有单测全部通过

### Requirement: 协程栈内存上界

单协程栈占用 SHALL 维持公式 `MEM_PAGE_SIZE * 2 + (STACK / MEM_PAGE_SIZE + 1) * MEM_PAGE_SIZE`（STACK=131072 时约 137216 B），后续改动不得增大该占用。

#### Scenario: 栈占用回归

- **WHEN** 修改栈管理或调度代码后运行栈内存单测
- **THEN** 单协程栈占用不超过上述公式计算值

### Requirement: 协程生命周期回收

协程执行完回调后 SHALL 回到池中挂起供下次创建复用，不得为每次请求重新映射一块新栈。

#### Scenario: 高并发短连接内存

- **WHEN** 服务端处理 5 万次短连接请求
- **THEN** 服务端 VmSize 增量小于 64MB（tests/st_http_server_unittest 校验）

### Requirement: 同线程协程通知

同一 OS 线程内的协程通知 SHALL 通过 `st_notify` / `st_notify_wait` / `st_wait` 完成，不占用 fd。

#### Scenario: 粘滞通知立即返回

- **WHEN** 协程调用 `st_wait` 时发现通知粘滞位已置
- **THEN** 用 `poll(timeout=0)` 探测 fd 后立即返回，不进入无限期阻塞
