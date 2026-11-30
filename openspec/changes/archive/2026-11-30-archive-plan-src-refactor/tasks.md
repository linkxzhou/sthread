# archive-plan-src-refactor · 任务（已完成）

## 1. Phase 0 基线

- [x] 1.1 三件套 + 符号快照 + RSS 基线锚定（验证：design.md Phase 0 表）

## 2. Phase 1 P-A 死代码

- [x] 2.1 A1/A2/A3：删 `BindItem`/`WaitEvents`/`Startup` 转发器；daemon 由 Init 绑定（验证：grep 零命中）
- [x] 2.2 A5/A6/A7/A8：死代码直删并清引用（验证：三件套全绿）
- [x] 2.3 测试改写 `StReadSmoke`（验证：`make -C tests run` 绿）

## 3. Phase 2 P-B 泄漏

- [x] 3.1 buffer 池化归还路径修复（验证：ASan + loopback 循环 RSS 平稳）
- [x] 3.2 `Reset`/`FreePtr` 语义与注释（验证：keepalive/conn_manager 单测）

## 4. Phase 3 P-C 头依赖

- [x] 4.1 `st_connection.h` include `st_sys.h`；去 kqueue 直连（验证：g++13 与 clang 双编译过）
- [x] 4.2 C4：`StServer` 去 `app/st_c.h`（验证：include 扫描）

## 5. Phase 4 C1 契约

- [x] 5.1 `WaitFdReady` 统一 8 个 `st_*`（验证：单点实现）
- [x] 5.2 返回值/errno 契约成文并回归（验证：`st_sys_api_unittest`）
- [x] 5.3 D4 事件表容量 `min(rlim_cur, 65535)`（验证：低 ulimit 环境运行）

## 6. 出口

- [x] 6.1 三件套全绿 + format-check + 收尾提交（验证：`ae4a040`/`43bc36f`）
