# 20261217-0019 修复 VLESS 核心结果所有权转移编译失败

## 变更摘要

VLESS 构建 run `49837939478` 中 Secret scan 和依赖准备通过，但 `vless_proxy.cpp` 编译失败：`StartCore()` 的结果保存为 `const auto`，随后对其中 `unique_ptr` 成员调用 `std::move` 时实际选择了已删除的拷贝赋值。将结果对象改为非 const 后重新构建。

## 修改内容

- `Telegram/SourceFiles/mtproto/vless_proxy.{h,cpp}`：
  - 修复前的 CI 错误为 `C2280`，位置在 `MTP::VlessProxy::startup()` 和 `activateNode()` 将 `StartCore()` 返回的 `process` / `tempDir` 移入成员时。
  - 两处 `const auto started` 改为 `auto started`，使 `std::move` 正常绑定到 `unique_ptr` 的移动赋值；不改变运行时逻辑和持久化格式。
- 该次构建日志显示 `vless_proxy_box.cpp`、`connection_box.cpp`、`application.cpp`、`core_settings_proxy.cpp` 等已编译通过，未发现其他 `error C`/`error LNK`；`vless_proxy_data.cpp` 及部分消费方文件在构建中断前尚未编译，下一次构建会覆盖。
- 更新 `HANDOFF.md` 的 VLESS 状态与记录链接。

## 验证

- 本地：门禁单测 12/12、`check_tracked_paths.py` 与逐提交门禁通过；静态复核了 `StartCore()` 返回值及其两个 `unique_ptr` 成员的移动路径。
- CI：最终 run `49869185300`（源 commit `8dddc8b`）全部成功；build 日志显示 `vless_proxy.cpp` 和此前未编译的 `vless_proxy_data.cpp` 均编译成功，没有 `error C` / `warning C`；产物校验见 [20261217-0020](20261217-0020-verify-vless-build.md)。
- 保留失败运行 `49837939478` 的结论：Docs gate、Secret scan、Decide build、prepare 均成功，build 仅因上述 `C2280` 失败，故本修复是必要且已由新 run 验证的。

## 影响与回滚

- 影响：仅修复编译错误，无行为变化。
- 风险：剩余未编译文件仍可能暴露其他编译问题；需要下一次完整构建确认。
- 回滚：`git revert` 本提交。

## 关联提交

- 前置修复：`f8c7bdd`；VLESS 核心/打包 `de7ec31`、界面 `f64a568`。
