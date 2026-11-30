/*
 * Copyright (C) zhoulv2000@163.com
 *
 * st_muduo：muduo 核心的 sthread 复刻（单头文件框架层）。
 * 架构映射（详见 openspec/changes/replicate-muduo-uwsskynet-cores/design.md
 * A1）： EventLoop        -> 每 OS 线程一个 st_init_frame 调度实例
 *   Channel/Poller   -> StIOState（epoll/kqueue 内置，不复刻 poller 抽象）
 *   Acceptor         -> st_accept 协程内同步 accept
 *   Connector        -> st_connect + 退避重连协程
 *   TcpConnection    -> 每连接一协程，同步 st_read/st_write 循环
 *   Buffer           -> readIndex/writeIndex 精简版
 *   TimerQueue       -> StHeapTimer（一次性/周期/取消）
 *   EventLoopThreadPool -> N 线程 × 各自实例 + round-robin 分发
 * 跨线程任务投递（runInLoop）：管道 fd + 各线程待执行队列（design 开放问题 1
 * 的首版方案）。
 */

#ifndef _ST_MUDUO_H_
#define _ST_MUDUO_H_

#include "app/st_c.h"
#include "app/st_frame.h"
#include "src/st_server.h"
#include "src/st_sys.h"
#include "stlib/st_heap_timer.h"
#include "stlib/st_log.h"
#include "stlib/st_util.h"
#include <errno.h>
#include <fcntl.h>
#include <map>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#include <vector>

namespace stmuduo {

using namespace sthread;
using namespace stlib;

/* ============ Buffer：muduo Buffer 语义精简版（readIndex/writeIndex）
 * ============ */

class Buffer {
public:
  explicit Buffer(size_t cap = 4096) : buf_(NULL), cap_(0), ridx_(0), widx_(0) {
    buf_ = (char *)malloc(cap);
    if (buf_ != NULL) {
      cap_ = cap;
    }
  }

  ~Buffer() { free(buf_); }

  size_t ReadableBytes() const { return widx_ - ridx_; }

  size_t WritableBytes() const { return cap_ - widx_; }

  const char *Peek() const { return buf_ + ridx_; }

  void Retrieve(size_t n) {
    if (n >= ReadableBytes()) {
      RetrieveAll();
    } else {
      ridx_ += n;
    }
  }

  void RetrieveAll() {
    ridx_ = 0;
    widx_ = 0;
  }

  void Append(const char *data, size_t n) {
    EnsureWritable(n);
    memcpy(buf_ + widx_, data, n);
    widx_ += n;
  }

  /* 读到 \n 为止（不含），返回长度；没有完整行返回 0 */
  size_t FindLineEnd(const char **line) {
    for (size_t i = ridx_; i < widx_; i++) {
      if (buf_[i] == '\n') {
        *line = buf_ + ridx_;
        return i - ridx_;
      }
    }
    return 0;
  }

  void EnsureWritable(size_t n) {
    if (WritableBytes() >= n) {
      return;
    }
    /* muduo 语义：挪到前面；还不够就扩容 */
    if (ridx_ + WritableBytes() >= n) {
      size_t readable = ReadableBytes();
      memmove(buf_, buf_ + ridx_, readable);
      ridx_ = 0;
      widx_ = readable;
    } else {
      size_t newcap = (cap_ * 2 > widx_ + n) ? cap_ * 2 : (widx_ + n);
      char *nb = (char *)realloc(buf_, newcap);
      if (nb != NULL) {
        buf_ = nb;
        cap_ = newcap;
      }
    }
  }

  char *WritePtr() { return buf_ + widx_; }

  void HasWritten(size_t n) { widx_ += n; }

  /* 从 fd 收数据进缓冲，返回收到的字节数；0=对端关闭 -1=错误/超时 */
  ssize_t ReadFd(int fd, int timeout) {
    EnsureWritable(1024);
    ssize_t n = st_read(fd, WritePtr(), WritableBytes(), timeout);
    if (n > 0) {
      HasWritten((size_t)n);
    }
    return n;
  }

