/*
 * R1 闭环归档：本复现程序用于排查 st_uws 观察到的「连接间歇性失聪」。
 * 最终结论：间歇性失败为测试脚本吞帧假象（101+welcome 同段读取后丢弃）；
 * 但排查过程暴露并修复了一个真实竞态：kqueue/epoll 的旧 socket 迟到事件
 * （EV_EOF）在 fd 复用后会被 Dispatch 按 fd 误投给新连接的 item，
 * 可能清掉新连接的事件注册。修复为 fd 代际（seq）校验：
 *   stlib/st_kqueue.h / stlib/st_epoll.h  —— StFileEvent/StFiredEvent 加
 *   seq；AddEvent 冷注册推进；ClearFd/BumpFdSeq 推进；EV_SET/epoll data
 *   携带 seq。
 *   src/st_thread.cc Dispatch —— 事件 seq 与当前 fd 代际不一致即丢弃。
 *
 * 最小复现：双 TCP 连接 echo；只往 a 写，观察 b 是否也收到。
 * 用法：./repro-uws-stale-event 127.0.0.1 7907
 */

#include "app/st_c.h"
#include "src/st_server.h"
#include "stlib/st_log.h"
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

using namespace sthread;
using namespace stlib;

/* 每连接协程：读一行回一行 */
static void ConnEcho(void *p) {
  int fd = (int)(long)p;
  StEventItem *item = Instance<UtilPtrPool<StEventItem> >()->AllocPtr();
  item->SetOsfd(fd);
  item->DisableInput();
  item->DisableOutput();
  if (!GlobalEventSchedule()->Add(item)) {
    fprintf(stderr, "[conn %d] Add failed\n", fd);
    UtilPtrPoolFree(item);
    ::close(fd);
    return;
  }
  fprintf(stderr, "[conn %d] start\n", fd);
  char buf[256];
  for (;;) {
    ssize_t n = st_read(fd, buf, sizeof(buf), 15000);
    if (n == 0) {
      break;
    }
    if (n < 0) {
      if (errno == ETIME) {
        continue;
      }
      break;
    }
    fprintf(stderr, "[conn %d] recv %zd bytes: %.*s\n", fd, n, (int)n, buf);
    st_write(fd, buf, (size_t)n, 3000);
  }
  fprintf(stderr, "[conn %d] closed\n", fd);
  GlobalEventSchedule()->ClearItem(item);
  UtilPtrPoolFree(item);
  ::close(fd);
}

int main(int argc, char *argv[]) {
  const char *ip = "127.0.0.1";
  int port = 7907;
  if (argc >= 2) ip = argv[1];
  if (argc >= 3) port = atoi(argv[2]);

  signal(SIGPIPE, SIG_IGN);
  LOG_LEVEL(LLOG_CRIT);

  if (!st_init_frame()) {
    return 1;
  }
  st_set_hook_flag();

  int lfd = ::socket(AF_INET, SOCK_STREAM, 0);
  int yes = 1;
  ::setsockopt(lfd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
  int flags = ::fcntl(lfd, F_GETFL, 0);
  if (flags >= 0) ::fcntl(lfd, F_SETFL, flags | O_NONBLOCK);
  struct sockaddr_in addr;
  memset(&addr, 0, sizeof(addr));
  addr.sin_family = AF_INET;
  addr.sin_addr.s_addr = inet_addr(ip);
  addr.sin_port = htons((uint16_t)port);
  if (::bind(lfd, (struct sockaddr *)&addr, sizeof(addr)) < 0 ||
      ::listen(lfd, 16) < 0) {
    perror("bind/listen");
    return 1;
  }
  StEventItem *litem = Instance<UtilPtrPool<StEventItem> >()->AllocPtr();
  litem->SetOsfd(lfd);
  litem->EnableInput();
  litem->DisableOutput();
  GlobalEventSchedule()->Add(litem);
  fprintf(stderr, "mini_repro listening %s:%d\n", ip, port);

  for (;;) {
    int rc = st_wait(lfd, 1, 1000);
    if (rc < 0 && errno != ETIME) break;
    if (!(rc & ST_WAIT_FD)) continue;
    int cfd = ::accept(lfd, NULL, NULL);
    if (cfd < 0) continue;
    int cflags = ::fcntl(cfd, F_GETFL, 0);
    if (cflags >= 0) ::fcntl(cfd, F_SETFL, cflags | O_NONBLOCK);
    fprintf(stderr, "[accept] new fd %d\n", cfd);
    Instance<StSysSchedule>()->CreateThread(
        NewStClosure(ConnEcho, (void *)(long)cfd), true);
  }
  return 0;
}
