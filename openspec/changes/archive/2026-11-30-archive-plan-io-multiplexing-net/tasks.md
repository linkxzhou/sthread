# archive-plan-io-multiplexing-net · 任务（已完成）

## 1. epoll/kqueue 头修复

- [x] 1.1 `st_epoll.h`：`m_file_events_`→`m_file_`、guard、`<fcntl.h>`（验证：语法检查零 error）
- [x] 1.2 `st_kqueue.h`：guard、`<fcntl.h>`（验证：同上）

## 2. D4 符号拆分

- [x] 2.1 框架超时 API → `st_*`（`src/st_sys.*`，9 函数）（验证：头/实现名对齐）
- [x] 2.2 hook POSIX API → `sys_*`（`app/st_sys.*`，17 函数）（验证：同链无冲突）
- [x] 2.3 对外 API 名保持不变（验证：`app/st_c.h` 五个符号签名未动）

## 3. 调度与连接

- [x] 3.1 `StEventSchedule` 构造初始化 + `Reset()` 失败路径（验证：NULL 断言）
- [x] 3.2 `src/st_manager.h` 转发 `st_sys.h`（验证：无幽灵头）

## 4. 产出

- [x] 4.1 `libmthread.a` / `.so` 在本机产出（验证：`make -C src` 绿；`otool -L` 仅系统库）
- [x] 4.2 arm64 stub 过渡可链接（验证：Apple Silicon 链接零 error）

## 遗留 / 延期

- L4 keepalive 枚举修复 → 04（已修）
- 回环运行时测试、Linux CI → 04/08
- arm64 真实 asm → 后续落地（已完成于 09 之前的 keepalive 分支）
