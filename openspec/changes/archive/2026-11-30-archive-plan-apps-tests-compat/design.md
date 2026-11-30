# archive-plan-apps-tests-compat · 设计与落地记录（原 plan/04 回归清单）

## 回归记录（2026-09-15，Apple Silicon arm64，分支 `impl-l4-keepalive`）

### 构建

| 项 | 结果 |
| --- | --- |
| `make lib` → `libmthread.a`/`.so` | 通过 |
| `make -C app/st_dns` / `st_memcacheclient` / `st_wrk` | 通过 |
| `make -C tests all`（primary） | 通过 |
| `otool -L libmthread.so` | 仅系统库（plan/03 已验） |

### 单测（arm64）

| 测试 | 结果 | 备注 |
| --- | --- | --- |
| `st_singleton_unittest` | PASSED | |
| `st_base_unittest` | PASSED | `StEventItem`（原 `st_base`/`StEventSuper`） |
| `st_thread_unittest` | PASSED | daemon/primo 可取；`Wait(10)` 真实 arm64 ucontext 切换通过 |
| `st_manager_unittest` | PASSED | `st_init_frame` + `CreateThread` |
| `st_connection_unittest` | PASSED | `st_connect` 不再递归进 hook |
| `st_session_unittest` | PASSED | TAILQ / 栈内存公式 |
| `st_keepalive_unittest` | PASSED | 枚举 0x11/0x21 + `Keeplive()` |
| `st_main_unittest` | exit 0 | pthread + `Instance` |
| `st_server_unittest` | 编译通过 | 只验 `CreateSocket`+`Listen`，不进 `Loop` |
| `st_c_unittest` | 编译通过 | 含外网请求，不作 CI 强制 |

### App 运行

| App | 结果 | 备注 |
| --- | --- | --- |
| `st_dns` | 部分通过 | 150 协程创建进 IO wait；合成域名 UDP 超时（预期无 A 记录）无崩溃 |
| `st_memcacheclient` | 通过 | 本机 memcached :11211，`STORED`/`VALUE k1` 可见 |
| `st_wrk` | 通过 | `-n 3 -c 3 -d 2s` → 3 requests ~832 req/s |

## 本阶段关键改动

1. `app/st_action.{h,cc}` 精简（历史 `mt_action` 已删，未整包恢复）
2. `app/st_frame.h` + `st_init_frame()` 兼容
3. `src/st_server.h` 命名收敛（`Manager`→`StSysSchedule` 等）
4. `stlib/st_test.h` 断言失败 `exit(0)`→`exit(1)`
5. 三个 app makefile 接 `make.inc`；`tests/Makefile` 重写并链 `libmthread.a`

## 明确不做 / known-failure（当时口径）

| 项 | 状态 |
| --- | --- |
| L4 keepalive | **已修**（`|` + `Keeplive()`） |
| arm64 真实 ucontext/asm | **已落地**（`NEEDARM64CONTEXT` + `libthread_makecontext`） |
| 完整恢复历史 `mt_action` 多路 poll 客户端 | 用精简 `st_action` 替代 |
| 高并发 1 万+ 协程实测 | 待测（后续 08/12 覆盖） |
| `tests/uthread.*` vs `stlib/ucontext/uthread.*` 并存 | 未删（后续 06 D2 处理） |

## 建议后续（当时）

1. Linux CI 跑 apps + DNS/wrk 冒烟 + tests（08 落地）
2. 万级协程 / QPS 专项压测（12 落地）
