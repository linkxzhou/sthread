# replicate-muduo-uwsskynet-cores · 设计

## A1. 架构映射（三方 → sthread）

### muduo（Reactor 多线程 → 每线程一调度实例）

| muduo 概念 | sthread 映射 | 说明 |
| --- | --- | --- |
| `EventLoop`（one loop per thread） | 每 OS 线程一个 `st_init_frame()` 调度实例 | 关键差异：muduo 回调驱动，sthread 同步写法——`loop->runInLoop(fn)` 变为向该线程队列投递后由其调度循环执行 |
| `Channel`/`Poller`（epoll/kqueue） | `StIOState`（epoll/kqueue 已内置） | 不复刻 poller 抽象，直接用 sthread 事件层 |
| `Acceptor`/`TcpServer` | `StServer` 派生 | accept 协程内同步 accept |
| `Connector`/`TcpClient` | `StClientConnection` + 退避重连协程 | muduo 的 retry 语义自实现 |
| `TcpConnection` + 回调 (`onMessage` 等) | `StConnection` 派生 + `NewStClosure` | 业务仍是回调形状，但内部协程同步等待 |
| `Buffer`（读写缓冲 + `retrieveAll`） | 自实现精简版（可参考 `stlib/st_buffer.h`） | muduo Buffer 语义（readIndex/writeIndex）单文件复刻 |
| `TimerQueue`（时间堆） | `StHeapTimer` | timerfd 方案不复刻，直接用堆定时器 + 协程 `Sleep` |
| `EventLoopThreadPool` | N 个线程 × 各自调度实例 + 主线程分发（round-robin） | 验证多实例并存与跨线程边界 |

复刻范围：echo server（examples/echo）、daytime client、timer（examples/chrono 计数路径）、Connector 重连。不做：AsyncLogging、epoll 边缘细节、ZlibStream。

### uWebSockets（header-only 协议栈 → 协程每连接一线）

| uWS 概念 | sthread 映射 |
| --- | --- |
| `Loop`/`AsyncSocket` | `StSysSchedule` + 每连接一个读写协程（同步 `st_read`/`st_write` 循环） |
| `HttpParser`（llhttp 风格） | 精简解析器：请求行 + 头部 + Content-Length/chunked（C++98 手写状态机） |
| `HttpRouter` | 前缀树精简为有序数组匹配 + 通配 |
| `WebSocketHandshake`（sha1+base64 的 `Sec-WebSocket-Accept`） | 需补 `stlib/st_sha1.h`、`stlib/st_base64.h`（或并入 `st_http_util.h`） |
| `WebSocketProtocol` 帧编解码 | FIN/opcode/mask/长度（16/64 位扩展）解析与编码；不做 deflate |
| `TopicTree` 广播 | 精简主题表：topic → 连接集合，广播遍历写 |

复刻范围：HTTP 路由 server + ws echo + ws 广播聊天（对齐现有 `st_chat` 但走 ws 协议）。不做：Http3、压缩、集群、proxy。

### skynet（actor 单线程调度 → 协程化 worker）

| skynet 概念 | sthread 映射 |
| --- | --- |
| `struct skynet_context`（service） | C++ 类 `Service`：name/handle/消息回调/私有数据 |
| `message_queue`（每 service） | `StTAILQ` 或数组环形队列 + spinlock（单进程内可直接简化为 mutex，无跨进程） |
| worker 线程调度（`skynet_server.c`） | 主进程 N 个 worker OS 线程，各持一个 sthread 调度实例从全局队列抢 service 队列；**service 内切换用协程而非 C 栈切片**——sthread 的协程让「切片调度」退化为「队列空则让出」，这是最自然的映射 |
| `socket_server`（epoll/kqueue + pipe 唤醒） | 直接换 `StSysSchedule` + `StServer`/`StClientConnection`（skynet 最重的 socket 层整体被 sthread 吸收） |
| `skynet_timer`（时间轮） | `StHeapTimer`（精度需求低，堆足够） |
| `skynet_module`（dlopen） | 首版静态注册表；dlopen 留扩展点不做 |
| Lua 层 | 不做（`lualib/` 整体跳过），服务回调用 C++ 闭包 |

复刻范围：ping-pong 双服务、网关转发链（client→gateway→echo）、消息切片让出。不做：harbor/cluster、lua、malloc_hook、monitor。

## A1.1 缺陷台账（复刻过程中发现并修复的 sthread / 组件 bug）

