# fix-main-bugfix-cleanup · 任务清单

## 1. 阶段 A · 正确性基线（P0，已完成）

- [x] 1.1 修 `ConnNullBuffers` 测试前提：分别断言 Reset 后缓冲存在、空缓冲 −1、无效 fd −2（验证：`make -C tests run TRACE=0` 该用例通过）
- [x] 1.2 增加同进程同协程 4 次 `udp_sendrecv` loopback 回归（验证：新增用例通过；不宣称 Linux 历史故障已修复）

## 2. 阶段 B · 生命周期与错误路径（P0/P1，已完成）

- [x] 2.1 客户端事件项由连接对象在 Reset/析构时注销、归还（验证：定向测试 + ASan 无泄漏）
- [x] 2.2 `Create` 检查事件注册失败并清理（验证：注入注册失败用例）
- [x] 2.3 `_get_conn` 创建失败归还连接；`_release_conn` 归还非 keepalive；keepalive 关闭归还不声称真复用（验证：`st_c`/conn_manager 用例）
- [x] 2.4 `Add(fdset)` 逐项转移维护 parent/size；非空 fdset 的 Schedule 失败恢复原队列（验证：调度定向测试）

## 3. 阶段 C · 低风险清理（P1/P2，已完成）

- [x] 3.1 清理注释掉的归还代码与过时注释（验证：`make lib` 绿）
- [x] 3.2 文档链接与索引更新（验证：无死链）

## 4. 跨平台验收（P0，未完成）

- [ ] 4.1 Linux 容器/VM：`make lib TRACE=0`、`make apps TRACE=0`、`make -C tests run TRACE=0`、`make test TRACE=0` 全绿（验证：三件套输出全绿；known-failure 显式记录）
- [ ] 4.2 复现并定性 Linux 历史 UDP 故障（同进程连续 `udp_sendrecv`、`st_recvfrom==4`）（验证：可稳定复现则修复，否则记录为 known-failure 并保留 `-n == -c` 口径）
- [ ] 4.3 复现 Linux `st_context_unittest` 64KiB `makecontext` 栈 SIGABRT（验证：定位根因并修复，或在 specs 基线保留已知限制）
- [ ] 4.4 ASAN=1 独立干净构建跑三件套（验证：零报错）

## 5. 协程回收独立方案（P1，未完成）

- [ ] 5.1 澄清切栈期间外部持有指针契约，设计 Yield 后归还方案（验证：设计文档 + 长期 RSS 验证方案）
- [ ] 5.2 实现协程创建后自动回收并回归（验证：RSS 长时平稳 + 三件套全绿）

## Workflow follow-up

- 全部任务完成后 `openspec archive fix-main-bugfix-cleanup`（含 specs 合并）
