# archive-plan-coroutine-scheduler · 任务（已完成）

## 1. 符号恢复

- [x] 1.1 考古 `STACK` / `Stack` / `context_switch` / `context_exit` 并恢复 `stlib/st_context.{h,cc}`（验证：符号存在且编入 stlib/makefile 与 src/makefile）
- [x] 1.2 `src/st_thread.cc` 恢复可编译（验证：`g++ -std=c++98 -fsyntax-only` 零 error）

## 2. 命名统一（D3）

- [x] 2.1 D3(A)：统一到 `St*` 新名 / `Global*Schedule()` / `LOG_ASSERT`，删旧名引用（验证：grep 旧名零命中）
- [x] 2.2 D3(B)：`StSysSchedule` getter 别名 daemon/primo；`Startup` 转发 `StartUp`；析构不 delete（验证：单一 daemon 入口）
- [x] 2.3 `app/thread.h` 改转发 `src/st_thread.h`（验证：apps include 不再拿旧定义）

## 3. 周边修复

- [x] 3.1 `src/st_poll.h`：补 include、`StEventItem` 前置、删孤儿 `m_type_`（验证：编译过）
- [x] 3.2 `st_epoll.h` / `st_kqueue.h` 删非法 `memset(m_file_.data, …)`（验证：编译过）
- [x] 3.3 `ActiveThreadStartUp` NULL 检查早退；flag/state 改 `SetFlag`/`HasFlag`/`SetState`（验证：编译过）

## 遗留 / 延期

- D4 `extern "C"` 符号拆分 → 03
- arm64 真实汇编 → 03 stub 过渡，后续真机落地
- L7/L8/L9（reclaim_list、timer 语义、协程回收）→ 记录在案，独立排期
