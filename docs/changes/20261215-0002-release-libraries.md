# 20261215-0002 修复 Release 构建缺失 Release 依赖库

## 变更摘要

首次 `custom/win64` CI 运行的 Windows 构建失败，原因是 prepare 阶段沿用了上游 Debug 构建的 `skip-release` 选项，只准备了 Debug 第三方库，而应用以 Release 配置编译。移除 `skip-release`，让 prepare 同时生成 Release 库，并把 prepare 参数纳入缓存 key，避免继续使用缺少 Release 库的旧缓存。

## 修改内容

- `.github/workflows/client.yml`：
  - 新增 workflow 级 `PREPARE_ARGS: "silent"`。
  - prepare 实际命令由 `win.bat skip-release silent` 改为 `win.bat %PREPARE_ARGS%`，即不再跳过 release 依赖。
  - prepare/build 的缓存 key 计算中加入 `$PREPARE_ARGS`，参数变化时自动产生新 key。
  - prepare 的保存缓存步骤仅在 `cache-hit != 'true'` 时执行，避免已有 key 时重复保存失败。
- 说明：不修改客户端源码；沿用 Release x64、公开 API 凭据、关闭自动更新/崩溃上报的配置。
- 旧基线构建 run `49331923143` 运行同一错误路径，已取消，避免浪费 runner。

## 验证

- 失败运行：`49335496178`（commit `d676294`），`Prepare libraries` 成功，`Configure and build` 失败。
  - 关键错误：
    - `LINK : fatal error LNK1181: cannot open input file '...\Libraries\win64\Qt-6.12.1\plugins\tls\qschannelbackend.lib'`
    - `init.obj : error LNK2038: mismatch detected for '_ITERATOR_DEBUG_LEVEL': value '0' doesn't match value '2'`
    - `RuntimeLibrary: value 'MT_StaticRelease' doesn't match 'MTd_StaticDebug'`
    - `LINK : fatal error LNK1181: cannot open input file '...\Libraries\win64\libavif\Release\avif.lib'`
  - 结论：Debug 库被用于 Release 链接；`prepare.py` 中 `skip-release` 会跳过 `release` scope 的依赖安装。
- 本地检查：YAML 解析通过；门禁单元测试 12/12 通过；gitleaks 当前树扫描通过；本地逐提交门禁（提交后）通过。
- 修复后的 CI 运行：待推送后补写 run ID、结果和产物哈希。

## 影响与回滚

- 影响：首次修复构建需要额外生成 Release 依赖库，耗时增加；缓存 key 变化，旧缓存只可作为部分回退来源；之后 Release 库命中缓存。
- 风险：prepare 冷启动时间较长；若仍有 Release 依赖问题，按同一流程继续修复并记录。当前没有其他配置变更。
- 回滚：回滚本提交会恢复 `skip-release`（会再次触发构建失败），不建议单独回滚；可 `git revert` 后按下一条记录修复。
- 凭据：无变更，仍不包含任何 secret。

## 关联提交

- 失败运行：https://github.com/oupengfei/tdesktop/actions/runs/49335496178
- 前一变更记录：[20261215-0001](20261215-0001-client-change-governance.md)
