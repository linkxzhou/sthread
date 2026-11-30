/*
 * Copyright (C) zhoulv2000@163.com
 *
 * st_uws：uWebSockets 核心的 sthread 复刻（单头文件框架层）。
 * 架构映射（design.md A2）：
 *   uS::Loop          -> st_init_frame 调度实例（协程天然事件驱动）
 *   uWS::App 路由     -> 路径前缀路由表（method + path 精确/前缀匹配）
 *   WebSocketContext  -> 握手升级 + 帧编解码（stlib/st_ws_frame）+ per-conn
 * 协程 Hub 广播          -> 连接注册表 + 逐个发送（广播语义） Upgrade 响应 ->
 * 101 + Sec-WebSocket-Accept（stlib/st_http_util）
 */

#ifndef _ST_UWS_H_
#define _ST_UWS_H_

#include "app/st_c.h"
#include "src/st_server.h"
#include "stlib/st_http_util.h"
#include "stlib/st_log.h"
#include "stlib/st_util.h"
#include "stlib/st_ws_frame.h"
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <map>
#include <netinet/in.h>
#include <pthread.h>
#include <string>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#include <vector>

namespace stuws {

using namespace sthread;
using namespace stlib;

/* ============ HttpResponse：路由 handler 的简化响应 ============ */

class HttpResponse {
public:
  HttpResponse(int fd) : fd_(fd), status_(200), sent_(false) {}

  void WriteHeader(const char *name, const char *value) {
    headers_.push_back(std::string(name) + ": " + value);
  }

  /* 发送完整响应（一次性写完；协程内同步） */
  void End(int status, const char *body, size_t body_len,
           const char *content_type = "text/plain") {
    char head[512];
    int n = snprintf(
        head, sizeof(head),
        "HTTP/1.1 %d %s\r\nContent-Type: %s\r\nContent-Length: %zu\r\n"
        "Connection: close\r\n",
        status, StHttpUtil::StatusText(status), content_type, body_len);
    for (size_t i = 0; i < headers_.size(); i++) {
      n += snprintf(head + n, sizeof(head) - (size_t)n, "%s\r\n",
                    headers_[i].c_str());
    }
    n += snprintf(head + n, sizeof(head) - (size_t)n, "\r\n");
    if (st_write(fd_, head, (size_t)n, 3000) != (ssize_t)n) {
      sent_ = true;
      return;
    }
    if (body != NULL && body_len > 0) {
      st_write(fd_, body, body_len, 3000);
    }
    sent_ = true;
  }

  bool Sent() const { return sent_; }
  int Fd() const { return fd_; }

private:
  int fd_;
  int status_;
  bool sent_;
  std::vector<std::string> headers_;
};

/* ============ WebSocket 连接（升级后的会话） ============ */

class App; /* 前向 */

class WebSocket {
public:
  typedef void (*MessageFn)(App *, WebSocket *, const unsigned char *, size_t,
                            int opcode);
  typedef void (*OpenFn)(App *, WebSocket *);

  WebSocket(App *app, int fd) : app_(app), fd_(fd), closed_(false) {}

  int Fd() const { return fd_; }

  /* 服务器发送：不掩码 */
  void Send(const char *data, size_t n, int opcode = ST_WS_OP_TEXT) {
    unsigned char *out = new unsigned char[StWsFrame::FrameSize(n, 0) + 1];
    int len =
        StWsFrame::EncodeServer(opcode, (const unsigned char *)data, n, 1, out);
    if (st_write(fd_, out, (size_t)len, 3000) != (ssize_t)len) {
      closed_ = true;
    }
    delete[] out;
  }

  void SendText(const std::string &s) {
    Send(s.data(), s.size(), ST_WS_OP_TEXT);
  }

  /* 主动关闭：发 CLOSE 帧再断 */
  void Close(int code = 1000) {
    if (!closed_) {
      unsigned char p[2] = {(unsigned char)((code >> 8) & 0xFF),
                            (unsigned char)(code & 0xFF)};
      Send((const char *)p, 2, ST_WS_OP_CLOSE);
    }
    closed_ = true;
  }

  bool Closed() const { return closed_; }

  /* 升级后的读循环主体（协程内）：解析帧并回调 */
  void RunLoop(MessageFn on_message);

  App *AppRef() { return app_; }

private:
  App *app_;
  int fd_;
  bool closed_;
};

/* ============ App：HTTP 路由 + ws 升级 + 连接注册表 ============ */

class App {
public:
  typedef void (*HttpHandler)(HttpResponse *, StHttpUtil::Request *);
  typedef WebSocket::MessageFn WsMessageFn;
  typedef WebSocket::OpenFn WsOpenFn;

  struct Route {
    std::string method;
    std::string path; /* 精确匹配；以 * 结尾则前缀匹配 */
    HttpHandler handler;
  };

  App() : next_id_(1) {}

  /* 注册 HTTP 路由；path 形如 "/hello" 或 "/api/*" */
  void Get(const char *path, HttpHandler h) { AddRoute("GET", path, h); }
  void Post(const char *path, HttpHandler h) { AddRoute("POST", path, h); }

  void AddRoute(const char *method, const char *path, HttpHandler h) {
    Route r;
    r.method = method;
    r.path = path;
    r.handler = h;
    routes_.push_back(r);
  }

