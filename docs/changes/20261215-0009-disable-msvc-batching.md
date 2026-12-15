# 20261215-0009 关闭 MSVC 批处理编译以避免 cl 堆耗尽

## 变更摘要

运行 `49532806473` 验证了拆分后的缓存方案：prepare 成功并把清理后的依赖缓存（约 **1.71 GB**）保存成功，build 成功恢复缓存；但串行编译（`--parallel 1`、`CL_MPCount=1`）仍在约 2 小时 31 分后出现 46 处 `C1060: compiler is out of heap space`。日志显示 `/MP` 会让同一个 cl 进程分批编译大量源文件，内存占用随批次累积。改为关闭 MSVC 多进程/批处理编译（`/p:MultiProcessorCompilation=false`），让 MSBuild 为每个源文件启动独立的 cl 进程，并允许 2 个项目级并发。

## 修改内容

- `.github/workflows/client.yml`：编译命令改为
  `cmake --build ..\out --config Release --target Telegram --parallel 2 -- /p:MultiProcessorCompilation=false`。
- 缓存 key 不变；`prepare` 会命中本次运行保存的清理后缓存，不再重新准备依赖。
- 不修改客户端源码或 Release 参数。

## 验证

- 运行 `49532806473`（commit `51573f6`）：
  - prepare 成功（约 1 小时 50 分；清理后缓存保存成功，GitHub cache API 显示 1,708,352,439 字节、key 以 `Windows-x64-release-libs-pruned-` 开头）；
  - build 成功恢复缓存；
  - `Configure and build` 约 2 小时 31 分后失败，出现 46 处 `C1060`，日志有 `Compiling...` 批次，失败集中在批次中的多个文件；
  - 说明问题不是并发数过高，而是 cl 在处理大批次源文件时的内存耗尽。
- 本地检查：YAML 解析通过；门禁单元测试 12/12 通过；当前树 gitleaks 扫描通过；本地逐提交门禁（提交后）通过。
- 修复后的 CI 运行：run `49585586843` 中 prepare 命中缓存、build 恢复缓存；关闭批处理后仍出现 11 处 `C1060` 与 216 处 `C3859`/`C1076`，后续处理见 [20261215-0010](20261215-0010-ninja-generator.md)。

## 影响与回滚

- 影响：关闭 `/MP` 后每个源文件使用独立 cl 进程，进程内存不跨文件累积；编译可能略慢，项目级并发保持 2。缓存命中时 prepare 很快，build 仍是主要耗时。
- 风险：若单个巨型 qrc 源文件本身仍超过可用内存，可能再次出现 C1060；届时应继续按流程调整（例如为这些文件禁用 PCH 或进一步限制编译），并记录。
- 回滚：恢复 `/MP` 会重现批次内 cl 堆耗尽，不建议单独回滚。
- 凭据：无变更；未新增任何 secret。

## 关联提交

- 失败运行：https://github.com/oupengfei/tdesktop/actions/runs/49532806473
- 前置记录：[20261215-0008](20261215-0008-split-pruned-cache.md)
