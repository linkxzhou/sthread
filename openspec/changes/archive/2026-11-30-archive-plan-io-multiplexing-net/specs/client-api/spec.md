## ADDED Requirements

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
