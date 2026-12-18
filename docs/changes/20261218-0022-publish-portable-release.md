# 20261218-0022 发布可下载的 Windows 便携版 Release

## 变更摘要

用户反馈构建包下载不到（需求 R-014）。此前构建包只上传为 GitHub Actions artifact，下载需要登录 GitHub；随后两次纯文档提交的运行没有产物，在最新运行中找不到可下载文件。为此发布公开 GitHub Release `win64-portable-20261217`，把成功构建 run `49869185300` 的原始便携包和 `SHA256SUMS.txt` 作为直接下载附件，并更新需求台账、流程文档和交接文档。未修改源码、workflow 或构建产物。

## 修改内容

- 发布公开 Release（GitHub 外部操作，不进入 git 历史）：
  - Release：`win64-portable-20261217`（ID `488008531`），页面 https://github.com/oupengfei/tdesktop/releases/tag/win64-portable-20261217，2026-12-18T14:23:47Z 发布，非草稿、非预发布。
  - 标签指向构建源 commit `8dddc8bab205ee64325551c5236579217a73a294`（构建运行 `49869185300`）。
  - 附件 `Telegram-portable-x64.zip`（asset ID `901520276`，109,413,004 字节，SHA256 `8751aa26a605fd180cd4a6d992c5b42f855c3a5206f9a6b559b92edfa5af1a2e`）。
  - 附件 `SHA256SUMS.txt`（asset ID `901520188`，93 字节），内容与 zip 校验值一致。
  - Release 说明包含源码 commit、构建 run、Xray 版本、包内容、运行方式和校验方法。
  - 没有把二进制加入 git；未重新编译，附件就是 run `49869185300` 下载并校验过的原始 zip。
- `docs/REQUIREMENTS.md`：新增 R-014（开发状态已开发、完成状态已完成、验收状态待验收），明细记录原始要求、背景、验收要点、Release 证据；更新台账更新记录和说明。
- `docs/PROCESS.md`：在编译/产物要求中补充用户下载方式——Actions artifact 需要 GitHub 登录且纯文档运行没有产物，面向用户的直接下载使用公开 Release 附件并记录到需求台账与 `HANDOFF.md`。
- `HANDOFF.md`：增加直接下载入口、当前状态、需求台账摘要、待办和最近变更记录；记录附件大小、SHA256 与标签指向的源码 commit。
- 本提交不含代码、构建配置、凭据或二进制文件。

## 验证

- 本地：需求台账 R-001–R-014 状态表和明细齐全；门禁脚本单测 12/12、`check_tracked_paths.py`、YAML 解析和逐提交文档门禁通过；本提交 `build-needed` 为 `false`。
- Release 校验：
  - 通过 GitHub API 确认 Release 已发布、非草稿/非预发布，两个附件状态均为 `uploaded`；
  - API 返回的附件 digest 与本地一致：zip 为 `sha256:8751aa26a605fd180cd4a6d992c5b42f855c3a5206f9a6b559b92edfa5af1a2e`；
  - 不带认证的 HTTP HEAD 访问 Release 页面返回 200；不带认证访问 zip 下载地址返回 200，`Content-Length` 为 109,413,004，`Content-Type` 为 `application/octet-stream`；
  - 远端标签 `refs/tags/win64-portable-20261217` 指向 `8dddc8bab205ee64325551c5236579217a73a294`。
- CI：本提交是纯文档修改，预期 Docs gate / Secret scan 通过、`Decide build` 为 `false`；结果由推送后的运行提供，不产生新构建或新 artifact。
- 需求验收：R-014 保持“待验收”，等待用户实际点击 Release 附件确认可下载。

## 影响与回滚

- 影响：用户可直接从公开 GitHub Release 下载便携包，无需登录 GitHub；构建包在 Actions artifact 保留期（至 2026-12-23）结束后仍可通过该 Release 获取。除新增公开 Release 和需求/流程/交接文档外无仓库文件变化。
- 风险：Release 附件公开可见；包仍为未签名构建，Windows 可能提示 SmartScreen。若需要私密分发，应改用未公开的方式，但当前 fork 本身为公开仓库。
- 回滚：本提交可 `git revert` 回退文档；Release 和标签需要在 GitHub 上手动删除（或经 API 删除 Release/标签），删除后用户将失去免登录下载入口。

## 关联需求

- 新增 R-014“构建产物可直接下载”；关联 R-001（构建与产物）。

## 关联提交

- 本提交为 docs-only 提交；附件来自 run `49869185300`（源 commit `8dddc8b`），构建与产物校验见 [20261217-0020](20261217-0020-verify-vless-build.md)。
