# archive-plan-coroutine-scheduler · 设计与落地记录

## 符号考古结论（本阶段最大不确定性，实测解决）

| 符号 | 来源 | 处理 |
| --- | --- | --- |
| `STACK` | 历史 `stlib/ucontext/st_ucontext.h`：早期 `131072`，`478d209` 为 `260096`（256K） | 恢复为 `260096` |
| `Context` / `Stack` | 同上历史头文件 | 恢复 |
| `context_switch` / `context_exit` / `context_init` | 历史 `stlib/st_ucontext.cc`（swapcontext 封装） | 恢复到 `stlib/st_context.cc` |

厂商 `stlib/ucontext/ucontext.{h,c,asm.S}` 只提供 get/set/swap/makecontext；调度器面向的封装是项目层代码，在 ucontext 更新提交中被摘丢。新增 `stlib/st_context.h` / `st_context.cc` 并编入两处 makefile。

## 当时的风险集中点

1. 步骤 1「完全找不到符号」→ 需新写切换代码属设计变更，须重新授权（实测：找到了，无需）。
2. Apple Silicon 无 arm64 汇编分支 → 03 阶段以 stub 过渡，后续真实落地（`NEEDARM64CONTEXT` + libtask asm）。
3. 两个 daemon 循环与两套所有权模型（`st_thread.h` vs `st_sys.h`）→ 按 D3(B) 收敛为单一 `StSysSchedule::StartUp`。

## 已知遗留（记录在案，未修）

| # | 问题 | 后续去向 |
| --- | --- | --- |
| L7 | `m_reclaim_list_` 预留还是死代码 | 记录，不删 |
| L8 | `StTimer::m_time_expired_` 的 `uint64_t` 初值 `-1` 与 `HeapValue()` 返回 `int64_t` 语义相反 | 记录不改；05 文档化 |
| L9 | 协程对象不回收（`// TODO: 回收sthread`） | 独立排期（09 阶段 B 记录：切栈契约未澄清，仍待独立方案） |
| L4 | keepalive `&`→`|` | 单独阶段（04 已修） |

## 验证

- `g++ -std=c++98 -fsyntax-only -I. src/st_thread.cc` → 0 error（Apple clang；arm64 当时仍走 `ucontext-power.h` 警告，属已知限制）
- 协程单测 T1–T8 当时优先保编译，未在本机完整跑通；arm64 真机切换落地后由 `st_thread_unittest` 覆盖
