/*
 * Copyright (C) zhoulv2000@163.com
 */

#ifndef _ST_THREAD_H_
#define _ST_THREAD_H_

#include "st_poll.h"
#include "st_public.h"
#include "stlib/st_heap_timer.h"
#include "stlib/st_util.h"

namespace sthread {

using namespace stlib;

class StThread;

/* 用途：协程调度器——维护 run/io/pend/sleep 队列，负责 Yield/Wakeup/切换。
 * 线程模型：Instance 线程局部；每 OS 线程一份；协程不可跨线程迁移。
 * 所有权：惰性创建并持有 daemon/primo；普通 StThread 经
 * AllocThread/对象池分配。 */
class StThreadSchedule {
public:
  StThreadSchedule() : m_active_thread_(NULL), m_daemon_(NULL), m_primo_(NULL) {
    CPP_TAILQ_INIT(&m_run_list_);     // 运行队列
    CPP_TAILQ_INIT(&m_io_list_);      // io队列
    CPP_TAILQ_INIT(&m_pend_list_);    // 阻塞队列
    CPP_TAILQ_INIT(&m_reclaim_list_); // 恢复队列
  }

  ~StThreadSchedule() {
    m_active_thread_ = NULL;
    /* 普通协程在 Recycle 里回池。daemon/primo 跟进程走，这里不 delete。 */
    m_daemon_ = NULL;
    m_primo_ = NULL;
  }

  // 启动函数入口

  StThreadItem *DaemonThread(void);

  StThreadItem *PrimoThread(void);

  inline void ResetHeapSize(int32_t max_num) {
    m_sleep_list_.HeapResize(max_num);
  }

  inline StThreadItem *GetActiveThread() { return m_active_thread_; }

  inline void SetActiveThread(StThreadItem *thread) {
    m_active_thread_ = thread;
  }

  void SwitchThread(StThreadItem *rthread, StThreadItem *sthread);

  // 让出当前线程
  int32_t Yield(StThreadItem *thread);

  int32_t Sleep(StThreadItem *thread);

  int32_t Pend(StThreadItem *thread);

  int32_t Unpend(StThreadItem *thread);

  int32_t IOWaitToRunable(StThreadItem *thread);

  int32_t InsertIOWait(StThreadItem *thread);

  int32_t RemoveIOWait(StThreadItem *thread);

  int32_t InsertRunable(StThreadItem *thread);

  int32_t RemoveRunable(StThreadItem *thread);

  int32_t InsertSleep(StThreadItem *thread);

  int32_t RemoveSleep(StThreadItem *thread);

  /* 给 target 记一次通知，并在它正停在睡眠堆或 IO 队列时把它放进可运行队列。
   * 不 Unpend，不跨 OS 线程。调用方已确认 target 属于本调度器。 */
  int32_t Notify(StThreadItem *target);

  /* 回调结束后把普通协程放回 UtilPtrPool 并挂起，栈不释放。
   * 池满则挂到回收队列，切走之后再 delete。daemon/primo 不走这里。 */
  void Recycle(StThread *thread);

  void DetachForReuse(StThread *thread);

  /* 释放回收队列里已经切走的协程。current 还在自己的栈上，先留着。 */
  void ReapReclaim(StThreadItem *current);

  // 唤醒父亲线程
  void WakeupParent(StThreadItem *thread);

  // 唤醒sleep的列表中的线程
  void Wakeup(int64_t now);

  // pop最新一个运行的线程
  StThreadItem *PopRunable();

  StThread *CreateThread(StClosure *closure, bool runable = true);

  // 创建线程
  StThread *AllocThread();

  // !debug print
  inline void ForeachPrint() {
    LOG_TRACE("m_run_list_ size: %d, m_io_list_ size: %d,"
              " m_pend_list_ size: %d, m_reclaim_list_: %d",
              CPP_TAILQ_SIZE(&m_run_list_), CPP_TAILQ_SIZE(&m_io_list_),
              CPP_TAILQ_SIZE(&m_pend_list_), CPP_TAILQ_SIZE(&m_reclaim_list_));
  }

public:
  StThreadItemQueue m_run_list_, m_io_list_, m_pend_list_, m_reclaim_list_;
  StHeapList<StThreadItem> m_sleep_list_;
  StThreadItem *m_active_thread_, *m_daemon_, *m_primo_;
};

/* 用途：事件调度器——fd→StEventItem 索引、与
 * StIOState（epoll/kqueue）交互、Schedule/Wait。
 * 线程模型：线程局部单例；m_event_ 容量默认到 m_maxfd_（65535）。
 * 所有权：持有 StIOState；item 指针不独占所有权（由连接/池管理）。 */
class StEventSchedule {
public:
  typedef StEventItem *StEventItemPtr;

