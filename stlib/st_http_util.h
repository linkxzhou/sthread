/*
 * Copyright (C) zhoulv2000@163.com
 *
 * HTTP 请求解析辅助：请求行 / 头部 / Content-Length / chunked 尺寸。
 * 状态码文本与 Sec-WebSocket-Accept 计算也在此。
 */

#ifndef _ST_HTTP_UTIL_H_
#define _ST_HTTP_UTIL_H_

#include "st_base64.h"
#include "st_def.h"
#include "st_sha1.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

namespace stlib {

class StHttpUtil {
public:
  /* 解析结果容器（指针均指向输入缓冲内部，不拷贝） */
  struct Request {
    const char *method; /* "GET" / "POST" */
    size_t method_len;
    const char *path; /* 不含 query */
    size_t path_len;
    const char *query; /* 可为 NULL */
    size_t query_len;
    const char *version; /* "HTTP/1.1" */
    size_t version_len;
    const char *body; /* 可为 NULL */
    size_t body_len;
    long content_length; /* -1 表示未知/chunked */
    int chunked;         /* Transfer-Encoding: chunked */

    void Reset() {
      method = path = query = version = body = NULL;
      method_len = path_len = query_len = version_len = body_len = 0;
      content_length = -1;
      chunked = 0;
    }
  };

  /* 从头查找字段值（忽略大小写）；找到返回指针与长度，找不到返回 NULL */
  static const char *FindHeader(const char *hdrs, size_t n, const char *name,
                                size_t *vlen) {
    size_t nlen = strlen(name);
    size_t i = 0;

    while (i < n) {
      /* 找行尾；区间末尾没有 CRLF 时把剩余当作最后一行 */
      size_t eol = i;
      while (eol + 1 < n && !(hdrs[eol] == '\r' && hdrs[eol + 1] == '\n')) {
        eol++;
      }
      if (eol + 1 >= n) {
        eol = n; /* 末行无 CRLF：行尾即区间尾 */
      }
      /* 行首忽略大小写比较字段名 */
      if (eol - i > nlen + 1 && hdrs[i + nlen] == ':' &&
          strncasecmp(hdrs + i, name, nlen) == 0) {
        size_t vs = i + nlen + 1;
        while (vs < eol && (hdrs[vs] == ' ' || hdrs[vs] == '\t')) {
          vs++;
        }
        *vlen = eol - vs;
        return hdrs + vs;
      }
      i = eol + 2;
      if (eol == n) {
        break; /* 末行已处理 */
      }
    }
    return NULL;
  }

  /* 解析完整请求（头必须收齐；返回 0 成功，-1 破损，>0 还需字节数按
   * content-length） */
  static int Parse(const char *buf, size_t n, Request *req) {
    const char *p;
    const char *sp1, *sp2, *eol, *hdr_end;
    size_t vlen;

    req->Reset();
    if (n < 16) {
      return -1;
    }
    /* 请求行：METHOD SP PATH SP VERSION CRLF */
    eol = (const char *)memmem(buf, n, "\r\n", 2);
    if (eol == NULL) {
      return -1;
    }
    sp1 = (const char *)memchr(buf, ' ', (size_t)(eol - buf));
    if (sp1 == NULL) {
      return -1;
    }
    sp2 = (const char *)memchr(sp1 + 1, ' ', (size_t)(eol - sp1 - 1));
    if (sp2 == NULL) {
      return -1;
    }
    req->method = buf;
    req->method_len = (size_t)(sp1 - buf);
    req->path = sp1 + 1;
    req->path_len = (size_t)(sp2 - sp1 - 1);
    req->version = sp2 + 1;
    req->version_len = (size_t)(eol - sp2 - 1);

    /* query 分离 */
    p = (const char *)memchr(req->path, '?', req->path_len);
    if (p != NULL) {
      req->query = p + 1;
      req->query_len = req->path_len - (size_t)(p - req->path) - 1;
      req->path_len = (size_t)(p - req->path);
    }

    /* 头部区结束 */
    hdr_end = (const char *)memmem(eol, n - (size_t)(eol - buf), "\r\n\r\n", 4);
    if (hdr_end == NULL) {
      return -1; /* 头没收齐：调用方继续收 */
    }

    /* Content-Length */
    p = FindHeader(eol, (size_t)(hdr_end - eol), "Content-Length", &vlen);
    if (p != NULL) {
      char tmp[32];
      if (vlen < sizeof(tmp)) {
        memcpy(tmp, p, vlen);
        tmp[vlen] = '\0';
        req->content_length = atol(tmp);
      }
    }
    p = FindHeader(eol, (size_t)(hdr_end - eol), "Transfer-Encoding", &vlen);
    if (p != NULL && vlen >= 7 && strncasecmp(p, "chunked", 7) == 0) {
      req->chunked = 1;
      req->content_length = -1;
    }

    /* body 起点 */
    req->body = hdr_end + 4;
    if (req->chunked) {
      req->body_len = n - (size_t)(req->body - buf); /* 已收到的部分 */
      return 0;
    }
    if (req->content_length >= 0) {
      size_t have = n - (size_t)(req->body - buf);
      if (have < (size_t)req->content_length) {
        return (int)((size_t)req->content_length - have); /* 还差多少 */
      }
      req->body_len = (size_t)req->content_length;
    } else {
      req->body_len = 0;
    }
    return 0;
  }

  /* RFC6455：SHA1(key + GUID) 再 base64 */
  static int WsAcceptHash(const char *key, size_t key_len, char *out,
                          size_t out_cap) {
    static const char kGuid[] = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";
    unsigned char cat[128];
    unsigned char sha[20];
    size_t total = key_len + sizeof(kGuid) - 1;

    if (key == NULL || out == NULL || out_cap < 29 || total > sizeof(cat)) {
      return -1;
    }
    memcpy(cat, key, key_len);
    memcpy(cat + key_len, kGuid, sizeof(kGuid) - 1);
    StSha1::Digest(cat, total, sha);
    return StBase64::Encode(sha, 20, out);
  }

  static const char *StatusText(int code) {
    switch (code) {
    case 200:
      return "OK";
    case 101:
      return "Switching Protocols";
    case 400:
      return "Bad Request";
    case 404:
      return "Not Found";
    case 426:
      return "Upgrade Required";
    default:
      return "Internal Server Error";
    }
  }
};

} // namespace stlib

#endif // _ST_HTTP_UTIL_H_
