# 20261215-0005 合并依赖准备与编译以避免超限缓存

## 变更摘要

运行 `49378965744` 的 `Prepare libraries` 最终成功（Release 依赖已完整准备），但随后的 `Build portable package` 在恢复库缓存时失败：缓存压缩包为 11,593,560,924 字节，超过 GitHub Actions 仓库免费缓存额度（10 GB），缓存没能保留/恢复。将 prepare 与 build 合并为一个 Windows job，不再依赖跨 job 的库缓存。

## 修改内容

- `.github/workflows/client.yml`：
  - 删除独立的 `Prepare libraries` job，把其步骤并入 `Build portable package` job；build 现在 `needs: [docs-gate, secret-scan, changes]`。
  - 移除 `Restore libraries cache` / `Save libraries cache`、`fail-on-cache-miss` 以及缓存 key 计算；不再依赖 actions/cache 传递库。
  - 保留 `PREPARE_ARGS`、`SKIP_DUMPSYMS`、SDK 解析、MSVC 工具集、NuGet 源、Release 编译与打包上传步骤。
  - 单 job 超时保持 350 分钟；首次/每次构建都要在同一个 job 内完成依赖准备与应用编译。
- 更新文档说明该取舍（见本文、`HANDOFF.md`、`docs/PROCESS.md`）。
- 不修改客户端源码与 Release 构建参数。

## 验证

- 运行 `49378965744`（commit `3f9fd7f`）：
  - Docs gate、Secret scan、Decide build 通过；
  - `Prepare libraries` 成功（说明 Release 依赖完整，ATL/SKIP_DUMPSYMS 修复有效）；
  - `Build portable package` 在 `Restore libraries cache` 失败：
    - prepare 日志显示缓存上传 11,593,560,924 字节后输出 `Cache saved with key: Windows-x64-release-libs-036375...`；
    - build 日志报 `Failed to restore cache entry. Exiting as fail-on-cache-miss is set.`；
    - GitHub caches API 返回 `total_count: 0`，说明该缓存未保留（超出免费 10 GB 配额）。
- 本地检查：YAML 解析通过；门禁单元测试 12/12 通过；当前树 gitleaks 扫描通过；本地逐提交门禁（提交后）通过。
- 修复后的 CI 运行：待推送后补写 run ID、结果和产物哈希。

## 影响与回滚

- 影响：每次需要编译的推送都从零准备依赖并编译，耗时明显增加（预计数小时）；不再需要缓存配额，也避免 `fail-on-cache-miss` 的跨 job 脆弱性。纯文档提交仍跳过编译。
- 风险：单 job 接近 350 分钟上限；若超时，后续可按需引入裁剪后的 <10 GB 缓存或调整方案并记录。
- 回滚：恢复独立 prepare job 与缓存步骤会重现本次缓存超限失败，不建议单独回滚。
- 凭据：无变更；未新增任何 secret。

## 关联提交

- 失败运行：https://github.com/oupengfei/tdesktop/actions/runs/49378965744
- 前置记录：[20261215-0004](20261215-0004-skip-dumpsyms.md)
