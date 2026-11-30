# archive-plan-cross-platform-android · 设计与落地记录

## 落地（2026-10-07，Linux g++ 13.3.0 + NDK r27d clang 18.0.4）

| 阶段 | 提交 | 结果 |
| --- | --- | --- |
| 计划 | `2daad14` | Windows 移到 §1.3 不实现 |
| P0 | `9a7293b` | `st_platform.h`、`make.inc` dumpmachine、`context_make` 失败返回、D7 |
| P1 | `c30688b` | `app/st_httpclient`、smoke 脚本、单测、`_build.yml` 阻塞 smoke |
| P2 | `a12da7d` | ELF 符号名、`.note.GNU-stack`、`make android`、`build-android.yml` |
| P4 | 本提交 | docs 同步 |

## 验证摘录

- Linux：`make lib` 无 GNU-stack 警告；`.so` text 170635（−1.1%）；`ldd` 无第三方；`make smoke-httpclient` `ok get/conc/post/refused/https/body/stress/keepalive`；`make -C stlib/tests run` 全绿
- Android：arm64-v8a / x86_64 均 `libmthread.so` + `asm.o` 导出无前缀符号 + `.note.GNU-stack`；NEEDED 仅三个系统库；`stlib/libst.so`、apps、unittest 的 NEEDED 同样干净
- GitHub Actions 可跑 Android 构建（`build-android.yml` 只编译；`0f192b5` 时验证）

## 偏差（相对原文）

1. **没有 P3**：Windows（MinGW/Fibers/WSAPoll/IOCP/句柄映射）整段不实现，阶段号保留 P4。
2. **D7 只改 `app/st_sys.h` 的 `HOOK_SYSCALL`**：`src/st_sys.cc` 的 ENOSYS 分支未动（避免与执行中的 plan/09 交叉）。
3. **`context_make` malloc 失败返回 −1**（原文无此处理）。
4. **`.note.GNU-stack` 加在所有 ELF asm.S**（含 Linux 上 text 为空的）。
5. **`make android` 同时构建 stlib**；Android `.so` 链接行多 `$(ST_LDLIBS)`。
6. **非 x86 不再强加 `-m32/-m64`**；不引入 `ST_EXE`。
7. **httpclient 日志 `LLOG_CRIT`**（`LLOG_ERR` 打 stdout 会与 curl 输出混淆）；fd 泄漏检查为结束前 `fcntl` 扫描 0..255，>32 失败；不做 IPv6；不用 keepalive 枚举。
