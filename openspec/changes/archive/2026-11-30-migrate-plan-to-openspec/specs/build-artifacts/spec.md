## ADDED Requirements

### Requirement: 唯一交付物

仓库 SHALL 交付 `libmthread.a` 与 `libmthread.so`（仓库根目录），使用方只需链接其中一个；`src/*.cc` 不直接被使用方编译。

#### Scenario: make lib 产出

- **WHEN** 执行 `make lib`
- **THEN** 仓库根出现 `libmthread.a` / `libmthread.so`，`make clean` 后工作区无残留产物

### Requirement: 零第三方运行时依赖

`libmthread.a` / `.so` SHALL 不链接任何第三方库：Linux/macOS 只依赖 `-lpthread -ldl` 对应系统库，Android 仅 `-ldl`（pthread 在 bionic）。

#### Scenario: 依赖检查

- **WHEN** 对产物执行 `ldd`（Linux）或 `otool -L`（macOS）
- **THEN** 输出只含系统库；gperftools/ASan 仅为默认关闭的开发期开关

### Requirement: C++98 与语言约束

库代码 SHALL 在 `-std=c++98` 下零 error：禁止 C++11 及以后特性（`auto`、`nullptr`、右值引用等）；`__thread`、`__builtin_expect` 等 GNU 扩展可用；回调用 `NewStClosure`。

#### Scenario: C++98 编译

- **WHEN** 以 `-std=c++98`（可加 `-pedantic`）编译库与 stlib 测试
- **THEN** 零 error 零 warning 阻塞

### Requirement: 双平台可编译

Linux（g++/clang，epoll）与 macOS（clang++，kqueue，含 Apple Silicon arm64 真实 ucontext/asm）SHALL 均可编译通过全量目标。

#### Scenario: 双平台三件套

- **WHEN** 在两个平台分别执行 `make lib`、`make test`（stlib）、`make -C tests run`
- **THEN** 均通过（Linux `st_context_unittest` 64KiB makecontext 栈 SIGABRT 为已知限制，单独记录）

### Requirement: 平台抽象集中

平台选择 SHALL 集中于 `stlib/st_platform.h`（编译期宏）与 `make.inc`（`$(CC) -dumpmachine` 推导）；新平台接入只需扩展这两处，不引入 boost.context 等第三方上下文库。

#### Scenario: Android 交叉编译

- **WHEN** `make android ABI=arm64-v8a API=21`（NDK，只编译）
- **THEN** 产出对应架构的 `libmthread.so`，NEEDED 仅系统库；`armeabi-v7a` 在编译前被拒绝

### Requirement: 代码风格权威

代码格式 SHALL 以 `.clang-format`（LLVM 基线 + `m_x_` 成员命名）为唯一权威，`make format-check` 覆盖仓库自写代码白名单（`FORMAT_SRC`），非声明 Google Style。

#### Scenario: 格式检查

- **WHEN** 执行 `make format-check`
- **THEN** 白名单内文件零偏差；vendor 代码（http_parser、libtask asm）不在范围内

### Requirement: 测试框架自带

测试 SHALL 使用自带 `stlib/st_test.h` / `st_test.cc`（仅测试构建，不进 libmthread），不引入 gtest；断言失败 SHALL 以非零退出码结束以便 CI 判定。

#### Scenario: 断言失败可判定

- **WHEN** 测试中插入一个失败断言并运行
- **THEN** 测试进程退出码非 0
