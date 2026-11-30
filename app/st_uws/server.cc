/*
 * Copyright (C) zhoulv2000@163.com
 *
 * uWebSockets hello-world 的 sthread 复刻：
 *   GET /hello       -> "Hello world!"
 *   GET /api/*       -> 前缀路由回显路径
 *   POST /echo       -> 回显 body
 *   ws  /ws          -> echo
 *   ws  /broadcast   -> 任一连接的消息广播给全部
 *   GET /stats       -> 当前 ws 连接数（压测观测用）
 * 用法：./st_uws_server [ip] [port]
 */

#include "st_uws.h"

using namespace stuws;

static App g_app;

static void OnHello(HttpResponse *resp, StHttpUtil::Request *) {
  resp->End(200, "Hello world!", 12);
}

static void OnApiPrefix(HttpResponse *resp, StHttpUtil::Request *req) {
  char body[128];
  int n = snprintf(body, sizeof(body), "api path: %.*s", (int)req->path_len,
                   req->path);
  resp->End(200, body, (size_t)n);
}

static void OnEchoPost(HttpResponse *resp, StHttpUtil::Request *req) {
  resp->End(200, req->body ? req->body : "", req->body_len);
}

static void OnStats(HttpResponse *resp, StHttpUtil::Request *) {
  char body[64];
  int n = snprintf(body, sizeof(body), "ws_connections=%zu", g_app.WsCount());
  resp->End(200, body, (size_t)n);
}

static void OnWsOpen(App *app, WebSocket *ws) { ws->SendText("welcome"); }

static void OnWsEcho(App *, WebSocket *ws, const unsigned char *data, size_t n,
                     int opcode) {
  ws->Send((const char *)data, n,
           opcode == ST_WS_OP_TEXT ? ST_WS_OP_TEXT : ST_WS_OP_BIN);
}

static void OnWsBroadcast(App *app, WebSocket *ws, const unsigned char *data,
                          size_t n, int) {
  app->Broadcast((const char *)data, n);
}

int main(int argc, char *argv[]) {
  const char *ip = "0.0.0.0";
  int port = 7901;

  signal(SIGPIPE, SIG_IGN);
  LOG_LEVEL(LLOG_CRIT);

  if (argc >= 2) {
    ip = argv[1];
  }
  if (argc >= 3) {
    port = atoi(argv[2]);
  }

  g_app.Get("/hello", OnHello);
  g_app.Get("/api/*", OnApiPrefix);
  g_app.Post("/echo", OnEchoPost);
  g_app.Get("/stats", OnStats);
  g_app.Ws("/ws", OnWsOpen, OnWsEcho);
  g_app.Ws("/broadcast", OnWsOpen, OnWsBroadcast);

  if (!st_init_frame()) {
    fprintf(stderr, "st_init_frame failed\n");
    return 1;
  }
  st_set_hook_flag();

  HttpServer server(&g_app, ip, port);
  if (!server.Ok()) {
    return 1;
  }
  printf("uws listening %s:%d\n", ip, port);
  fflush(stdout);
  server.Run();
  return 0;
}
