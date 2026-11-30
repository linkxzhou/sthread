/*
 * Copyright (C) zhoulv2000@163.com
 *
 * RFC4648 Base64 编解码（ws 握手 Sec-WebSocket-Accept 必需）。
 * C++98 header-only，零依赖。不接受换行；解码遇非法字符返回 -1。
 */

#ifndef _ST_BASE64_H_
#define _ST_BASE64_H_

#include "st_def.h"
#include <stdint.h>
#include <string.h>

namespace stlib {

class StBase64 {
public:
  /* 编码：out 容量至少 4*((n+2)/3)+1；返回写入字节数（不含 \0） */
  static int Encode(const unsigned char *in, size_t n, char *out) {
    static const char kTab[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    size_t i = 0;
    int o = 0;

    if (in == NULL || out == NULL) {
      return -1;
    }
    for (i = 0; i + 3 <= n; i += 3) {
      uint32_t v = ((uint32_t)in[i] << 16) | ((uint32_t)in[i + 1] << 8) |
                   (uint32_t)in[i + 2];
      out[o++] = kTab[(v >> 18) & 0x3F];
      out[o++] = kTab[(v >> 12) & 0x3F];
      out[o++] = kTab[(v >> 6) & 0x3F];
      out[o++] = kTab[v & 0x3F];
    }
    if (n - i == 1) {
      uint32_t v = (uint32_t)in[i] << 16;
      out[o++] = kTab[(v >> 18) & 0x3F];
      out[o++] = kTab[(v >> 12) & 0x3F];
      out[o++] = '=';
      out[o++] = '=';
    } else if (n - i == 2) {
      uint32_t v = ((uint32_t)in[i] << 16) | ((uint32_t)in[i + 1] << 8);
      out[o++] = kTab[(v >> 18) & 0x3F];
      out[o++] = kTab[(v >> 12) & 0x3F];
      out[o++] = kTab[(v >> 6) & 0x3F];
      out[o++] = '=';
    }
    out[o] = '\0';
    return o;
  }

  static int EncodeStr(const char *in, char *out) {
    return Encode((const unsigned char *)in, strlen(in), out);
  }

  /* 解码：out 容量至少 3*n/4+1；返回解码字节数；非法输入 -1 */
  static int Decode(const char *in, size_t n, unsigned char *out) {
    static signed char kRev[256];
    static bool kInit = false;
    size_t i = 0;
    int o = 0;
    uint32_t acc = 0;
    int nbits = 0;

    if (!kInit) {
      /* 运行时建逆表：避免手写 256 项出错 */
      memset(kRev, -1, sizeof(kRev));
      for (int c = 0; c < 64; c++) {
        const char *pos =
            strchr("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz"
                   "0123456789+/",
                   kTabChar(c));
        if (pos != NULL) {
          kRev[(unsigned char)*pos] = (signed char)c;
        }
      }
      kInit = true;
    }
    if (in == NULL || out == NULL || (n % 4) != 0) {
      return -1;
    }
    for (i = 0; i < n; i++) {
      signed char v;
      if (in[i] == '=') {
        /* 只允许尾部 1~2 个 = */
        if (i + 2 < n) {
          return -1;
        }
        break;
      }
      v = kRev[(unsigned char)in[i]];
      if (v < 0) {
        return -1;
      }
      acc = (acc << 6) | (uint32_t)v;
      nbits += 6;
      if (nbits >= 8) {
        nbits -= 8;
        out[o++] = (unsigned char)((acc >> nbits) & 0xFF);
      }
    }
    return o;
  }

private:
  static char kTabChar(int idx) {
    static const char tab[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    return tab[idx];
  }

public:
  /* ws 握手便捷：key + GUID 拼接后 SHA1 再 base64，输出 29 字节可读串 */
  static int WsAcceptHash(const char *key, size_t key_len, char *out,
                          size_t out_cap);
};

} // namespace stlib

/* 需要 SHA-1：单独放 st_http_util.h 里实现，避免 st_base64.h 强依赖 st_sha1.h
 */

#endif // _ST_BASE64_H_
