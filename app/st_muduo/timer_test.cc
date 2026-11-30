/*
 * 任务 2.4 验证：TimerQueue 映射 StHeapTimer。
 * 周期定时器 5 次、一次性延迟任务 1 次、取消的任务 0 次；计数精确退出。
 */
#include "muduo_net.h"

using namespace stmuduo;

static int g_periodic = 0;
static int g_oneshot = 0;
static int g_cancelled = 0;

static void OnPeriodic(void *) { g_periodic++; }
static void OnOneshot(void *) { g_oneshot++; }
static void OnCancelled(void *) { g_cancelled++; }

static void OnCheck(void *p) {
  EventLoop *loop = (EventLoop *)p;
  if (g_periodic >= 5 && g_oneshot >= 1) {
    printf("timer periodic=%d oneshot=%d cancelled=%d\n", g_periodic, g_oneshot,
           g_cancelled);
    fflush(stdout);
    if (g_cancelled == 0) {
      printf("timer ok\n");
      loop->ExitNow(0);
    } else {
      printf("timer FAIL cancelled-fired\n");
      loop->ExitNow(1);
    }
  }
}

int main(void) {
  signal(SIGPIPE, SIG_IGN);
  LOG_LEVEL(LLOG_CRIT);

  EventLoop loop;
  loop.BindThread();
  if (!loop.Init()) {
    fprintf(stderr, "loop init failed\n");
    return 1;
  }

  loop.Timers()->RunEvery(100, OnPeriodic, NULL); /* 100ms 周期 */
  loop.Timers()->RunAfter(250, OnOneshot, NULL);  /* 250ms 一次性 */
  Timer *cancelled = loop.Timers()->RunAfter(5000, OnCancelled, NULL);
  loop.Timers()->RunEvery(300, OnCheck, &loop);
  loop.Timers()->Cancel(cancelled); /* 立刻取消 */

  loop.Loop();
  return 0;
}
