# archive-plan-foundation-build · 任务（已完成）

## 1. stlib 绿基线

- [x] 1.1 修复 6 处 `ucontext/st_def.h` → `st_def.h`（验证：`g++ -fsyntax-only` stlib 全过）
- [x] 1.2 修复 `__THREAD` → `__thread`（验证：同上，`-std=c++98` 零 error）
- [x] 1.3 四个 stlib 测试 Linux + macOS 编译运行通过（验证：`make test` 输出 ALL STLIB TESTS PASSED）

## 2. 构建系统

- [x] 2.1 新增 `make.inc` 公共开关（验证：五处 makefile include 同一份）
- [x] 2.2 建立根 `makefile`（验证：`make` / `make lib` / `make clean` 行为正确）
- [x] 2.3 `src/makefile` 的 `LIB_O` 按真实文件重写（验证：`make -C src -n` 无 No rule 错误）
- [x] 2.4 定义 `libmthread.a`/`.so` 组成与系统库（验证：`otool -L` / `ldd` 仅系统库）

## 3. 风格与决策落地

- [x] 3.1 D1：`.clang-format` `Standard: Latest` → `Cpp03`，文档措辞改「本仓库 style」（验证：`make format-check` 白名单内通过）
- [x] 3.2 D2：移除 gperftools gitlink，tcmalloc/profiler 默认关（验证：`git ls-files -s thirdparty` 无 160000 条目）
- [x] 3.3 D5：移除 Bazel 残留（验证：`WORKSPACE` 不存在）
- [x] 3.4 D6：补 `COPYRIGHT` 与 `thirdparty/readme.md` 来源说明（验证：文件存在且提及 Russ Cox MIT）

## 4. 仓库卫生

- [x] 4.1 补 `.gitignore` 并取消跟踪 `.DS_Store`、历史产物（验证：`make clean` 后 `git status --porcelain` 为空；`memcache.pcap` 有意保留）

## 遗留 / 延期

- `src/` 恢复、符号拆分、apps/tests 修复分别由 02/03/04 承接（见 design.md 移交表）
