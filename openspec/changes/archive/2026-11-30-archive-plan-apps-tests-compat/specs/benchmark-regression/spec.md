## ADDED Requirements

### Requirement: keepalive 枚举语义正确

连接类型枚举 SHALL 用按位或组合：`eTCP_KEEPLIVE_CONN = 0x11`（`eTCP_CONN | IS_KEEPLIVE`），`Keeplive()` SHALL 返回 `IS_KEEPLIVE` 判定；keepalive 与短连接可正确区分。

#### Scenario: keepalive 单测

- **WHEN** 运行 `st_keepalive_unittest`（枚举 0x11/0x21 组合）
- **THEN** 测试通过，keepalive 连接被正确识别

### Requirement: 测试断言失败可判定

`stlib/st_test.h` 的断言失败 SHALL 以 `exit(1)`（非零）结束进程，使 CI 能凭退出码判定失败。

#### Scenario: 失败断言退出码

- **WHEN** 测试中触发一个失败断言
- **THEN** 进程退出码为 1

### Requirement: 三 app 编译回归

`app/st_dns`、`app/st_memcacheclient`、`app/st_wrk` SHALL 编译通过并链接 `libmthread.a`；DNS 与 HTTP 示例可跑。

#### Scenario: apps 构建

- **WHEN** 执行三个目录的 `make`
- **THEN** 全部产出二进制，`ldd`/`otool -L` 仅系统库

### Requirement: 示例兼容层

示例 app SHALL 通过 `app/st_frame.h` 的 `Frame` 与 `st_init_frame()` 获得调度入口，`st_action` 精简版 SHALL 以 `tcp_sendrecv`/`udp_sendrecv` 为唯一收发路径。

#### Scenario: 示例运行

- **WHEN** 运行 `st_dns`（合成域名冒烟）与 `st_wrk`（`-n 3 -c 3 -d 2s` 本机压测）
- **THEN** 协程创建、IO wait、收发路径可用（arm64 真实 ucontext + L4 之后成立）

### Requirement: 测试套件可运行

`make -C tests run` SHALL 编译并运行全部框架单测；历史测试名经 `tests/st_test_compat.h` 映射到现行 API。

#### Scenario: 回归运行

- **WHEN** 执行 `make -C tests run`
- **THEN** singleton/base/thread/manager/connection/session/keepalive/main 等 unittest 通过或编译通过（含外网依赖项仅编译不强跑）
