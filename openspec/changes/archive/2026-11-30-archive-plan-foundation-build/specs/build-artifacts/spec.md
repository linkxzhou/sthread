## ADDED Requirements

### Requirement: stlib 绿色基线

`stlib/` 四个测试（`st_buffer_test` / `st_hash_list_test` / `st_heap_test` / `st_heap_timer_test`）SHALL 在 Linux 与 macOS 上编译并运行通过，`-std=c++98` 下零 error。

#### Scenario: stlib 测试运行

- **WHEN** 执行 `make test`（stlib/tests）
- **THEN** 四个测试退出码 0 且输出 `ALL STLIB TESTS PASSED`

### Requirement: 根构建入口

仓库根 SHALL 提供 `makefile` 使「到当前目录下执行 `make`」成立；`make lib` 产出 `libmthread.a` / `.so`，`make clean` 后 `git status` 干净。

#### Scenario: 根 make 可用

- **WHEN** 在仓库根执行 `make` 与 `make lib`
- **THEN** stlib 测试目标与库产物目标均可完成，无 `No rule to make target` 错误

### Requirement: 零第三方运行时依赖

`libmthread.a` / `.so` SHALL 不链接任何第三方库；gperftools（tcmalloc/profiler）与 ASan 只能是默认关闭的开发期开关（`make.inc`）。

#### Scenario: 产物依赖检查

- **WHEN** 对 `libmthread.so` 执行 `ldd`（Linux）或 `otool -L`（macOS）
- **THEN** 只出现系统库

### Requirement: C++98 干净

库与 stlib SHALL 在 `-std=c++98` 下编译零 error，不使用 C++11 及以后的语言特性；`__thread`、`__builtin_expect` 等 GNU 扩展可用。

#### Scenario: C++98 语法检查

- **WHEN** 对 `stlib/tests/*.cc` 逐个执行 `g++ -std=c++98 -fsyntax-only -I.`
- **THEN** 全部零 error

### Requirement: 格式权威与隔离

代码风格 SHALL 以 `.clang-format`（LLVM 基线 + `m_x_` 命名，`Standard: Cpp03`）为唯一权威；格式化检查只覆盖本仓库自写代码（`FORMAT_SRC` 白名单），不做全库格式化。

#### Scenario: 格式检查

- **WHEN** 执行 `make format-check`
- **THEN** 白名单内文件通过；vendor 代码（`http_parser.c`、`asm.S` 等）不在检查范围

### Requirement: 构建开关集中

五个 makefile 的公共编译开关（`TRACE` / `DEBUG` / `ASAN` / `TCMALLOC` / `PROFILER`、`-m32`/`-m64` 仅 x86 追加）SHALL 集中在 `make.inc`，不散落重复。

#### Scenario: 开关复用

- **WHEN** 查看根 `makefile`、`src/makefile`、`stlib/makefile`、`tests/Makefile`、app 子目录 makefile
- **THEN** 均通过 include `make.inc` 获取统一开关，无各自硬编码副本
