/* st_http_util 解析与状态码测试 */
#include "stlib/st_http_util.h"
#include "stlib/st_test.h"
#include <string.h>

using namespace stlib;

/* TEST 宏要求 base 为已有类型 */
struct HttpUtilBase {};

TEST(HttpUtilBase, parse_get) {
  const char req[] = "GET /index.html?a=1&b=2 HTTP/1.1\r\n"
                     "Host: example.com\r\n"
                     "Connection: Upgrade\r\n"
                     "\r\n";
  StHttpUtil::Request r;
  int rc = StHttpUtil::Parse(req, sizeof(req) - 1, &r);
  ASSERT_EQ(rc, 0);
  ASSERT_EQ(std::string(r.method, r.method_len), std::string("GET"));
  ASSERT_EQ(std::string(r.path, r.path_len), std::string("/index.html"));
  ASSERT_EQ(std::string(r.query, r.query_len), std::string("a=1&b=2"));
  ASSERT_EQ(std::string(r.version, r.version_len), std::string("HTTP/1.1"));
  size_t vlen;
  const char *v =
      StHttpUtil::FindHeader(req + 18, sizeof(req) - 19, "HOST", &vlen);
  ASSERT_TRUE(v != NULL);
  ASSERT_EQ(std::string(v, vlen), std::string("example.com"));
}

TEST(HttpUtilBase, parse_post_body) {
  const char req[] = "POST /submit HTTP/1.1\r\n"
                     "Content-Length: 11\r\n"
                     "\r\n"
                     "hello=world";
  StHttpUtil::Request r;
  int rc = StHttpUtil::Parse(req, sizeof(req) - 1, &r);
  ASSERT_EQ(rc, 0);
  ASSERT_EQ(r.content_length, 11L);
  ASSERT_EQ(std::string(r.body, r.body_len), std::string("hello=world"));
}

TEST(HttpUtilBase, parse_partial_body) {
  const char req[] = "POST /submit HTTP/1.1\r\n"
                     "Content-Length: 20\r\n"
                     "\r\n"
                     "short";
  StHttpUtil::Request r;
  int rc = StHttpUtil::Parse(req, sizeof(req) - 1, &r);
  ASSERT_EQ(rc, 15); /* 还差 15 字节 body */
}

TEST(HttpUtilBase, status_text) {
  ASSERT_EQ(std::string(StHttpUtil::StatusText(200)), std::string("OK"));
  ASSERT_EQ(std::string(StHttpUtil::StatusText(101)),
            std::string("Switching Protocols"));
}

int main() { return RUN_ALL_TESTS(); }
