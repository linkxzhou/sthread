# st_skynet — skynet actor 模型核心复刻

复刻 [skynet](https://github.com/cloudwu/skynet) 的 actor 模型核心，验证 sthread 的**多 worker 线程消息调度**。核心跑通即可，不追求完整功能。

## 架构映射

| skynet 概念 | sthread 映射 |
| --- | --- |
| `skynet_context`（service） | C++ 类 `Service`：name/handle/消息回调/私有数据 |
| 每 service 消息队列 | 环形数组队列 + mutex（单进程内简化，无跨进程） |
| worker 线程调度 | N 个 worker OS 线程，各持一个 sthread 调度实例；**service 内切换用协程**——「C 栈切片」退化为「队列空则让出」 |
| `socket_server` | 整体被 sthread 吸收（`StSysSchedule` + `StServer`） |
| `skynet_timer` 时间轮 | `StHeapTimer`（精度需求低，堆足够） |
| `skynet_module`（dlopen） | 静态注册表；dlopen 留扩展点不做 |
| Lua 层 | 不做，服务回调用 C++ 闭包 |

## 跑法

```bash
make -C app/st_skynet
./app/st_skynet/st_skynet [gate_port]                  # 默认 7950：ping-pong 100 轮 + 网关 echo
./app/st_skynet/st_skynet [gate_port] --bench M N      # M 个乒乓服务 × N 轮（TTL=16）
```

- ping-pong：`ping`/`pong` 两服务跨线程投递 100 轮，输出 `ping-pong done: ok`
- 网关：TCP gateway service 收到数据转发 echo service 回写
- bench：本机消息吞吐约 714 万 msg/s（2026-11 macOS arm64 实测）

## 所有权模型（重要）

`DispatchAll` 派发消息后**回调负责释放消息**，调度器不无条件 `delete`——否则 double free（缺陷台账 B6）。新增消息类型时回调必须释放。

## 不复刻清单

harbor/cluster、Lua、`malloc_hook`、monitor、dlopen 动态模块。
