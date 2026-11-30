/* st_base64 RFC4648 测试向量 */
#include "stlib/st_base64.h"
#include "stlib/st_test.h"
#include <string.h>

using namespace stlib;

/* TEST 宏要求 base 为已有类型 */
struct Base64Base {};

TEST(Base64Base, rfc4648_vectors) {
  struct Vec {
    const char *raw;
    const char *b64;
  };
  Vec vecs[] = {
      {"", ""},
      {"f", "Zg=="},
      {"fo", "Zm8="},
      {"foo", "Zm9v"},
      {"foob", "Zm9vYg=="},
      {"fooba", "Zm9vYmE="},
      {"foobar", "Zm9vYmFy"},
  };
  for (int i = 0; i < 7; i++) {
    char out[32];
    int n = StBase64::Encode((const unsigned char *)vecs[i].raw,
                             strlen(vecs[i].raw), out);
    ASSERT_EQ(n, (int)strlen(vecs[i].b64));
    ASSERT_EQ(std::string(out), std::string(vecs[i].b64));
  }
}

TEST(Base64Base, roundtrip) {
  unsigned char raw[255];
  unsigned char back[255];
  char enc[360];
  for (int i = 0; i < 255; i++) {
    raw[i] = (unsigned char)i;
  }
  for (int n = 0; n <= 255; n += 7) {
    if (n > 255) {
      break;
    }
    int e = StBase64::Encode(raw, (size_t)n, enc);
    ASSERT_GE(e, 0);
    int d = StBase64::Decode(enc, (size_t)e, back);
    ASSERT_EQ(d, n);
    ASSERT_TRUE(memcmp(raw, back, (size_t)n) == 0);
  }
}

TEST(Base64Base, decode_invalid) {
  unsigned char out[16];
  ASSERT_EQ(StBase64::Decode("A", 1, out), -1);    /* 长度非 4 倍数 */
  ASSERT_EQ(StBase64::Decode("AB!D", 4, out), -1); /* 非法字符 */
  ASSERT_EQ(StBase64::Decode("A===", 4, out), -1); /* = 位置非法 */
}

int main() { return RUN_ALL_TESTS(); }
