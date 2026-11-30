# archive-plan-stlib-refactor · 设计与落地记录

## 决策（全部按建议拍板，2026-09-16）

| 决策 | 结论 |
| --- | --- |
| D1 `stlib/tiny/` | 删除（未被任何 makefile 引用） |
| D2 `stlib/ucontext/{uthread.*,ucontext_test.c,ucontext_stub_arm64.c}` | 删除（保留 `stlib/tests/ucontext/` 上游参考样例） |
| D3 `stlib/st_util.h` 宏族 | 按 A6/A7 清单删 |
| D4 `time64_t` | 迁 `stlib/st_def.h` 保留（`app/st_c.cc` 在用） |
| D5 测试符号 | `st_test.o` 不进产物（D6 口径前置） |
| D7 kqueue 错误码 | `EV_ERROR|EV_EOF` → `ST_EVERR` |
| 测试宏改名 | 不改（牵动全仓调用点，只文档化） |

## Phase 0 基线锚定（2026-09-16，HEAD `418650f`）

- `make -C stlib/tests run`: ALL STLIB TESTS PASSED（4 binaries）
- `make lib`: `.a` 1643152 B / `.so` 220112 B；`otool -L` 仅 libc++/libSystem
- `nm -gU libmthread.a` 导出约 618；`tests/` 关键回归全绿；覆盖率 ~74%（gate 70）

## Phase 1–4 落地要点

- Phase 1 死代码：见 proposal 清单；符号 618→615
- Phase 2 潜伏 bug：B1–B20（operator==、IPv6、`__thread`、localtime_r、构造初始化、StHashList、StBufferPool、GetUniqid 锁、timer int64_t、epoll_create(size)、kqueue 错误码、`g_context_running` 重命名等）
- Phase 3 堆：`HeapUp` 并入；bench push_us≈9479 pop_us≈43042
- Phase 4 文档化：st_test 宏族、生产侧常见宏说明

## 三件套出口

每 Phase 结束均验证：stlib tests / `make lib` / 全部 `st_*_unittest` 全绿；`format-check` 通过。收尾提交 `cf62edd`。

## 已知保留（记录在案）

- `stlib/st_util.h` 生产侧宏族仅文档化未改名（调用点多）
- Linux 验证留 CI（R5）：本期仅 macOS 本机
