/*
 * Copyright (C) zhoulv2000@163.com
 *
 * 任务 1.1：多调度实例最小探针。两个 OS 线程各自 st_init_frame() +
 * 各自的 echo 端口，验证 Instance<T>() 线程局部、事件表、退出共存。
 * 任一断言失败输出 FAIL；全部通过输出 probe ok。
 */

#include "app/st_c.h"
#include "src/st_server.h"
#include "stlib/st_log.h"
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

using namespace sthread;
using namespace stlib;

static const int kProbePorts[2] = {17801, 17802};

/* 每个 worker 线程：独立 st_init_frame + echo server + 自测一次回显 */
struct ProbeWorker {
  int index;
  int listen_fd;
  int echo_ok;
  void *instance_ptr;
};

struct ClientArg {
  int port;
  int *echo_ok;
};

/* 自连自收协程：先 sleep 确保服务端进入 st_wait 后再连接 */
static void probe_client(void *p) {
  ClientArg *a = (ClientArg *)p;
  int fd;
  StEventItem *item;

  st_sleep(300);

  fd = ::socket(AF_INET, SOCK_STREAM, 0);
  if (fd < 0) {
    return;
  }
  struct sockaddr_in dst;
  memset(&dst, 0, sizeof(dst));
  dst.sin_family = AF_INET;
  dst.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  dst.sin_port = htons((uint16_t)a->port);
  if (st_connect(fd, (struct sockaddr *)&dst, sizeof(dst), 3000) < 0) {
    ::close(fd);
    return;
  }
  /* 连接 fd 也要进事件表才能 st_send/st_recv */
  item = Instance<UtilPtrPool<StEventItem> >()->AllocPtr();
  item->SetOsfd(fd);
  item->DisableInput();
  item->DisableOutput();
  if (!GlobalEventSchedule()->Add(item)) {
    goto EXIT;
  }
  {
    const char *msg = "ping\n";
    char buf[64];
    int n;
    if (st_send(fd, msg, 5, 0, 3000) != 5) {
      goto EXIT;
    }
    n = st_recv(fd, buf, sizeof(buf), 0, 3000);
    if (n == 5 && memcmp(buf, msg, 5) == 0) {
      *(a->echo_ok) = 1;
    }
  }
EXIT:
  if (GlobalEventSchedule()->GetEventItem(fd) == item) {
    GlobalEventSchedule()->ClearItem(item);
  }
  UtilPtrPoolFree(item);
  ::close(fd);
}

static void *probe_worker(void *arg) {
  ProbeWorker *w = (ProbeWorker *)arg;
  int port = kProbePorts[w->index];
  StSysSchedule *sched;
  ClientArg cargs;
  StEventItem *litem;
  int lfd;
  uint64_t deadline;

  /* Instance<T>() 必须是线程局部的：记录指针，main 里跨线程比较 */
  sched = Instance<StSysSchedule>();
  w->instance_ptr = sched;

  if (!st_init_frame()) {
    fprintf(stderr, "probe worker %d: st_init_frame failed\n", w->index);
    return NULL;
  }
  st_set_hook_flag();

  /* 手工建监听 fd 并注册事件表（不用 StServer，避免共享对象池语义干扰） */
  lfd = ::socket(AF_INET, SOCK_STREAM, 0);
  if (lfd < 0) {
    perror("socket");
    return NULL;
  }
  {
    int yes = 1;
    ::setsockopt(lfd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
  }
  struct sockaddr_in addr;
  memset(&addr, 0, sizeof(addr));
  addr.sin_family = AF_INET;
  addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  addr.sin_port = htons((uint16_t)port);
  if (::bind(lfd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
    perror("bind");
    return NULL;
  }
  if (::listen(lfd, 16) < 0) {
    perror("listen");
    return NULL;
  }
  {
    /* ::accept 用非阻塞 fd；事件就绪由 st_wait 判定 */
    int flags = ::fcntl(lfd, F_GETFL, 0);
    if (flags >= 0) {
      ::fcntl(lfd, F_SETFL, flags | O_NONBLOCK);
    }
  }

  litem = Instance<UtilPtrPool<StEventItem> >()->AllocPtr();
  litem->SetOsfd(lfd);
  litem->EnableInput();
  litem->DisableOutput();
  if (!GlobalEventSchedule()->Add(litem)) {
    fprintf(stderr, "probe worker %d: Add listen item failed\n", w->index);
    return NULL;
  }
  w->listen_fd = lfd;

  cargs.port = port;
  cargs.echo_ok = &w->echo_ok;
  sched->CreateThread(NewStClosure(probe_client, (void *)&cargs), true);

  /* st_wait 轮询：echo_ok 置位或超时即退出，不用无限 st_accept */
  deadline = Util::TimeMs() + 8000;
  for (;;) {
    int rc;
    int connfd;
    if (w->echo_ok) {
      break;
    }
    if (Util::TimeMs() > deadline) {
      break;
    }
    rc = st_wait(lfd, 1, 500);
    if (rc < 0 && errno != ETIME) {
      break;
    }
    if (!(rc & ST_WAIT_FD)) {
      continue;
    }
    connfd = ::accept(lfd, NULL, NULL);
    if (connfd < 0) {
      continue;
    }
    {
      StEventItem *citem = Instance<UtilPtrPool<StEventItem> >()->AllocPtr();
      char buf[128];
      int n;
      citem->SetOsfd(connfd);
      citem->DisableInput();
      citem->DisableOutput();
      GlobalEventSchedule()->Add(citem);
      n = st_recv(connfd, buf, sizeof(buf), 0, 5000);
      if (n > 0) {
        st_send(connfd, buf, (size_t)n, 0, 3000);
      }
      GlobalEventSchedule()->ClearItem(citem);
      UtilPtrPoolFree(citem);
    }
    ::close(connfd);
  }
  return NULL;
}

int main(void) {
  ProbeWorker workers[2];
  pthread_t tids[2];
  int i;
  int fail = 0;

  signal(SIGPIPE, SIG_IGN);
  LOG_LEVEL(LLOG_CRIT);

  for (i = 0; i < 2; i++) {
    memset(&workers[i], 0, sizeof(workers[i]));
    workers[i].index = i;
    workers[i].listen_fd = -1;
    workers[i].instance_ptr = NULL;
  }

  for (i = 0; i < 2; i++) {
    if (pthread_create(&tids[i], NULL, probe_worker, &workers[i]) != 0) {
      perror("pthread_create");
      return 1;
    }
  }
  for (i = 0; i < 2; i++) {
    pthread_join(tids[i], NULL);
  }

  /* 主线程自己的实例与 worker 的也必须独立 */
  if (!st_init_frame()) {
    fprintf(stderr, "FAIL main st_init_frame\n");
    fail = 1;
  }
  if (Instance<StSysSchedule>() == NULL) {
    fprintf(stderr, "FAIL main instance\n");
    fail = 1;
  }
  for (i = 0; i < 2; i++) {
    if (workers[i].instance_ptr == NULL) {
      fprintf(stderr, "FAIL worker %d no instance\n", i);
      fail = 1;
    }
    if (!workers[i].echo_ok) {
      fprintf(stderr, "FAIL worker %d echo\n", i);
      fail = 1;
    }
  }
  /* 线程局部性：两个 worker 的实例指针必须不同 */
  if (workers[0].instance_ptr != NULL &&
      workers[0].instance_ptr == workers[1].instance_ptr) {
    fprintf(stderr, "FAIL instance not thread-local\n");
    fail = 1;
  }
  if (fail) {
    printf("probe FAIL\n");
    return 1;
  }
  printf("probe ok\n");
  return 0;
}
