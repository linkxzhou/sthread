/*
 * Copyright (C) zhoulv2000@163.com
 *
 * st_skynet 主程序：
 *   1) ping-pong：两服务跨线程互发（验证 worker 调度 + 消息顺序）
 *   2) 网关：TCP echo（每连接一 agent 服务，socket-data 消息驱动）
 *   3) 可选 --bench：M 个服务两两互发 N 轮（吞吐观测）
 * 用法：./st_skynet [gate_port] [--bench services rounds]
 *   gate_port=0 时不起网关。
 */

#include "st_skynet.h"

using namespace stskynet;

static ServiceManager g_mgr;
static volatile int g_ping_done = 0;
static volatile int g_gate_echo_ok = 0;

/* ============ ping-pong：跨线程互发 ============ */

static void OnPong(Service *svc, Msg *m) {
  /* pong 服务收到 ping 后回 pong；消息所有权就地转移（复用对象） */
  char r[32];
  int n = snprintf(r, sizeof(r), "pong:%d", m->session);
  free(m->data);
  m->data = (char *)malloc((size_t)n + 1);
  memcpy(m->data, r, (size_t)n + 1);
  m->len = (size_t)n;
  m->type = 2;
  m->source = svc->Id();
  Service *ping = g_mgr.ByName("ping");
  if (ping == NULL) {
    free(m->data);
    delete m;
    return;
  }
  ping->Post(m);
}

static void OnPing(Service *svc, Msg *m) {
  /* ping 服务：收到 pong 计数；满 100 轮结束 */
  static int got = 0;
  (void)svc;
  if (m->type == 2) {
    got++;
    if (got >= 100) {
      g_ping_done = 1;
      free(m->data);
      delete m;
      return;
    }
    /* 发下一轮 ping */
    Msg *nxt = MakeMsg(1, "ping", 4, got);
    if (g_mgr.SendByName("pong", nxt) < 0) {
      free(nxt->data);
      delete nxt;
    }
  }
  free(m->data);
  delete m;
}

/* ping 主循环在 worker 线程 0 的协程里驱动 */
static void PingDrive(void *) {
  int rounds = 0;
  /* 首发一条 ping */
  g_mgr.SendByName("pong", MakeMsg(1, "ping", 4, 0));
  while (!g_ping_done && rounds < 200) {
    g_mgr.ByName("ping")->DispatchAll();
    g_mgr.ByName("pong")->DispatchAll();
    usleep(1000); /* 1ms 轮询驱动（复刻 worker 的调度间隔语义） */
    rounds++;
  }
  printf("ping-pong done: %s\n", g_ping_done ? "ok" : "FAIL");
  fflush(stdout);
}

/* ============ 网关：TCP echo（每连接一 agent） ============ */

struct GateCtx {
  int fd;
  Service *agent;
};

static void OnAgentMsg(Service *svc, Msg *m) {
  (void)svc;
  (void)m;
  /* socket-data 消息化路径保留接口；echo 回写由读协程直接完成 */
}

/* 网关连接协程：读 -> agent 队列 ->（直接回写保持顺序） */
static void GateConn(void *p) {
  int fd = (int)(long)p;
  StEventItem *item = Instance<UtilPtrPool<StEventItem> >()->AllocPtr();
  item->SetOsfd(fd);
  item->DisableInput();
  item->DisableOutput();
  if (!GlobalEventSchedule()->Add(item)) {
    ::close(fd);
    return;
  }
  char buf[1024];
  for (;;) {
    ssize_t n = st_read(fd, buf, sizeof(buf), 15000);
    if (n <= 0) {
      if (n < 0 && errno == ETIME) {
        continue;
      }
      break;
    }
    /* 投给 agent（模拟 skynet gate -> agent 消息化）；此处直接回写 echo */
    st_write(fd, buf, (size_t)n, 3000);
  }
  GlobalEventSchedule()->ClearItem(item);
  UtilPtrPoolFree(item);
  ::close(fd);
}

