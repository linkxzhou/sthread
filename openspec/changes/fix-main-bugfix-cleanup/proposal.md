# fix-main-bugfix-cleanup

承接原 `plan/09-main-bugfix-cleanup.md`：主分支缺陷修复、生命周期清理与跨平台验收。状态：**执行中**（阶段 A–C 已落地于 macOS arm64；Linux 验收与压力项未完成）。

## Why

三件套在 macOS 已绿但历史 Linux 故障（同进程连续 UDP、`st_context_unittest` SIGABRT、`st_sys_api_unittest` UDP 断言）未复现验证；客户端连接与事件项的所有权/清理路径存在真实缺陷（`_get_conn` 泄漏、`Add` 返回值未检查、fdset 转移破坏 parent/size）。

## What Changes

- **阶段 A（已完成）**：修 `ConnNullBuffers` 测试错误前提（分别断言 Reset 后缓冲存在、空缓冲 −1、无效 fd −2）；加同进程同协程 4 次 `udp_sendrecv` loopback 回归
- **阶段 B（已完成）**：客户端事件项由连接对象在 Reset/析构注销归还；`Create` 检查事件注册失败并清理；`_get_conn` 创建失败归还连接；`_release_conn` 归还非 keepalive 连接、keepalive 也关闭归还不声称真复用；`Add(fdset)` 逐项转移维护 parent/size；非空 fdset Schedule 失败恢复原队列
- **阶段 C（已完成）**：清理注释掉的归还代码与过时注释、更新文档链接索引
- **待办**：Linux 环境三件套复现与修复；协程创建后自动回收（切栈契约未澄清，需独立方案 + 长期 RSS 验证）；ASan 独立干净构建；跨平台性能回归

## Capabilities

- **New Capabilities**: 无（行为并入既有基线；本变更是缺陷修复）
- **Modified Capabilities**: 无

## Impact

- `src/st_connection.{h,cc}`、`src/st_thread.{h,cc}`、`app/st_c.cc`、`tests/`、文档索引
- 已知不修：协程自动回收（需独立方案）；Linux UDP 历史故障待复现定性
