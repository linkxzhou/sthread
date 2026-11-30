# fix-main-bugfix-cleanup · 设计与执行记录

## 目标与边界

按「复现和锁定缺陷 → 修复资源与事件生命周期 → 安全精简 → 双平台验证」推进。保持 C++98、现有 API/枚举数值/超时/栈尺寸、协程调度模型和 epoll/kqueue 双平台行为；不引入运行时依赖。keepalive 真连接复用属功能设计，单列决策不混入 bugfix。仅证实无调用且无 ABI/测试/文档契约时删除代码。

## 2026-10-06 现状与证据（macOS arm64）

- `make lib TRACE=0` 绿；stlib 全过
- `make -C tests run TRACE=0` 失败起点：`ConnNullBuffers` 断言前提失效（`Reset()` 会归还并重分配 buffer，注释与现状相反）——先修测试前提再测真分支
- 可疑路径（均已处置或记录）：`_get_conn` Create 失败返回 NULL 未归还（已修）；`_release_conn` 无 `FreePtr`（已修）；`StConnection` 创建事件项后 `Add` 返回值未检查（已修）；`StThread` 析构仅清指针未回收协程（记录，独立方案）；`Schedule` fdset Add 失败回滚缺失（已修）；fd 复用过期 owner（已修）
- 历史 Linux 记录（同进程连续 UDP、64KiB makecontext SIGABRT、UDP `st_recvfrom==4`）为**待复现**，不视为已验证根因

## 已落地（2026-10-06，macOS arm64）

- **阶段 A**：修测试前提 + 4 次 `udp_sendrecv` loopback 回归（macOS 上修复前也可通过，不能据此宣称 Linux 已修复）
- **阶段 B**：连接/事件项所有权修复全集（见 proposal）；侵入式队列逐项转移；新增定向测试
- **阶段 C**：注释与文档清理；保留默认 `make` 目标
- 验证：`make apps TRACE=0`、`make -C tests run TRACE=0`（含新增）、`make test TRACE=0` 全过；`format-check`（绝对路径 clang-format）过；`otool -L` 仅 libc++/libSystem；HTTP smoke 10/10 error=0、DNS smoke 10/10 fail=0（样本小不与 Linux 基线直接比）

## 明确未完成（阻塞归档）

1. Linux 三件套复现与修复（UDP 连续、context SIGABRT、sys_api UDP）
2. 协程创建后自动回收（切栈/外部持有指针契约未澄清；直接在 Yield 归还会悬挂）
3. ASan=1 独立干净构建验证
4. fd/RSS 长时压力与跨平台性能回归

## 最终验收口径（原文保留）

- macOS arm64 + Linux：`make lib/apps/-C tests run/test TRACE=0` 全绿；平台可用时 ASan 独立构建
- 覆盖 UDP 连续请求、TCP/UDP 超时、fd 复用/注册失败、协程创建回收
- `otool -L`/`ldd` 零新增第三方依赖
- Linux 不可用时标记出口未验证，不得声称全平台完成