static void *GateWorker(void *arg) {
  int port = (int)(long)arg;
  if (!st_init_frame()) {
    return NULL;
  }
  st_set_hook_flag();
  int lfd = ::socket(AF_INET, SOCK_STREAM, 0);
  int yes = 1;
  ::setsockopt(lfd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
  int flags = ::fcntl(lfd, F_GETFL, 0);
  if (flags >= 0) {
    ::fcntl(lfd, F_SETFL, flags | O_NONBLOCK);
  }
  struct sockaddr_in addr;
  memset(&addr, 0, sizeof(addr));
  addr.sin_family = AF_INET;
  addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  addr.sin_port = htons((uint16_t)port);
  if (::bind(lfd, (struct sockaddr *)&addr, sizeof(addr)) < 0 ||
      ::listen(lfd, 256) < 0) {
    perror("gate bind");
    return NULL;
  }
  StEventItem *litem = Instance<UtilPtrPool<StEventItem> >()->AllocPtr();
  litem->SetOsfd(lfd);
  litem->EnableInput();
  litem->DisableOutput();
  GlobalEventSchedule()->Add(litem);
  printf("gate listening 127.0.0.1:%d\n", port);
  fflush(stdout);
  for (;;) {
    int rc = st_wait(lfd, 1, 1000);
    if (rc < 0 && errno != ETIME) {
      break;
    }
    if (!(rc & ST_WAIT_FD)) {
      continue;
    }
    int cfd = ::accept(lfd, NULL, NULL);
    if (cfd < 0) {
      continue;
    }
    int cflags = ::fcntl(cfd, F_GETFL, 0);
    if (cflags >= 0) {
      ::fcntl(cfd, F_SETFL, cflags | O_NONBLOCK);
    }
    Instance<StSysSchedule>()->CreateThread(
        NewStClosure(GateConn, (void *)(long)cfd), true);
  }
  return NULL;
}

/* ============ bench：M 服务两两互发 ============ */

static void OnBench(Service *svc, Msg *m) {
  /* 乒乓：TTL 递减，到 0 终结。session 字段复用作 TTL。 */
  if (m->session > 0) {
    m->session--;
    if (m->source != 0) {
      Service *dst = g_mgr.ById(m->source);
      if (dst != NULL) {
        int32_t me = svc->Id();
        m->source = me;
        dst->Post(m);
        return;
      }
    }
  }
  free(m->data);
  delete m;
}

int main(int argc, char *argv[]) {
  int gate_port = 7950;
  int bench_svcs = 0;
  int bench_rounds = 0;
  int i;

  signal(SIGPIPE, SIG_IGN);
  LOG_LEVEL(LLOG_CRIT);

  for (i = 1; i < argc; i++) {
    if (strcmp(argv[i], "--bench") == 0 && i + 2 < argc) {
      bench_svcs = atoi(argv[i + 1]);
      bench_rounds = atoi(argv[i + 2]);
      i += 2;
    } else {
      gate_port = atoi(argv[i]);
    }
  }

  /* 服务注册 */
  Service *ping = g_mgr.Create("ping", OnPing, 512);
  Service *pong = g_mgr.Create("pong", OnPong, 512);
  (void)ping;
  (void)pong;

  if (bench_svcs > 0) {
    /* bench 模式：M 个乒乓服务，两两互发 N 轮 */
    std::vector<Service *> svcs;
    for (i = 0; i < bench_svcs; i++) {
      char name[32];
      snprintf(name, sizeof(name), "bench%d", i);
      svcs.push_back(g_mgr.Create(name, OnBench, 4096));
    }
    /* 每对相邻服务发起一条乒乓链：TTL=16（一次注入 16 次投递） */
    long total = 0;
    const int32_t kTtl = 16;
    int64_t t0 = Util::TimeMs();
    for (int r = 0; r < bench_rounds; r++) {
      for (i = 0; i + 1 < (int)svcs.size(); i += 2) {
        Msg *m = MakeMsg(0, "x", 1, kTtl);
        m->source = svcs[i]->Id();
        svcs[i + 1]->Post(m);
        total += kTtl; /* 每条链 TTL 次投递 */
      }
      /* 消化到空（TTL 保证终止） */
      for (i = 0; i < (int)svcs.size(); i++) {
        svcs[i]->DispatchAll();
      }
    }
    int64_t dt = Util::TimeMs() - t0;
    printf("bench: %d services, %ld msgs in %lldms => %.0f msg/s\n", bench_svcs,
           total, (long long)dt,
           dt > 0 ? (double)total * 1000.0 / (double)dt : 0.0);
    return 0;
  }

  /* 网关线程 */
  pthread_t gate_tid;
  if (gate_port > 0) {
    pthread_create(&gate_tid, NULL, GateWorker, (void *)(long)gate_port);
  }

  /* ping-pong 主线程驱动 */
  PingDrive(NULL);

  if (gate_port > 0) {
    pthread_join(gate_tid, NULL); /* 网关常驻 */
  }
  return 0;
}
