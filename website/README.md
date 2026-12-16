# SrP-CFG 官网与 `/console` 指令站

SrP-CFG 的前端子项目，基于 React 19、TypeScript、React Router 8（`ssr: false` + 构建期预渲染）、Tailwind CSS 与 Pagefind，构建产物输出至 `website/build/client`，随根目录 Cloudflare Worker（`worker/index.ts`、`wrangler.toml`）统一部署至 [`cfg.srprolin.com`](https://cfg.srprolin.com/)。

## 环境要求

- Node.js ≥ 22 与 pnpm 11.3（根目录执行 `pnpm install --frozen-lockfile --ignore-scripts`）
- Python 3.12+（用于 `/console` 数据校验、索引构建与内容包打包）

## 常用命令

在根目录通过 workspace filter 运行（或在 `website/` 下直接运行 `pnpm <script>`）：

```bash
# 本地开发（自动准备 /console 索引与 sitemap）
pnpm --filter srp-cfg-website dev

# 类型检查与单元测试
pnpm --filter srp-cfg-website lint
pnpm --filter srp-cfg-website test
pnpm --filter srp-cfg-website console:test

# 生产构建（预渲染静态页 + Pagefind 分片索引）与本地预览
pnpm --filter srp-cfg-website build
pnpm --filter srp-cfg-website preview

# 收集前端生产依赖许可到 website/public/third-party-licenses.txt
pnpm --filter srp-cfg-website licenses:collect
```

本地预览需要模拟线上内容包下载时，可在仓库根目录先打包内容包：

```bash
python3 scripts/package_content.py --output website/public
```

## 相关文档

- 架构、Worker 分发接口与 `/console` 管线：[`../docs/architecture.md`](../docs/architecture.md)
- 本地开发、验证门禁与部署工作流（`test.yml` / `deploy.yml` / `update.yml`）：[`../docs/development.md`](../docs/development.md)
- 外部网络契约与内容包清单协议：[`../docs/reference.md`](../docs/reference.md)
- `/console` 数据流水线、翻译与校验规范：[`scripts/console/README.md`](scripts/console/README.md)