  /* 把可读区全部写往 fd；返回 0 成功 -1 失败 */
  int WriteFd(int fd, int timeout) {
    size_t left = ReadableBytes();
    const char *p = Peek();
    while (left > 0) {
      ssize_t n = st_write(fd, p, left, timeout);
      if (n <= 0) {
        return -1;
      }
      p += n;
      left -= (size_t)n;
    }
    RetrieveAll();
    return 0;
  }

private:
  char *buf_;
  size_t cap_;
  size_t ridx_;
  size_t widx_;
};

/* ============ 定时器：映射 StHeapTimer，支持一次性/周期/取消 ============ */

class TimerQueue;

class Timer : public StTimer {
public:
  typedef void (*Fn)(void *);

  Timer(Fn fn, void *arg, int interval_ms, bool repeat)
      : fn_(fn), arg_(arg), interval_(interval_ms), repeat_(repeat),
        alive_(true), heap_(NULL) {}

  /* 周期重入堆需要拿 StHeapTimer；绑定到所属调度器的堆指针 */
  void BindHeap(StHeapTimer *heap) { heap_ = heap; }

  virtual void Timeout() {
    if (!alive_) {
      return;
    }
    fn_(arg_);
    if (repeat_ && alive_ && heap_ != NULL) {
      /* 周期定时器：重新入堆（daemon 循环会再 CheckExpired） */
      SetExpiredTime(Util::TimeMs() + interval_);
      heap_->Startup(this, 0);
    }
  }

  void Cancel() { alive_ = false; }

  bool Alive() const { return alive_; }

  int Interval() const { return interval_; }

private:
  Fn fn_;
  void *arg_;
  int interval_;
  bool repeat_;
  bool alive_;
  StHeapTimer *heap_;
};

class TimerQueue {
public:
  explicit TimerQueue(StSysSchedule *sched) : sched_(sched) {}

  /* 返回定时器指针作为 TimerId；取消传回 Cancel */
  Timer *RunAfter(int delay_ms, Timer::Fn fn, void *arg) {
    return AddTimer(delay_ms, fn, arg, false);
  }

  Timer *RunEvery(int interval_ms, Timer::Fn fn, void *arg) {
    return AddTimer(interval_ms, fn, arg, true);
  }

  void Cancel(Timer *t) {
    if (t != NULL) {
      t->Cancel();
      sched_->GetStHeapTimer()->Stop(t);
    }
  }

  /* 退出前清掉全部周期定时器并 delete（一次性定时器到点自清理由堆负责） */
  void CancelAll() {
    for (size_t i = 0; i < all_.size(); i++) {
      all_[i]->Cancel();
      sched_->GetStHeapTimer()->Stop(all_[i]);
      delete all_[i];
    }
    all_.clear();
  }

  StHeapTimer *GetHeapTimer() { return sched_->GetStHeapTimer(); }

private:
  Timer *AddTimer(int ms, Timer::Fn fn, void *arg, bool repeat) {
    Timer *t = new Timer(fn, arg, ms, repeat);
    t->BindHeap(sched_->GetStHeapTimer());
    /* 先放到 ms 之后；Startup 会覆盖为 now+interval，语义一致 */
    if (!sched_->GetStHeapTimer()->Startup(t, ms)) {
      delete t;
      return NULL;
    }
    all_.push_back(t);
    return t;
  }

  StSysSchedule *sched_;
  std::vector<Timer *> all_;
};

/* ============ EventLoop：每 OS 线程一个，持调度实例与跨线程任务管道
 * ============ */

class EventLoop {
public:
  typedef void (*Functor)(void *);

  EventLoop()
      : quit_(false), sched_(NULL), thread_id_(), pending_lock_(), tasks_(),
        timers_(NULL), pending_worker_(NULL) {
    pthread_mutex_init(&pending_lock_, NULL);
  }

