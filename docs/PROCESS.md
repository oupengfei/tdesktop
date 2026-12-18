# 客户端修改流程与约束

本文件是 `custom/win64` 分支的强制流程。开始任何修改前先读本文件、`HANDOFF.md` 和 `docs/REQUIREMENTS.md`（需求台账）。

## 六条硬约束

1. 每次修改都必须形成 commit；每次修改或故障修复都必须有变更记录。
2. 每次修改都必须更新交接文档 `HANDOFF.md`。
3. 变更记录和交接文档的更新由 CI 门禁逐提交检查，不靠自觉。
4. 密码、PAT、私钥等凭据绝不上传到云端仓库、workflow、日志或产物。
5. 所有编译在 GitHub Actions 的托管 runner 上完成；本地不装工具链、不编译。
6. 用户提出的每项要求都必须记录在 `docs/REQUIREMENTS.md`，并维护开发状态、完成状态和验收状态；不得只留在对话里。

## 分支与基线

- 工作分支：`custom/win64`，基于上游 `telegramdesktop/tdesktop` 的 `v7.5.3`。
- 构建只编译当前提交：`actions/checkout` 拉取本 fork 的 `custom/win64`，产物 `BUILD-INFO.txt` 记录源 commit SHA。
- fork 的 `dev` 仅作为上游参照和门禁的祖先判断基准，不直接在上面开发。
- 同步上游：用 merge 提交把上游/`dev` 引入 `custom/win64`，在 merge 提交里同时更新 `HANDOFF.md` 和变更记录；不要用 force-push 或 rebase 重写 `custom/win64` 历史。
- 上游自带的 `.github/workflows` 已在本分支删除，只保留 `client.yml`，避免 push 时误触发上游构建。合并上游后如它们被重新引入，需要再次清理并记录。

## 每次修改的步骤

1. 确认工作区干净，拉取最新 `custom/win64`。
2. 核对 `docs/REQUIREMENTS.md`：新用户要求先新增需求条目；本次修改改变了已有需求的开发、完成或验收状态时，一并更新需求状态表和验收证据。
3. 修改代码或配置。本地只读代码、编辑、git 和 GitHub API。
4. 在 `docs/changes/` 新建或更新记录，文件名 `YYYYMMDD-<slug>.md`，格式参照 `docs/templates/change-record.md`。必须包含以下小节且内容非空：
   - `## 变更摘要`
   - `## 修改内容`
   - `## 验证`
   - `## 影响与回滚`
5. 更新 `HANDOFF.md` 的当前状态、最近变更、下一步和最新构建信息。
6. `git add` 后再提交。代码、需求台账变化（如有）、变更记录、交接文档必须在同一个 commit 里：
   ```
   git add -A
   git commit -m "<一句话说明改动>"
   python3 scripts/ci/change_gate.py docs --base HEAD~1 --head HEAD --upstream-ref origin/dev
   git push origin custom/win64
   ```
   本地门禁失败就修改内容并 `git commit --amend`，直到通过。
7. 推送后等 GitHub Actions：
   - `Docs gate` 逐提交检查文档；
   - `Secret scan` 检查凭据；
   - `Decide build` 判断是否需要 Windows 编译；代码/构建文件改动会触发编译，纯文档改动跳过编译；
   - 前两项失败时 Windows 构建不会运行。
8. 构建成功后，从 GitHub Actions 下载 artifact，校验后把 run ID 与产物 SHA256 追加到对应变更记录，同时更新 `HANDOFF.md`，单独提交（纯文档提交跳过编译，但门禁与扫描仍运行）。
9. 结束前确认 `git status` 干净、最新改动已提交并推送。

## 变更记录

- 一个逻辑修改至少一份记录；故障修复也必须记录原因、修复方式和验证。
- 可以跨多个提交更新同一份记录；每个 commit 都会检查该 commit 是否修改了某份记录及其交接文档。
- 模板见 `docs/templates/change-record.md`。记录需要描述“为什么改、改了什么、如何验证、如何回滚”，不要只贴 diff。
- 构建验证结果在构建完成后补写（见上第 8 步）。

## 需求台账

- 位置：`docs/REQUIREMENTS.md`。用户全部已知要求的开发状态、完成状态和验收状态在其中的“需求状态表”里维护。
- 需求编号使用 `R-xxx`；新要求必须新增编号并写入状态表和明细，编号不重复使用。需求不删除，作废或拆分时保留旧编号并说明替代关系。
- 需求状态的含义以台账的“状态口径”为准。开发状态变为“已开发”前对应实现必须已提交；完成状态变为“已完成”前该需求适用的文档、构建与产物校验必须完成（纯文档或流程需求不要求新的构建产物）。
- 功能项只有在用户明确确认 Windows 实机验收通过后才能写“验收通过”；构建、CI、静态检查成功只能记为“自动验证通过”或“持续生效”。尚未确认的功能项保持“待验收”。
- 需求台账的更新与该需求的代码/配置、变更记录、`HANDOFF.md` 更新放在同一次提交中。变更记录写明关联的 `R-xxx`；没有需求变化时写明“无需求变更”。
- 需求台账是需求状态的唯一来源；`HANDOFF.md` 只保留入口和当前摘要，不重复维护需求状态表。

## 交接文档

`HANDOFF.md` 必须让下一个会话无需翻历史即可开始，至少保持以下信息准确：

