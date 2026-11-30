#include "app/st_c.h"
#include "src/st_connection.h"
#include "src/st_poll.h"
#include "src/st_server.h"
#include "src/st_sys.h"
#include "src/st_thread.h"
#include "stlib/st_closure.h"
#include "stlib/st_netaddr.h"
#include "tests/st_test_compat.h"
#include <fcntl.h>
#include <signal.h>
#include <stdlib.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <unistd.h>

ST_NAMESPACE_USING

static volatile int g_child_ran = 0;
static void cov_worker() { g_child_ran = 1; }

TEST(StStatus, SleepAndCreateThread) {
  ASSERT_TRUE(st_init_frame());
  st_set_hook_flag();
  st_sleep(1);
  g_child_ran = 0;
  StThread *t =
      GlobalThreadSchedule()->CreateThread(NewStClosure(cov_worker), true);
  ASSERT_TRUE(t != NULL);
  StThread *t2 =
      GlobalThreadSchedule()->CreateThread(NewStClosure(cov_worker), false);
  ASSERT_TRUE(t2 != NULL);
}

class ConnNullBufferProbe : public StClientConnection<StEventItem> {
public:
  int SendWithoutBuffer() {
    stlib::StBuffer *saved = m_sendbuf_;
    m_sendbuf_ = NULL;
    int result = SendData();
    m_sendbuf_ = saved;
    return result;
  }
  int RecvWithoutBuffer() {
    stlib::StBuffer *saved = m_recvbuf_;
    m_recvbuf_ = NULL;
    int result = RecvData();
    m_recvbuf_ = saved;
    return result;
  }
};

TEST(StStatus, ConnNullBuffers) {
  ASSERT_TRUE(st_init_frame());
  ConnNullBufferProbe conn;
  conn.StConnection::Reset();
  ASSERT_TRUE(conn.GetSendBuffer() != NULL);
  ASSERT_TRUE(conn.GetRecvBuffer() != NULL);
  ASSERT_TRUE(conn.SendWithoutBuffer() == -1);
  ASSERT_TRUE(conn.RecvWithoutBuffer() == -1);
  ASSERT_TRUE(conn.RecvData() == -2);
}

TEST(StStatus, ThreadScheduleNullAndParent) {
  ASSERT_TRUE(st_init_frame());
  StThreadSchedule *ss = GlobalThreadSchedule();
  ASSERT_TRUE(ss->InsertRunable(NULL) < 0);
  ASSERT_TRUE(ss->RemoveRunable(NULL) < 0);
  ASSERT_TRUE(ss->InsertIOWait(NULL) < 0);
  ASSERT_TRUE(ss->IOWaitToRunable(NULL) < 0);
  ASSERT_TRUE(ss->InsertSleep(NULL) < 0);
  ASSERT_TRUE(ss->RemoveSleep(NULL) < 0);
  ASSERT_TRUE(ss->Pend(NULL) < 0);
  ASSERT_TRUE(ss->Unpend(NULL) < 0);
  ASSERT_TRUE(ss->Sleep(NULL) < 0);
  /* Yield(NULL) would SwitchThread with null — not a supported contract. */

  StThread *parent = ss->AllocThread();
  StThread *child = ss->AllocThread();
  ASSERT_TRUE(parent != NULL && child != NULL);
  parent->AddSubStThread(child);
  ASSERT_TRUE(!parent->HasNoSubStThread());
  ASSERT_TRUE(child->GetParent() == parent);
  ss->Pend(parent);
  ss->WakeupParent(child);
  ASSERT_TRUE(parent->HasNoSubStThread());
  /* RemoveSleep on non-sleeping thread hits heap-delete error path. */
  StThread *t = ss->AllocThread();
  ASSERT_TRUE(ss->RemoveSleep(t) < 0);
  UtilPtrPoolFree(t);
  UtilPtrPoolFree(child);
  UtilPtrPoolFree(parent);
}

