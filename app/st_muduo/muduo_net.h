/*
 * Copyright (C) zhoulv2000@163.com
 *
 * st_muduo 网络层：TcpConnection / Acceptor / TcpServer / Connector /
 * TcpClient / EventLoopThreadPool。全部协程同步写法。
 */

#ifndef _ST_MUDUO_NET_H_
#define _ST_MUDUO_NET_H_

#include "muduo.h"
#include <string>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>

namespace stmuduo {

/* ============ TcpConnection：每连接一协程，回调形状对齐 muduo ============ */

class TcpConnection {
public:
  typedef void (*MessageFn)(TcpConnection *, Buffer *);
  typedef void (*ConnectFn)(TcpConnection *);
  typedef void (*CloseFn)(TcpConnection *);

  TcpConnection(EventLoop *loop, int fd, const char *peer)
      : loop_(loop), fd_(fd), peer_(peer), alive_(true), on_message_(NULL),
        on_connect_(NULL), on_close_(NULL), ctx_(NULL) {
    /* fd 进事件表：协程内 st_read/st_write 依赖 GetEventItem(fd) */
    item_ = Instance<UtilPtrPool<StEventItem> >()->AllocPtr();
    item_->SetOsfd(fd_);
    item_->DisableInput();
    item_->DisableOutput();
    GlobalEventSchedule()->Add(item_);
  }

  ~TcpConnection() {
    if (item_ != NULL) {
      if (GlobalEventSchedule()->GetEventItem(fd_) == item_) {
        GlobalEventSchedule()->ClearItem(item_);
      }
      UtilPtrPoolFree(item_);
      item_ = NULL;
    }
    if (fd_ >= 0) {
      ::close(fd_);
      fd_ = -1;
    }
  }

  void SetCallbacks(MessageFn on_message, ConnectFn on_connect,
                    CloseFn on_close) {
    on_message_ = on_message;
    on_connect_ = on_connect;
    on_close_ = on_close;
  }

  void *GetContext() { return ctx_; }
  void SetContext(void *ctx) { ctx_ = ctx; }

  EventLoop *GetLoop() { return loop_; }
  int GetFd() { return fd_; }
  const char *GetPeer() { return peer_.c_str(); }
  bool Alive() { return alive_; }

  /* 发送任意字节（协程内同步写完） */
  void Send(const char *data, size_t n) {
    if (!alive_) {
      return;
    }
    outbuf_.Append(data, n);
    if (outbuf_.WriteFd(fd_, 3000) != 0) {
      alive_ = false;
    }
  }

  void Send(const std::string &s) { Send(s.data(), s.size()); }

  void Shutdown() { alive_ = false; }

