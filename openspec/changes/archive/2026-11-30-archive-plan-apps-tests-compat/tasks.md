# archive-plan-apps-tests-compat · 任务（已完成）

## 1. L4 keepalive 修复

- [x] 1.1 `eTCP_KEEPLIVE_CONN` 枚举 `&`→`|`（0x11）；`Keeplive()` 改 `IS_KEEPLIVE`（验证：`st_keepalive_unittest` PASSED）

## 2. 兼容层

- [x] 2.1 `app/st_action.{h,cc}` 精简并走 `tcp_sendrecv`/`udp_sendrecv`（验证：编译过）
- [x] 2.2 `app/st_frame.h` + `st_init_frame()`（验证：示例编译过）
- [x] 2.3 `src/st_server.h` 命名收敛（验证：grep 旧名零命中）
- [x] 2.4 `tests/st_test_compat.h` 历史名映射（验证：tests 编译过）

## 3. 测试框架

- [x] 3.1 `stlib/st_test.h` 断言失败 `exit(1)`（验证：故意失败断言退出码非 0）

## 4. 构建

- [x] 4.1 三个 app makefile 接 `make.inc`、修 include（验证：三目录 make 绿）
- [x] 4.2 `tests/Makefile` 重写并链 `libmthread.a`（验证：`make -C tests all` 绿）
- [x] 4.3 回归清单执行并记录（验证：design.md 表格全绿或注明 known-failure）

## 遗留 / 延期

- Linux CI 与万级压测 → 08/12 承接
- `tests/uthread.*` 并存清理 → 06 D2