TEST(StStatus, EventAddDeleteEdges) {
  ASSERT_TRUE(st_init_frame());
  StEventSchedule *es = GlobalEventSchedule();
  ASSERT_TRUE(!es->Add((StEventItem *)NULL));
  ASSERT_TRUE(!es->Delete((StEventItem *)NULL));

  StEventItem *item = Instance<UtilPtrPool<StEventItem> >()->AllocPtr();
  item->SetOsfd(-1);
  item->EnableInput();
  ASSERT_TRUE(!es->Add(item));

  int fds[2];
  ASSERT_TRUE(pipe(fds) == 0);
  item->SetOsfd(fds[0]);
  item->EnableInput();
  ASSERT_TRUE(es->Add(item));

  /* empty-slot delete on another item same fd events */
  StEventItem *ghost = Instance<UtilPtrPool<StEventItem> >()->AllocPtr();
  ghost->SetOsfd(fds[1]);
  ghost->EnableInput();
  ASSERT_TRUE(es->Delete(ghost)); /* empty slot -> true */

  /* replace conflict: new item same fd */
  StEventItem *item2 = Instance<UtilPtrPool<StEventItem> >()->AllocPtr();
  item2->SetOsfd(fds[0]);
  item2->EnableInput();
  item2->EnableOutput();
  ASSERT_TRUE(es->Add(item2));

  /* mismatch delete */
  ASSERT_TRUE(!es->Delete(item));

  es->ClearItem(item2);
  UtilPtrPoolFree(item2);
  UtilPtrPoolFree(item);
  UtilPtrPoolFree(ghost);
  close(fds[0]);
  close(fds[1]);
}

TEST(StStatus, ScheduleFdsetFailureRollback) {
  ASSERT_TRUE(st_init_frame());
  StThreadItem *thread = GlobalThreadSchedule()->AllocThread();
  ASSERT_TRUE(thread != NULL);
  StEventItemQueue fdset;
  CPP_TAILQ_INIT(&fdset);
  StEventItem invalid;
  invalid.SetOsfd(-1);
  invalid.EnableInput();
  CPP_TAILQ_INSERT_TAIL(&fdset, &invalid, m_next_);
  ASSERT_TRUE(!GlobalEventSchedule()->Schedule(thread, &fdset, NULL,
                                               stlib::Util::TimeMs() + 10));
  ASSERT_TRUE(CPP_TAILQ_SIZE(&fdset) == 1);
  ASSERT_TRUE(CPP_TAILQ_FIRST(&fdset) == &invalid);
  ASSERT_TRUE(CPP_TAILQ_EMPTY(&thread->GetFdSet()));
  CPP_TAILQ_REMOVE(&fdset, &invalid, m_next_);
  UtilPtrPoolFree((StThread *)thread);
}

TEST(StStatus, PollCallbacksAndThreadItemApis) {
  StEventItem item;
  item.SetOsfd(7);
  ASSERT_TRUE(item.EvInput() == 0);
  ASSERT_TRUE(item.EvOutput() == 0);
  ASSERT_TRUE(item.EvHangup() == 0);

  StThreadItem *t = GlobalThreadSchedule()->AllocThread();
  ASSERT_TRUE(t != NULL);
  t->SetName("cov");
  ASSERT_TRUE(t->GetName() != NULL);
  void *priv = malloc(8);
  t->SetPrivate(priv);
  ASSERT_TRUE(t->GetPrivate() == priv);
  t->SetWakeupTime(123);
  ASSERT_TRUE(t->GetWakeupTime() == 123);
  t->Reset();
  ASSERT_TRUE(t->GetPrivate() == NULL);
  free(priv);
  UtilPtrPoolFree(t);
}

TEST(StStatus, WriteEagainAndReadTimeout) {
  ASSERT_TRUE(st_init_frame());
  st_set_hook_flag();

  int sv[2];
  ASSERT_TRUE(socketpair(AF_UNIX, SOCK_STREAM, 0, sv) == 0);
  int snd = 2 * 1024;
  setsockopt(sv[0], SOL_SOCKET, SO_SNDBUF, &snd, sizeof(snd));
  setsockopt(sv[1], SOL_SOCKET, SO_RCVBUF, &snd, sizeof(snd));
  int fl = fcntl(sv[0], F_GETFL, 0);
  fcntl(sv[0], F_SETFL, fl | O_NONBLOCK);
  fl = fcntl(sv[1], F_GETFL, 0);
  fcntl(sv[1], F_SETFL, fl | O_NONBLOCK);

  StEventItem *item = Instance<UtilPtrPool<StEventItem> >()->AllocPtr();
  item->SetOsfd(sv[0]);
  item->EnableOutput();
  item->SetOwnerThread(GlobalThreadSchedule()->GetActiveThread());
  GlobalEventSchedule()->Add(item);

  /* Fill send buffer until EAGAIN so st_write schedules. */
  char junk[4096];
  memset(junk, 'x', sizeof(junk));
  for (int i = 0; i < 64; i++) {
    ssize_t n = st_write(sv[0], junk, sizeof(junk), 30);
    if (n < 0) {
      break;
    }
  }
  /* Peer still unread: short read timeout. */
  StEventItem *ritem = Instance<UtilPtrPool<StEventItem> >()->AllocPtr();
  ritem->SetOsfd(sv[1]);
  ritem->EnableInput();
  ritem->SetOwnerThread(GlobalThreadSchedule()->GetActiveThread());
  GlobalEventSchedule()->Add(ritem);
  char rbuf[16];
  errno = 0;
  /* May ETIME if buffer drained, or return bytes if write side filled peer. */
  (void)st_read(sv[1], rbuf, sizeof(rbuf), 5);

  GlobalEventSchedule()->ClearItem(item);
  GlobalEventSchedule()->ClearItem(ritem);
  UtilPtrPoolFree(item);
  UtilPtrPoolFree(ritem);
  close(sv[0]);
  close(sv[1]);
}