  /* 连接协程主循环：读 -> 缓冲 -> on_message 驱动业务 */
  static void Run(void *p) {
    TcpConnection *c = (TcpConnection *)p;
    if (c->on_connect_ != NULL) {
      c->on_connect_(c);
    }
    while (c->alive_) {
      ssize_t n = c->inbuf_.ReadFd(c->fd_, 30000);
      if (n == 0) {
        break; /* 对端关闭 */
      }
      if (n < 0) {
        if (errno == ETIME) {
          continue; /* 空闲超时继续等 */
        }
        break;
      }
      if (c->on_message_ != NULL) {
        c->on_message_(c, &c->inbuf_);
      }
      if (c->inbuf_.ReadableBytes() > 256 * 1024) {
        c->inbuf_.RetrieveAll(); /* 业务不消费则丢弃，防膨胀 */
      }
    }
    c->alive_ = false;
    if (c->on_close_ != NULL) {
      c->on_close_(c);
    }
    delete c;
  }

private:
  EventLoop *loop_;
  int fd_;
  std::string peer_;
  bool alive_;
  StEventItem *item_;
  Buffer inbuf_;
  Buffer outbuf_;
  MessageFn on_message_;
  ConnectFn on_connect_;
  CloseFn on_close_;
  void *ctx_;
};

/* ============ Acceptor：监听 + 每连接建 TcpConnection 并投到指定 loop
 * ============ */

class Acceptor {
public:
  Acceptor(EventLoop *loop, const char *ip, int port)
      : loop_(loop), listen_fd_(-1) {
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
        ::listen(listen_fd_, 128) < 0) {
      fprintf(stderr, "acceptor bind/listen failed: %s\n", strerror(errno));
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

  ~Acceptor() {
    if (item_ != NULL) {
      GlobalEventSchedule()->ClearItem(item_);
      UtilPtrPoolFree(item_);
    }
    if (listen_fd_ >= 0) {
      ::close(listen_fd_);
    }
  }

  bool Ok() { return listen_fd_ >= 0; }

  /* 在 loop 线程内跑：accept 就绪后把连接交给 NewConnFn（由 TcpServer 提供） */
  void LoopAccept(void (*new_conn)(void *), void *server) {
    for (;;) {
      int rc = st_wait(listen_fd_, 1, 1000);
      if (rc < 0 && errno != ETIME) {
        break;
      }
      if (!(rc & ST_WAIT_FD)) {
        continue;
      }
      struct sockaddr_in cli;
      socklen_t clen = sizeof(cli);
      int connfd = ::accept(listen_fd_, (struct sockaddr *)&cli, &clen);
      if (connfd < 0) {
        continue;
      }
      {
        int flags = ::fcntl(connfd, F_GETFL, 0);
        if (flags >= 0) {
          ::fcntl(connfd, F_SETFL, flags | O_NONBLOCK);
        }
      }
      /* 通过回调把 connfd 交回 TcpServer；参数打包走堆 */
      AcceptCtx *ctx = new AcceptCtx();
      ctx->connfd = connfd;
      ctx->cli = cli;
      ctx->server = server;
      loop_->RunInLoop(new_conn, ctx);
    }
  }

  struct AcceptCtx {
    int connfd;
    struct sockaddr_in cli;
    void *server;
  };

private:
  EventLoop *loop_;
  int listen_fd_;
  StEventItem *item_;
};

/* ============ TcpServer：Acceptor + 连接分发（单 loop 或线程池） ============
 */

class TcpServer {
public:
  typedef TcpConnection::MessageFn MessageFn;

  TcpServer(EventLoop *loop, const char *ip, int port)
      : loop_(loop), acceptor_(NULL), next_(0) {
    acceptor_ = new Acceptor(loop, ip, port);
  }

  ~TcpServer() { st_safe_delete(acceptor_); }

  bool Ok() { return acceptor_ != NULL && acceptor_->Ok(); }

  void SetMessageCb(MessageFn cb) { on_message_ = cb; }

  /* 可选：多线程时连接被 round-robin 投递到 worker loop */
  void SetWorkerLoops(std::vector<EventLoop *> *loops) { workers_ = loops; }

  /* 在 loop 线程内调用：进入 accept 循环（阻塞不返回） */
  void Start() { acceptor_->LoopAccept(TcpServer::NewConn, this); }

  static void NewConn(void *p) {
    Acceptor::AcceptCtx *ctx = (Acceptor::AcceptCtx *)p;
    TcpServer *s = (TcpServer *)ctx->server;
    EventLoop *target = s->PickLoop();
    char peer[64];
    snprintf(peer, sizeof(peer), "%s:%d", inet_ntoa(ctx->cli.sin_addr),
             (int)ntohs(ctx->cli.sin_port));
    int fd = ctx->connfd;
    delete ctx;
    if (target == NULL) {
      ::close(fd);
      return;
    }
    TcpConnection *conn = new TcpConnection(target, fd, peer);
    conn->SetCallbacks(s->on_message_, NULL, NULL);
    if (target == s->loop_) {
      /* 同一调度实例：直接起协程 */
      target->Sched()->CreateThread(
          NewStClosure(TcpConnection::Run, (void *)conn), true);
    } else {
      /* 跨线程：目标 loop 的队列投一个建协程任务 */
      target->QueueInLoop(SpawnConn, conn);
    }
  }

