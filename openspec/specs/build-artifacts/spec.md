# build-artifacts Specification

## Purpose

定义构建与产物基线：`libmthread.a`/`.so` 唯一交付物、零第三方运行时依赖、C++98、双平台编译（Linux/macOS/Android NDK）、平台抽象集中、`.clang-format` 风格权威与自带测试框架。构建系统与产物组成的改动先对照本能力。

## Requirements

### Requirement: stlib 绿色基线

`stlib/` 四个测试（`st_buffer_test` / `st_hash_list_test` / `st_heap_test` / `st_heap_timer_test`）SHALL 在 Linux 与 macOS 上编译并运行通过，`-std=c++98` 下零 error。

#### Scenario: stlib 测试运行

- **WHEN** 执行 `make test`（stlib/tests）
- **THEN** 四个测试退出码 0 且输出 `ALL STLIB TESTS PASSED`

### Requirement: 根构建入口

仓库根 SHALL 提供 `makefile` 使「到当前目录下执行 `make`」成立；`make lib` 产出 `libmthread.a` / `.so`，`make clean` 后 `git status` 干净。

#### Scenario: 根 make 可用

- **WHEN** 在仓库根执行 `make` 与 `make lib`
- **THEN** stlib 测试目标与库产物目标均可完成，无 `No rule to make target` 错误

### Requirement: 零第三方运行时依赖

`libmthread.a` / `.so` SHALL 不链接任何第三方库；gperftools（tcmalloc/profiler）与 ASan 只能是默认关闭的开发期开关（`make.inc`）。

#### Scenario: 产物依赖检查

- **WHEN** 对 `libmthread.so` 执行 `ldd`（Linux）或 `otool -L`（macOS）
- **THEN** 只出现系统库

### Requirement: C++98 干净

库与 stlib SHALL 在 `-std=c++98` 下编译零 error，不使用 C++11 及以后的语言特性；`__thread`、`__builtin_expect` 等 GNU 扩展可用。

#### Scenario: C++98 语法检查

- **WHEN** 对 `stlib/tests/*.cc` 逐个执行 `g++ -std=c++98 -fsyntax-only -I.`
- **THEN** 全部零 error

### Requirement: 格式权威与隔离

代码风格 SHALL 以 `.clang-format`（LLVM 基线 + `m_x_` 命名，`Standard: Cpp03`）为唯一权威；格式化检查只覆盖本仓库自写代码（`FORMAT_SRC` 白名单），不做全库格式化。

#### Scenario: 格式检查

- **WHEN** 执行 `make format-check`
- **THEN** 白名单内文件通过；vendor 代码（`http_parser.c`、`asm.S` 等）不在检查范围

### Requirement: 构建开关集中

五个 makefile 的公共编译开关（`TRACE` / `DEBUG` / `ASAN` / `TCMALLOC` / `PROFILER`、`-m32`/`-m64` 仅 x86 追加）SHALL 集中在 `make.inc`，不散落重复。

#### Scenario: 开关复用

- **WHEN** 查看根 `makefile`、`src/makefile`、`stlib/makefile`、`tests/Makefile`、app 子目录 makefile
- **THEN** 均通过 include `make.inc` 获取统一开关，无各自硬编码副本

### Requirement: 测试代码不进产物

`stlib/st_test.{h,cc}` SHALL 仅用于测试构建，`st_test.o` 不得编入 `libmthread.a`/`.so` 或 `libst.a`；公开头不得 include `st_test.h`。

#### Scenario: 产物无测试符号

- **WHEN** 对 `libmthread.a` 执行 `nm` 查找 `StTester` 相关符号
- **THEN** 无命中；`src/st_public.h` 无 `st_test.h` include

### Requirement: 线程局部缓存正确

`stlib` 内的 IP 解析缓存与日志缓冲 SHALL 使用线程局部存储（`__thread`）且时间转换用 `localtime_r`，多线程互不串扰。

#### Scenario: 并发日志与地址解析

- **WHEN** 多线程同时打日志并解析 `StNetAddr`
- **THEN** 输出不交错破坏、解析结果不互串

### Requirement: 容器节点所有权明确