  ~EventLoop() {
    pthread_mutex_destroy(&pending_lock_);
    st_safe_delete(timers_);
  }

  /* 在本线程调用：初始化调度实例 */
  bool Init() {
    if (!st_init_frame()) {
      return false;
    }
    st_set_hook_flag();
    sched_ = Instance<StSysSchedule>();
    timers_ = new TimerQueue(sched_);
    StartPendingWorker();
    return (sched_ != NULL && timers_ != NULL);
  }

  StSysSchedule *Sched() { return sched_; }

  TimerQueue *Timers() { return timers_; }

  /* 事件循环：直接跑 daemon 的 StartUp（库内既有循环）。
   * pending 任务不走这里——由 PendingWorker 协程在调度器内驱动。
   * 退出机制：定时器到期回调里调 Quit() 无效（StartUp 不看 quit_），
   * 正确退出用 _exit 保底或让进程随 main 返回；这里提供 ExitNow。 */
  void Loop() {
    StSysSchedule::StartUp(sched_);
    if (timers_ != NULL) {
      timers_->CancelAll();
    }
  }

  /* 用例退出：直接终止进程（StartUp 是死循环，正常返回不可能） */
  void ExitNow(int rc) {
    fflush(stdout);
    fflush(stderr);
    _exit(rc);
  }

  void Quit() { quit_ = true; }

  /* 跨线程安全：投递任务并唤醒本 loop */
  void QueueInLoop(Functor fn, void *arg) {
    Task t;
    t.fn = fn;
    t.arg = arg;
    pthread_mutex_lock(&pending_lock_);
    tasks_.push_back(t);
    pthread_mutex_unlock(&pending_lock_);
    if (pending_worker_ != NULL) {
      st_notify(pending_worker_);
    }
  }

  /* 同线程直接执行，跨线程走队列（对应 muduo runInLoop） */
  void RunInLoop(Functor fn, void *arg) {
    if (IsInLoopThread()) {
      fn(arg);
    } else {
      QueueInLoop(fn, arg);
    }
  }

  bool IsInLoopThread() { return (pthread_self() == thread_id_); }

  void BindThread() { thread_id_ = pthread_self(); }

  /* 在 Init 后、Loop 前调用：起跨线程任务消化协程 */
  void StartPendingWorker() {
    pending_worker_ = (StThread *)(sched_->CreateThread(
        NewStClosure(PendingWorkerEntry, (void *)this), true));
  }

  /* 收尾：取消全部周期定时器，避免 daemon 循环空转 */
  void CancelAllTimers() {
    if (timers_ != NULL) {
      timers_->CancelAll();
    }
  }

private:
  struct Task {
    Functor fn;
    void *arg;
  };

  void DoPending() {
    std::vector<Task> local;
    pthread_mutex_lock(&pending_lock_);
    local.swap(tasks_);
    pthread_mutex_unlock(&pending_lock_);
    for (size_t i = 0; i < local.size(); i++) {
      local[i].fn(local[i].arg);
    }
  }

  /* 跨线程任务消化协程：st_notify_wait 睡到有任务或超时 */
  static void PendingWorkerEntry(void *p) {
    EventLoop *loop = (EventLoop *)p;
    for (;;) {
      /* quit 由外部线程置位；任务队列空则睡 50ms 醒来复查 */
      loop->DoPending();
      if (loop->quit_) {
        break;
      }
      pthread_mutex_lock(&loop->pending_lock_);
      bool empty = loop->tasks_.empty();
      pthread_mutex_unlock(&loop->pending_lock_);
      st_notify_wait(empty ? 50 : 0);
    }
  }

  bool quit_;
  StSysSchedule *sched_;
  pthread_t thread_id_;
  pthread_mutex_t pending_lock_;
  std::vector<Task> tasks_;
  TimerQueue *timers_;
  StThread *pending_worker_;
};

} // namespace stmuduo

#endif
