# replicate-muduo-uwsskynet-cores · 任务清单

## 1. 前置与基础设施

- [x] 1.1 多调度实例最小探针：双线程各跑 `st_init_frame()` + 各自 echo，验证 `Instance<T>()`/事件表/退出共存（验证：探针程序断言通过；若暴露 bug 走 R1 闭环修复并记录 design.md）
- [x] 1.2 根 `makefile` 增加三个样例目录与 `smoke-muduo/-uws/-skynet` 目标（验证：`make apps` 编译三个新样例）

## 2. st_muduo（Reactor 多线程）

- [x] 2.1 骨架：`EventLoop` 线程封装（每线程一调度实例）、跨线程任务投递（首版管道 fd）、`Buffer` 精简版（验证：单线程内任务投递回执断言）
- [x] 2.2 `TcpServer`/`Acceptor`（`StServer` 派生）+ `TcpConnection` 闭包化（验证：单线程 echo 冒烟）
- [x] 2.3 `TcpClient`/`Connector` 退避重连 + daytime 用例（验证：server 重启后客户端自动恢复）
- [x] 2.4 `TimerQueue` 映射 `StHeapTimer`：周期与一次性任务、取消（验证：定时器用例计数断言）
- [x] 2.5 多线程：`EventLoopThreadPool` round-robin 分发（验证：`make smoke-muduo` N=50 并发回显断言通过）

## 3. stlib 公共组件（uws 前置）

- [x] 3.1 `stlib/st_sha1.h` + 测试向量（验证：`stlib/tests/st_sha1_test.cc` 过 RFC 向量）
- [x] 3.2 `stlib/st_base64.h` + 测试向量（验证：同上）
- [x] 3.3 `stlib/st_ws_frame.h` 帧编解码 + RFC6455 向量（验证：`st_ws_frame_test.cc` 掩码/16/64 位长度/分片用例）
- [x] 3.4 `stlib/st_http_util.h` 请求行与头部解析（验证：解析单测）
- [x] 3.5 `stlib/st_ring_queue.h` SPSC 环形队列（验证：并发读写单测；仅 st_skynet 采用则可降级放样例目录）

## 4. st_uws（HTTP/WebSocket 协议栈）

- [x] 4.1 HTTP 解析器（请求行/头/Content-Length/chunked）+ 路由（验证：curl 路由断言含 404）
- [x] 4.2 WebSocket 握手（`Sec-WebSocket-Accept`）+ echo 端点（验证：自带 ws 客户端握手-收发-关闭断言）
- [x] 4.3 广播主题树精简版 + ws 聊天端点（验证：双客户端广播一致性断言）
- [x] 4.4 并发压力：500 连接 30s（验证：`make smoke-uws` 无崩溃无 fd 泄漏，`fcntl` 扫描判定）

## 5. st_skynet（actor 模式）

- [x] 5.1 `Service` 上下文 + 每服务消息队列 + 静态模块注册（验证：单服务自投递计数断言）
- [x] 5.2 worker 调度循环（首版 N=1 纯协程）：全局队列取队列、队列空让出、切片阈值（验证：积压服务与其他服务公平运行断言）
- [x] 5.3 socket 层换 sthread：网关 service 收 TCP 转投 echo service（验证：网关链路收发顺序断言）
- [x] 5.4 定时器映射 `StHeapTimer`；ping-pong 用例 1 万轮（验证：`make smoke-skynet` 计数精确、退出码 0）
- [x] 5.5 （增量）多 worker 线程抢占（验证：N=2 双 worker ping-pong 与网关并发无错序）

## 6. 收尾

- [x] 6.1 三样例 README（架构映射表、跑法、不复刻清单）（验证：文档示例与真实 make 目标一致）
- [x] 6.2 全量回归：`make lib` + `make test` + `make -C tests run` + `make apps` 全绿（验证：三件套零失败；新增 stlib 单测纳入 `make -C stlib/tests run`）
- [x] 6.3 `FORMAT_SRC` 白名单、`.gitignore` 新二进制、`make format-check` 通过（验证：格式检查零偏差）

## Workflow follow-up

- 发现并修复的 sthread bug 逐条记录到 design.md「缺陷台账」小节；涉及契约变更的另开变更
- 全部完成后 `openspec validate replicate-muduo-uwsskynet-cores --strict` → `openspec archive replicate-muduo-uwsskynet-cores`