`StHashList::HashRemove` SHALL 返回摘除的节点指针（调用方负责释放），不得哑元丢弃；`~StBufferPool` SHALL 释放全部缓冲节点无泄漏。

#### Scenario: 池析构泄漏检查

- **WHEN** 构造-使用-析构 `StBufferPool` 后用 ASan/泄漏检查运行
- **THEN** 零泄漏

### Requirement: 堆算法正确

`StHeap` 的上浮/下沉 SHALL 满足堆性质；删除未启动定时器（值 0）SHALL 被跳过不触发。

#### Scenario: 堆基准测试

- **WHEN** 运行 `st_heap_test`（bench N=1e5）
- **THEN** 结果有序且 push≈9479us / pop≈43042us 量级（无 O(n²) 退化）

#### Scenario: 未启动定时器不触发

- **WHEN** timer 值为 0（未启动）时调用 `CheckExpired`
- **THEN** 跳过该节点，不误触发

### Requirement: 无死代码残留

已确认无调用的宏、类型、函数 SHALL 从 stlib 移除（`ST_MAXTIME` 族、`LOGA` 族、空 singleton 宏、BSD `TAILQ_*`、`ApiResize`、`StFiredEvent.data[]`、`stlib/tiny/`、`stlib/ucontext` 冗余文件）。

#### Scenario: grep 清零

- **WHEN** grep 上述符号与文件
- **THEN** 零命中（`stlib/tests/ucontext/` 参考样例保留除外）

### Requirement: 平台推导自动化

`make.inc` SHALL 以 `$(CC) -dumpmachine` 推导 `ST_OS` / `ST_ARCH`（Android 三元组先匹配 android 再 linux），平台宏集中定义于 `stlib/st_platform.h`；新平台接入只需扩展这两处。

#### Scenario: 三元组解析

- **WHEN** 分别以 `x86_64-pc-linux-gnu`、`aarch64-linux-android21`、`arm64-apple-darwin24` 等三元组推导
- **THEN** ST_OS/ST_ARCH 映射正确（android 优先于 linux）

### Requirement: Android 只编译支持

`make android ABI= API=` SHALL 交叉编译产出 `libmthread.so`（NDK，仅 arm64-v8a / x86_64，API 21），只验证编译不跑设备；`armeabi-v7a` 与缺失 NDK 环境变量 SHALL 在进编译前拒绝并报错。

#### Scenario: arm64-v8a 产物

- **WHEN** `make android ABI=arm64-v8a API=21`
- **THEN** 产出 ARM aarch64 `libmthread.so`，`asm.o` 导出无 `_` 前缀 `setmcontext`/`getmcontext`，NEEDED 仅 libdl/libm/libc

#### Scenario: 不支持 ABI 拒绝

- **WHEN** `make android ABI=armeabi-v7a`
- **THEN** make 在编译前失败并提示不支持

### Requirement: 上下文分配失败安全

`context_make` 在底层 `malloc` 失败时 SHALL 返回 −1，不得在空指针上继续；成功路径 `ss_sp + 16`、`ss_size - 64`、`ty`/`tx` 拆分保持不变。

#### Scenario: 分配失败路径

- **WHEN** 注入 malloc 失败（或极限内存下）调用 `context_make`
- **THEN** 返回 −1，无空指针解引用

### Requirement: ELF 栈段标注

所有 ELF 平台的 `asm.S` 末尾 SHALL 带 `.note.GNU-stack`，链接 `libmthread.so` 无 executable-stack 警告。

#### Scenario: 链接零警告

- **WHEN** Linux 上 `make lib`
- **THEN** 无 `missing .note.GNU-stack` 警告

### Requirement: HTTP 客户端样例

`app/st_httpclient` SHALL 作为契约 API 的真实使用样例（get/并发/post/连接拒绝/https/body/压力/keepalive 场景），`make smoke-httpclient` 全绿；日志级别 `LLOG_CRIT` 不污染响应体输出。

#### Scenario: smoke 全绿

- **WHEN** 执行 `make smoke-httpclient`
- **THEN** 输出 `ok get/conc/post/refused/https/body/stress/keepalive`
