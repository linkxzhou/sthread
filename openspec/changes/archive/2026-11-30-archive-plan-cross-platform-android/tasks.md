# archive-plan-cross-platform-android · 任务（已完成）

## 1. P0 平台抽象

- [x] 1.1 `st_platform.h` + `make.inc` dumpmachine 推导（验证：三元组映射正确）
- [x] 1.2 `context_make` 失败返回 −1（验证：无空指针继续）
- [x] 1.3 D7 hook 静态链接回退（验证：dlsym 失败走 `::name`）

## 2. P1 httpclient

- [x] 2.1 `app/st_httpclient` + smoke 脚本 + 单测（验证：`make smoke-httpclient` 全绿）
- [x] 2.2 CI 接入阻塞 smoke（验证：`_build.yml` 生效）

## 3. P2 Android

- [x] 3.1 ELF 符号名与 `.note.GNU-stack`（验证：链接零警告）
- [x] 3.2 `make android`（arm64-v8a/x86_64，API 21，只编译）（验证：NDK 产物 NEEDED 仅系统库）
- [x] 3.3 `build-android.yml`（验证：Actions 只编译绿）

## 4. P4 文档

- [x] 4.1 readme/readme_en/AGENTS 同步（验证：文档与目标一致）

## 遗留 / 延期

- Windows、模拟器、armeabi-v7a/x86 → 不做
