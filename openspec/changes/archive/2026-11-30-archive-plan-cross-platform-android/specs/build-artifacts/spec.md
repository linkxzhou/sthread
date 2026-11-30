## ADDED Requirements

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
