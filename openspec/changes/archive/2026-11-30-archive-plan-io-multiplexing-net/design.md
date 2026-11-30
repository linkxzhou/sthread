# archive-plan-io-multiplexing-net · 设计与落地记录

## D4 拆分决策（原决策点，已拍板执行）

- (a) 采纳：框架层 `st_*`（带 timeout），hook 层 `sys_*`（POSIX 形状）。
- `app/st_c.h` 的 5 个对外 API 名保持不变（按「必须不变」处理）。
- 波及面：`src/`、`app/`、`tests/` 约 15 个文件，需逐点判断「调 `st_` 层还是 `sys_` 层」——这是本阶段最易错处，先建调用点映射表再动手。

## 已落地

- `st_epoll.h`: `m_file_events_` → `m_file_`；独立 include guard；补 `<fcntl.h>`
- `st_kqueue.h`: 独立 include guard；补 `<fcntl.h>`（非法 `memset(m_file_.data)` 已在 02 删除）
- D4 双前缀拆分 + HOOK 宏/syscall 表/`sock_flag` 恢复
- `src/st_manager.h` 转发 `st_sys.h`
- `StEventSchedule::m_thread_schedule_` 构造置 NULL；`Reset()` 失败路径
- `libmthread.a` / `.so` 首次在 Apple Silicon 产出
- arm64: `ucontext_stub_arm64.c` + makefile 条件；协程切换未实现，仅保证可链接（后续真实 asm 落地，stub 已在 06 D2 删除）

## 明确未做（按当时用户确认）

- L4 keepalive `&`→`|`：单独阶段（04 修复）
- TCP/UDP 回环运行时测试（arm64 stub 下切换不可用）
- 完整 Linux CI 验证（后续 push 看 Actions）

## 当时记录在案、未改的观察

| # | 观察 | 处理 |
| --- | --- | --- |
| L6 | `app/st_sys.h` 的 `sys_fd` 用 4 bit 存超时（上限 15） | 记录文档化 |
| L7 | `app/st_c.h` 的 `extern "C"` 块里有 `int &bufsize`，非纯 C 可用 | 已知限制（AGENTS 收录） |
| L10 | `ST_MAX_FD`（65535*2）与 `StEventSchedule` 硬编码 65535 不一致 | 记录不改 |

## 验证

- `make -C src` → `libmthread.a` + `libmthread.so`
- `otool -L libmthread.so` 仅系统库
