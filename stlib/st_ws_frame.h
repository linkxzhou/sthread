/*
 * Copyright (C) zhoulv2000@163.com
 *
 * RFC6455 WebSocket 帧编解码。客户端->服务器帧必须掩码，服务器->客户端不掩码。
 * 支持长度 7/16/64 位扩展；分片不在此合并（上层按 opcode 感知）。
 */

#ifndef _ST_WS_FRAME_H_
#define _ST_WS_FRAME_H_

#include "st_def.h"
#include <stdint.h>
#include <string.h>

namespace stlib {

#define ST_WS_OP_CONT 0x0
#define ST_WS_OP_TEXT 0x1
#define ST_WS_OP_BIN 0x2
#define ST_WS_OP_CLOSE 0x8
#define ST_WS_OP_PING 0x9
#define ST_WS_OP_PONG 0xA

class StWsFrame {
public:
  /* 解析头部。返回：
   *   >0 已消费的字节数（头部含掩码键，不含载荷）
   *    0 数据不足
   *   -1 协议错误
   * 出参：fin/opcode/masked/payload_len/mask */
  static int ParseHeader(const unsigned char *in, size_t n, int *fin,
                         int *opcode, int *masked, uint64_t *payload_len,
                         unsigned char *mask) {
    size_t need = 2;
    uint64_t plen;

    if (in == NULL || n < 2) {
      return 0;
    }
    *fin = (in[0] & 0x80) ? 1 : 0;
    *opcode = in[0] & 0x0F;
    *masked = (in[1] & 0x80) ? 1 : 0;
    plen = in[1] & 0x7F;

    if (plen == 126) {
      need += 2;
      if (n < need) {
        return 0;
      }
      plen = ((uint64_t)in[2] << 8) | (uint64_t)in[3];
    } else if (plen == 127) {
      need += 8;
      if (n < need) {
        return 0;
      }
      plen = 0;
      for (int i = 0; i < 8; i++) {
        plen = (plen << 8) | (uint64_t)in[2 + i];
      }
      if (plen > (1ULL << 40)) {
        return -1; /* 防御：超长帧直接拒绝 */
      }
    }
    if (*masked) {
      need += 4;
      if (n < need) {
        return 0;
      }
      memcpy(mask, in + need - 4, 4);
    } else {
      memset(mask, 0, 4);
    }
    *payload_len = plen;
    return (int)need;
  }

  /* 解掩码/掩码：原地转换 payload */
  static void ApplyMask(unsigned char *data, size_t n,
                        const unsigned char *mask) {
    for (size_t i = 0; i < n; i++) {
      data[i] ^= mask[i & 3];
    }
  }

  /* 编码一个服务器->客户端 帧（不掩码）。
   * out 容量至少 FrameSize(n, 0)；返回写入字节数。 */
  static int EncodeServer(int opcode, const unsigned char *payload, size_t n,
                          int fin, unsigned char *out) {
    int o = 0;
    out[o++] = (unsigned char)((fin ? 0x80 : 0x00) | (opcode & 0x0F));
    if (n < 126) {
      out[o++] = (unsigned char)n;
    } else if (n <= 0xFFFF) {
      out[o++] = 126;
      out[o++] = (unsigned char)((n >> 8) & 0xFF);
      out[o++] = (unsigned char)(n & 0xFF);
    } else {
      out[o++] = 127;
      for (int i = 7; i >= 0; i--) {
        out[o++] = (unsigned char)((n >> (8 * i)) & 0xFF);
      }
    }
    if (n > 0 && payload != NULL) {
      memcpy(out + o, payload, n);
      o += (int)n;
    }
    return o;
  }

  /* 编码一个客户端->服务器 帧（强制掩码） */
  static int EncodeClient(int opcode, const unsigned char *payload, size_t n,
                          int fin, unsigned char *out,
                          const unsigned char *mask4) {
    int o = 0;
    unsigned char m[4];
    if (mask4 != NULL) {
      memcpy(m, mask4, 4);
    } else {
      m[0] = 0x12;
      m[1] = 0x34;
      m[2] = 0x56;
      m[3] = 0x78;
    }
    out[o++] = (unsigned char)((fin ? 0x80 : 0x00) | (opcode & 0x0F));
    if (n < 126) {
      out[o++] = (unsigned char)(0x80 | n);
    } else if (n <= 0xFFFF) {
      out[o++] = (unsigned char)(0x80 | 126);
      out[o++] = (unsigned char)((n >> 8) & 0xFF);
      out[o++] = (unsigned char)(n & 0xFF);
    } else {
      out[o++] = (unsigned char)(0x80 | 127);
      for (int i = 7; i >= 0; i--) {
        out[o++] = (unsigned char)((n >> (8 * i)) & 0xFF);
      }
    }
    memcpy(out + o, m, 4);
    o += 4;
    if (n > 0 && payload != NULL) {
      memcpy(out + o, payload, n);
      ApplyMask(out + o, n, m);
      o += (int)n;
    }
    return o;
  }

  /* 头部+载荷总编码尺寸（容量预算用） */
  static size_t FrameSize(size_t n, int masked) {
    size_t h = 2;
    if (n >= 126 && n <= 0xFFFF) {
      h += 2;
    } else if (n > 0xFFFF) {
      h += 8;
    }
    if (masked) {
      h += 4;
    }
    return h + n;
  }
};

} // namespace stlib

#endif // _ST_WS_FRAME_H_
