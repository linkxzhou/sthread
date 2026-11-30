/* st_sha1 RFC3174 测试向量 + ws 握手向量（RFC6455 1.3） */
#include "stlib/st_http_util.h"
#include "stlib/st_sha1.h"
#include "stlib/st_test.h"
#include <stdio.h>
#include <string.h>

using namespace stlib;

/* TEST 宏要求 base 为已有类型：真实类名冲突，用独立标记 */
struct Sha1Base {};

static void Hex(const unsigned char *d, char *out) {
  static const char tab[] = "0123456789abcdef";
  for (int i = 0; i < 20; i++) {
    out[i * 2] = tab[(d[i] >> 4) & 0xF];
    out[i * 2 + 1] = tab[d[i] & 0xF];
  }
  out[40] = '\0';
}

TEST(Sha1Base, rfc3174_vectors) {
  struct Vec {
    const char *in;
    const char *hex;
  };
  /* RFC3174 附录 A/B/C（"abc"、长串、"a"） */
  Vec vecs[] = {
      {"abc", "a9993e364706816aba3e25717850c26c9cd0d89d"},
      {"abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq",
       "84983e441c3bd26ebaae4aa1f95129e5e54670f1"},
      {"a", "86f7e437faa5a7fce15d1ddcb9eaeaea377667b8"},
  };
  for (int i = 0; i < 3; i++) {
    unsigned char d[20];
    char hex[41];
    StSha1::Digest(vecs[i].in, strlen(vecs[i].in), d);
    Hex(d, hex);
    ASSERT_EQ(std::string(hex), std::string(vecs[i].hex));
  }
}

TEST(Sha1Base, million_a) {
  /* 一百万个 'a'（流式喂入验证 Update 分块） */
  unsigned char d[20];
  char hex[41];
  StSha1 s;
  char chunk[1000];
  memset(chunk, 'a', sizeof(chunk));
  for (int i = 0; i < 1000; i++) {
    s.Update(chunk, sizeof(chunk));
  }
  s.Final(d);
  Hex(d, hex);
  ASSERT_EQ(std::string(hex),
            std::string("34aa973cd4c4daa4f61eeb2bdbad27316534016f"));
}

TEST(Sha1Base, ws_handshake_vector) {
  /* RFC6455 1.3：key "dGhlIHNhbXBsZSBub25jZQ==" ->
   * "s3pPLMBiTxaQ9kYGzzhZRbK+xOo=" */
  char out[64];
  int n = StHttpUtil::WsAcceptHash("dGhlIHNhbXBsZSBub25jZQ==", 24, out,
                                   sizeof(out));
  ASSERT_EQ(n, 28);
  ASSERT_EQ(std::string(out), std::string("s3pPLMBiTxaQ9kYGzzhZRbK+xOo="));
}

int main() { return RUN_ALL_TESTS(); }
