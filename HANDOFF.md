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
- 基线构建（旧孤儿分支 `build/win64-portable` 上的 workflow）run `49331923143` 在与下列相同的 Release 依赖问题出现前已取消；不再产出基线产物。
- 首次 `custom/win64` CI（run `49335496178`，commit `d676294`）：门禁、扫描、prepare 全部通过，Release 编译因只准备了 Debug 依赖而失败（LNK1181 / LNK2038）。修复见 `20261215-0002`。
- 已移除 prepare 的 `skip-release`，并把 prepare 参数加入缓存 key。第二次 CI（run `49361717764`，commit `8d7a088`）门禁/扫描通过，但 prepare 构建 Release 版 breakpad 时缺少 ATL 头文件（`atlbase.h`/`atlcomcli.h`）失败。修复见 `20261215-0003`。
- 第三次 CI（run `49371877507`，commit `4a1c816`）安装 ATL 后仍失败：ATL 落在默认 14.52 工具集，编译用 14.44 工具集，breakpad 仍找不到 ATL 头文件。修复见 `20261215-0004`。
- 第四次 CI（run `49378965744`，commit `3f9fd7f`）：Docs gate/Secret scan/Decide build 通过，prepare 成功（Release 依赖已完整准备），但 build 在恢复缓存时失败。缓存压缩包 11,593,560,924 字节，超过免费 10 GB 缓存额度，GitHub caches API 返回 0，`fail-on-cache-miss` 导致 job 失败。修复见 `20261215-0005`。
- 第五次 CI（run `49420907946`，commit `712df57`）：单 job 的 prepare 成功（2 小时 43 分），但 `Configure and build` 因 C: 盘空间耗尽失败（`No space left on device`）。原因是合并 job 时遗漏了上游的 `libraries_prune.sh` 清理步骤。修复见 `20261215-0006`。
- 第六次 CI（run `49447801365`，commit `18ecebf`）：prepare 成功，prune 后 C: 剩 45 GB；`Configure and build` 在 Telegram.vcxproj 因 MSVC 并行编译 PCH 内存耗尽失败（`C3859`/`C1076`/`PCH: Unable to commit memory`）。修复见 `20261215-0007`。
- 已改为只构建 `Telegram` 目标（同上游 release build.bat），并追加 `/p:CL_MPCount=2` 限制并行编译，job 超时调到 355 分钟；新的 CI 运行待推送后记录。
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
- **缓存注意**：曾尝试把 `TBuild/ThirdParty` 与 `TBuild/Libraries` 作为 actions/cache 在 prepare/build 之间传递；成功准备的缓存压缩包约 11.59 GB，超过 GitHub 免费 10 GB 配额，build 的 `fail-on-cache-miss` 因此失败。当前改为单个 Windows job 内顺序执行 prepare + configure + build（不依赖缓存），耗时数小时，job 超时 350 分钟。若后续要恢复缓存，必须把缓存压到 10 GB 以内并验证，同时记录变更。
- 产物保留 7 天；下载后保存到本地 `dist/`（已被 `.gitignore` 忽略）。
- Windows 运行：解压 `Telegram-portable-x64.zip`，运行 `Telegram-portable-x64/Telegram.exe`。`TelegramForcePortable/` 是便携模式标记，账号数据保存在该目录；首次运行有 SmartScreen 未签名提示，属预期。

## 最近提交与构建

- 最近变更记录：[20261215-0007 限制编译并发以缓解 Release 构建内存耗尽](docs/changes/20261215-0007-limit-compiler-memory.md)
- onboarding 提交：`d676294`（门禁、扫描、workflow、流程文档与本交接文档）。
- 修复提交：`8d7a088`（Release 库）、`4a1c816`（ATL 尝试）、`3f9fd7f`（SKIP_DUMPSYMS）、`712df57`（单 job）、`18ecebf`（磁盘清理）与 0007 对应的新提交（用 `git log -1` 查看）。
- CI 历史：run `49335496178` 失败（缺 Release 库）；run `49361717764` 失败（缺 ATL）；run `49371877507` 失败（ATL 工具集不匹配）；run `49378965744` prepare 成功但缓存超限导致 build 失败；run `49420907946` prepare 成功但磁盘耗尽；run `49447801365` prepare 成功但 PCH 内存耗尽；最新运行待记录。
- 基线构建 run `49331923143` 已取消；不使用其产物。

## 待办与已知问题

- [ ] 推送 `20261215-0007` 修复提交，确认门禁/扫描通过，单 job 内完成 Release prepare、清理、编译、打包成功（耗时数小时）。
- [ ] 成功后下载产物、校验 x64/便携目录/SHA256，补写记录与本文。
- [ ] 如构建耗时接近超时，评估裁剪缓存或拆分步骤的方案，并按流程记录。
- [ ] 删除旧孤儿分支 `build/win64-portable`。
- [ ] （可选，需在 GitHub 网页操作）为 `custom/win64` 开启分支保护并启用 secret scanning / push protection。
- [ ] （建议）构建稳定后吊销此前在对话中暴露的 PAT，并重新生成仅用于本地操作的 token。

## 规则摘要

- 每次修改 = 一个 commit = 代码/配置 + `docs/changes/` 记录 + `HANDOFF.md` 更新。
- 文档门禁逐 commit 检查；上游提交（`origin/dev` 祖先）跳过；merge 提交按第一父提交差异检查，同样要更新文档。
- 凭据绝不入库、不打日志、不进产物；workflow 只用 `contents: read`，不使用 PAT。详细规则与命令见 `docs/PROCESS.md`。
