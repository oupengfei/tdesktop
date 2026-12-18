# 交接文档 — mytele-win

本文件随每次修改更新。CI 门禁要求每个 commit 同时更新本文件和 `docs/changes/` 下的记录。

用户需求台账见 [docs/REQUIREMENTS.md](docs/REQUIREMENTS.md)，需求状态以该文件为准。

## 项目与分支

| 项目 | 值 |
| --- | --- |
| 仓库（fork） | `oupengfei/tdesktop` |
| 工作分支 | `custom/win64` |
| 上游基线 | `telegramdesktop/tdesktop` tag `v7.5.3`，commit `2ace1e894515be4cf8c9e9c69347346404effe42` |
| 本地工作区 | `/home/ubuntu/dsh/个人通信/mytele-win` |
| 构建平台 | GitHub Actions：`ubuntu-latest` 跑门禁/扫描，`windows-latest` 编译 |
| 目标产物 | `Telegram-portable-x64.zip`（x64 Release，便携模式，未签名） |
| 直接下载 | [win64-portable-20261217](https://github.com/oupengfei/tdesktop/releases/tag/win64-portable-20261217)（公开 Release，附件 `Telegram-portable-x64.zip`） |

## 新会话上手顺序

1. `cd /home/ubuntu/dsh/个人通信/mytele-win && git status --short --branch && git log --oneline -5`
2. 阅读 `docs/PROCESS.md` 的约束与步骤和 `docs/REQUIREMENTS.md` 的当前需求；本文是状态快照，需求状态以需求台账为准。
3. 凭据只在本地 `.secrets/gh-token`（已被忽略，权限 600）；`.git-askpass.sh` 供 git 推送使用。绝不要把 token 内容写进仓库、命令输出或交接文档。
4. 按用户需求先在 `docs/REQUIREMENTS.md` 新增/更新需求条目和开发、完成、验收状态，再修改代码/配置；按 `docs/PROCESS.md` 新建/更新变更记录与本文，提交并推送。
5. 推送后等待 GitHub Actions：先 `Docs gate` / `Secret scan`，再按需触发 Windows 构建；成功后下载 artifact 到 `dist/` 校验，并把 run ID、SHA256 补写进变更记录和本文（单独文档提交）。
6. 本机没有 `gh` CLI；使用 `.secrets/gh-token` + GitHub REST API 查询运行、下载 artifact。创建/推送 commit 用 git 即可。
7. 本地不编译，不安装/调用 Visual Studio 或 cmake。

## 当前状态（2026-12-18）

- 已建立治理流程、文档门禁、凭据扫描与 `custom/win64` 构建工作流；该变更的对应记录见下方“最近变更”。
- 20261217 已建立用户需求台账 [docs/REQUIREMENTS.md](docs/REQUIREMENTS.md)，回填 R-001–R-013 的原始要求、开发/完成/验收状态和验收证据；后续用户要求与状态变化必须先更新该台账。
- 已删除本分支上的全部上游 workflow 文件，只保留 `.github/workflows/client.yml`，避免 push 到 `custom/win64` 时误触发上游构建/测试。
- 基线构建（旧孤儿分支 `build/win64-portable` 上的 workflow）run `49331923143` 在与下列相同的 Release 依赖问题出现前已取消；不再产出基线产物。
- 首次 `custom/win64` CI（run `49335496178`，commit `d676294`）：门禁、扫描、prepare 全部通过，Release 编译因只准备了 Debug 依赖而失败（LNK1181 / LNK2038）。修复见 `20261215-0002`。
- 已移除 prepare 的 `skip-release`，并把 prepare 参数加入缓存 key。第二次 CI（run `49361717764`，commit `8d7a088`）门禁/扫描通过，但 prepare 构建 Release 版 breakpad 时缺少 ATL 头文件（`atlbase.h`/`atlcomcli.h`）失败。修复见 `20261215-0003`。
- 第三次 CI（run `49371877507`，commit `4a1c816`）安装 ATL 后仍失败：ATL 落在默认 14.52 工具集，编译用 14.44 工具集，breakpad 仍找不到 ATL 头文件。修复见 `20261215-0004`。
- 第四次 CI（run `49378965744`，commit `3f9fd7f`）：Docs gate/Secret scan/Decide build 通过，prepare 成功（Release 依赖已完整准备），但 build 在恢复缓存时失败。缓存压缩包 11,593,560,924 字节，超过免费 10 GB 缓存额度，GitHub caches API 返回 0，`fail-on-cache-miss` 导致 job 失败。修复见 `20261215-0005`。
- 第五次 CI（run `49420907946`，commit `712df57`）：单 job 的 prepare 成功（2 小时 43 分），但 `Configure and build` 因 C: 盘空间耗尽失败（`No space left on device`）。原因是合并 job 时遗漏了上游的 `libraries_prune.sh` 清理步骤。修复见 `20261215-0006`。
- 第六次 CI（run `49447801365`，commit `18ecebf`）：prepare 成功，prune 后 C: 剩 45 GB；`Configure and build` 在 Telegram.vcxproj 因 MSVC 并行编译 PCH 内存耗尽失败（`C3859`/`C1076`/`PCH: Unable to commit memory`）。修复见 `20261215-0007`。
- 第七次 CI（run `49476061934`，commit `bba22d2`）：prepare 成功（3 小时 04 分），prune 后 C: 剩 43 GB；`Configure and build` 运行 2 小时 27 分后仍出现 46 处 `C1060: compiler is out of heap space`，且整个 job 已接近 355 分钟上限。修复见 `20261215-0008`。
- 第八次 CI（run `49532806473`，commit `51573f6`）：拆分方案生效——prepare 成功并保存清理后缓存（GitHub cache 约 1.71 GB），build 成功恢复缓存；但串行编译约 2 小时 31 分后仍出现 46 处 `C1060`，日志显示 `/MP` 批次内 cl 进程堆耗尽。修复见 `20261215-0009`。
- 第九次 CI（run `49585586843`，commit `ed6c4d0`）：prepare 命中缓存成功（约 12 分钟），build 恢复缓存成功；关闭 `/MP` 后仍出现 11 处 `C1060` 和 216 处 `C3859`/`C1076`（PCH 无法提交内存）。修复见 `20261215-0010`。
- **第十次 CI（run `49612209233`，commit `b11055e`）成功**：改用 Ninja Multi-Config 生成器后，prepare 命中缓存（约 16 分钟），build 编译打包成功（约 2 小时 25 分）。产物已下载并校验（详见“最近提交与构建”）。
- 当前没有构建阻塞项；VLESS 批次已成功构建并校验产物，新增客户端功能修改可直接按流程进行。
- 20261216 客户端功能批次已完成构建：0011–0014 功能提交和 0015 编译修复已推送；run `49755547814` 成功（源 commit `af00b25`），产物已下载校验；Windows 运行时交互验收待用户确认。
- 20261216/17 VLESS 代理批次已完成并构建：0016–0019 已推送，run `49869185300` 成功（源 commit `8dddc8b`），Docs gate / Secret scan / Decide build / prepare / build 全部成功；产物已下载校验；Windows 运行时验收待用户确认。
- 20261218 用户反馈构建包无法下载（R-014）；已发布公开 Release `win64-portable-20261217`（tag 指向构建源 `8dddc8b`，附件为 run `49869185300` 的原始 zip 与 `SHA256SUMS.txt`），匿名访问下载链接返回 200；用户已确认“下载验证通过”（2026-12-18，R-014 验收通过）。
- 旧孤儿分支 `build/win64-portable` 在确认新流程可用后删除。

## 需求台账

- 用户需求、开发状态、完成状态和验收状态统一维护在 [docs/REQUIREMENTS.md](docs/REQUIREMENTS.md)。
- 当前状态摘要：R-001–R-014 已开发并完成交付；R-001 构建/产物自动验证通过；R-002/R-003 治理规则持续生效；R-004–R-012 功能项待用户 Windows 实机验收；R-013 需求台账待用户确认覆盖完整性和状态准确性；R-014 已验收通过（用户确认下载）。
- 维护本台账的记录见 [20261217-0021 用户需求台账](docs/changes/20261217-0021-requirements-ledger.md)、[20261218-0022 发布可下载的便携版 Release](docs/changes/20261218-0022-publish-portable-release.md)；后续每个需求变更必须同步更新台账、变更记录和本文。

## 20261216 客户端功能批次

- 变更记录：
  - [20261216-0011 移除全部 Telegram 广告位](docs/changes/20261216-0011-remove-ads.md)
  - [20261216-0012 将本地账户上限提高到 100](docs/changes/20261216-0012-account-limit.md)
  - [20261216-0013 解除客户端受保护内容限制](docs/changes/20261216-0013-protected-content-access.md)
  - [20261216-0014 受保护内容自动复制重发及临时文件清理](docs/changes/20261216-0014-protected-content-resend.md)
  - [20261216-0015 修复受保护转发批次编译失败](docs/changes/20261216-0015-fix-protected-copy-batch.md)
- 状态：run `49755547814`（源 commit `af00b25`）Docs gate / Secret scan / Decide build / prepare / build 全部成功；artifact `Telegram-portable-x64`（ID `16993228461`）；产物已下载校验。
- 产物：`dist/Telegram-portable-x64.zip`，92,315,193 字节，SHA256 `f50244b6f8f0fe5f1b0e362257121f1573595e99e33bbe8b61f79507cd4eee63`，`SHA256SUMS.txt` 校验 OK；`Telegram.exe` 278,185,984 字节，PE32+ x86-64、Release、未签名、无 `Updater.exe`；`BUILD-INFO.txt` 源 commit `af00b25`；旧 `b11055e` 产物备份在 `dist/previous-b11055e/`。
- 下一步：由用户在 Windows 上做实机交互验收（广告位、账户数、受保护内容保存/复制/截图、受保护转发复制、临时目录清理）；如发现问题，按流程新增修复提交并重新构建。
- 运行时验收状态：尚未执行（Linux 环境无法登录 Telegram），这是本批次唯一未自动验证的部分。
- 受保护转发临时文件：只写入便携数据目录下的 `tdata/temp_<dataName>/protected_forward/<random>/`；上传成功/失败/取消后删除，下次该账户会话启动时清扫遗留；不写 Downloads、媒体缓存或文件位置库。验证时检查该目录为空。
- 已知取舍：复制支持文本、照片和普通文档类媒体；相册逐条发送，上传完成顺序可能影响显示顺序；TTL、付费媒体、投票、位置、联系人等跳过并显示不可用提示；特殊媒体可能表现为普通文件；账户实际上限 100；Premium 旧宣传文案未改。
- 构建仍由现有 `client.yml` 完成，不改 workflow、缓存 key、依赖或凭据。

## 20261216 VLESS 代理批次

- 变更记录：
  - [20261216-0016 VLESS 代理核心与 Xray 打包](docs/changes/20261216-0016-vless-proxy-core.md)
  - [20261216-0017 VLESS 代理设置界面](docs/changes/20261216-0017-vless-proxy-ui.md)
  - [20261216-0018 VLESS CI 误报与退出收尾修复](docs/changes/20261216-0018-vless-ci-and-shutdown-fixes.md)
  - [20261217-0019 修复 VLESS 核心结果所有权转移编译失败](docs/changes/20261217-0019-fix-vless-start-move.md)
  - [20261217-0020 VLESS Windows 构建与产物校验](docs/changes/20261217-0020-verify-vless-build.md)
- 状态：run `49869185300`（源 commit `8dddc8b`）Docs gate / Secret scan / Decide build / Prepare libraries / Build portable package 全部成功；artifact `Telegram-portable-x64`（ID `17049955840`）；产物已下载校验。
- 产物：内层 `dist/Telegram-portable-x64.zip` 109,413,004 字节，SHA256 `8751aa26a605fd180cd4a6d992c5b42f855c3a5206f9a6b559b92edfa5af1a2e`，`SHA256SUMS.txt` 校验 OK；`Telegram.exe` 278,339,072 字节，PE32+ x86-64、Release、未签名、无 `Updater.exe`；`xray/xray.exe`、`geoip.dat`、`geosite.dat`、`LICENSE` 与固定 Xray-core v26.11.9 Windows 发布包逐一 SHA-256 一致；`BUILD-INFO.txt` 记录源 commit `8dddc8b`、run `49869185300` 和 Xray 信息；旧 `af00b25` 产物备份在 `dist/previous-af00b25/`。
- 设计：Xray-core v26.11.9 固定从 GitHub 发布包下载并校验，作为本机回环 SOCKS5 网关；官方代理设置保留，VLESS 使用独立的持久化数据尾块和运行时覆盖层。代理设置顶部有官方/VLESS 模式切换和 VLESS 节点管理入口；管理面板支持导入、更新、改名、删除、来源标记和重连。
- 下一步：由用户在 Windows 上用真实节点/订阅实机验收连接、导入/更新、互斥、上次节点和退出清理；如发现问题，按流程新增修复提交并重新构建。
- 运行时验收状态：尚未执行（Linux 环境无法登录/使用真实节点），这是本批次唯一未自动验证的部分。

## 构建与产物

- 触发：push 到 `custom/win64`、指向 `custom/win64` 的 PR、手动 `workflow_dispatch`。
- Jobs：
  - `Docs gate`：逐提交检查变更记录与 `HANDOFF.md`，并先跑门禁脚本单元测试。
  - `Secret scan`：固定版本 gitleaks（v8.30.1，校验和验证）+ 禁止跟踪路径清单。
  - `Decide build`：非文档文件有改动或手动触发时为 `true`。
  - `Prepare libraries` / `Build portable package`：仅在前述检查通过且需要编译时运行。
- 源码：直接构建本 fork 当前 commit；`BUILD-INFO.txt` 写入源仓库、commit SHA、workflow run。
- VLESS 打包：build 末尾从固定 Xray-core v26.11.9 GitHub release 下载并校验 SHA-256，暂存 `xray/xray.exe`、`geoip.dat`、`geosite.dat`、`LICENSE`，执行 `xray.exe version`，再把 `xray/` 放入便携包；`BUILD-INFO.txt` 记录版本与归档哈希。
- **缓存注意**：第一次尝试在 prune 之前缓存 `TBuild/ThirdParty` 与 `TBuild/Libraries`，压缩包约 11.59 GB，超过 GitHub 免费 10 GB 配额，导致 build 恢复失败。现在 prepare 先 prune 再保存缓存（`Windows-x64-release-libs-pruned-...`），只保存清理后的依赖；实测缓存约 1.71 GB，build 可成功恢复。prepare 命中缓存时跳过 prepare/prune/save；build 使用 `fail-on-cache-miss: true`。编译内存问题见 0007/0009/0010 记录。
- 产物保留 7 天；下载后保存到本地 `dist/`（已被 `.gitignore` 忽略）。
- Windows 运行：解压 `Telegram-portable-x64.zip`，运行 `Telegram-portable-x64/Telegram.exe`。`TelegramForcePortable/` 是便携模式标记，账号数据保存在该目录；首次运行有 SmartScreen 未签名提示，属预期。

## 最近提交与构建

- 20261216 功能批次：0011 移除广告、0012 账户上限、0013 受保护内容访问、0014 复制重发、0015 修复编译；run `49755547814` 成功，产物已下载校验。
- 20261216/17 VLESS 批次：`de7ec31`（核心/打包）、`f64a568`（界面）、`f8c7bdd`（CI 误报与退出收尾修复）、`8dddc8b`（核心所有权移动修复）；run `49869185300` **成功**，产物已下载校验。此前 run `49836331573` 因 Secret scan 误报失败，run `49837939478` 因 `vless_proxy.cpp` 的 `unique_ptr` 复制赋值错误失败。
- 20261216 功能提交：`74b12cd`（去广告）、`b8c0f10`（账户上限）、`8932508`（受保护内容访问）、`0dc39be`（复制重发）、`af00b25`（编译修复）。
- 最近变更记录：[20261218-0023 下载验证通过（R-014 验收确认）](docs/changes/20261218-0023-verify-release-download.md)（用户确认与文档更新见该记录）
- onboarding 提交：`d676294`（门禁、扫描、workflow、流程文档与本交接文档）。
- 修复提交历史（按时间）：`8d7a088`（Release 库）、`4a1c816`（ATL 尝试）、`3f9fd7f`（SKIP_DUMPSYMS）、`712df57`（单 job）、`18ecebf`（磁盘清理）、`bba22d2`（限制并发）、`51573f6`（拆分+缓存）、`ed6c4d0`（关闭 MP）、`b11055e`（Ninja 生成器）、`af00b25`（20261216 批次 Batch 构造修复）；本文档校验提交见 `git log -1`。
- CI 历史：run `49335496178` 失败（缺 Release 库）；run `49361717764` 失败（缺 ATL）；run `49371877507` 失败（ATL 工具集不匹配）；run `49378965744` 准备成功但缓存超限导致 build 失败；run `49420907946` 准备成功但磁盘耗尽；run `49447801365` 准备成功但 PCH 内存耗尽；run `49476061934` 准备成功但 46 处 C1060；run `49532806473` 拆分/缓存成功但串行编译仍 C1060；run `49585586843` 关闭 MP 后仍 C3859/C1076；run `49612209233` **成功**；run `49728920089` 门禁/扫描/prepare 通过但 build 在 `apiwrap.cpp` 失败（C2672，`Batch` 构造），修复见 0015；run `49755547814` **成功**；run `49836331573` 的 Secret scan 因公开 Xray SHA-256 误报失败；run `49837939478` 门禁/扫描/prepare 通过但 build 在 `vless_proxy.cpp` 失败（C2280，`const` 结果无法移动 `unique_ptr`），修复见 0019；run `49869185300` **成功**。
- 基线构建 run `49331923143` 已取消；不使用其产物。
- 最新成功构建：run `49869185300`，artifact `Telegram-portable-x64`（ID `17049955840`，外层 108,875,646 字节），源 commit `8dddc8bab205ee64325551c5236579217a73a294`。
- 本地产物：`dist/Telegram-portable-x64.zip`（109,413,004 字节，SHA256 `8751aa26a605fd180cd4a6d992c5b42f855c3a5206f9a6b559b92edfa5af1a2e`，已用 `SHA256SUMS.txt` 校验）与解压目录 `dist/Telegram-portable-x64/`（PE32+ x86-64，Release，未签名，无 `Updater.exe`；`Telegram.exe` 278,339,072 字节；含 `xray/` 四个 Xray 文件）。旧 `af00b25` 和 `b11055e` 产物分别备份在 `dist/previous-af00b25/`、`dist/previous-b11055e/`。
- 旧孤儿分支 `build/win64-portable` 已删除；本 fork 当前只保留 `custom/win64` 工作分支和 `dev` 上游参照。

## 待办与已知问题

- [x] 推送 `20261215-0010` 修复提交，确认门禁/扫描通过，Ninja 构建完成 Release 编译、打包成功。
- [x] 成功后下载产物、校验 x64/便携目录/SHA256，补写记录与本文。
- [x] 删除旧孤儿分支 `build/win64-portable`。
- [x] 20261216 功能批次：四个功能提交与 0015 修复已推送；run `49755547814` 构建成功，产物已下载校验并补写记录和本文。
- [ ] 由用户在 Windows 实机验收：广告位消失、账户可超过 6 个、受保护内容保存/复制/截图、受保护转发复制为不带来源的新消息、临时目录清理。
- [x] VLESS 代理批次：0016–0019 推送并成功构建（run `49869185300`），产物已下载校验并补写记录和本文。
- [ ] 由用户在 Windows 上用真实 VLESS 链接/订阅实机验收：连接、手动/订阅导入、更新清空、官方/VLESS 互斥、上次节点记忆/恢复、节点改名/删除和退出清理。
- [ ] 用户确认 [docs/REQUIREMENTS.md](docs/REQUIREMENTS.md) 已覆盖全部历史要求，且开发/完成/验收状态准确（R-013）。
- [x] 用户确认可通过公开 Release 下载 Windows 便携构建包（R-014，2026-12-18 回复“下载验证通过”）。
- [ ] （可选，需在 GitHub 网页操作）为 `custom/win64` 开启分支保护并启用 secret scanning / push protection。
- [ ] （建议）构建稳定后吊销此前在对话中暴露的 PAT，并重新生成仅用于本地操作的 token。

## 规则摘要

- 每次修改 = 一个 commit = 代码/配置 + `docs/changes/` 记录 + `HANDOFF.md` 更新。
- 用户需求统一维护在 `docs/REQUIREMENTS.md`；新要求或开发/完成/验收状态变化必须连同实现、变更记录和 `HANDOFF.md` 一起更新。验收通过只以用户明确确认为准，构建/CI 成功不代替实机验收。
- 文档门禁逐 commit 检查；上游提交（`origin/dev` 祖先）跳过；merge 提交按第一父提交差异检查，同样要更新文档。
- 凭据绝不入库、不打日志、不进产物；workflow 只用 `contents: read`，不使用 PAT。详细规则与命令见 `docs/PROCESS.md`。
