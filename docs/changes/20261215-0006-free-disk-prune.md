# 20261215-0006 构建前清理依赖占用磁盘（官方 prune 步骤）

## 变更摘要

运行 `49420907946` 在合并后的单 job 中完成 prepare（2 小时 43 分），但随后 Configure and build 因 C: 盘空间耗尽失败（`LNK1108`、`LNK1180`、`C1085: No space left on device`）。合并 job 时遗漏了上游 workflow 中的 `libraries_prune.sh` 清理步骤；补回该步骤和 `LibrariesPath` 环境变量。

## 修改内容

- `.github/workflows/client.yml`：
  - `Prepare directories` 中增加 `LibrariesPath=%GITHUB_WORKSPACE%\TBuild\Libraries\win64` 环境变量。
  - 在 `Prepare libraries` 之后、`Configure and build` 之前新增 `Free up disk space` 步骤，调用上游 `Telegram/build/libraries_prune.sh`，参数与上游 `win.yml` 保持一致（保留库、头文件、CMake/pc 配置、objects、cache_keys、patches、nv-codec-headers、wallet_engine 源码等，删除其余构建中间/源文件）。
  - 清理后输出 C: 盘剩余空间，便于后续排查。
- 不改动客户端源码、Release 配置或单 job 策略。

## 验证

- 运行 `49420907946`（commit `712df57`）：
  - Docs gate、Secret scan、Decide build 通过；
  - `Prepare libraries` 成功（23:44–02:27，2 小时 43 分）；
  - `Configure and build` 在 02:27–02:31 失败于编译器/链接器写文件：
    - `codegen_lang.exe : fatal error LNK1108: cannot write file at 0x1000000`
    - `codegen_style.exe : fatal error LNK1180: insufficient disk space to complete link`
    - `error C1085: Cannot write compiler generated file ...: No space left on device`
  - 日志显示开始时 `26.3 GB -> 53.9 GB free`（清理预装软件后），prepare 与编译输出耗尽 C: 空间。
- 本地检查：YAML 解析通过；门禁单元测试 12/12 通过；当前树 gitleaks 扫描通过；本地逐提交门禁（提交后）通过。
- 修复后的 CI 运行：待推送后补写 run ID、结果和产物哈希。

## 影响与回滚

- 影响：构建前删除上游明确不需要的第三方构建中间文件，释放磁盘；构建时间增加清理步骤的少量时间，后续单 job 有足够空间完成 Release 编译与打包。
- 风险：清理脚本来自上游，按其保留列表执行；如果 Release 构建仍缺文件或磁盘不足，按流程继续调整并记录。清理只作用于 `TBuild/Libraries/win64`，不影响工作区或凭据。
- 回滚：删除该步骤即可恢复合并 job 原状，但会再次在磁盘耗尽处失败，不建议单独回滚。
- 凭据：无变更；未新增任何 secret。

## 关联提交

- 失败运行：https://github.com/oupengfei/tdesktop/actions/runs/49420907946
- 前置记录：[20261215-0005](20261215-0005-single-build-job.md)