TEST(StStatus, ConnectTimeoutPath) {
  ASSERT_TRUE(st_init_frame());
  st_set_hook_flag();

  int fd = socket(AF_INET, SOCK_STREAM, 0);
  ASSERT_TRUE(fd >= 0);
  int fl = fcntl(fd, F_GETFL, 0);
  fcntl(fd, F_SETFL, fl | O_NONBLOCK);

  StEventItem *item = Instance<UtilPtrPool<StEventItem> >()->AllocPtr();
  item->SetOsfd(fd);
  item->EnableOutput();
  item->SetOwnerThread(GlobalThreadSchedule()->GetActiveThread());
  GlobalEventSchedule()->Add(item);

  struct sockaddr_in dst;
  memset(&dst, 0, sizeof(dst));
  dst.sin_family = AF_INET;
  dst.sin_port = htons(81);
  /* TEST-NET-1 — typically blackholed / slow to fail */
  dst.sin_addr.s_addr = htonl(0xCB007101); /* 203.0.113.1 */
  errno = 0;
  /* Exercise connect wait/timeout/error branches; outcome is network-dependent.
   */
  (void)st_connect(fd, (struct sockaddr *)&dst, sizeof(dst), 8);

  GlobalEventSchedule()->ClearItem(item);
  UtilPtrPoolFree(item);
  close(fd);
}

TEST(StStatus, PeerCloseReadZero) {
  ASSERT_TRUE(st_init_frame());
  st_set_hook_flag();

  int sv[2];
  ASSERT_TRUE(socketpair(AF_UNIX, SOCK_STREAM, 0, sv) == 0);
  close(sv[1]); /* peer closed */

  StEventItem *item = Instance<UtilPtrPool<StEventItem> >()->AllocPtr();
  item->SetOsfd(sv[0]);
  item->EnableInput();
  GlobalEventSchedule()->Add(item);

  char buf[8];
  ssize_t n = st_read(sv[0], buf, sizeof(buf), 200);
  /* EOF -> 0 from st_read / recv path */
  ASSERT_TRUE(n == 0 || n < 0);

  GlobalEventSchedule()->ClearItem(item);
  UtilPtrPoolFree(item);
  close(sv[0]);
}

class UdpSrvConn : public StServerConnection<UdpSrvConn> {
public:
  virtual int32_t DoInput(void *buf, int32_t len) {
    (void)buf;
    return len > 0 ? len : -1;
  }
  virtual int32_t DoOutput(void *buf, int32_t &len) {
    memcpy(buf, "UO", 2);
    len = 2;
    return 0;
  }
  virtual int32_t DoProcess() { return 0; }
  virtual int32_t DoError(int32_t err) {
    (void)err;
    return 0;
  }
};

TEST(StStatus, UdpServerCreateListen) {
  ASSERT_TRUE(st_init_frame());
  StServer<UdpSrvConn, eUDP_CONN> *server =
      new StServer<UdpSrvConn, eUDP_CONN>();
  server->SetHookFlag();
  StNetAddr addr;
  addr.SetAddr("127.0.0.1", 19401);
  int fd = server->CreateSocket(addr);
  ASSERT_TRUE(fd >= 0);
  /* UDP sockets do not listen(2); CreateSocket already covers SOCK_DGRAM path.
   */
  (void)server->Listen();
  delete server;
}

