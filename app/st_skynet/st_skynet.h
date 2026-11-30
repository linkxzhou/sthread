/*
 * Copyright (C) zhoulv2000@163.com
 *
 * st_skynet：skynet 核心的 sthread 复刻（单头文件框架层）。
 * 架构映射（design.md A3）：
 *   skynet_context    -> Service（名字 + 消息队列 + 回调）
 *   message queue     -> StRingQueue<Msg*>（SPSC；MPMC 由全局投递锁保护）
 *   worker 线程       -> N OS 线程各自 sthread 实例消费就绪队列
 *   skynet.send       -> 全局哈希名字表 + 跨线程投递（就绪队列）
 *   网关（gate）       -> TCP echo 网关，每连接绑定一个 agent 服务
 *   ping-pong         -> 两个服务互发验证跨线程消息投递顺序
 */

#ifndef _ST_SKYNET_H_
#define _ST_SKYNET_H_

#include "app/st_c.h"
#include "src/st_server.h"
#include "stlib/st_log.h"
#include "stlib/st_ring_queue.h"
#include "stlib/st_util.h"
#include <errno.h>
#include <fcntl.h>
#include <map>
#include <netinet/in.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#include <vector>

namespace stskynet {

using namespace sthread;
using namespace stlib;

/* ============ 消息与服务 ============ */

struct Msg {
  int32_t source;  /* 发送者服务 id */
  int32_t session; /* 会话号（请求响应配对用） */
  int32_t type;    /* 消息类型：0=text 1=ping 2=pong 3=socket-data */
  size_t len;
  char *data; /* malloc；由接收方 free */
};

class Service {
public:
  typedef void (*Callback)(Service *svc, Msg *msg);

  Service(int32_t id, const char *name, Callback cb, int qcap)
      : id_(id), name_(name), cb_(cb), q_(qcap), in_ready_(false), refs_(1),
        dead_(false) {
    pthread_mutex_init(&qlock_, NULL);
  }

  ~Service() { pthread_mutex_destroy(&qlock_); }

  int32_t Id() const { return id_; }
  const char *Name() const { return name_.c_str(); }

  /* 投递消息（任意线程调用）；队列满则阻塞重试（背压） */
  bool Post(Msg *m) {
    for (;;) {
      pthread_mutex_lock(&qlock_);
      if (dead_) {
        pthread_mutex_unlock(&qlock_);
        return false;
      }
      if (q_.Push(m)) {
        bool was_empty = !in_ready_;
        in_ready_ = true; /* 有消息即视为在就绪状态（简化：不入全局队列） */
        pthread_mutex_unlock(&qlock_);
        return true;
      }
      pthread_mutex_unlock(&qlock_);
      usleep(100);
    }
  }

  /* 消费一条（worker 线程调用）；空返回 NULL */
  Msg *Pop() {
    Msg *m = NULL;
    pthread_mutex_lock(&qlock_);
    if (q_.Pop(&m)) {
      if (q_.Empty()) {
        in_ready_ = false;
      }
    }
    pthread_mutex_unlock(&qlock_);
    return m;
  }

  bool HasMsg() {
    pthread_mutex_lock(&qlock_);
    bool has = !q_.Empty();
    pthread_mutex_unlock(&qlock_);
    return has;
  }

  /* 服务回调入口：逐条消化队列。
   * 消息所有权归回调：转发（Post）或终结（free data + delete）二选一，
   * DispatchAll 不做释放——避免转移后悬垂（ASAN 实证过的 use-after-free）。 */
  void DispatchAll() {
    for (;;) {
      Msg *m = Pop();
      if (m == NULL) {
        break;
      }
      if (cb_ != NULL) {
        cb_(this, m);
      } else {
        free(m->data);
        delete m;
      }
    }
  }

private:
  int32_t id_;
  std::string name_;
  Callback cb_;
  StRingQueue<Msg *> q_;
  bool in_ready_;
  int refs_;
  bool dead_;
  pthread_mutex_t qlock_;
};

/* ============ 服务管理器（名字表 + id 分配 + 跨线程投递） ============ */

class ServiceManager {
public:
  ServiceManager() : next_id_(1) { pthread_mutex_init(&lock_, NULL); }

  ~ServiceManager() { pthread_mutex_destroy(&lock_); }

  Service *Create(const char *name, Service::Callback cb, int qcap = 1024) {
    pthread_mutex_lock(&lock_);
    int32_t id = next_id_++;
    Service *s = new Service(id, name, cb, qcap);
    by_id_[id] = s;
    by_name_[name] = s;
    pthread_mutex_unlock(&lock_);
    return s;
  }

  Service *ByName(const char *name) {
    pthread_mutex_lock(&lock_);
    std::map<std::string, Service *>::iterator it = by_name_.find(name);
    Service *s = (it == by_name_.end()) ? NULL : it->second;
    pthread_mutex_unlock(&lock_);
    return s;
  }

  Service *ById(int32_t id) {
    pthread_mutex_lock(&lock_);
    std::map<int32_t, Service *>::iterator it = by_id_.find(id);
    Service *s = (it == by_id_.end()) ? NULL : it->second;
    pthread_mutex_unlock(&lock_);
    return s;
  }

  /* 按名字投递（返回目标 id；找不到 -1） */
  int32_t SendByName(const char *name, Msg *m) {
    Service *s = ByName(name);
    if (s == NULL) {
      return -1;
    }
    m->source = 0;
    s->Post(m);
    return s->Id();
  }

  int32_t SendToId(int32_t id, Msg *m) {
    Service *s = ById(id);
    if (s == NULL) {
      return -1;
    }
    s->Post(m);
    return id;
  }

  /* 服务总数（观测） */
  size_t Count() {
    pthread_mutex_lock(&lock_);
    size_t c = by_id_.size();
    pthread_mutex_unlock(&lock_);
    return c;
  }

private:
  int32_t next_id_;
  std::map<int32_t, Service *> by_id_;
  std::map<std::string, Service *> by_name_;
  pthread_mutex_t lock_;
};

/* 便捷：构造一条 heap 消息 */
inline Msg *MakeMsg(int32_t type, const char *data, size_t len,
                    int32_t session = 0) {
  Msg *m = new Msg();
  m->source = 0;
  m->session = session;
  m->type = type;
  m->len = len;
  m->data = (char *)malloc(len + 1);
  memcpy(m->data, data, len);
  m->data[len] = '\0';
  return m;
}

} // namespace stskynet

#endif // _ST_SKYNET_H_
