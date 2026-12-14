# 交接文档 — mytele-win

本文件随每次修改更新。CI 门禁要求每个 commit 同时更新本文件和 `docs/changes/` 下的记录。

## 项目与分支

| 项目 | 值 |
| --- | --- |
| 仓库（fork） | `oupengfei/tdesktop` |
| 工作分支 | `custom/win64` |
| 上游基线 | `telegramdesktop/tdesktop` tag `v7.5.3`，commit `2ace1e894515be4cf8c9e9c69347346404effe42` |
| 本地工作区 | `/home/ubuntu/dsh/个人通信/mytele-win` |
| 构建平台 | GitHub Actions：`ubuntu-latest` 跑门禁/扫描，`windows-latest` 编译 |
| 目标产物 | `Telegram-portable-x64.zip`（x64 Release，便携模式，未签名） |

## 新会话上手顺序

1. `cd /home/ubuntu/dsh/个人通信/mytele-win && git status --short --branch && git log --oneline -5`
2. 阅读 `docs/PROCESS.md` 的约束与步骤；本文是其状态快照。
3. 凭据只在本地 `.secrets/gh-token`（已被忽略，权限 600）；`.git-askpass.sh` 供 git 推送使用。绝不要把 token 内容写进仓库、命令输出或交接文档。
4. 按用户需求修改代码/配置，然后按 `docs/PROCESS.md` 新建/更新变更记录与本文，提交并推送。
5. 推送后等待 GitHub Actions：先 `Docs gate` / `Secret scan`，再按需触发 Windows 构建；成功后下载 artifact 到 `dist/` 校验，并把 run ID、SHA256 补写进变更记录和本文（单独文档提交）。
6. 本机没有 `gh` CLI；使用 `.secrets/gh-token` + GitHub REST API 查询运行、下载 artifact。创建/推送 commit 用 git 即可。
7. 本地不编译，不安装/调用 Visual Studio 或 cmake。

## 当前状态（2026-12-15）

- 已建立治理流程、文档门禁、凭据扫描与 `custom/win64` 构建工作流；该变更的对应记录见下方“最近变更”。
- 已删除本分支上的全部上游 workflow 文件，只保留 `.github/workflows/client.yml`，避免 push 到 `custom/win64` 时误触发上游构建/测试。
- 基线构建（旧孤儿分支 `build/win64-portable` 上的 workflow）run `49331923143` 仍在进行中，目标为上游 v7.5.3；完成后下载并记录基线产物。
- 尚无客户端功能改动，等待第一项具体需求。
- 旧孤儿分支 `build/win64-portable` 在确认新流程可用后删除。

## 构建与产物

- 触发：push 到 `custom/win64`、指向 `custom/win64` 的 PR、手动 `workflow_dispatch`。
- Jobs：
  - `Docs gate`：逐提交检查变更记录与 `HANDOFF.md`，并先跑门禁脚本单元测试。
  - `Secret scan`：固定版本 gitleaks（v8.30.1，校验和验证）+ 禁止跟踪路径清单。
  - `Decide build`：非文档文件有改动或手动触发时为 `true`。
  - `Prepare libraries` / `Build portable package`：仅在前述检查通过且需要编译时运行。
- 源码：直接构建本 fork 当前 commit；`BUILD-INFO.txt` 写入源仓库、commit SHA、workflow run。
- **缓存注意**：Actions cache 按分支隔离，旧孤儿分支的第三方库缓存不能在 `custom/win64` 复用；`custom/win64` 第一次 prepare 是冷构建，完成后缓存供后续使用。`prepare` 与 `build` 各有 350 分钟上限。
- 产物保留 7 天；下载后保存到本地 `dist/`（已被 `.gitignore` 忽略）。
- Windows 运行：解压 `Telegram-portable-x64.zip`，运行 `Telegram-portable-x64/Telegram.exe`。`TelegramForcePortable/` 是便携模式标记，账号数据保存在该目录；首次运行有 SmartScreen 未签名提示，属预期。

## 最近提交与构建

- 最近变更记录：[20261215-0001 客户端变更治理与文档门禁](docs/changes/20261215-0001-client-change-governance.md)
- 当前 onboarding 提交包含门禁脚本、扫描、workflow、流程文档与本交接文档；提交 SHA 用 `git log -1` 查看（提交后才产生）。
- 本分支首次 CI 运行状态：待推送后记录（run 链接与结果补写于此）。
- 基线构建：run `49331923143`（旧 `build/win64-portable` 分支的 v7.5.3 构建），状态 `in_progress`，完成后补充 SHA256。

## 待办与已知问题

- [ ] 等基线 run `49331923143` 结束，下载并校验产物，记录 SHA256。
- [ ] 推送 onboarding 提交，确认 `Docs gate`、`Secret scan` 通过，Windows 构建启动并成功（首次冷缓存较慢）。
- [ ] 成功后下载产物、校验 x64/便携目录/SHA256，补写记录与本文。
- [ ] 删除旧孤儿分支 `build/win64-portable`。
- [ ] （可选，需在 GitHub 网页操作）为 `custom/win64` 开启分支保护并启用 secret scanning / push protection。
- [ ] （建议）构建稳定后吊销此前在对话中暴露的 PAT，并重新生成仅用于本地操作的 token。

## 规则摘要

- 每次修改 = 一个 commit = 代码/配置 + `docs/changes/` 记录 + `HANDOFF.md` 更新。
- 文档门禁逐 commit 检查；上游提交（`origin/dev` 祖先）跳过；merge 提交按第一父提交差异检查，同样要更新文档。
- 凭据绝不入库、不打日志、不进产物；workflow 只用 `contents: read`，不使用 PAT。详细规则与命令见 `docs/PROCESS.md`。