  StEventSchedule(int32_t max_num = 1024)
      : m_maxfd_(65535), m_iostate_(new StIOState()), m_event_(NULL),
        m_timeout_(30000), // 默认超时30s
        m_thread_schedule_(NULL) {
    int32_t r = Init(max_num);
    LOG_ASSERT(r >= 0);
  }

  ~StEventSchedule() {
    m_iostate_->Free(); // 释放链接
    st_safe_delete(m_iostate_);
    st_safe_delete_array(m_event_);
  }

  int32_t Init(int32_t max_num);

  bool Schedule(StThreadItem *thread, StEventItemQueue *item_list,
                StEventItem *item, uint64_t wakeup_timeout);

  bool Add(StEventItemQueue &item_list);

  bool Add(StEventItem *item);

  bool Delete(StEventItemQueue &item_list);

  bool Delete(StEventItem *item);

  bool AddFd(int32_t fd, int32_t new_events);

  bool DeleteFd(int32_t fd, int32_t new_events);

  inline bool IsValidFd(int32_t fd) {
    return ((fd >= m_maxfd_) || (fd < 0)) ? false : true;
  }

  inline StEventItem *GetEventItem(int32_t fd) {
    return IsValidFd(fd) ? m_event_[fd] : NULL;
  }

  void Dispatch(int32_t fdnum);

  void Wait(int32_t timeout); // 等待毫秒数

  // Init 失败路径的清理（对应历史 Reset；m_event_ 由 malloc 分配）
  inline void Reset() {
    if (m_iostate_ != NULL) {
      m_iostate_->Free();
    }
    st_safe_free(m_event_);
  }

  /* sys_close 在真正 close 之前调用。只清兴趣缓存，不碰 item 所有权。 */
  inline void ClearOsfd(int32_t fd) {
    if (m_iostate_ != NULL) {
      m_iostate_->ClearFd(fd);
    }
  }

  inline void ClearItem(StEventItem *item) {
    Delete(item);
    int osfd = item->GetOsfd();
    if (unlikely(!IsValidFd(osfd))) {
      LOG_ERROR("IsValidFd osfd, %d", osfd);
      return;
    }
    m_event_[osfd] = NULL;
    /* 推进 fd 代际：此后该 fd 上任何「旧注册」的迟到事件都视为过期，
     * 防止 fd 复用后被旧 socket 的 EOF/读写事件误杀（R1 修复）。 */
    if (m_iostate_ != NULL) {
      m_iostate_->BumpFdSeq(osfd);
    }
  }

protected:
  int32_t m_maxfd_, m_timeout_;
  StIOState *m_iostate_;
  StEventItemPtr *m_event_;
  StThreadSchedule *m_thread_schedule_;
};

/* 用途：可切换的协程实现（栈 + ucontext + Run）。
 * 线程模型：仅在所属 OS 线程的调度器内切换。context_make 将 Stack* 拆成 ty/tx
 * 再由 ActiveThreadStartUp 拼回（makecontext 限制）。所有权：栈由 context_make
 * 分配。普通协程回调结束后 Recycle 回 UtilPtrPool 并挂起，栈留着复用；空闲
 * 超过上限才 delete → context_free。daemon/primo 不入池。 */
class StThread : public StThreadItem {
public:
  StThread() : StThreadItem() {
    if (!InitStack()) {
      LOG_ERROR("StThread: InitStack failed");
      return;
    }
    InitContext();
  }

  virtual ~StThread() { FreeStack(); }

  /* 池化复用时清掉上一次的回调和队列标志，保留栈和 ucontext。 */
  virtual void Reset() {
    StThreadItem::Reset();
    m_flag_ = eNOT_INLIST;
  }

  virtual void Run(void) {}

  // 设置休眠时间
  virtual void Sleep(int32_t ms) {
    uint64_t now = Util::TimeMs();
    m_wakeup_time_ = now + ms;
    LOG_TRACE("now: %ld, m_wakeup_time_: %ld", now, m_wakeup_time_);
  }

