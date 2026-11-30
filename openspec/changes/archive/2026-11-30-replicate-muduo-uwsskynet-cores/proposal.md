# replicate-muduo-uwsskynet-cores

基于 sthread 复刻 `thirdparty/muduo`、`thirdparty/uWebSockets`、`thirdparty/skynet` 三个项目的核心功能，网络内核全部换成 sthread（协程调度 + epoll/kqueue），实现代码放 `app/`。不追求完整功能——目标是验证 sthread 是否有 bug、能否支撑完整能力。

## Why

sthread 目前只有单点样例（echo/DNS/HTTP/Redis/chat 等），缺少「真实框架级」的复杂度验证：多模块服务进程、actor 消息驱动、HTTP/WebSocket 协议栈。这三个项目恰好代表三种典型架构（Reactor 多线程、header-only 协议栈、actor 模型），用它们的核心场景压测 sthread，能系统性暴露调度、生命周期、fd 管理上的隐藏 bug。

## What Changes

- 新增三个验证样例（各含 README 与 makefile，接入根 `make apps` / smoke）：
  - `app/st_muduo`：复刻 muduo 核心——`EventLoop`（每 OS 线程一个，映射为每线程一个 sthread 调度实例）、`TcpServer`/`TcpConnection`/`Acceptor`/`Connector`、`Buffer`、`TimerQueue`。跑通 echo server + daytime client + 定时器用例（对应 muduo/examples/echo、daytime、timer 路径）。**多线程 EventLoop = 多个 sthread 实例各持 epoll/kqueue**，验证跨线程边界。
  - `app/st_uws`：复刻 uWebSockets 核心——HTTP 解析（`HttpParser` 精简为请求行+头+Content-Length/chunked）、`HttpRouter` 路由、WebSocket 握手（RFC6455 Sec-WebSocket-Accept）+ 帧编解码（文本/二进制/ping/pong/close，不做压缩与 Http3）。跑通 ws echo + HTTP 路由 + 聊天广播（TopicTree 精简版）。
  - `app/st_skynet`：复刻 skynet 核心——`service`（actor 服务，每 service 一个协程上下文）、`message_queue`（每 service 一个消息队列）、`skynet_server` 调度循环（worker 线程从全局队列取 service 队列，执行到消息空或切片用尽）、`socket_server`（换成 sthread 的 `StSysSchedule`）、`timer`（时间轮精简为 `StHeapTimer`）、`module` 动态加载（可选，首版静态注册）。跑通 ping-pong 服务 + 简单网关（client→agent→echo 服务转发链）。
- `stlib/` 按需补公共库（见 design.md A2 清单：不引入第三方，C++98）
- 每个样例附最小验证：功能冒烟脚本（`scripts/smoke_*.sh` 模式）+ 用例断言输出；发现 sthread bug 时修复库本体并回归三件套

## Capabilities

- **New Capabilities**:
  - `framework-replication`：三个复刻样例的可观测行为契约（各自功能跑通、内核仅 sthread、冒烟可验证）
- **Modified Capabilities**: 无（预期为新增样例与可选 stlib 补充；若过程中暴露并修复库 bug，修复项另行开变更或并入本变更并在 design.md 记录）

## Impact

- 新增 `app/st_muduo/`、`app/st_uws/`、`app/st_skynet/`（代码 + makefile + README）
- 根 `makefile`：`APPS` 列表、`smoke-muduo/-uws/-skynet` 目标；`FORMAT_SRC` 白名单；`.gitignore` 新二进制
- `stlib/` 可能新增公共头（HTTP 解析辅助、base64/sha1、时间轮等，全部 C++98 header-only 风格）
- 不改 `src/` 既有契约 API；库 bug 修复须带回归测试并跑全量三件套
