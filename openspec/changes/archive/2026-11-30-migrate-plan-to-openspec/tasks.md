# 迁移任务清单

## 1. OpenSpec 基础设施

- [x] 1.1 `openspec init` 完成初始化（验证：`openspec/` 目录与 `config.yaml` 存在，schema 为 spec-driven）
- [x] 1.2 `openspec new change migrate-plan-to-openspec` 创建迁移变更（验证：`openspec list` 可见该变更）

## 2. 迁移 12 份已完成 plan 为归档变更

- [x] 2.1 `archive-plan-foundation-build` ← plan/01：proposal / specs / design / tasks 四件套落盘（验证：`openspec validate archive-plan-foundation-build --strict` 通过）
- [x] 2.2 `archive-plan-coroutine-scheduler` ← plan/02（验证：同上 strict 通过）
- [x] 2.3 `archive-plan-io-multiplexing-net` ← plan/03（验证：同上）
- [x] 2.4 `archive-plan-apps-tests-compat` ← plan/04 + regression-checklist（验证：同上）
- [x] 2.5 `archive-plan-docs-agents-readme` ← plan/05 + landing-notes（验证：同上）
- [x] 2.6 `archive-plan-stlib-refactor` ← plan/06（验证：同上）
- [x] 2.7 `archive-plan-src-refactor` ← plan/07（验证：同上）
- [x] 2.8 `archive-plan-apps-bench-dnsserver` ← plan/08（验证：同上）
- [x] 2.9 `archive-plan-cross-platform-android` ← plan/10（验证：同上）
- [x] 2.10 `archive-plan-apps-more-scenarios` ← plan/11（验证：同上）
- [x] 2.11 `archive-plan-performance-optimization` ← plan/12（验证：同上）
- [x] 2.12 全部归档：`openspec archive archive-plan-* -y --skip-specs`（验证：`openspec list --archived` 含 11 项）

## 3. plan/09 转为活跃变更

- [x] 3.1 `openspec new change fix-main-bugfix-cleanup`，proposal/design/tasks 记录目标边界、已完成阶段 A–C、未完成验收（验证：`openspec list` 可见）
- [x] 3.2 任务清单区分「已完成（勾选）」与「Linux 验收待办」（验证：tasks.md 同时含 `[x]` 与 `[ ]`）

## 4. specs 现状基线

- [x] 4.1 五个能力基线 spec 落盘：coroutine-scheduling / event-io-backend / client-api / build-artifacts / benchmark-regression（验证：`openspec validate --specs --strict` 通过）
- [x] 4.2 基线内容提炼自 plan/README 六条硬约束与 AGENTS.md 九条约定，含已知限制场景（验证：`openspec list --specs` 列出 5 项）

## 5. AGENTS.md 与全仓引用替换

- [x] 5.1 AGENTS.md 增加「计划与变更（OpenSpec）」治理准则章节（验证：章节含 install/init/new/validate/archive 五步）
- [x] 5.2 AGENTS.md 内 `plan/` 引用改为 openspec 路径，目录结构表增加 `openspec/`（验证：`grep -n "plan/" AGENTS.md` 无命中）
- [x] 5.3 readme.md / readme_en.md / stlib/README.md / 各 app README / reports / tests / scripts 注释中的 `plan/` 引用改为归档路径（验证：`grep -rn "plan/" --include="*.md" --include="*.cpp" --include="*.h" --include="*.sh" --include="*.py" . | grep -v openspec | grep -v .git` 仅剩 openspec 归档目录内部自述）

## 6. 删除 plan/ 并收口

- [x] 6.1 `openspec validate migrate-plan-to-openspec --strict` 通过（验证：退出码 0）
- [x] 6.2 删除 `plan/` 目录（验证：`ls plan/` 报不存在；`git status` 显示删除）
- [x] 6.3 全仓残留扫描为零（验证：`grep -rn "plan/"` 在仓库文档中无失效链接）

## Workflow follow-up

- 归档本迁移变更：`openspec archive migrate-plan-to-openspec -y --skip-specs`（文档迁移类，specs 已由 4.x 直建基线，delta 无额外需求）