  void WakeupParent();

protected:
  bool InitStack() {
    if (NULL != m_stack_) {
      LOG_TRACE("m_stack_ = %p", m_stack_);
      return true;
    }
    int memsize =
        MEM_PAGE_SIZE * 2 + (m_stack_size_ / MEM_PAGE_SIZE + 1) * MEM_PAGE_SIZE;
    int rc = context_make(&m_stack_, (void (*)())ActiveThreadStartUp,
                          m_stack_size_, (unsigned int)memsize);
    if (rc == -1 || NULL == m_stack_) {
      LOG_ERROR("calloc stack failed, size : %ld", sizeof(Stack));
      return false;
    }
    m_stack_->m_id_ = Util::GetUniqid(); // 生成唯一id
    snprintf(m_name_, sizeof(m_name_) - 1, "T%u", m_stack_->m_id_);
    if (rc == -2) {
      LOG_ERROR("getcontext error");
    }
    return true;
  }

  void FreeStack() {
    if (NULL == m_stack_) {
      LOG_WARN("m_stack_ == NULL");
      return;
    }
    /* B1: Stack 结构体与 m_vaddr_ 分别 malloc，context_free 先释栈再释结构体。
     */
    context_free(m_stack_);
    m_stack_ = NULL;
  }

  void InitContext() {
    if (NULL == m_stack_) {
      return;
    }
    /* 协程尚未切换，此处写入与 makecontext 之前写入等价。 */
    m_stack_->m_private_ = this;
  }

  void RestoreContext(StThreadItem *thread) {
    LOG_TRACE("RestoreContext ### begin ### this: %p, thread: %p", this,
              thread);
    // 切换的线程相同
    if (thread == this) {
      return;
    }
    LOG_TRACE("================= run thread[name:%s] =================[%p]",
              this->GetName(), this);
    LOG_TRACE("contextswitch: (%p,%p) -> (%p,%p)", thread,
              &(thread->GetStack()->m_context_), this,
              &(this->GetStack()->m_context_));
    context_switch(&(thread->GetStack()->m_context_),
                   &(this->GetStack()->m_context_));
    LOG_TRACE("RestoreContext ### end ### this: %p, thread: %p", this, thread);
  }

  static void ActiveThreadStartUp(uint ty, uint tx) {
    LOG_TRACE("---------- ActiveThreadStartUp -----------");
    Stack *t;
    ulong z;
    z = tx << 16; /* hide undefined 32-bit shift from 32-bit compilers */
    z <<= 16;
    z |= ty;
    t = (Stack *)z;
    LOG_TRACE("ActiveThreadCallback: %p, t: %p, id: %d", t->m_private_, t,
              t->m_id_);
    StThread *thread = (StThread *)(t->m_private_);
    StThreadSchedule *thread_schedule = Instance<StThreadSchedule>();
    if (NULL == thread) {
      LOG_ERROR("ActiveThreadStartUp: thread is NULL");
      context_exit(0);
      return;
    }
    /* 不从 makecontext 入口返回：返回会按调用约定拆掉栈。
     * 跑完一个回调就 Recycle，下次 CreateThread 把新回调写进来再唤醒。 */
    for (;;) {
      LOG_TRACE("---------- [name: %s] -----------", thread->GetName());
      if (NULL != thread->m_callback_) {
        thread->m_callback_->Run();
      }
      if (thread->IsSubStThread()) {
        thread_schedule->WakeupParent(thread);
      }
      if (thread->IsDaemon() || thread->IsPrimo()) {
        thread_schedule->Yield(thread);
        continue;
      }
      thread_schedule->Recycle(thread);
    }
  }
};

inline StThreadItem *StThreadSchedule::DaemonThread(void) {
  if (m_daemon_ == NULL) {
    m_daemon_ = new StThread();
    m_daemon_->SetSchedule(this);
    m_daemon_->SetType(eDAEMON);
    m_daemon_->SetState(eRUNABLE);
    /* Callback set in StSysSchedule::Init → StSysSchedule::StartUp (C8/A3). */
    m_daemon_->SetName(THREAD_DAEMON_NAME);
  }
  return m_daemon_;
}

inline StThreadItem *StThreadSchedule::PrimoThread(void) {
  if (m_primo_ == NULL) {
    m_primo_ = new StThread();
    m_primo_->SetSchedule(this);
    m_primo_->SetType(ePRIMORDIAL);
    m_primo_->SetState(eRUNNING);
    m_primo_->SetName(THREAD_PRIMO_NAME);
    if (m_active_thread_ == NULL) {
      m_active_thread_ = m_primo_;
    }
  }
  return m_primo_;
}

inline StThread *StThreadSchedule::AllocThread() {
  StThread *thread =
      (StThread *)(Instance<UtilPtrPool<StThread> >()->AllocPtr());
  if (thread != NULL) {
    thread->SetSchedule(this);
  }
  return thread;
}

} // namespace sthread

#endif // _ST_THREAD_H_