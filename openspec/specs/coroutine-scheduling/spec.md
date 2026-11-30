# coroutine-scheduling Specification

## Purpose

定义协程调度模型的行为基线：ucontext 协作式调度、同步写法内部异步、栈内存上界与复用、同线程通知原语，以及调度语义不变式（枚举数值、`MEM_PAGE_SIZE`、默认栈、TLS 语义、1:1 调度）。调度核心的任何改动先对照本能力。

## Requirements

### Requirement: 调度器命名统一

框架核心 SHALL 统一使用新命名：`StThread` / `StThreadItem` / `StThreadSchedule` / `StEventItem` / `StSysSchedule` / `GlobalThreadSchedule()` / `GlobalEventSchedule()` / `LOG_ASSERT`；不保留旧名（`Thread` / `Manager` / `StEventSuper` 等）、不加 typedef 兼容层、不引入 namespace 包装。

#### Scenario: 旧名清零

- **WHEN** 对 `src/` 与 `stlib/` grep 旧名（`ThreadSchedule`、`StEventSuper`、`GlobalThreadScheduler`、`ASSERT` 宏）
- **THEN** 无定义无引用

### Requirement: 上下文切换封装存在

`stlib/st_context.{h,cc}` SHALL 提供 `context_init` / `context_switch` / `context_exit`（基于系统或 vendored ucontext 的项目层封装），并编入 `stlib/makefile` 与 `libmthread`。

#### Scenario: 调度器可编译

- **WHEN** 执行 `g++ -std=c++98 -fsyntax-only -I. src/st_thread.cc`
- **THEN** 零 error（Apple clang 实测通过）

### Requirement: daemon 与 primo 关系明确

`StSysSchedule` SHALL 通过 getter 别名持有 daemon/primo 协程，`StThreadSchedule::Startup` 仅转发 `StSysSchedule::StartUp`；析构不 delete 所指对象。

#### Scenario: 单一 daemon 循环

- **WHEN** 阅读 `src/st_sys.h` 与 `src/st_thread.h`
- **THEN** 只存在一个 daemon 事件循环入口（`StSysSchedule::StartUp`），无第二个所有权模型

### Requirement: 协程基础语义

协程 SHALL 支持 create / `Yield` / `Sleep` / `Wakeup` / `WakeupParent`，语义以「代码表达的语义意图」为基准修复，不改变设计（如不换队列容器、不动 `MEM_PAGE_SIZE` 与超时默认值）。

#### Scenario: 协程单测

- **WHEN** 运行 `st_thread_unittest`（daemon/primo 可取，`Wait(10)` 真实切换）
- **THEN** 测试通过（arm64 真机 ucontext 落地后成立）

### Requirement: 栈尺寸显式来源

默认 `STACK` 值 SHALL 有明确历史依据（恢复为 `260096`；后续 plan/12 拍板改为 `131072`），不得随意取值；`MEM_PAGE_SIZE` 保持 2048。

#### Scenario: 栈值可追溯

- **WHEN** 查看 `stlib/st_context.h` 中 `STACK` 定义
- **THEN** 值与注释来源（历史 `stlib/ucontext/st_ucontext.h`）一致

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
