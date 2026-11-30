# st_muduo — muduo Reactor 核心复刻（每线程一调度实例）

复刻 [muduo](https://github.com/chenshuo/muduo) 的 Reactor 网络库核心，验证 sthread 的**多 OS 线程独立调度实例**能力。目标是核心跑通、暴露并修复 sthread bug，不追求 muduo 完整功能。

## 架构映射

| muduo 概念 | sthread 映射 |
| --- | --- |
| `EventLoop`（one loop per thread） | 每 OS 线程一个 `st_init_frame()` 调度实例；`Loop()` 直接驱动 `StSysSchedule::StartUp`（不走 `Frame::Loop`，不嵌套 daemon） |
| `Channel` / `Poller` | 不复刻，直接用 sthread `StIOState`（epoll/kqueue 双后端） |
| `Acceptor` / `TcpServer` | `StServer` 派生，accept 协程内同步 accept |
| `Connector` / `TcpClient` | `StClientConnection` + 退避重连协程 |
| `TcpConnection` + 回调 | `StConnection` 派生 + `NewStClosure`；业务回调形状，内部协程同步等待 |
| `Buffer` | 自实现精简版（readIndex/writeIndex 语义） |
| `TimerQueue` | `StHeapTimer`（timerfd 方案不复刻） |
| `EventLoopThreadPool` | N 线程 × 各自调度实例 + round-robin 分发 |

## 跑法

```bash
make -C app/st_muduo          # 构建 4 个程序

./app/st_muduo/st_muduo_probe                    # 双线程双调度实例探针（17801/17802）
./app/st_muduo/st_muduo_echo [ip] [port] [nthreads]
                                                 # 默认 0.0.0.0:7801，threads=2
./app/st_muduo/st_muduo_daytime [ip] [port] [rounds]
                                                 # 连接 server 收行打印，默认收 3 轮退出；
                                                 # 对端需按行回数据（echo server 可当对端）
./app/st_muduo/st_muduo_timer                    # 定时器计数单测，跑完退出
```

示例：

```bash
./app/st_muduo/st_muduo_echo 127.0.0.1 7801 2
./app/st_muduo/st_muduo_daytime 127.0.0.1 7801 3
```

## 不复刻清单

AsyncLogging、epoll 边缘触发细节、ZlibStream、`runInLoop` 管道方案（已废弃，改为互斥队列 + `st_notify`）。

## 已修复的 sthread 问题（详见 openspec 变更 design.md 缺陷台账）

- 定时器单测：主线程 primo 栈上 `st_sleep(0)` 不进调度 → 先 `st_sleep(1)` 让出；`StartUp` 循环条件检查 `Quit()` 标志
