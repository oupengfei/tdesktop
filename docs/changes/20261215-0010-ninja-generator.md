# 20261215-0010 改用 Ninja Multi-Config 生成器规避 MSBuild 批处理内存问题

## 变更摘要

运行 `49585586843` 中 prepare 命中缓存（约 12 分钟），build 成功恢复清理后的依赖；关闭 `MultiProcessorCompilation` 后日志不再出现 `/MP` 的 `Compiling...` 批次，但编译仍在约 1 小时 48 分后出现 11 处 `C1060` 和 216 处 `C3859`/`C1076`（大量文件在同一时刻因无法为 PCH 申请内存而失败）。为彻底避免 MSBuild 的批处理行为，改用上游 CI 同样支持的 **Ninja Multi-Config** 生成器，保证每个源文件由独立的 cl 进程编译，并限制并发为 2。

## 修改内容

- `.github/workflows/client.yml`：
  - `Configure and build` 中 `configure.bat` 由 `x64` 参数改为 `-G "Ninja Multi-Config"`（与上游 win.yml 的 Ninja 矩阵写法一致；工具链仍由 msvc-dev-cmd 固定为 x64 和 14.44）。
  - 构建命令改为 `cmake --build ..\out --config Release --target Telegram --parallel 2`，不再传 MSBuild 属性。
- 不修改客户端源码、Release 配置、依赖缓存 key 或 prepare job；由于缓存 key 不变，下一次 prepare 继续命中缓存。
- 上游 win.yml 的 Windows 矩阵包含 `Ninja Multi-Config`，该生成器受支持；构建输出仍为 `out\Release\Telegram.exe`。

## 验证

- 运行 `49585586843`（commit `ed6c4d0`）：
  - Docs gate、Secret scan、Decide build 通过；prepare 命中缓存成功（16:10–16:22）；
  - build 成功恢复缓存，`Configure and build` 于 16:22–18:10 运行后失败；
  - 日志 11 处 `C1060`、216 处 `C3859`/`C1076`，出现 `PCH: Unable to commit memory across file map`，失败集中在多个源文件同时刻；
  - 说明仅关闭 MSVC 批处理仍不足以避免该 runner 上的 PCH 内存失败，改用 Ninja 改变构建器层的行为。
- 本地检查：YAML 解析通过；门禁单元测试 12/12 通过；当前树 gitleaks 扫描通过；本地逐提交门禁（提交后）通过。
- 修复后的 CI 运行：**run `49612209233` 成功**（commit `b11055e`）。
  - prepare 命中缓存（18:14–18:30，约 16 分钟），build 18:30–20:55（约 2 小时 25 分）。
  - artifact：`Telegram-portable-x64`（ID `16930110909`，91,851,835 字节）。
  - 本地校验：PE32+ x86-64；`BUILD-INFO.txt` 显示 `Config: Release, x64, MSVC toolset 14.44`、源 commit `b11055eb8894cc534103a51281c1778787f6caab`；`TelegramForcePortable/` 空目录存在；`Telegram.exe` 278,222,336 字节；zip SHA256 `09d551cd5d1ef0ba47e0f9e661883b6c8b2a1a30503d93ec5f798f2d335d2c84`；`SHA256SUMS.txt` 校验 OK。
  - 产物已保存在本地 `dist/Telegram-portable-x64.zip`（并解压到 `dist/Telegram-portable-x64/`）。未签名；不含 `Updater.exe`（自动更新关闭）。
  - 旧孤儿分支 `build/win64-portable` 已删除。

## 影响与回滚

- 影响：应用构建从 MSBuild/VS 生成器切换到 Ninja Multi-Config；每个源文件的 cl 调用独立，限制 2 个并行任务。依赖库仍来自同一缓存；输出路径不变。
- 风险：若单个源文件/PCH 仍超过可用内存，可能继续出现 `C3859`/`C1060`；届时可按流程降低并发或改用 Debug 配置，并记录。Ninja 生成器配置可能暴露与 VS 生成器不同的问题。
- 回滚：恢复 `configure.bat x64` 与 MSBuild 构建命令会回到此前的内存失败，不建议单独回滚。
- 凭据：无变更；未新增任何 secret。

## 关联提交

- 失败运行：https://github.com/oupengfei/tdesktop/actions/runs/49585586843
- 前置记录：[20261215-0009](20261215-0009-disable-msvc-batching.md)
