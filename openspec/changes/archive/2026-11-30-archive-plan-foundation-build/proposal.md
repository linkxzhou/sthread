# archive-plan-foundation-build

归档原 `plan/01-foundation-build-style.md`：让 `stlib/` 成为可编译、可运行、双平台、C++98 干净的绿色基线，并定义清楚 `libmthread` 到底是什么。状态：**已实现**（落地记录见 design.md）。

## Why

仓库处于未完成的重命名重构中间态，整棵源码树无法编译（`g++ -fsyntax-only` 在第一个 include 即失败）。`stlib/` 离可编译只差两个修复，是唯一可快速锚定为「绿色基线」的部分；`src/` 是重灾区且是 readme 承诺的唯一交付物来源。

## What Changes

- 修复 `stlib/` 的 include 路径笔误（`ucontext/st_def.h` → `st_def.h`，实际 6 处）与 `__THREAD` → `__thread` 宏笔误
- 建立根目录 `makefile` 与 `make.inc`（公共编译开关），`src/makefile` 的 `LIB_O` 按真实文件重写
- 定义 `libmthread.a` / `.so` 的目标组成与系统库依赖（`-lpthread -ldl`）
- `.clang-format` 决策 D1：保留 LLVM 基线 + `m_x_` 命名，`Standard: Latest` → `Cpp03`；文档措辞去「Google Style」
- 清理已跟踪二进制 / `.DS_Store`，补 `.gitignore`（D9）
- 移除 `thirdparty/gperftools` gitlink（D2），`-ltcmalloc` / `-lprofiler` 改默认关
- 移除 Bazel 残留（D5：`WORKSPACE`、`stlib/ucontext/BUILD`、空 `build.bzl`）
- 补 Russ Cox `COPYRIGHT` 与第三方来源说明（D6 许可部分）

## Capabilities

- **New Capabilities**: `build-artifacts`（构建产物定义、C++98、零第三方依赖、格式权威）
- **Modified Capabilities**: 无（历史批次，基线由本批建立）

## Impact

- `stlib/`、根 `makefile`、`make.inc`、`.clang-format`、`.gitignore`、`COPYRIGHT`、`thirdparty/readme.md`
- 当时未动 `src/`（留给 02/03）；`app/st_c.*` / `app/st_sys.*` 编进库但未做目录搬迁