TEST(StStatus, SysNullActiveThread) {
  ASSERT_TRUE(st_init_frame());
  st_set_hook_flag();
  StThreadSchedule *ss = GlobalThreadSchedule();
  StThreadItem *saved = ss->GetActiveThread();
  ss->SetActiveThread(NULL);
  char buf[8];
  struct sockaddr_in dst;
  memset(&dst, 0, sizeof(dst));
  dst.sin_family = AF_INET;
  dst.sin_port = htons(9);
  dst.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  errno = 0;
  ASSERT_TRUE(
      st_sendto(0, buf, 1, 0, (struct sockaddr *)&dst, sizeof(dst), 10) < 0);
  ASSERT_TRUE(errno == EINVAL);
  errno = 0;
  ASSERT_TRUE(st_recvfrom(0, buf, 1, 0, NULL, NULL, 10) < 0);
  ASSERT_TRUE(errno == EINVAL);
  errno = 0;
  ASSERT_TRUE(st_connect(0, (struct sockaddr *)&dst, sizeof(dst), 10) < 0);
  ASSERT_TRUE(errno == EINVAL);
  errno = 0;
  ASSERT_TRUE(st_read(0, buf, 1, 10) < 0);
  ASSERT_TRUE(errno == EINVAL);
  errno = 0;
  ASSERT_TRUE(st_write(0, buf, 1, 10) < 0);
  ASSERT_TRUE(errno == EINVAL);
  errno = 0;
  ASSERT_TRUE(st_send(0, buf, 1, 0, 10) < 0);
  ASSERT_TRUE(errno == EINVAL);
  errno = 0;
  ASSERT_TRUE(st_recv(0, buf, 1, 0, 10) < 0);
  ASSERT_TRUE(errno == EINVAL);
  ss->SetActiveThread(saved);
}

TEST(StStatus, UdpRecvfromTimeout) {
  ASSERT_TRUE(st_init_frame());
  st_set_hook_flag();
  int fd = socket(AF_INET, SOCK_DGRAM, 0);
  ASSERT_TRUE(fd >= 0);
  int fl = fcntl(fd, F_GETFL, 0);
  fcntl(fd, F_SETFL, fl | O_NONBLOCK);
  struct sockaddr_in addr;
  memset(&addr, 0, sizeof(addr));
  addr.sin_family = AF_INET;
  addr.sin_port = htons(0);
  addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  ASSERT_TRUE(bind(fd, (struct sockaddr *)&addr, sizeof(addr)) == 0);

  StEventItem *item = Instance<UtilPtrPool<StEventItem> >()->AllocPtr();
  item->SetOsfd(fd);
  item->EnableInput();
  item->SetOwnerThread(GlobalThreadSchedule()->GetActiveThread());
  GlobalEventSchedule()->Add(item);

  char rbuf[32];
  struct sockaddr_in from;
  socklen_t flen = sizeof(from);
  errno = 0;
  int n = st_recvfrom(fd, rbuf, sizeof(rbuf), 0, (struct sockaddr *)&from,
                      &flen, 40);
  ASSERT_TRUE(n == -1 && errno == ETIME);

  GlobalEventSchedule()->ClearItem(item);
  UtilPtrPoolFree(item);
  close(fd);
}