| # | 组件 | 缺陷 | 修复 | 复现/验证 |
| --- | --- | --- | --- | --- |
| B1 | `stlib/st_kqueue.h`（fd 复用竞态） | 旧 socket EOF 事件迟到时按 fd 号索引，误杀复用该 fd 号的新连接（epoll 同理） | `StFileEvent` 增加代际字段 `seq`，事件派发前校验代际；kqueue/epoll 双后端同步实现 | `repro-uws-stale-event.cc` 复现脚本 + 200 连接压测零误杀 |
| B2 | `stlib/st_sha1.h` | `Final` 填充时 `buf_len+padlen` 未对齐 64 字节，`Block` 未触发，摘要输出初始值 | padlen 按 `buf_len+padlen ≡ 0 (mod 64)` 且含 8 字节位长重算 | RFC 3174 测试向量单测 |
| B3 | `stlib/st_http_util.h` | `FindHeader` 区间边界：末行无 `\r\n` 时提前返回 NULL | 修正扫描区间终点 | 解析单测 |
| B4 | `stlib/st_ws_frame.h`（测试向量） | 测试向量首字节 `0xFE` 含掩码位，need 计算偏大 | 修正测试向量为无掩码语义 | RFC 6455 向量单测 |
| B5 | st_muduo 定时器单测 | `st_sleep(0)` 在主线程 primo 栈上未进调度；`loop.Quit()` 未被 `StartUp` 检查 | 主线程先 `st_sleep(1)` 让出；`StartUp` 循环条件检查退出标志 | 定时器计数断言 |
| B6 | st_skynet `DispatchAll` | 无条件 `delete` 消息导致 double free（所有权应交回调） | 所有权模型改为「回调负责释放」；`OnPing`/`OnPong`/`OnBench` 各自释放 | ping-pong 100 轮跨线程 + ASAN 手查 |
| B7 | st_uws 路由 | 全局单回调被 `/broadcast` 覆盖 `/ws`，端点串台 | 改为 per-path 回调注册 | echo/broadcast 双端点断言 |

非库 bug 的坑（记录备考）：测试脚本吞 101+welcome 合并 TCP 段导致 ws_connect 间歇假超时——测试端修，库无改动。

## A2. stlib 公共库补充清单（按需，C++98、header-only、零依赖）

| 新增头 | 用途 | 消费方 |
| --- | --- | --- |
| `stlib/st_http_util.h` | 请求行/头部解析辅助、状态码、`Sec-WebSocket-Accept` | st_uws |
| `stlib/st_sha1.h` | RFC3174 SHA-1（ws 握手必需） | st_uws |
| `stlib/st_base64.h` | base64 编解码 | st_uws |
| `stlib/st_ws_frame.h` | RFC6455 帧解析/编码 | st_uws |
| `stlib/st_ring_queue.h` | 单生产者-单消费者环形队列（skynet 消息队列可用） | st_skynet |

原则：只为「两个以上样例共享」或「协议正确性必需」的代码进 stlib；否则放样例目录。全部配 `stlib/tests/` 单测（模式同 `st_*_test.cc`）。

## A3. 实施顺序（风险递进）

1. **st_muduo 先行**：最接近现有样例形态（TCP server/client），先验证多调度实例并存（sthread 目前样例全是单实例）——这是最可能暴露库 bug 的点（TLS 单例、`Instance<T>()` 线程语义、`RLIMIT_NOFILE` 事件表）。
2. **st_uws 次之**：验证协议栈复杂度（解析器状态机、大量并发连接的 fd/协程生命周期）。st_sha1/st_base64 需测试向量（RFC 与已知 ws 用例）。
3. **st_skynet 最后**：架构最重（消息驱动 + 多 worker），依赖前两步稳定后的库状态。

每步出口：样例冒烟脚本通过 + 三件套全绿 + 新增 stlib 组件单测通过。

## A4. 冒烟与验证方式

- `make smoke-muduo`：起多线程 echo server → 并发客户端 N=50 回显断言 → daytime/定时器用例输出 → 清理
- `make smoke-uws`：HTTP 路由断言（curl 对比）→ ws 握手+echo（python wscat 风格脚本或自带客户端）→ 500 连接压测 30s 无泄漏
- `make smoke-skynet`：ping-pong 1 万轮计数断言 → 网关链路收发断言 → 退出码判定
- 全部脚本模式对齐 `scripts/smoke_httpclient.sh`（本地跑，不进 CI；但 `make apps` 必须编译过）
- 样例内统一断言宏复用 `stlib/st_test.h`

## A5. 风险

| # | 风险 | 缓解 |
| --- | --- | --- |
| R1 | 多线程多调度实例：`Instance<T>()` TLS、全局单例、事件表初始化在多实例下的行为未实测 | st_muduo 第一个任务就是最小双线程双实例探针；发现 bug 按「复现驱动修复」闭环 |
| R2 | skynet worker 抢占队列的锁语义与协程让出交互复杂 | 首版 N=1 worker（纯协程串行），多 worker 作为增量验证项 |
| R3 | ws 握手/帧解析的正确性（掩码、64 位长度、分片） | RFC6455 测试向量 + `stlib/tests/st_ws_frame_test.cc` |
| R4 | 样例范围膨胀成完整复刻 | proposal 明确「核心跑通即可」；不做清单写死在各节 |
| R5 | 复刻暴露的库 bug 牵动 `src/` 契约 | 修复必须走「单测复现 → 最小修复 → 三件套 → design.md 记录」，重大契约变更另开变更 |

## 开放问题

1. st_muduo 的跨线程任务投递（`runInLoop`）首版用「管道唤醒 + 各线程队列」还是「条件变量 + 无 fd」？（倾向后者：sthread 已有 `st_notify`，但不占 fd 的通知目前限同线程；跨线程需验证。首版可先用管道 fd，简单可靠。）
   - **已决**：废弃管道方案，`EventLoop` 主循环直接调 `StSysSchedule::StartUp`；跨线程投递用互斥队列 + `st_notify` 唤醒目标线程。
2. st_skynet 是否需要 dlopen 动态模块？（默认不做，静态注册。）
   - **已决**：不做，静态注册表足够验证 actor 调度语义。
