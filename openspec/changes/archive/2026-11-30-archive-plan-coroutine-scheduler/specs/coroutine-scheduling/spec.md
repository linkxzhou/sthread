## ADDED Requirements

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
