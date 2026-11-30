# framework-replication Specification

## Purpose

TBD - created by archiving change replicate-muduo-uwsskynet-cores. Update Purpose after archive.

## Requirements

### Requirement: muduo 核心复刻

`app/st_muduo` SHALL 复刻 muduo 核心路径（EventLoop / TcpServer / TcpConnection / Acceptor / Connector / Buffer / TimerQueue），网络内核全部走 sthread（不链接 muduo 代码）；多线程场景下每个 OS 线程独立运行一个 sthread 调度实例。

#### Scenario: echo server 多线程

- **WHEN** 启动多线程 echo server（N 个 EventLoop 线程）并用并发客户端收发
- **THEN** 数据原样回显，无串扰、无 fd 泄漏

#### Scenario: 定时器与延迟任务

- **WHEN** 注册周期定时器与一次性延迟任务
- **THEN** 按时触发，取消后不再触发（复刻 muduo timer 路径语义）

#### Scenario: TCP 客户端重连

- **WHEN** Connector 连接的服务端重启
- **THEN** 客户端按退避重连并恢复收发

### Requirement: uWebSockets 核心复刻

`app/st_uws` SHALL 复刻 uWebSockets 核心路径（HTTP 解析 / 路由 / WebSocket 握手与帧编解码 / 广播主题树），网络内核全部走 sthread；不做 permessage-deflate、Http3、代理协议。

#### Scenario: HTTP 路由

- **WHEN** 客户端 GET/POST 不同路径
- **THEN** 路由命中对应处理器，404 有正确响应；Content-Length 与 chunked 体均可解析

#### Scenario: WebSocket 回显与广播

- **WHEN** 客户端完成 RFC6455 握手后发送文本/二进制帧
- **THEN** echo 端点回显原帧；广播端点将消息推给同一主题的全部连接；ping/pong 与 close 握手正确

#### Scenario: 并发连接压力

- **WHEN** 500 并发 WebSocket 连接持续收发
- **THEN** 无崩溃、无 fd 泄漏，断言输出通过

### Requirement: skynet 核心复刻

`app/st_skynet` SHALL 复刻 skynet 核心 actor 路径（service 上下文 / 每服务消息队列 / worker 调度循环 / socket 层换 sthread / 定时器），消息驱动语义遵循 skynet：service 串行处理自身队列消息，跨 service 经消息队列投递。

#### Scenario: ping-pong 服务

- **WHEN** 两个 service 互发 ping-pong 消息固定轮数
- **THEN** 消息顺序正确、计数精确、退出码 0

#### Scenario: 网关转发链

- **WHEN** 外部 TCP 客户端经网关 service 转发到 echo service 并收发
- **THEN** 转发链路无消息丢失或乱序；断言输出通过

#### Scenario: 服务切片调度

- **WHEN** 单个 service 队列积压超过切片阈值
- **THEN** 调度器让出执行权让其他 service 运行，无饥饿死锁

### Requirement: sthread 内核唯一性

三个复刻样例 SHALL 仅以 sthread 为网络/并发内核：链接 `libmthread.a`/`.so`，不链接 muduo/uWebSockets/skynet 的任何编译产物；三方代码仅作对照参考。

#### Scenario: 依赖检查

- **WHEN** 对三个样例二进制执行 `ldd`/`otool -L`
- **THEN** 仅系统库与 libmthread，无第三方网络库

### Requirement: 复现驱动库修复

复刻过程中发现的 sthread 缺陷 SHALL 在库本体修复并附回归测试，修复 SHALL 通过全量三件套（`make lib`、`make test`、`make -C tests run`）；不通过样例绕过掩盖缺陷。

#### Scenario: bug 修复闭环

- **WHEN** 样例暴露调度/生命周期/fd 缺陷
- **THEN** `tests/` 新增最小复现单测 → 修复 `src/`/`stlib/` → 三件套全绿 → design.md 记录该缺陷与修复
