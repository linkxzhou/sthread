## ADDED Requirements

### Requirement: 测试代码不进产物

`stlib/st_test.{h,cc}` SHALL 仅用于测试构建，`st_test.o` 不得编入 `libmthread.a`/`.so` 或 `libst.a`；公开头不得 include `st_test.h`。

#### Scenario: 产物无测试符号

- **WHEN** 对 `libmthread.a` 执行 `nm` 查找 `StTester` 相关符号
- **THEN** 无命中；`src/st_public.h` 无 `st_test.h` include

### Requirement: 线程局部缓存正确

`stlib` 内的 IP 解析缓存与日志缓冲 SHALL 使用线程局部存储（`__thread`）且时间转换用 `localtime_r`，多线程互不串扰。

#### Scenario: 并发日志与地址解析

- **WHEN** 多线程同时打日志并解析 `StNetAddr`
- **THEN** 输出不交错破坏、解析结果不互串

### Requirement: 容器节点所有权明确

`StHashList::HashRemove` SHALL 返回摘除的节点指针（调用方负责释放），不得哑元丢弃；`~StBufferPool` SHALL 释放全部缓冲节点无泄漏。

#### Scenario: 池析构泄漏检查

- **WHEN** 构造-使用-析构 `StBufferPool` 后用 ASan/泄漏检查运行
- **THEN** 零泄漏

### Requirement: 堆算法正确

`StHeap` 的上浮/下沉 SHALL 满足堆性质；删除未启动定时器（值 0）SHALL 被跳过不触发。

#### Scenario: 堆基准测试

- **WHEN** 运行 `st_heap_test`（bench N=1e5）
- **THEN** 结果有序且 push≈9479us / pop≈43042us 量级（无 O(n²) 退化）

#### Scenario: 未启动定时器不触发

- **WHEN** timer 值为 0（未启动）时调用 `CheckExpired`
- **THEN** 跳过该节点，不误触发

### Requirement: 无死代码残留

已确认无调用的宏、类型、函数 SHALL 从 stlib 移除（`ST_MAXTIME` 族、`LOGA` 族、空 singleton 宏、BSD `TAILQ_*`、`ApiResize`、`StFiredEvent.data[]`、`stlib/tiny/`、`stlib/ucontext` 冗余文件）。

#### Scenario: grep 清零

- **WHEN** grep 上述符号与文件
- **THEN** 零命中（`stlib/tests/ucontext/` 参考样例保留除外）