  static void SpawnConn(void *p) {
    TcpConnection *conn = (TcpConnection *)p;
    conn->GetLoop()->Sched()->CreateThread(
        NewStClosure(TcpConnection::Run, (void *)conn), true);
  }

private:
  EventLoop *PickLoop() {
    if (workers_ == NULL || workers_->empty()) {
      return loop_;
    }
    EventLoop *l = (*workers_)[next_ % workers_->size()];
    next_++;
    return l;
  }

  EventLoop *loop_;
  Acceptor *acceptor_;
  MessageFn on_message_;
  std::vector<EventLoop *> *workers_;
  int next_;
};

/* ============ Connector/TcpClient：退避重连 ============ */

class TcpClient {
public:
  typedef TcpConnection::MessageFn MessageFn;
  typedef TcpConnection::ConnectFn ConnectFn;

  TcpClient(EventLoop *loop, const char *ip, int port)
      : loop_(loop), ip_(ip), port_(port), on_message_(NULL), on_connect_(NULL),
        retry_ms_(500), max_retry_ms_(8000), stop_(false) {}

  void SetCallbacks(MessageFn on_message, ConnectFn on_connect) {
    on_message_ = on_message;
    on_connect_ = on_connect;
  }

  /* 在 loop 线程调用：起重连协程（阻塞在协程内，不占调用栈） */
  void Start() {
    loop_->Sched()->CreateThread(NewStClosure(TcpClient::Run, (void *)this),
                                 true);
  }

  void Stop() { stop_ = true; }

  /* 重连协程主体：连接成功跑业务循环，失败指数退避（对齐 muduo Connector
   * retry） */
  static void Run(void *p) {
    TcpClient *c = (TcpClient *)p;
    int backoff = c->retry_ms_;
    while (!c->stop_) {
      int fd = ::socket(AF_INET, SOCK_STREAM, 0);
      if (fd < 0) {
        st_sleep(backoff);
        continue;
      }
      {
        int flags = ::fcntl(fd, F_GETFL, 0);
        if (flags >= 0) {
          ::fcntl(fd, F_SETFL, flags | O_NONBLOCK);
        }
      }
      struct sockaddr_in dst;
      memset(&dst, 0, sizeof(dst));
      dst.sin_family = AF_INET;
      dst.sin_addr.s_addr = inet_addr(c->ip_.c_str());
      dst.sin_port = htons((uint16_t)c->port_);
      /* st_connect 依赖事件表：先注册一个空事件项 */
      {
        StEventItem *citem = Instance<UtilPtrPool<StEventItem> >()->AllocPtr();
        citem->SetOsfd(fd);
        citem->DisableInput();
        citem->DisableOutput();
        if (!GlobalEventSchedule()->Add(citem)) {
          UtilPtrPoolFree(citem);
          ::close(fd);
          st_sleep(backoff);
          continue;
        }
        if (st_connect(fd, (struct sockaddr *)&dst, sizeof(dst), 3000) < 0) {
          GlobalEventSchedule()->ClearItem(citem);
          UtilPtrPoolFree(citem);
          ::close(fd);
          st_sleep(backoff);
          backoff =
              (backoff * 2 > c->max_retry_ms_) ? c->max_retry_ms_ : backoff * 2;
          continue;
        }
        /* 连接成功：TcpConnection 构造会 Add 自己的 item，先摘掉这个 */
        GlobalEventSchedule()->ClearItem(citem);
        UtilPtrPoolFree(citem);
      }
      backoff = c->retry_ms_; /* 成功即复位退避 */
      {
        char peer[64];
        snprintf(peer, sizeof(peer), "%s:%d", c->ip_.c_str(), c->port_);
        TcpConnection *conn = new TcpConnection(c->loop_, fd, peer);
        conn->SetCallbacks(c->on_message_, c->on_connect_, NULL);
        TcpConnection::Run(conn); /* 同协程内跑完整个连接生命周期 */
      }
      if (!c->stop_) {
        st_sleep(backoff); /* 断开后稍等再试 */
      }
    }
  }

private:
  EventLoop *loop_;
  std::string ip_;
  int port_;
  MessageFn on_message_;
  ConnectFn on_connect_;
  int retry_ms_;
  int max_retry_ms_;
  bool stop_;
};

} // namespace stmuduo

#endif
