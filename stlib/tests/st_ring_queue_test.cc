/* st_ring_queue SPSC 环形队列测试 */
#include "stlib/st_ring_queue.h"
#include "stlib/st_test.h"
#include <unistd.h>

using namespace stlib;

/* TEST 宏要求 base 是已有类型：统一用空标记类 */
struct StRingQueueBase {};

#define RQBASE StRingQueueBase

TEST(RQBASE, basic_push_pop) {
  StRingQueue<int> q(8);
  ASSERT_TRUE(q.Empty());
  ASSERT_EQ((int)q.Capacity(), 8);
  for (int i = 0; i < 7; i++) { /* 满：cap-1 个可用 */
    ASSERT_TRUE(q.Push(i));
  }
  ASSERT_TRUE(!q.Push(99)); /* 满 */
  ASSERT_EQ((int)q.Size(), 7);
  int v;
  for (int i = 0; i < 7; i++) {
    ASSERT_TRUE(q.Pop(&v));
    ASSERT_EQ(v, i);
  }
  ASSERT_TRUE(!q.Pop(&v)); /* 空 */
  ASSERT_TRUE(q.Empty());
}

TEST(RQBASE, wraparound) {
  StRingQueue<int> q(4);
  int v;
  for (int round = 0; round < 10; round++) {
    ASSERT_TRUE(q.Push(round * 2));
    ASSERT_TRUE(q.Push(round * 2 + 1));
    ASSERT_TRUE(q.Push(round * 2 + 2));
    ASSERT_TRUE(!q.Push(-1));
    ASSERT_TRUE(q.Pop(&v));
    ASSERT_EQ(v, round * 2);
    ASSERT_TRUE(q.Pop(&v));
    ASSERT_EQ(v, round * 2 + 1);
    ASSERT_TRUE(q.Pop(&v));
    ASSERT_EQ(v, round * 2 + 2);
  }
}

/* 消费者线程入口：严格递增验证不丢不乱序 */
struct Arg {
  StRingQueue<long> *q;
  long total;
  long sum;
  long count;
};

static void *ConsMain(void *p) {
  Arg *a = (Arg *)p;
  long expect = 0;
  while (a->count < a->total) {
    long v;
    if (a->q->Pop(&v)) {
      if (v != expect) {
        a->sum = -1;
        return NULL;
      }
      expect = v + 1;
      a->count++;
      a->sum += v;
    } else {
      usleep(10);
    }
  }
  return NULL;
}

TEST(RQBASE, spsc_threads) {
  /* 双线程 SPSC：10 万条消息不丢不错 */
  StRingQueue<long> *q = new StRingQueue<long>(1024);
  const long kTotal = 100000;

  Arg *a = new Arg();
  a->q = q;
  a->total = kTotal;
  a->sum = 0;
  a->count = 0;

  pthread_t cons;
  pthread_create(&cons, NULL, ConsMain, a);

  for (long i = 0; i < kTotal; i++) {
    while (!q->Push(i)) {
      usleep(10);
    }
  }
  pthread_join(cons, NULL);
  ASSERT_EQ(a->count, kTotal);
  ASSERT_GE(a->sum, 0);
  ASSERT_EQ(a->sum, (kTotal - 1) * kTotal / 2);
  delete a;
  delete q;
}

int main() { return RUN_ALL_TESTS(); }
