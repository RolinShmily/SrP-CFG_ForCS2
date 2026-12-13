import type { MetaFunction } from "react-router";
import { Link } from "react-router";

import { DownloadSections } from "@/components/download-sections";
import { useI18n } from "@/context/i18n-context";
import { pageMeta } from "@/lib/console/seo";

export const meta: MetaFunction = () =>
  pageMeta({
    title: "下载中心 | SrP-CFG",
    description: "下载 SrP-CFG Windows 桌面工作台（Setup 安装版 / ZIP 便携版）与四套独立 CS2/CS:GO 内容包。",
    path: "/download/",
  });

export default function DownloadRoute() {
  const { t } = useI18n();

  return (
    <div className="mx-auto max-w-6xl px-4 py-10 sm:px-6 sm:py-14">
      <DownloadSections standalone />

      <div className="mt-10 flex items-center justify-between rounded-xl border border-line bg-surface/60 px-5 py-4 text-xs text-dim">
        <span>{t.home.consoleSubtitle}</span>
        <Link
          to="/console"
          prefetch="intent"
          className="ml-4 shrink-0 font-medium text-cs-orange transition hover:text-amber-300"
        >
          {t.nav.console} →
        </Link>
      </div>
    </div>
  );
}
