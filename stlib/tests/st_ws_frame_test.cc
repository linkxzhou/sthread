/* st_ws_frame RFC6455 帧编解码测试 */
#include "stlib/st_test.h"
#include "stlib/st_ws_frame.h"
#include <string.h>

using namespace stlib;

/* TEST 宏要求 base 为已有类型 */
struct WsFrameBase {};

TEST(WsFrameBase, parse_short_text) {
  /* RFC6455 5.7 例：掩码 "Hello" 文本帧 */
  unsigned char frame[] = {0x81, 0x85, 0x37, 0xfa, 0x21, 0x3d,
                           0x7f, 0x9f, 0x4d, 0x51, 0x58};
  int fin, opcode, masked;
  uint64_t plen;
  unsigned char mask[4];
  int n = StWsFrame::ParseHeader(frame, sizeof(frame), &fin, &opcode, &masked,
                                 &plen, mask);
  ASSERT_EQ(n, 6);
  ASSERT_TRUE(fin);
  ASSERT_EQ(opcode, ST_WS_OP_TEXT);
  ASSERT_TRUE(masked);
  ASSERT_EQ(plen, 5U);
  unsigned char payload[] = {0x7f, 0x9f, 0x4d, 0x51, 0x58};
  StWsFrame::ApplyMask(payload, 5, mask);
  ASSERT_EQ(std::string((char *)payload, 5), std::string("Hello"));
}

TEST(WsFrameBase, parse_lengths) {
  int fin, opcode, masked;
  uint64_t plen;
  unsigned char mask[4];
  /* 16 位长度（非掩码：0x7E；掩码版 0xFE 见 encode_roundtrip） */
  unsigned char f16[] = {0x82, 0x7E, 0x01, 0x00};
  ASSERT_EQ(StWsFrame::ParseHeader(f16, 4, &fin, &opcode, &masked, &plen, mask),
            4);
  ASSERT_EQ(plen, 256U);
  ASSERT_TRUE(!masked);
  /* 64 位长度（300 = 0x012C，非掩码 0x7F） */
  unsigned char f64[] = {0x82, 0x7F, 0, 0, 0, 0, 0, 0, 0x01, 0x2C};
  ASSERT_EQ(
      StWsFrame::ParseHeader(f64, 10, &fin, &opcode, &masked, &plen, mask), 10);
  ASSERT_EQ(plen, 300U);
  /* 数据不足返回 0 */
  ASSERT_EQ(StWsFrame::ParseHeader(f64, 5, &fin, &opcode, &masked, &plen, mask),
            0);
}

TEST(WsFrameBase, encode_roundtrip) {
  unsigned char out[64];
  unsigned char back[64];
  int n = StWsFrame::EncodeServer(ST_WS_OP_TEXT, (const unsigned char *)"hi", 2,
                                  1, out);
  ASSERT_EQ(n, 4);
  int fin, opcode, masked;
  uint64_t plen;
  unsigned char mask[4];
  int h = StWsFrame::ParseHeader(out, (size_t)n, &fin, &opcode, &masked, &plen,
                                 mask);
  ASSERT_EQ(h, 2);
  ASSERT_EQ(plen, 2U);
  ASSERT_TRUE(!masked);
  memcpy(back, out + 2, 2);
  ASSERT_EQ(std::string((char *)back, 2), std::string("hi"));

  /* 客户端掩码帧 roundtrip */
  unsigned char cm[4] = {1, 2, 3, 4};
  n = StWsFrame::EncodeClient(ST_WS_OP_BIN, (const unsigned char *)"xyz", 3, 1,
                              out, cm);
  h = StWsFrame::ParseHeader(out, (size_t)n, &fin, &opcode, &masked, &plen,
                             mask);
  ASSERT_EQ(h, 6);
  ASSERT_TRUE(masked);
  ASSERT_EQ(plen, 3U);
  memcpy(back, out + 6, 3);
  StWsFrame::ApplyMask(back, 3, mask);
  ASSERT_EQ(std::string((char *)back, 3), std::string("xyz"));
}

TEST(WsFrameBase, close_ping_pong) {
  unsigned char out[16];
  int n = StWsFrame::EncodeServer(ST_WS_OP_PING, NULL, 0, 1, out);
  ASSERT_EQ(n, 2);
  int fin, opcode, masked;
  uint64_t plen;
  unsigned char mask[4];
  StWsFrame::ParseHeader(out, (size_t)n, &fin, &opcode, &masked, &plen, mask);
  ASSERT_EQ(opcode, ST_WS_OP_PING);
  ASSERT_EQ(plen, 0U);

  n = StWsFrame::EncodeServer(ST_WS_OP_CLOSE, (const unsigned char *)"\x03\xe8",
                              2, 1, out);
  StWsFrame::ParseHeader(out, (size_t)n, &fin, &opcode, &masked, &plen, mask);
  ASSERT_EQ(opcode, ST_WS_OP_CLOSE);
  ASSERT_EQ(plen, 2U);
}

int main() { return RUN_ALL_TESTS(); }
