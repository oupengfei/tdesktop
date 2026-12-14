# 20261215-0001 客户端变更治理与文档门禁

## 变更摘要

在 fork 的 `custom/win64` 分支建立客户端修改治理流程：每个 commit 必须带变更记录并更新交接文档，CI 用逐提交门禁强制执行，增加凭据扫描，并让 Windows 构建直接来自本分支提交。本次不修改客户端功能。

## 修改内容

- 新增 `.github/workflows/client.yml`：
  - `Docs gate`：解析比较基线，逐提交校验 `HANDOFF.md` 与 `docs/changes/*.md` 的更新和必需小节，并运行门禁单元测试。
  - `Secret scan`：固定版本 gitleaks v8.30.1（校验和验证）扫描本次提交范围与工作树；`check_tracked_paths.py` 拒绝本地凭据类文件被跟踪。
  - `Decide build`：源码/构建相关文件有改动时为 `true`，纯文档提交跳过编译。
  - `Prepare libraries` / `Build portable package`：检查通过后编译 x64 Release；源码改成本 fork 当前 commit；产物 `BUILD-INFO.txt` 记录源 commit 与 run；`TelegramForcePortable/` 便携标记保留。
- 删除本分支上全部上游 `.github/workflows/*.yml`（保留 `client.yml`），避免 push 到 `custom/win64` 时误触发上游工作流。
- 新增 `scripts/ci/change_gate.py`、`scripts/ci/github_base.sh`、`scripts/ci/check_tracked_paths.py` 及 `scripts/ci/tests/test_change_gate.py`。
- 新增 `.gitleaks.toml`：扩展默认规则，仅对上游已公开的三条 API/测试凭据精确值豁免，无宽泛豁免。
- 新增 `docs/PROCESS.md`、`docs/templates/change-record.md`、`HANDOFF.md` 与本记录。
- 修改 `AGENTS.md`：在开头加入 fork 治理说明，指向 `HANDOFF.md` 与 `docs/PROCESS.md`，声明不用上游任务队列和本地编译。
- 修改 `.gitignore`：忽略 `/.secrets/`、`/.git-askpass.sh`、`/dist/`、`/package/`。
- 注意：分支 `custom/win64` 创建自上游 v7.5.3；构建缓存按分支隔离，首次 custom 分支编译需要重新准备第三方库。

## 验证

- 门禁脚本单元测试：`python3 -m unittest discover -s scripts/ci/tests -v`，12/12 通过（覆盖缺记录、缺交接、记录不完整、合并提交、上游提交跳过、构建判定、凭据路径拒绝）。
- YAML 解析通过。
- 本地 gitleaks：`gitleaks dir` 在允许配置下通过；在临时仓库中验证合成 GitHub token 被检出，同时公开 API 凭据被精确豁免。
- 文档门禁的本地逐提交检查：在提交后运行。
- GitHub Actions 的完整运行（含 Windows 构建）结果与产物哈希在构建完成后补写。

## 影响与回滚

- 影响：本分支后续所有提交都要带变更记录和交接文档更新；上游 workflow 不再在本分支运行；Windows 编译改由本分支提交触发。
- 风险：首次构建冷缓存耗时长；Actions cache 按分支隔离。上游 workflow 被删除后如需恢复，可从上游重新引入，但须再次记录并清理不需要的触发。
- 回滚：`git revert <本提交>` 可恢复旧 workflow 与状态；构建验证提交另外 revert。删除上游 workflows 的部分会一并恢复。
- 凭据：未新增、未提交任何凭据；公开 nightly API 凭据沿用上游公开值。本地 `.secrets/` 仍被忽略。

## 关联提交

- 待填写（提交后由 `git log` 查看；如后续有修复提交在此补充）。
