## ADDED Requirements

### Requirement: 契约 C 风格 API

库 SHALL 通过 `app/st_c.h` 提供契约 API：`st_init_frame()`、`st_set_hook_flag()`、`udp_sendrecv(...)`、`tcp_sendrecv(..., CheckLengthCallback, bool keeplive = false)`，其名称与签名保持稳定。

#### Scenario: 使用方仅链接库产物

- **WHEN** 使用方只链接 `libmthread.a` / `libmthread.so` 并 include `app/st_c.h` + `app/st_frame.h`
- **THEN** 可完成初始化、hook 开关与 TCP/UDP 收发，无需编译 `src/*.cc`

### Requirement: st_* 超时与错误码约定

`src/st_sys.h` 的 `st_*` I/O 包装 SHALL 遵守：超时返回 `-1` 且 `errno == ETIME`；`-2` 仅表示无事件项（`errno=EINVAL`）；`-3` 仅表示 `Schedule`/`Add` 失败。

#### Scenario: 读超时

- **WHEN** 协程内 `st_read` 在超时内未就绪
- **THEN** 返回 `-1` 且 `errno` 为 `ETIME`

#### Scenario: 调度失败

- **WHEN** 事件调度注册失败
- **THEN** 返回 `-3`，与超时 `-1` 可区分

### Requirement: tcp/udp_sendrecv 状态码独立

`tcp_sendrecv` / `udp_sendrecv` SHALL 使用 `app/st_c.h` 声明的状态码体系（如 TCP 接收超时为 `-3`），与 `st_*` 的约定相互独立，不得混用。

#### Scenario: TCP 接收超时分类

- **WHEN** `tcp_sendrecv` 发送成功但接收超时
- **THEN** 返回 `-3`（按 `app/st_c.h` 状态码），而非 `st_*` 约定的 `-1/ETIME`

### Requirement: POSIX hook libc 形状

`app/st_sys.cc` 的 syscall hook（`sys_read` / `sys_recv` / `sys_sendto` / …）SHALL 对调用方保持 libc 形状：失败返回 `-1` 且 errno 已设置；hook 登记项默认不挂 epoll/kqueue 兴趣，真正等待时再打开。

#### Scenario: 普通 fd 不干扰调度

- **WHEN** hook 开启后对非协程持有的普通 fd 进行读
- **THEN** 走原生系统调用语义，daemon 不空转

### Requirement: keepalive 语义诚实

`eTCP_KEEPLIVE_CONN`（0x11）与 `Keeplive()`（`IS_KEEPLIVE`）SHALL 语义正确；keepalive 连接当前不做 hash 真复用这一已知限制 SHALL 在代码注释中诚实说明。

#### Scenario: keepalive 枚举判定

- **WHEN** 单测用 0x11/0x21 枚举组合验证 `Keeplive()`
- **THEN** keepalive 连接被正确识别（st_keepalive_unittest 通过）

#### Scenario: 不声称真复用

- **WHEN** keepalive 请求连接关闭
- **THEN** 连接被关闭并归还，`FreePtr` 仍 `HashRemove`，注释明示未做真池复用

### Requirement: 连接失败保留 errno

`StConnection::Create` 失败路径 SHALL 保存失败时的 errno 再清理，避免清理动作覆盖真实错误码。

#### Scenario: 连接超时 errno

- **WHEN** `Create` 连接超时（如不可达地址）
- **THEN** 返回 `-2` 且 errno 保留 `ETIME`，不被后续 `Delete` 失败改成 `ENOENT`
