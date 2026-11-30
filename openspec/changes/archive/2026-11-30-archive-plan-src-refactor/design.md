# archive-plan-src-refactor · 设计与落地记录

## 决策（已拍板 2026-09-16）

| 决策 | 结论 |
| --- | --- |
| D1 keepalive 复用 | 不做真池复用；仅诚实注释（`FreePtr` 仍 HashRemove），完整复用另立项 |
| D2 `WaitEvents` | 删除；对应测试改 `StReadSmoke`（`st_read`） |
| D3 `st_recvfrom` n==0 语义 | 保持注释口径（对端关闭）不改 |
| D4 事件表容量 | `min(rlim_cur, 65535)`；setrlimit 失败仅告警 |
| D6 覆盖率 | 沿用 ~74% 作为不低于线，不新增硬 gate |

## `st_*` 返回值/errno 对照（R1/C1 预备实测，现行行为摘要）

| API | 成功 | `n==0` | 超时 | 调度失败 |
| --- | --- | --- | --- | --- |
| `st_read`/`st_write`/`st_recv`/`st_send` | 正值/`nbyte` | 句柄或对端关闭 | `-1`/`ETIME` | `-2`/`-3` |
| `st_recvfrom`/`st_sendto` | 正值 | 0（D3 保持） | `-1`/`ETIME` | `-2`/`-3` |
| `st_connect` | `0`；`EISCONN`→0 | — | `-1`/`ETIME` | `-2`/`-3` |
| `st_accept` | connfd | — | 无显式超时（B3） | `-2`/`-3` |

> 2026-10 更正：等到唤醒但没有 IO 事件（`Schedule` 置 `errno=ETIME`）返回 `-1`，不再 `-3`。`-2` 只表示无事件项（`EINVAL`）；`-3` 只表示 Schedule/Add 失败。

## Phase 0 基线（2026-09-16，HEAD `cf62edd`）

- 三件套全绿；`.a` 1435008 B / `.so` 216000 B；`nm -gU libmthread.so` 129 符号
- RSS 基线（N=100 峰值）：`st_loopback_unittest` mean 3.868 MB；`st_server_unittest` mean 3.833 MB（σ≈0.01）

## Phase 1–4 落地要点

- **P-A**（`6431b0f`）：A1 删 `BindItem`；A2/D2 删 `WaitEvents`；A3/C8 删 `Startup` 转发器，daemon 由 `StSysSchedule::Init` 绑 `StartUp`；A5/A6/A8 直删；A7 grep 清引用
- **P-B**：buffer 池化归还、`Reset` 语义、`FreePtr` 注释（缺口的 `Reset` 归还后再取由 plan/08 `2ed314b` 补齐）
- **P-C**：include 收敛、C4 去 `app/st_c.h`
- **C1**：`WaitFdReady` 统一 + 契约成文
- 收尾 `ae4a040`/`43bc36f`

## 已知保留

- TRACE=0 未关 PVERB（后续收口）
- Linux/Docker 验证（R7）当时未做（08 在 Linux agent VM 补）
