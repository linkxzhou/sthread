/*
 * Copyright (C) zhoulv2000@163.com
 *
 * RFC3174 SHA-1（ws 握手 Sec-WebSocket-Accept 必需）。
 * C++98 header-only，零依赖。输入任意长度，输出 20 字节摘要。
 */

#ifndef _ST_SHA1_H_
#define _ST_SHA1_H_

#include "st_def.h"
#include <stdint.h>
#include <string.h>

namespace stlib {

class StSha1 {
public:
  StSha1() { Reset(); }

  void Reset() {
    h_[0] = 0x67452301u;
    h_[1] = 0xEFCDAB89u;
    h_[2] = 0x98BADCFEu;
    h_[3] = 0x10325476u;
    h_[4] = 0xC3D2E1F0u;
    len_ = 0;
    buf_len_ = 0;
  }

  /* 分块喂入 */
  void Update(const void *data, size_t n) {
    const unsigned char *p = (const unsigned char *)data;
    len_ += (uint64_t)n * 8; /* 位计数，最后进填充 */
    while (n > 0) {
      size_t take = (n > 64 - buf_len_) ? (64 - buf_len_) : n;
      memcpy(buf_ + buf_len_, p, take);
      buf_len_ += take;
      p += take;
      n -= take;
      if (buf_len_ == 64) {
        Block(buf_);
        buf_len_ = 0;
      }
    }
  }

  /* 输出 20 字节摘要到 out（至少 20 字节） */
  void Final(unsigned char out[20]) {
    unsigned char pad[128];
    size_t padlen;
    uint64_t bits = len_;

    /* 填充规则：0x80 + k*0x00 + 8 字节大端位长，
     * 使 buf_len_ + padlen 为 64 的倍数（padlen 含那 8 字节）。
     * buf_len_=56..63 时补到下一个 64 边界。 */
    padlen = (buf_len_ <= 55) ? (56 - buf_len_ + 8) : (120 - buf_len_ + 8);
    pad[0] = 0x80;
    if (padlen > 9) {
      memset(pad + 1, 0, padlen - 9);
    }
    for (int i = 0; i < 8; i++) {
      /* 大端位长：最高字节在 pad[padlen-8] */
      pad[padlen - 8 + i] = (unsigned char)((bits >> (56 - 8 * i)) & 0xFF);
    }
    /* 静态喂入：绕开 Update 对 len_ 的累加（bits 已提前取出） */
    const unsigned char *p = pad;
    size_t left = padlen;
    while (left > 0) {
      size_t take = (left > 64 - buf_len_) ? (64 - buf_len_) : left;
      memcpy(buf_ + buf_len_, p, take);
      buf_len_ += take;
      p += take;
      left -= take;
      if (buf_len_ == 64) {
        Block(buf_);
        buf_len_ = 0;
      }
    }

    for (int i = 0; i < 5; i++) {
      out[i * 4 + 0] = (unsigned char)((h_[i] >> 24) & 0xFF);
      out[i * 4 + 1] = (unsigned char)((h_[i] >> 16) & 0xFF);
      out[i * 4 + 2] = (unsigned char)((h_[i] >> 8) & 0xFF);
      out[i * 4 + 3] = (unsigned char)(h_[i] & 0xFF);
    }
  }

  /* 便捷：一次算完 */
  static void Digest(const void *data, size_t n, unsigned char out[20]) {
    StSha1 s;
    s.Update(data, n);
    s.Final(out);
  }

private:
  static uint32_t Rotl(uint32_t x, int n) { return (x << n) | (x >> (32 - n)); }

  void Block(const unsigned char *p) {
    uint32_t w[80];
    uint32_t a, b, c, d, e, f, k, temp;
    int i;

    for (i = 0; i < 16; i++) {
      w[i] = ((uint32_t)p[i * 4] << 24) | ((uint32_t)p[i * 4 + 1] << 16) |
             ((uint32_t)p[i * 4 + 2] << 8) | (uint32_t)p[i * 4 + 3];
    }
    for (i = 16; i < 80; i++) {
      w[i] = Rotl(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
    }

    a = h_[0];
    b = h_[1];
    c = h_[2];
    d = h_[3];
    e = h_[4];
    for (i = 0; i < 80; i++) {
      if (i < 20) {
        f = (b & c) | ((~b) & d);
        k = 0x5A827999u;
      } else if (i < 40) {
        f = b ^ c ^ d;
        k = 0x6ED9EBA1u;
      } else if (i < 60) {
        f = (b & c) | (b & d) | (c & d);
        k = 0x8F1BBCDCu;
      } else {
        f = b ^ c ^ d;
        k = 0xCA62C1D6u;
      }
      temp = Rotl(a, 5) + f + e + k + w[i];
      e = d;
      d = c;
      c = Rotl(b, 30);
      b = a;
      a = temp;
    }

    h_[0] += a;
    h_[1] += b;
    h_[2] += c;
    h_[3] += d;
    h_[4] += e;
  }

  uint32_t h_[5];
  uint64_t len_;
  unsigned char buf_[64];
  size_t buf_len_;
};

} // namespace stlib

#endif // _ST_SHA1_H_
