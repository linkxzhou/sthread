/*
 * Copyright (C) zhoulv2000@163.com
 *
 * muduo examples/daytime client 的 sthread 复刻：连接 daytime server，
 * 读取一行时间并输出；带 Connector 退避重连（server 重启后自动恢复）。
 * 用法：./st_muduo_daytime [ip] [port] [rounds]
 */

#include "muduo_net.h"

using namespace stmuduo;

static int g_recv_ok = 0;
static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;

static void OnMessage(TcpConnection *conn, Buffer *buf) {
  const char *line;
  size_t n = buf->FindLineEnd(&line);
  if (n == 0) {
    return;
  }
  if (n > 0 && line[n - 1] == '\r') {
    n--;
  }
  printf("daytime: %.*s\n", (int)n, line);
  fflush(stdout);
  buf->RetrieveAll();
  pthread_mutex_lock(&g_lock);
  g_recv_ok++;
  pthread_mutex_unlock(&g_lock);
  conn->Shutdown(); /* daytime 一次即断，验证重连 */
}

/* 定时器回调：收满 rounds 次输出汇总并退出事件循环 */
static void QuitCheck(void *p);

struct QuitArg {
  EventLoop *loop;
  int rounds;
};

static void QuitCheck(void *p) {
  QuitArg *qa = (QuitArg *)p;
  pthread_mutex_lock(&g_lock);
  int got = g_recv_ok;
  pthread_mutex_unlock(&g_lock);
  if (got >= qa->rounds) {
    printf("daytime rounds=%d done\n", got);
    fflush(stdout);
    qa->loop->ExitNow(0);
  }
}

int main(int argc, char *argv[]) {
  const char *ip = "127.0.0.1";
  int port = 7802;
  int rounds = 3;

  signal(SIGPIPE, SIG_IGN);
  LOG_LEVEL(LLOG_CRIT);

  if (argc >= 2) {
    ip = argv[1];
  }
  if (argc >= 3) {
    port = atoi(argv[2]);
  }
  if (argc >= 4) {
    rounds = atoi(argv[3]);
  }

  EventLoop loop;
  loop.BindThread();
  if (!loop.Init()) {
    fprintf(stderr, "loop init failed\n");
    return 1;
  }

  TcpClient client(&loop, ip, port);
  client.SetCallbacks(OnMessage, NULL);

  /* 定时器：每 700ms 检查收满 rounds 次则退出（验证 TimerQueue + 重连共存） */
  static QuitArg qa;
  qa.loop = &loop;
  qa.rounds = rounds;
  loop.Timers()->RunEvery(700, QuitCheck, &qa);

  client.Start();
  loop.Loop();
  return 0;
}
