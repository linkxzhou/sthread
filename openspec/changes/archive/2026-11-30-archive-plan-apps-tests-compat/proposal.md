# archive-plan-apps-tests-compat

归档原 `plan/04-apps-tests-compat.md` 与 `plan/04-regression-checklist.md`：三个 app（`st_dns` / `st_memcacheclient` / `st_wrk`）与 `tests/` 恢复可编译可运行，兼容回归清单建立。状态：**已实现**（回归记录见 design.md 表格）。

## Why

`app/` 与 `tests/` 全部依赖 `src/`，在其恢复前连「验证」动作都无法进行。03 产出库后，apps/tests 的 makefile、旧名引用、失真测试都必须接上，端到端才可跑。

## What Changes

- `app/st_action.{h,cc}` 精简 `IMessage`/`IMtAction`/`IMtActionClient`，`SendRecv` 走 `tcp_sendrecv`/`udp_sendrecv`（历史 `mt_action` 未整包恢复）
- `app/st_frame.h` + `st_init_frame()` 提供示例 app 的 `Frame` 兼容
- `src/st_server.h`：`Manager`→`StSysSchedule`、`StEventSuper`→`StEventItem`、`Handle*`→`Do*`、`Close`→`ClearItem`
- **L4 keepalive 修复**：`eTCP_KEEPLIVE_CONN=0x11`（`&`→`|`）、`Keeplive()`=`IS_KEEPLIVE`
- `stlib/st_test.h` 断言失败 `exit(0)` → **`exit(1)`**（CI 可判定）
- 三个 app makefile 接 `make.inc`、`-I../..`；`tests/Makefile` 链 `libmthread.a` 并按真实文件重写 target
- 建立 `tests/st_test_compat.h` 把历史测试名映射到现行 `St*` API

## Capabilities

- **New Capabilities**: `benchmark-regression`（回归清单口径），`client-api`（keepalive 语义修复并入）
- **Modified Capabilities**: 无

## Impact

- `app/st_action.*`、`app/st_frame.h`、`app/st_dns`、`app/st_memcacheclient`、`app/st_wrk`、`tests/*`、`stlib/st_test.h`
- 分支 `impl-l4-keepalive`（含 arm64 ucontext + L4），回归记录以提交时间为准
