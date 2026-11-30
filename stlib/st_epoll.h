/*
 * Copyright (C) zhoulv2000@163.com
 */

#ifndef _ST_EPOLL_H_
#define _ST_EPOLL_H_

#include "st_def.h"
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <sys/epoll.h>
#include <unistd.h>

namespace stlib {

#define EVENT_SIZE 1024

typedef struct {
  int32_t fd;
  int32_t mask;
  uint32_t seq; /* fd 代际：对抗旧 socket 迟到事件与 fd 复用竞态 */
} StFiredEvent;

typedef struct {
  int32_t mask; /* one of READABLE|WRITABLE */
  void *client_data;
  uint32_t seq; /* 每次「冷注册」（mask 从无到有）递增；ClearFd 时递增 */
} StFileEvent;

/* 用途：Linux epoll 后端；与 st_kqueue.h 中同名类公开接口必须一致。
 * 线程模型：仅服务本线程 StEventSchedule。
 * 所有权：Create/Free 管理内部数组；m_file_[fd].mask 为本地事件掩码缓存。 */
class StIOState {
public:
  int32_t Create(int32_t size) {
    m_events_ = (struct epoll_event *)malloc(sizeof(struct epoll_event) * size);
    m_file_ = (StFileEvent *)malloc(sizeof(StFileEvent) * size);
    m_fired_ = (StFiredEvent *)malloc(sizeof(StFiredEvent) * size);
    m_epfd_ = -1;
    m_size_ = 0;

    if (NULL == m_events_ || NULL == m_file_ || NULL == m_fired_) {
      Free();
      return ST_ERROR;
    }

    m_epfd_ = epoll_create(size);
    if (m_epfd_ == -1) {
      Free();
      return ST_ERROR;
    }

    m_size_ = size;

    memset(m_file_, 0, sizeof(StFileEvent) * size);
    memset(m_fired_, 0, sizeof(StFiredEvent) * size);

    fcntl(m_epfd_, F_SETFD, FD_CLOEXEC);

    return ST_OK;
  }

  void Free() {
    if (m_epfd_ > 0) {
      ::close(m_epfd_);
      m_epfd_ = -1;
    }

    st_safe_free(m_events_);
    st_safe_free(m_file_);
    st_safe_free(m_fired_);

    m_size_ = 0;
  }

  /* 传入的 mask 就是最终兴趣，不再或上旧位。与 kqueue AddEvent 一致。
   * UDP 套接字常可写，留下 EPOLLOUT 会让 epoll_wait 空转。 */
  int32_t AddEvent(int32_t fd, int32_t mask) {
    if (m_file_[fd].mask == mask) {
      return ST_OK;
    }
    if (mask == ST_NONE) {
      return DelEvent(fd, m_file_[fd].mask);
    }

    if (m_file_[fd].mask == ST_NONE) {
      m_file_[fd].seq++; /* 冷注册：fd 复用后首次注册，进入新代际 */
    }
    struct epoll_event ee = {0}; /* avoid valgrind warning */
    int32_t op = (m_file_[fd].mask == ST_NONE) ? EPOLL_CTL_ADD : EPOLL_CTL_MOD;

    ee.events = 0;
    if (mask & ST_READABLE)
      ee.events |= EPOLLIN;
    if (mask & ST_WRITEABLE)
      ee.events |= EPOLLOUT;
    ee.data.u64 = ((uint64_t)(uint32_t)fd << 32) | m_file_[fd].seq;

    if (epoll_ctl(m_epfd_, op, fd, &ee) == -1) {
      return ST_ERROR;
    }

    m_file_[fd].mask = mask;

    return ST_OK;
  }

  int32_t DelEvent(int32_t fd, int32_t delmask) {
    struct epoll_event ee = {0}; /* avoid valgrind warning */
    int32_t cur = m_file_[fd].mask;
    int32_t mask;

    /* 已经没有兴趣：不要再 EPOLL_CTL_DEL。第二次会 ENOENT，并被打成错误日志。
     */
    if (cur == ST_NONE) {
      return ST_OK;
    }
    mask = cur & (~delmask);
    if (mask == cur) {
      return ST_OK;
    }

    ee.events = 0;
    if (mask & ST_READABLE)
      ee.events |= EPOLLIN;
    if (mask & ST_WRITEABLE)
      ee.events |= EPOLLOUT;
    ee.data.u64 = ((uint64_t)(uint32_t)fd << 32) | m_file_[fd].seq;

    if (mask != ST_NONE) {
      if (epoll_ctl(m_epfd_, EPOLL_CTL_MOD, fd, &ee) == -1) {
        return ST_ERROR;
      }
    } else {
      /* Note, Kernel < 2.6.9 requires a non null event pointer even for
       * EPOLL_CTL_DEL. */
      if (epoll_ctl(m_epfd_, EPOLL_CTL_DEL, fd, &ee) == -1) {
        /* 内核里已经没有这条登记（close，或上一次已经摘掉）。 */
        if (errno == ENOENT) {
          m_file_[fd].mask = ST_NONE;
          return ST_OK;
        }
        return ST_ERROR;
      }
    }

    m_file_[fd].mask = mask;

    return ST_OK;
  }

  /* close 之后内核会丢掉该 fd 的兴趣，用户态 mask 必须一起清零。
   * 否则 fd 号复用时 AddEvent 会走 MOD，或因 mask 相同直接返回。 */
  void ClearFd(int32_t fd) {
    if (m_file_ == NULL || fd < 0 || fd >= m_size_) {
      return;
    }
    m_file_[fd].mask = ST_NONE;
    m_file_[fd].seq++; /* fd 代际推进：旧 socket 迟到事件此后失效 */
  }

  /* 代际查询：Dispatch 比对事件与当前注册是否同一代 fd */
  uint32_t GetFdSeq(int32_t fd) {
    if (m_file_ == NULL || fd < 0 || fd >= m_size_) {
      return 0;
    }
    return m_file_[fd].seq;
  }

  /* 代际推进：事件表 ClearItem 时调用，使旧注册的迟到事件失效 */
  void BumpFdSeq(int32_t fd) {
    if (m_file_ == NULL || fd < 0 || fd >= m_size_) {
      return;
    }
    m_file_[fd].seq++;
  }

  int32_t Poll(struct timeval *tvp = NULL) {
    int32_t retval, numevents = 0;

    retval = epoll_wait(m_epfd_, m_events_, m_size_,
                        tvp ? (tvp->tv_sec * 1000 + tvp->tv_usec / 1000) : -1);
    if (retval > 0) {
      int32_t j;

      numevents = retval;
      for (j = 0; j < numevents; j++) {
        int32_t mask = 0;
        struct epoll_event *e = m_events_ + j;

        if (e->events & EPOLLIN)
          mask |= ST_READABLE;
        if (e->events & EPOLLOUT)
          mask |= ST_WRITEABLE;
        if (e->events & EPOLLERR)
          mask |= ST_EVERR;
        if (e->events & EPOLLHUP)
          mask |= ST_EVERR;

        m_fired_[j].fd = (int32_t)(e->data.u64 >> 32);
        m_fired_[j].mask = mask;
        m_fired_[j].seq = (uint32_t)(e->data.u64 & 0xFFFFFFFFu);
      }
    }

    return numevents;
  }

  StFiredEvent *EventList() { return m_fired_; }

  const char *ApiName(void) { return "epoll"; }

private:
  int32_t m_epfd_, m_size_;
  struct epoll_event *m_events_;
  StFileEvent *m_file_;

public:
  StFiredEvent *m_fired_;
};

} // namespace stlib

#endif