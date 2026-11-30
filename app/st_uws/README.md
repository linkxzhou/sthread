# st_uws — uWebSockets HTTP/WebSocket 核心复刻

复刻 [uWebSockets](https://github.com/uNetworking/uWebSockets) 的 HTTP + WebSocket 服务核心，验证 sthread 协程在协议栈场景下的连接生命周期管理。核心跑通即可，不追求完整功能。

## 架构映射

| uWS 概念 | sthread 映射 |
| --- | --- |
| `Loop` / `AsyncSocket` | `StSysSchedule` + 每连接一个读写协程（同步 `st_read`/`st_write` 循环） |
| `HttpParser`（llhttp 风格） | `stlib/st_http_util.h` 精简解析器：请求行 + 头部 + Content-Length/chunked |
| `HttpRouter` | 有序数组 + 通配前缀匹配（`/api/*`），**per-path 回调注册** |
| `Sec-WebSocket-Accept` 握手 | `stlib/st_sha1.h` + `stlib/st_base64.h` |
| WebSocket 帧编解码 | `stlib/st_ws_frame.h`（RFC 6455：FIN/opcode/mask/16/64 位长度） |
| `TopicTree` 广播 | 精简主题表：topic → 连接集合，广播遍历写 |

## 跑法

```bash
make -C app/st_uws
./app/st_uws/st_uws_server [ip] [port]      # 默认 0.0.0.0，端口必传时格式同下

# HTTP 路由
curl http://127.0.0.1:3010/hello
curl http://127.0.0.1:3010/api/xyz
curl -X POST -d hello http://127.0.0.1:3010/echo
curl http://127.0.0.1:3010/stats
curl -s -o /dev/null -w '%{http_code}\n' http://127.0.0.1:3010/no-such   # 404

# WebSocket（/ws echo、/broadcast 广播），需 ws 客户端
```

## 不复刻清单

Http3、permessage-deflate 压缩、集群、proxy。

## 已修复的 sthread 问题（详见 openspec 变更 design.md 缺陷台账）

- **kqueue fd 复用竞态（B1）**：旧 socket EOF 事件迟到，按 fd 号误杀复用该 fd 的新连接。`StFileEvent` 增加代际 `seq`，事件派发前校验；epoll 同步实现
- 路由串台（B7）：全局单回调被后注册端点覆盖 → 改 per-path 回调

压测注意：测试客户端可能吞掉 101+welcome 合并 TCP 段造成假超时（测试脚本已修，库无改动）。
