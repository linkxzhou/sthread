# archive-plan-foundation-build · 设计与落地记录

## 关键决策（原 plan/README 决策点）

| 决策点 | 结论 |
| --- | --- |
| D1 `.clang-format` 基线 | (a) 保留 LLVM + `m_x_`，`Standard: Latest` → `Cpp03`；文档不再声称 Google Style |
| D2 `thirdparty/gperftools` | (a) 移除 gitlink（无 `.gitmodules` 的坏 submodule 指针），tcmalloc/profiler 默认关 |
| D5 Bazel | (a) 移除残留（`WORKSPACE`、`stlib/ucontext/BUILD`、空 `build.bzl`），构建只用 makefile |
| D6 第三方示例定性 | (a) 补 Russ Cox `COPYRIGHT`；不代选本仓库 LICENSE；不删 `stlib/tests/ucontext/` 与 `stlib/tiny/`（tiny 后在 06 D1 删除） |

## 与计划的偏差（落地时实测）

1. `ucontext/st_def.h` 笔误实际 6 处（不止计划的 3 处）；改为同目录裸文件名 `"st_def.h"` 而非 `"stlib/st_def.h"`。
2. 新增 `make.inc`（计划没有）：5 个 makefile 需要同一套开关。
3. 根 `makefile` 默认目标是 `stlib` 而非 `lib`（当时 `src/` 编不过；后续已改）。
4. `clang-format` 检查范围非全库：全量格式化会产生淹没性 diff（http_parser 2399 处、asm.S 982 处），改为 `FORMAT_SRC` 白名单，实际格式化量 6 文件 15 增 14 删。
5. `-m32`/`-m64` 仅在 x86 追加：arm64 上 clang 报 `unsupported option '-m64'`。
6. 顺手卫生：13 个源文件可执行位 `100755`→`100644`；`tests/Makefile` 硬编码的 `-ltcmalloc -lprofiler -fsanitize=address` 改走 `make.inc` 开关。

## 验证方式

```bash
for f in stlib/tests/*.cc; do g++ -std=c++98 -fsyntax-only -I. "$f"; done
make test                       # ALL STLIB TESTS PASSED
make stlib && ls -l stlib/libst.a stlib/libst.so
make -C src -n                  # LIB_O 只引用存在的源
make && make clean && git status --porcelain   # 应为空
make format-check CLANG_FORMAT=clang-format-18
```

注意：`stlib/st_test.h` 当时 `StTester` 断言失败打印 `[FAILED]` 后 `exit(0)`，退出码恒 0 不能单独作判据；`make test` 的 run 目标以「退出码 0 + 无 `[FAILED]` + 有 `==== PASSED n tests`」三条件判定（已用故意失败断言验证过非 0 返回）。该语义在 plan/04 中改为 `exit(1)`。

## 移交后续阶段的问题（当时口径）

| # | 问题 | 去向 |
| --- | --- | --- |
| L1 | `src/` 编译不过：旧名无定义、`Stack`/`STACK`/`eThreadType` 未声明 | 02 |
| L3 | `stlib/ucontext` 无 arm64 分支，Apple Silicon `make stlib` 编不过 | 02（后续已落地 `NEEDARM64CONTEXT`） |
| L5 | `st_epoll.h` 两处硬错误 | 03 |
| L6 | `src/st_sys.h` 与 `app/st_sys.h` 同名 `extern "C"` 符号冲突 | 03（D4） |
| L9 | `tests/Makefile` target 对不上真实文件 | 04 |
| L10/L11 | 无 LICENSE；readme 构建说明失真 | 05 |