- 当前分支、基线、最新提交和正在进行的任务；
- 最新构建 run、产物位置、SHA256、是否已验证；
- 需求台账入口及当前待用户验收的需求摘要；
- 未完成事项、已知问题和下一步；
- 如何提交、等待 CI、下载与校验产物；
- 凭据与门禁规则的位置（只写路径，不写凭据内容）。

## 文档门禁

- 实现：`scripts/ci/change_gate.py docs`，由 `.github/workflows/client.yml` 的 `docs-gate` job 调用。
- 比较基线：push 用事件中的 `before`；PR 用 `pull_request.base.sha`；手动触发或新分支（before 全零）用 `merge-base(HEAD, origin/dev)`。不接受外部传入任意基线。
- 逐个检查 `base..head` 的提交；已是 `origin/dev` 祖先的上游提交跳过，其余每个提交（包括 merge 提交，按相对第一父提交的差异）都必须同时修改 `HANDOFF.md` 和一份合法的 `docs/changes/*.md`。
- 记录合法性：四个必需小节都存在且非空。
- 门禁脚本自带 12 个单元测试：`python3 -m unittest discover -s scripts/ci/tests -v`，`docs-gate` 每次先跑测试。
- 禁止通过开新分支、force-push、修改门禁脚本等方式绕过。修改门禁脚本本身同样要按本流程留下记录和交接更新。

## 凭据规则

- 本地凭据只放在被 `.gitignore` 忽略的 `.secrets/`（目录权限建议 600），例如 `.secrets/gh-token`；`.git-askpass.sh` 同样只留在本地。
- 禁止出现在 commit、PR、issue、workflow、日志、artifact、聊天输出中的内容包括：PAT、密码、私钥、会话令牌、个人 API 凭据。
- `scripts/ci/check_tracked_paths.py` 拒绝以下文件被跟踪：`.secrets/`、`gh-token`、`.git-askpass*`、`*.pat`、SSH 私钥、`.env*`、`credentials.json`、`service-account*.json`。
- `secret-scan` 用固定版本 gitleaks（v8.30.1，带官方校验和验证）扫描本次提交范围和工作树；只有上游已公开的 Telegram API/测试凭据在 `.gitleaks.toml` 里按**精确值**豁免，不得添加宽泛豁免。
- 如未来构建确实需要秘密，只能放在 GitHub repository/organization secrets 中，通过 `${{ secrets.* }}` 注入，且不打印、不写入文件、不打进产物。当前构建不需要任何 secret。
- workflow 权限保持 `contents: read`，不使用 PAT。本地 PAT 仅用于 git 推送和查询/下载 Actions。

## 编译要求

- 所有编译只在 GitHub Actions 的 `windows-latest` 上进行；本地不安装 Visual Studio/Qt，不运行 cmake。
- 构建配置：x64 Release、公开 nightly API 凭据、关闭自动更新与崩溃上报、关闭 warnings-as-errors。现在分为 prepare 与 build 两个 Windows job：prepare 准备依赖并先用官方 `libraries_prune.sh` 清理，再缓存清理后的 `TBuild/ThirdParty` + `TBuild/Libraries`（`Windows-x64-release-libs-pruned-...`）；build 恢复该缓存后用 `Ninja Multi-Config` 生成器编译 `Telegram` 目标（`--parallel 2`），每个源文件由独立 cl 进程编译。不要恢复 prune 之前那份 11.59 GB 的超限缓存（见 `docs/changes/20261215-0005-single-build-job.md`、`docs/changes/20261215-0008-split-pruned-cache.md`）。若缓存仍超限或编译内存不足，继续按流程调整并记录。
- 输出：`Telegram-portable-x64.zip`，含 `Telegram.exe`（及存在时的 `Updater.exe`）、`xray/`（Xray 运行时和许可）、`BUILD-INFO.txt`、空的 `TelegramForcePortable/`；`SHA256SUMS.txt` 一并上传。当前构建目标只编译 `Telegram`，使用 `--parallel 2` 控制 PCH 内存；自动更新已关闭，`Updater.exe` 可不生成。VLESS 运行时固定下载并校验 Xray-core v26.11.9 的 Windows x64 发布包，把 `xray/xray.exe`、`xray/geoip.dat`、`xray/geosite.dat` 和 `xray/LICENSE` 放进便携包；构建信息记录版本和 SHA-256。
- artifact 保留 7 天；下载后放到本地 `dist/`（已被忽略），并记录 SHA256。
- 用户下载：Actions artifact 需要登录 GitHub，纯文档提交的运行也没有产物；面向用户的直接下载使用公开 GitHub Release 附件（必要时补 `SHA256SUMS.txt`），标签、链接与 SHA256 记入需求台账和 `HANDOFF.md`。

## 产物校验清单

在 Linux 本地可以这样校验（不运行程序）：

```
unzip -l Telegram-portable-x64.zip
unzip -q Telegram-portable-x64.zip -d /tmp/telegram-portable
file /tmp/telegram-portable/Telegram-portable-x64/Telegram.exe   # 应显示 x86-64
sha256sum -c SHA256SUMS.txt
```

Windows 上的实际启动和登录由用户在 Windows 上验证。

## 分支保护建议（需在 fork 网页设置里手动开启）

- 对 `custom/win64` 启用保护：禁止 force push，要求 `Docs gate`、`Secret scan` 通过后才能合并/推送。
- 在 fork 设置中启用 secret scanning 与 push protection 作为额外兜底。
