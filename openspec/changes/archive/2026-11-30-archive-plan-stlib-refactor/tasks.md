# archive-plan-stlib-refactor · 任务（已完成）

## 1. Phase 0 基线

- [x] 1.1 锚定 HEAD、三件套、符号数、覆盖率基线（验证：design.md Phase 0 表）

## 2. Phase 1 死代码（D1–D7）

- [x] 2.1 删 `stlib/tiny/` 与 `stlib/ucontext` 冗余文件（验证：文件不存在）
- [x] 2.2 删宏族/空宏/BSD TAILQ/ApiResize（验证：grep 零命中）
- [x] 2.3 `src/st_public.h` 去 `st_test.h`（验证：`nm` 无测试符号）
- [x] 2.4 文档同步（makefile 注释、COPYRIGHT、thirdparty/readme.md）（验证：无已删项残留）

## 3. Phase 2 潜伏 bug

- [x] 3.1 B1–B6：比较/IPv6/`__thread`/localtime_r/构造初始化/日志级别（验证：单测全绿）
- [x] 3.2 B8–B14：StHashList/StBufferPool/GetUniqid/timer int64_t/epoll_create（验证：ASan 与单测）
- [x] 3.3 B15–B20：kqueue 错误码/ST_DEBUG/g_context_running/EV_DELETE 注释/singleton 注释/SetBuffer 边界（验证：单测全绿）

## 4. Phase 3 堆

- [x] 4.1 `HeapUp` 修复并入（验证：heap bench N=1e5 通过）

## 5. Phase 4 文档化

- [x] 5.1 测试宏与生产宏文档化（验证：stlib/README.md 含宏族说明）

## 6. 出口

- [x] 6.1 三件套全绿 + format-check 通过 + 符号只减不增（验证：618→615）