  /* ws 行为：per-path 回调（路径 -> open/message），杜绝全局覆盖 */
  struct WsRoute {
    std::string path;
    WsOpenFn on_open;
    WsMessageFn on_message;
  };

  void Ws(const char *path, WsOpenFn on_open, WsMessageFn on_message) {
    WsRoute r;
    r.path = path;
    r.on_open = on_open;
    r.on_message = on_message;
    ws_routes_.push_back(r);
  }

  /* 广播：给所有存活 ws 连接发文本 */
  void Broadcast(const char *data, size_t n) {
    pthread_mutex_lock(&ws_lock_);
    for (std::map<int, WebSocket *>::iterator it = ws_conns_.begin();
         it != ws_conns_.end(); ++it) {
      if (!it->second->Closed()) {
        it->second->Send(data, n, ST_WS_OP_TEXT);
      }
    }
    pthread_mutex_unlock(&ws_lock_);
  }

  size_t WsCount() {
    pthread_mutex_lock(&ws_lock_);
    size_t c = ws_conns_.size();
    pthread_mutex_unlock(&ws_lock_);
    return c;
  }

  void RegisterWs(WebSocket *w) {
    pthread_mutex_lock(&ws_lock_);
    ws_conns_[w->Fd()] = w;
    pthread_mutex_unlock(&ws_lock_);
  }

  void UnregisterWs(WebSocket *w) {
    pthread_mutex_lock(&ws_lock_);
    ws_conns_.erase(w->Fd());
    pthread_mutex_unlock(&ws_lock_);
  }

  /* 处理一个已 accept 的连接（协程入口）：HTTP 循环或 ws 升级 */
  void HandleConn(int fd);

  /* 路由分发 */
  bool Dispatch(HttpResponse *resp, StHttpUtil::Request *req);

  /* 按路径取 ws 路由；找不到返回 NULL */
  const WsRoute *FindWsRoute(const char *path, size_t len) {
    for (size_t i = 0; i < ws_routes_.size(); i++) {
      if (ws_routes_[i].path.size() == len &&
          memcmp(ws_routes_[i].path.data(), path, len) == 0) {
        return &ws_routes_[i];
      }
    }
    return NULL;
  }

private:
  std::vector<Route> routes_;
  std::vector<WsRoute> ws_routes_;
  std::map<int, WebSocket *> ws_conns_;
  pthread_mutex_t ws_lock_ = PTHREAD_MUTEX_INITIALIZER;
  uint64_t next_id_;
};

/* ============ 监听器：accept -> 每连接一协程 ============ */

class HttpServer {
public:
  HttpServer(App *app, const char *ip, int port) : app_(app), listen_fd_(-1) {
    listen_fd_ = ::socket(AF_INET, SOCK_STREAM, 0);
    {
      int yes = 1;
      ::setsockopt(listen_fd_, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
    }
    int flags = ::fcntl(listen_fd_, F_GETFL, 0);
    if (flags >= 0) {
      ::fcntl(listen_fd_, F_SETFL, flags | O_NONBLOCK);
    }
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = inet_addr(ip);
    addr.sin_port = htons((uint16_t)port);
    if (::bind(listen_fd_, (struct sockaddr *)&addr, sizeof(addr)) < 0 ||
        ::listen(listen_fd_, 512) < 0) {
      fprintf(stderr, "uws bind/listen failed: %s\n", strerror(errno));
      ::close(listen_fd_);
      listen_fd_ = -1;
      return;
    }
    item_ = Instance<UtilPtrPool<StEventItem> >()->AllocPtr();
    item_->SetOsfd(listen_fd_);
    item_->EnableInput();
    item_->DisableOutput();
    GlobalEventSchedule()->Add(item_);
  }

  ~HttpServer() {
    if (item_ != NULL) {
      GlobalEventSchedule()->ClearItem(item_);
      UtilPtrPoolFree(item_);
    }
    if (listen_fd_ >= 0) {
      ::close(listen_fd_);
    }
  }

  bool Ok() { return listen_fd_ >= 0; }

  /* 在调度线程内调用：进入 accept 循环 */
  void Run() {
    for (;;) {
      int rc = st_wait(listen_fd_, 1, 1000);
      if (rc < 0 && errno != ETIME) {
        break;
      }
      if (!(rc & ST_WAIT_FD)) {
        continue;
      }
      int connfd = ::accept(listen_fd_, NULL, NULL);
      if (connfd < 0) {
        continue;
      }
      {
        int flags = ::fcntl(connfd, F_GETFL, 0);
        if (flags >= 0) {
          ::fcntl(connfd, F_SETFL, flags | O_NONBLOCK);
        }
      }
      ConnArg *arg = new ConnArg();
      arg->server = this;
      arg->fd = connfd;
      Instance<StSysSchedule>()->CreateThread(
          NewStClosure(HttpServer::ConnMain, (void *)arg), true);
    }
  }

  struct ConnArg {
    HttpServer *server;
    int fd;
  };

  static void ConnMain(void *p) {
    ConnArg *a = (ConnArg *)p;
    HttpServer *s = a->server;
    int fd = a->fd;
    delete a;
    s->app_->HandleConn(fd);
    ::close(fd);
  }

private:
  App *app_;
  int listen_fd_;
  StEventItem *item_;
};

} // namespace stuws

#include "st_uws_impl.h"

#endif // _ST_UWS_H_