TEST(StStatus, ConnectBlackholeTimeout) {
  /* 前置探测：TEST-NET 黑洞地址在 VPN/透明代理环境会被网关代答，
   * 连接真的建立（getpeername 成功），黑洞不再黑洞。探测到该情况
   * 就跳过本用例，避免环境误报。 */
  {
    int pfd = socket(AF_INET, SOCK_STREAM, 0);
    ASSERT_TRUE(pfd >= 0);
    int pfl = fcntl(pfd, F_GETFL, 0);
    fcntl(pfd, F_SETFL, pfl | O_NONBLOCK);
    struct sockaddr_in pd;
    memset(&pd, 0, sizeof(pd));
    pd.sin_family = AF_INET;
    pd.sin_port = htons(81);
    pd.sin_addr.s_addr = htonl(0xC0000201);
    errno = 0;
    (void)connect(pfd, (struct sockaddr *)&pd, sizeof(pd));
    fd_set w;
    struct timeval tv;
    FD_ZERO(&w);
    FD_SET(pfd, &w);
    tv.tv_sec = 1;
    tv.tv_usec = 0;
    if (select(pfd + 1, NULL, &w, NULL, &tv) > 0 && FD_ISSET(pfd, &w)) {
      struct sockaddr_storage peer;
      socklen_t plen = sizeof(peer);
      if (getpeername(pfd, (struct sockaddr *)&peer, &plen) == 0) {
        close(pfd);
        printf("skip: 192.0.2.1 answered (VPN/proxy env), not a blackhole\n");
        return;
      }
    }
    close(pfd);
  }
  ASSERT_TRUE(st_init_frame());
  st_set_hook_flag();
  int fd = socket(AF_INET, SOCK_STREAM, 0);
  ASSERT_TRUE(fd >= 0);
  int fl = fcntl(fd, F_GETFL, 0);
  fcntl(fd, F_SETFL, fl | O_NONBLOCK);
  StEventItem *item = Instance<UtilPtrPool<StEventItem> >()->AllocPtr();
  item->SetOsfd(fd);
  item->EnableOutput();
  item->SetOwnerThread(GlobalThreadSchedule()->GetActiveThread());
  GlobalEventSchedule()->Add(item);
  struct sockaddr_in dst;
  memset(&dst, 0, sizeof(dst));
  dst.sin_family = AF_INET;
  dst.sin_port = htons(81);
  dst.sin_addr.s_addr = htonl(0xC0000201); /* 192.0.2.1 TEST-NET */
  errno = 0;
  int rc = st_connect(fd, (struct sockaddr *)&dst, sizeof(dst), 40);
  int err = errno;
  GlobalEventSchedule()->ClearItem(item);
  UtilPtrPoolFree(item);
  close(fd);
  ASSERT_TRUE(rc == -1);
  ASSERT_TRUE(err == ETIME);

  /* 另开一个 fd。复用仍在 EINPROGRESS 的套接字会得到 EALREADY，不是超时。
   * StConnection::Connect 把 ETIME 报成 -1，其它失败报成 -2。 */
  int fd2 = socket(AF_INET, SOCK_STREAM, 0);
  ASSERT_TRUE(fd2 >= 0);
  fl = fcntl(fd2, F_GETFL, 0);
  fcntl(fd2, F_SETFL, fl | O_NONBLOCK);
  StEventItem *item2 = Instance<UtilPtrPool<StEventItem> >()->AllocPtr();
  ASSERT_TRUE(item2 != NULL);
  item2->SetOsfd(fd2);
  item2->EnableOutput();
  item2->SetOwnerThread(GlobalThreadSchedule()->GetActiveThread());
  ASSERT_TRUE(GlobalEventSchedule()->Add(item2));
  StClientConnection<StEventItem> conn;
  StNetAddr addr;
  conn.SetOsfd(fd2);
  conn.SetTimeout(40);
  addr.SetAddr("192.0.2.1", 81);
  errno = 0;
  int32_t cr = conn.Connect(addr);
  int cerr = errno;
  GlobalEventSchedule()->ClearItem(item2);
  UtilPtrPoolFree(item2);
  conn.SetOsfd(-1);
  close(fd2);
  ASSERT_TRUE(cr == -1);
  ASSERT_TRUE(cerr == ETIME);
}

TEST(StStatus, FreeStackReleasesVaddr) {
  /* B1: new/delete 多轮（烟雾，配合 RSS 基线人工对比） */
  for (int i = 0; i < 32; i++) {
    StThread *th = new StThread();
    ASSERT_TRUE(th != NULL);
    ASSERT_TRUE(th->GetStack() != NULL);
    delete th;
  }
}

TEST(StStatus, PrivateNotFreedOnReset) {
  /* B2: 栈上 private 经 Reset 不得 free */
  ASSERT_TRUE(st_init_frame());
  StThread *th = GlobalThreadSchedule()->AllocThread();
  ASSERT_TRUE(th != NULL);
  int stack_probe = 42;
  th->SetPrivate(&stack_probe);
  th->Reset();
  ASSERT_TRUE(th->GetPrivate() == NULL);
  ASSERT_TRUE(stack_probe == 42);
  UtilPtrPoolFree(th);
}

TEST(StStatus, ThreadIdPositiveWithStack) {
  /* B19 相关：有栈时 id 非 0 */
  ASSERT_TRUE(st_init_frame());
  StThread *th = GlobalThreadSchedule()->AllocThread();
  ASSERT_TRUE(th != NULL);
  ASSERT_TRUE(th->GetStThreadid() != 0);
  UtilPtrPoolFree(th);
}

int main(int argc, char *argv[]) {
  (void)argc;
  (void)argv;
  signal(SIGPIPE, SIG_IGN);
  return RUN_ALL_TESTS();
}
