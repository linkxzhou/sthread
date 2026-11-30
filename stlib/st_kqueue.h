/*
 * Copyright (C) zhoulv2000@163.com
 */

#ifndef _ST_KQUEUE_H_
#define _ST_KQUEUE_H_

#include "st_def.h"
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/event.h>
#include <sys/time.h>
#include <sys/types.h>
#include <unistd.h>

namespace stlib {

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

/* 用途：macOS/OpenBSD kqueue 后端；与 st_epoll.h 中同名类公开接口必须一致。
 * 线程模型：仅服务本线程 StEventSchedule。
 * 所有权：Create/Free 管理内部结构；勿只改一边接口。 */
class StIOState {
public:
  int32_t Create(int32_t size) {
    m_events_ = (struct kevent *)malloc(sizeof(struct kevent) * size);
    m_file_ = (StFileEvent *)malloc(sizeof(StFileEvent) * size);
    m_fired_ = (StFiredEvent *)malloc(sizeof(StFiredEvent) * size);
    m_kqfd_ = -1;
    m_size_ = 0;

    if (NULL == m_events_ || NULL == m_file_ || NULL == m_fired_) {
      Free();
      return ST_ERROR;
    }

    m_kqfd_ = kqueue();
    if (m_kqfd_ == -1) {
      Free();
      return ST_ERROR;
    }

    m_size_ = size;

    memset(m_file_, 0, sizeof(StFileEvent) * size);
    memset(m_fired_, 0, sizeof(StFiredEvent) * size);

    fcntl(m_kqfd_, F_SETFD, FD_CLOEXEC);

    return ST_OK;
  }

  void Free() {
    if (m_kqfd_ > 0) {
      ::close(m_kqfd_);
      m_kqfd_ = -1;
    }

    st_safe_free(m_events_);
    st_safe_free(m_file_);
    st_safe_free(m_fired_);

    m_size_ = 0;
  }

  /* 绝对掩码：新 mask 里没有的过滤器要 EV_DELETE。
   * epoll 的 AddEvent 同样是替换，不是或上旧兴趣。 */
  int32_t AddEvent(int32_t fd, int32_t mask) {
    if (m_file_[fd].mask == mask) {
      return ST_OK;
    }

    struct kevent ke[1];
    if (mask & ST_READABLE) {
      if (m_file_[fd].mask == ST_NONE) {
        m_file_[fd].seq++; /* 冷注册：新代际（fd 复用后首次注册） */
      }
      EV_SET(&ke[0], fd, EVFILT_READ, EV_ADD | EV_ENABLE, 0, 0,
             (void *)(uintptr_t)m_file_[fd].seq);
      if (kevent(m_kqfd_, ke, 1, NULL, 0, NULL) == -1) {
        return ST_ERROR;
      }
    } else {
      EV_SET(&ke[0], fd, EVFILT_READ, EV_DELETE, 0, 0, NULL);
      /* ENOENT when filter absent is expected; ignore. */
      if (kevent(m_kqfd_, ke, 1, NULL, 0, NULL) == -1) {
      }
    }

    if (mask & ST_WRITEABLE) {
      if (m_file_[fd].mask == ST_NONE) {
        m_file_[fd].seq++;
      }
      EV_SET(&ke[0], fd, EVFILT_WRITE, EV_ADD | EV_ENABLE, 0, 0,
             (void *)(uintptr_t)m_file_[fd].seq);
      if (kevent(m_kqfd_, ke, 1, NULL, 0, NULL) == -1) {
        return ST_ERROR;
      }
    } else {
      EV_SET(&ke[0], fd, EVFILT_WRITE, EV_DELETE, 0, 0, NULL);
      /* ENOENT when filter absent is expected; ignore. */
      if (kevent(m_kqfd_, ke, 1, NULL, 0, NULL) == -1) {
      }
    }

    m_file_[fd].mask = mask;

    return ST_OK;
  }

  int32_t DelEvent(int32_t fd, int32_t delmask) {
    /* Remaining interest set — sync via AddEvent (absolute ADD/DELETE),
     * matching epoll DelEvent semantics. Old code deleted filters present
     * in the *remaining* mask (inverted) and could leave stale kevents. */
    int32_t mask = m_file_[fd].mask & (~delmask);
    return AddEvent(fd, mask);
  }

  /* 与 epoll 的 ClearFd 同义：close 后丢掉用户态兴趣缓存。
   * fd 即将关闭/复用：推进代际，使旧 socket 的迟到事件失效。 */
  void ClearFd(int32_t fd) {
    if (m_file_ == NULL || fd < 0 || fd >= m_size_) {
      return;
    }
    m_file_[fd].mask = ST_NONE;
    m_file_[fd].seq++;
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

    if (tvp != NULL) {
      struct timespec timeout;
      timeout.tv_sec = tvp->tv_sec;
      timeout.tv_nsec = tvp->tv_usec * 1000;
      retval = kevent(m_kqfd_, NULL, 0, m_events_, m_size_, &timeout);
    } else {
      retval = kevent(m_kqfd_, NULL, 0, m_events_, m_size_, NULL);
    }

    if (retval > 0) {
      numevents = retval;
      for (int32_t j = 0; j < numevents; j++) {
        int32_t mask = 0;
        struct kevent *e = m_events_ + j;

        if (e->filter == EVFILT_READ)
          mask |= ST_READABLE;
        if (e->filter == EVFILT_WRITE)
          mask |= ST_WRITEABLE;
        /* Align with epoll EPOLLERR/EPOLLHUP → ST_EVERR (D7). */
        if (e->flags & (EV_ERROR | EV_EOF))
          mask |= ST_EVERR;
        m_fired_[j].fd = e->ident;
        m_fired_[j].mask = mask;
        m_fired_[j].seq = (uint32_t)(uintptr_t)e->udata;
      }
    }

    return numevents;
  }

  StFiredEvent *EventList() { return m_fired_; }

  const char *ApiName(void) { return "kqueue"; }

private:
  int32_t m_kqfd_, m_size_;
  struct kevent *m_events_;
  StFileEvent *m_file_;

public:
  StFiredEvent *m_fired_;
};

} // namespace stlib

#endif