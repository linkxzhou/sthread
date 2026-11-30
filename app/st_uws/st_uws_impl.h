/*
 * Copyright (C) zhoulv2000@163.com
 *
 * st_uws 实现：连接处理主循环 + ws 握手升级 + 帧读循环。
 * 被 st_uws.h 尾部 include（header-only 单元内实现分离）。
 */

#ifndef _ST_UWS_IMPL_H_
#define _ST_UWS_IMPL_H_

namespace stuws {

/* 连接 fd 的事件表注册/清理（协程内使用的守卫） */
struct FdGuard {
  StEventItem *item;
  int fd;
  bool ok;

  FdGuard(int f) : item(NULL), fd(f), ok(false) {
    item = Instance<UtilPtrPool<StEventItem> >()->AllocPtr();
    item->SetOsfd(fd);
    item->DisableInput();
    item->DisableOutput();
    ok = GlobalEventSchedule()->Add(item);
  }

  ~FdGuard() {
    if (item != NULL) {
      if (GlobalEventSchedule()->GetEventItem(fd) == item) {
        GlobalEventSchedule()->ClearItem(item);
      }
      UtilPtrPoolFree(item);
    }
  }
};

inline void App::HandleConn(int fd) { /* 收完整 HTTP 头（上限 8KB） */
  std::string buf;
  buf.reserve(8192);
  FdGuard guard(fd);
  if (!guard.ok) {
    return;
  }
  for (;;) {
    if (buf.find("\r\n\r\n") != std::string::npos) {
      break;
    }
    if (buf.size() > 8192) {
      return; /* 头过大直接断 */
    }
    char chunk[2048];
    ssize_t n = st_read(fd, chunk, sizeof(chunk), 10000);
    if (n <= 0) {
      return;
    }
    buf.append(chunk, (size_t)n);
  }

  StHttpUtil::Request req;
  int rc = StHttpUtil::Parse(buf.data(), buf.size(), &req);
  if (rc < 0) {
    return;
  }
  if (rc > 0) {
    /* body 未收齐：继续收剩余（简单场景，一次性收完） */
    size_t need = (size_t)rc;
    std::string rest;
    rest.resize(need);
    ssize_t got = 0;
    while ((size_t)got < need) {
      ssize_t n =
          st_read(fd, (char *)rest.data() + got, need - (size_t)got, 10000);
      if (n <= 0) {
        return;
      }
      got += n;
    }
    buf.append(rest);
    rc = StHttpUtil::Parse(buf.data(), buf.size(), &req);
    if (rc != 0) {
      return;
    }
  }

  /* ws 升级判定：路径精确命中 ws 路由即升级 */
  const App::WsRoute *wr = FindWsRoute(req.path, req.path_len);
  if (wr != NULL) {
    /* 直接在头区找 Sec-WebSocket-Key */
    const char *hdrs = buf.data();
    size_t klen;
    const char *wskey =
        StHttpUtil::FindHeader(hdrs, buf.size(), "Sec-WebSocket-Key", &klen);
    if (wskey != NULL && klen >= 16 && klen <= 64) {
      char accept[64];
      if (StHttpUtil::WsAcceptHash(wskey, klen, accept, sizeof(accept)) > 0) {
        char resp[256];
        int n = snprintf(resp, sizeof(resp),
                         "HTTP/1.1 101 Switching Protocols\r\n"
                         "Upgrade: websocket\r\n"
                         "Connection: Upgrade\r\n"
                         "Sec-WebSocket-Accept: %s\r\n\r\n",
                         accept);
        if (st_write(fd, resp, (size_t)n, 3000) == (ssize_t)n) {
          WebSocket *ws = new WebSocket(this, fd);
          RegisterWs(ws);
          if (wr->on_open != NULL) {
            wr->on_open(this, ws);
          }
          ws->RunLoop(wr->on_message);
          UnregisterWs(ws);
          delete ws;
        }
        return;
      }
    }
    /* 头缺失：426 */
    HttpResponse resp(fd);
    resp.End(426, "Upgrade Required", 16);
    return;
  }

  /* 普通 HTTP 路由 */
  HttpResponse resp(fd);
  if (!Dispatch(&resp, &req)) {
    resp.End(404, "Not Found", 9);
  }
}

inline bool App::Dispatch(HttpResponse *resp, StHttpUtil::Request *req) {
  const char *method = req->method;
  size_t mlen = req->method_len;
  const char *path = req->path;
  size_t plen = req->path_len;

  for (size_t i = 0; i < routes_.size(); i++) {
    const Route &r = routes_[i];
    if (r.method.size() != mlen || memcmp(r.method.data(), method, mlen) != 0) {
      continue;
    }
    bool match = false;
    if (!r.path.empty() && r.path[r.path.size() - 1] == '*') {
      /* 前缀匹配 */
      match = (plen >= r.path.size() - 1 &&
               memcmp(r.path.data(), path, r.path.size() - 1) == 0);
    } else {
      match = (r.path.size() == plen && memcmp(r.path.data(), path, plen) == 0);
    }
    if (match) {
      r.handler(resp, req);
      return true;
    }
  }
  return false;
}

inline void WebSocket::RunLoop(MessageFn on_message) {
  std::string buf;
  for (;;) {
    if (closed_) {
      break;
    }
    char chunk[4096];
    ssize_t n = st_read(fd_, chunk, sizeof(chunk), 30000);
    if (n == 0) {
      break; /* 对端关闭 */
    }
    if (n < 0) {
      if (errno == ETIME) {
        /* 空闲超时：回个 PING 保活（客户端 PONG 响应会进读缓冲） */
        unsigned char ping[2];
        StWsFrame::EncodeServer(ST_WS_OP_PING, NULL, 0, 1, ping);
        st_write(fd_, ping, 2, 3000);
        continue;
      }
      break;
    }
    buf.append(chunk, (size_t)n);

    /* 连续解帧 */
    for (;;) {
      int fin, opcode, masked;
      uint64_t plen;
      unsigned char mask[4];
      int h =
          StWsFrame::ParseHeader((const unsigned char *)buf.data(), buf.size(),
                                 &fin, &opcode, &masked, &plen, mask);
      if (h == -1) {
        closed_ = true;
        return;
      }
      if (h == 0) {
        break; /* 头不全 */
      }
      if (buf.size() < (size_t)h + plen) {
        break; /* 载荷不全 */
      }
      unsigned char *payload = (unsigned char *)buf.data() + h; /* 就地解掩码 */
      if (masked) {
        StWsFrame::ApplyMask(payload, (size_t)plen, mask);
      }
      switch (opcode) {
      case ST_WS_OP_CLOSE:
        /* 回 CLOSE 确认后结束 */
        {
          unsigned char p[2] = {0x03, 0xe8};
          Send((const char *)p, 2, ST_WS_OP_CLOSE);
          closed_ = true;
          buf.clear();
          return;
        }
      case ST_WS_OP_PING:
        /* PONG 载荷回显 ping 载荷 */
        if (plen > 0) {
          Send((const char *)payload, (size_t)plen, ST_WS_OP_PONG);
        } else {
          unsigned char empty[2];
          StWsFrame::EncodeServer(ST_WS_OP_PONG, NULL, 0, 1, empty);
          st_write(fd_, empty, 2, 3000);
        }
        break;
      case ST_WS_OP_PONG:
        break; /* 保活确认，忽略 */
      default:
        if (on_message != NULL) {
          on_message(app_, this, payload, (size_t)plen, opcode);
        }
        break;
      }
      buf.erase(0, (size_t)h + (size_t)plen);
      if (closed_) {
        return;
      }
    }
  }
}

} // namespace stuws

#endif // _ST_UWS_IMPL_H_
