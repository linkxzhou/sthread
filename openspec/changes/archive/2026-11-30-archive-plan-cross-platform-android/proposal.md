# archive-plan-cross-platform-android

归档原 `plan/10-cross-platform-android-httpclient.md`：平台抽象层 + Android NDK 交叉编译 + `st_httpclient` 样例。状态：**已完成**（P0–P2、P4；Windows/模拟器/armv7 不做）。

## Why

仓库平台选择散落且只实测过 Linux/macOS；需要集中式平台抽象（`st_platform.h` + `make.inc` 自动推导），并把协程栈底座扩展到 Android（NDK），同时补一个真实 HTTP 客户端样例验证库的对外可用性。

## What Changes

- `stlib/st_platform.h` 平台宏集中；`make.inc` 用 `$(CC) -dumpmachine` 推导 `ST_OS`/`ST_ARCH`（先匹配 android 再 linux）
- ELF `setmcontext`/`getmcontext` 无 `_` 前缀导出；全部 ELF `asm.S` 末尾加 `.note.GNU-stack`（消可执行栈警告）
- `context_make` 在 `malloc` 失败时返回 −1；`make android ABI= API=`（只编译；仅 arm64-v8a/x86_64，armeabi-v7a 进编译前拒绝；无 NDK 环境变量时拒绝）
- `app/st_httpclient` 样例 + `scripts/smoke_httpclient.sh` + `make smoke-httpclient`（get/conc/post/refused/https/body/stress/keepalive）
- D7：静态链接下 hook 走「dlsym 失败则 `::name`」（只改 `HOOK_SYSCALL`）
- P4 文档：`readme.md`/`readme_en.md`/`AGENTS.md` 同步；体积 `.so` text −1.1% / `.a` −2.0%

## Capabilities

- **New Capabilities**: 无（并入 `build-artifacts` 平台抽象条目）
- **Modified Capabilities**: 无

## Impact

- `stlib/st_platform.h`、`stlib/ucontext/asm.S`、`stlib/st_context.cc`、`make.inc`、`makefile`、`app/st_httpclient`、`scripts/`、`.github/workflows/build-android.yml`（只编译）
