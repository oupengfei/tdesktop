# 20261215-0007 限制编译并发以缓解 Release 构建内存耗尽

## 变更摘要

运行 `49447801365` 中 prepare 与磁盘清理成功（清理后 C: 可用 45 GB），但 Release 的 `Configure and build` 在编译 Telegram 项目时大面积报 `C3859`（无法为 PCH 创建虚拟内存）与 `C1076`（编译器内部堆上限），属于 MSVC 并发生成过多 PCH 编译进程导致的内存失败。改为只构建 `Telegram` 目标，并通过 MSBuild 的 `CL_MPCount=2` 限制每个项目的并行编译进程数，同时把 job 超时从 350 调到 355 分钟。

## 修改内容

- `.github/workflows/client.yml`：
  - `cmake --build` 由构建全部目标改为 `--target Telegram`，与上游 `Telegram/build/build.bat` 的 Release 构建方式一致。
  - 在 `--` 后追加 `/p:CL_MPCount=2`，限制每个项目的 MSVC 多进程编译（`/MP`）并发数，降低 PCH 内存峰值。
  - `build` job 的 `timeout-minutes` 从 350 调整为 355（GitHub 单 job 上限为 360）。
- 不改动客户端源码和 Release 配置；不再构建 `Updater.exe`（自动更新已关闭，打包脚本对缺失 `Updater.exe` 已有处理）。
- 记录：磁盘问题已由 `20261215-0006` 的 prune 步骤解决，本次仅处理内存问题。

## 验证

- 运行 `49447801365`（commit `18ecebf`）：
  - Docs gate、Secret scan、Decide build 通过；
  - prepare 成功；prune 后日志显示 `C: 150G 106G 45G 71%`，磁盘充足；
  - `Configure and build` 在 `Telegram.vcxproj` 编译阶段失败，大量：
    - `error C3859: Failed to create virtual memory for PCH`
    - `error C1076: compiler limit: internal heap limit reached`
    - `PCH: Unable to commit memory across file map`
  - 失败集中在同一时刻的 Telegram 项目多个源文件，与 `/MP` 并发 PCH 的内存峰值一致。
- 本地检查：YAML 解析通过；门禁单元测试 12/12 通过；当前树 gitleaks 扫描通过；本地逐提交门禁（提交后）通过。
- 修复后的 CI 运行：待推送后补写 run ID、结果和产物哈希。

## 影响与回滚

- 影响：单个 Telegram 项目内并行编译数从默认值降到 2，编译时间可能增加；只构建应用目标，不再构建无关目标。产物为 `Telegram.exe`（`Updater.exe` 不再生成，自动更新关闭）。
- 风险：仍可能出现内存不足（属于环境限制）；若再次发生，可按同一流程进一步降低并发或重试，并记录。单 job 接近上限时同样需要记录。
- 回滚：移除 `/p:CL_MPCount=2` 或恢复全目标构建会重新增加内存峰值/时长，不建议单独回滚。
- 凭据：无变更；未新增任何 secret。

## 关联提交

- 失败运行：https://github.com/oupengfei/tdesktop/actions/runs/49447801365
- 前置记录：[20261215-0006](20261215-0006-free-disk-prune.md)
