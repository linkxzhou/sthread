/*
 * Copyright (C) zhoulv2000@163.com
 *
 * muduo examples/echo 的 sthread 复刻：多线程 echo server。
 * 用法：./st_muduo_echo [ip] [port] [threads]
 * 主线程 accept，N 个 EventLoop 工作线程各自跑独立 sthread 调度实例，
 * 连接按 round-robin 投递给工作线程（EventLoopThreadPool 语义）。
 */

#include "muduo_net.h"

using namespace stmuduo;

static int g_conn_count = 0;
static pthread_mutex_t g_count_lock = PTHREAD_MUTEX_INITIALIZER;

static void OnMessage(TcpConnection *conn, Buffer *buf) {
  /* echo：可读区原样回写（muduo echo 的 retrieveAll + send 语义） */
  size_t n = buf->ReadableBytes();
  if (n == 0) {
    return;
  }
  conn->Send(buf->Peek(), n);
  buf->RetrieveAll();
}

struct WorkerArg {
  EventLoop *loop;
};

static void *worker_main(void *p) {
  WorkerArg *w = (WorkerArg *)p;
  w->loop->BindThread();
  if (!w->loop->Init()) {
    fprintf(stderr, "worker loop init failed\n");
    return NULL;
  }
  w->loop->Loop();
  return NULL;
}

int main(int argc, char *argv[]) {
  const char *ip = "0.0.0.0";
  int port = 7801;
  int nthreads = 2;
  int i;

  signal(SIGPIPE, SIG_IGN);
  LOG_LEVEL(LLOG_CRIT);

  if (argc >= 2) {
    ip = argv[1];
  }
  if (argc >= 3) {
    port = atoi(argv[2]);
  }
  if (argc >= 4) {
    nthreads = atoi(argv[3]);
  }
  if (port <= 0 || port > 65535 || nthreads < 0 || nthreads > 16) {
    fprintf(stderr, "usage: %s [ip] [port] [threads]\n", argv[0]);
    return 2;
  }

  /* worker 线程先起：各自 Init + Loop（独立调度实例） */
  std::vector<EventLoop *> loops;
  std::vector<pthread_t> tids;
  std::vector<WorkerArg> args(nthreads > 0 ? nthreads : 1);
  for (i = 0; i < nthreads; i++) {
    EventLoop *l = new EventLoop();
    args[i].loop = l;
    pthread_t tid;
    if (pthread_create(&tid, NULL, worker_main, &args[i]) != 0) {
      perror("pthread_create");
      return 1;
    }
    tids.push_back(tid);
    loops.push_back(l);
  }
  /* 等工作线程就绪（Init 完成）再进 accept，避免投递丢任务 */
  usleep(200 * 1000);

  /* 主线程也是 EventLoop（baseLoop） */
  EventLoop main_loop;
  main_loop.BindThread();
  if (!main_loop.Init()) {
    fprintf(stderr, "main loop init failed\n");
    return 1;
  }

  TcpServer server(&main_loop, ip, port);
  if (!server.Ok()) {
    fprintf(stderr, "server init failed\n");
    return 1;
  }
  server.SetMessageCb(OnMessage);
  if (!loops.empty()) {
    server.SetWorkerLoops(&loops);
  }

  printf("listening %s:%d threads=%d\n", ip, port, nthreads);
  fflush(stdout);
  server.Start();
  return 0;
}
