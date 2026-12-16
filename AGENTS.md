# 维护钩子

| 触发 | 同步动作 |
| --- | --- |
| 功能新增 / 行为变更 | 更新 `CHANGELOG.md` 未发布段；同步 `README.md` 与 `README.zh-CN.md` 三模块；更新 `docs/architecture.md` 或 `docs/design.md`；补充 `tests/` 对应样例 |
| 内容包（`content/`）条目新增或变更 | 同步对应 `catalog.json` 与 `content/srp-cfg/runtime/commands.cfg`（如适用）；核对 `content/srp-cfg/valve/settings.cfg` 基线覆盖；运行 `scripts/check_repository.py` 与 `tests/content/test_content_packages.py` |
| CLI / 参数 / API / JSON Schema / 外部网络契约变更 | 更新 `docs/reference.md` |
| 构建 / 测试流程变更 | 更新 `docs/development.md` |
| 依赖 / 第三方代码 / 资源变更 | 更新 `THIRD_PARTY_NOTICES`；前端生产依赖变更时通过 `website` 的 `licenses:collect` 校验许可收集 |
| 版本发布（tag） | 同步根 `CMakeLists.txt` 的 `SRP_APP_VERSION` 与 `CHANGELOG.md` 归档（含双语摘要）；运行 `scripts/extract_changelog.py --check` |
| 根目录入口文件/目录或资产位置变更 | 更新双语 README 路由链接、本文件、`.github/workflows/` 路径 |
| workflow 新增 / 触发变更 | 更新本文件与 `docs/development.md` 工作流分工 |
| `tests/` 结构或样例变更 | 更新本文件与 `.github/workflows/test.yml` 路径 |
| `/console` 上游数据或脚本变更 | 同步 `website/scripts/console/README.md`；运行 `tests/console/` 与 `website/scripts/console/validate.py` |

## 备注

- 不设 `publish.yml`：无 npm / PyPI 包分发。
- 不设 `CODE_OF_CONDUCT.md` 与 PR 模板：暂无社区治理需求。
- 独立内容包仅由 `deploy.yml` 分发至 `cfg.srprolin.com`，`release.yml` 仅发布桌面端软件制品。
