# 20261215-0008 拆分 prepare/build 并缓存清理后的依赖，串行编译

## 变更摘要

运行 `49476061934` 中单 job 的 prepare 成功（3 小时 04 分），但 `Configure and build` 运行 2 小时 27 分后仍因内存失败（46 处 `C1060: compiler is out of heap space`，集中在 Telegram 项目的 PCH/巨型 qrc 编译），整个 job 已接近 355 分钟上限。改为恢复独立的 prepare/build 两个 job：prepare 在 prune 之后才保存库缓存（清理后占用显著低于此前 11.59 GB 的超限缓存），build 只恢复该缓存并串行编译。

## 修改内容

- `.github/workflows/client.yml`：
  - 恢复 `prepare` job：checkout、SDK/MSVC 准备、恢复缓存、必要时 `Prepare libraries` + `Free up disk space`（prune），成功后保存 `TBuild/ThirdParty` 与 `TBuild/Libraries` 的缓存；只有缓存未命中时才准备/清理/保存。
  - `build` job 重新依赖 `prepare`；只恢复缓存（`fail-on-cache-miss: true`）后编译打包，不再在 build 内准备依赖。
  - 缓存 key 增加 `pruned-cache-v1` 标记，使用前缀 `Windows-x64-release-libs-pruned-`；构建 job 使用相同 key 恢复。
  - 编译改为串行：`cmake --build ..\out --config Release --target Telegram --parallel 1 -- /p:CL_MPCount=1`，将单个编译器进程的并发和 PCH 内存峰值降到最低。
  - 两个 job 的 `timeout-minutes` 均为 355。
- 不修改客户端源码、Release 参数、`SKIP_DUMPSYMS` 或磁盘 prune 命令。
- 设计依据：此前缓存超限是 **prune 之前** 的库（包含大量构建中间/源文件）；清理后整体磁盘净占用约 11 GB 未压缩（见日志 `C: 150G 106G 43G 72%` 相对于清理后起始 `53.9 GB free`）。缓存的是清理后的状态，预计压缩后明显低于 10 GB。prepare 命中缓存时直接跳过 prepare/prune，不会在已清理的目录上重新执行 prepare。

## 验证

- 运行 `49476061934`（commit `bba22d2`）：
  - prepare 成功，耗时 3 小时 04 分；prune 后 C: 可用 43 GB；
  - `Configure and build` 运行 2 小时 27 分后在 Telegram.vcxproj 失败，日志出现 46 处 `error C1060: compiler is out of heap space`；
  - 整个 job 运行约 5 小时 40 分，虽未到 355 分钟超时，但已接近上限；因此必须拆分 job 并降低并发。
- 本地检查：YAML 解析通过；门禁单元测试 12/12 通过；当前树 gitleaks 扫描通过；本地逐提交门禁（提交后）通过。
- 修复后的 CI 运行：run `49532806473` 中 prepare 成功，缓存大小 1,708,352,439 字节，build 成功恢复缓存；但串行编译仍因 `C1060`（cl 批次堆耗尽）失败，后续处理见 [20261215-0009](20261215-0009-disable-msvc-batching.md)。

## 影响与回滚

- 影响：prepare 与 build 分开，各自不超单 job 6 小时上限；prepare 首次仍需完整准备依赖并 prune 后保存缓存；之后命中缓存时 prepare 只需恢复与准备环境，build 串行编译。总墙钟时间可能更长，但各 job 有独立 6 小时额度。产物仍为 `Telegram.exe`（自动更新关闭，不构建 Updater）。
- 风险：清理后缓存若仍超过免费 10 GB，会在 save 时失败/被淘汰；串行编译时间可能较长。若发生，按流程继续调整（例如进一步裁剪缓存或调整并发），并留下记录。
- 回滚：恢复单 job 会回到接近 6 小时上限且内存耗尽的状态，不建议单独回滚。
- 凭据：无变更；未新增任何 secret；缓存和产物只包含公共构建输入与程序文件，不包含本地 `.secrets/`。

## 关联提交

- 失败运行：https://github.com/oupengfei/tdesktop/actions/runs/49476061934
- 前置记录：[20261215-0007](20261215-0007-limit-compiler-memory.md)
