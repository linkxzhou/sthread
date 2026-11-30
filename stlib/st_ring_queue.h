/*
 * Copyright (C) zhoulv2000@163.com
 *
 * 单生产者-单消费者（SPSC）环形队列。容量模板参数；满则 Push 失败。
 * 无锁仅在「一读一写两个执行流」下成立；st_skynet 的消息队列用它。
 */

#ifndef _ST_RING_QUEUE_H_
#define _ST_RING_QUEUE_H_

#include "st_def.h"
#include <stdint.h>
#include <string.h>

namespace stlib {

template <typename T> class StRingQueue {
public:
  explicit StRingQueue(uint32_t cap = 1024)
      : buf_(NULL), cap_(cap), head_(0), tail_(0) {
    buf_ = new T[cap_];
  }

  ~StRingQueue() { st_safe_delete_array(buf_); }

  /* 生产者侧：成功 true；满 false */
  bool Push(const T &v) {
    uint32_t next = (tail_ + 1) % cap_;
    if (next == head_) {
      return false;
    }
    buf_[tail_] = v;
    tail_ = next;
    return true;
  }

  /* 消费者侧：成功 true；空 false */
  bool Pop(T *out) {
    if (head_ == tail_) {
      return false;
    }
    *out = buf_[head_];
    head_ = (head_ + 1) % cap_;
    return true;
  }

  bool Empty() const { return head_ == tail_; }

  uint32_t Size() const {
    return (tail_ >= head_) ? (tail_ - head_) : (cap_ - head_ + tail_);
  }

  uint32_t Capacity() const { return cap_; }

private:
  T *buf_;
  uint32_t cap_;
  volatile uint32_t head_; /* 消费者推进 */
  volatile uint32_t tail_; /* 生产者推进 */
};

} // namespace stlib

#endif // _ST_RING_QUEUE_H_
