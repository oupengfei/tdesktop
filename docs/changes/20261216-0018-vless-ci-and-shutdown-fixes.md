# 20261216-0018 VLESS CI 误报与退出收尾修复

## 变更摘要

修复 VLESS 批次首次 CI 的 Secret scan 误报，并处理退出/异常路径：固定 Xray 发布包的公开 SHA-256 被 gitleaks 误判为 JFrog token；应用退出时先中止订阅请求再销毁窗口，窗口销毁后才释放 VLESS 管理器；Xray 意外退出时在界面报错；VLESS 模式下的代理配置错误提示改用实际生效的代理判断；两个 URL 输入框增加输入法提示。

## 修改内容

- `.gitleaks.toml`：增加只匹配 Xray-core v26.11.9 Windows 发布包 SHA-256 的 allowlist，说明这是公开归档校验值；未来升级 Xray 时必须同步更新这个精确值。
- `Telegram/SourceFiles/core/application.cpp`：
  - 退出时先中止 VLESS 订阅请求，再清理窗口；VLESS 管理器改到所有窗口和附加窗口销毁后再释放，避免仍有待执行刷新或隐藏窗口持有悬空指针。
  - `badMtprotoConfigurationError` 用 `activeProxyEnabled` / `activeProxy` 判断和确认，使 VLESS 本地代理出错时也能显示原有“禁用代理”提示；确认后仍走统一 `setCurrentProxy`，停止 VLESS 并切到官方系统代理。
- `Telegram/SourceFiles/mtproto/vless_proxy.{h,cpp}`：
  - 公开 `abortFetch()` 供退出流程在窗口清理前使用。
  - 监听活动 Xray 进程的 `finished`；意外退出时设置错误并通知界面。主动停止和切换节点时通过停止标志/对象生命周期忽略对应信号。该路径保持原有 fail-closed 语义，不自动切回官方或直连。
  - 不改变节点、订阅、上次节点和设置持久化格式。
- `Telegram/SourceFiles/boxes/vless_proxy_box.cpp`：手动链接和订阅 URL 输入框设置 URL 输入法提示（URL 字符、不自动大写、无联想）。
- 未修改 0016 中“更新订阅先删除订阅节点再请求”的用户约定；失败时订阅地址保留、节点保持清空的行为不变。

## 验证

- 本地：修正 allowlist 后，使用相同 gitleaks v8.30.1 与 `.gitleaks.toml` 扫描，结果 `no leaks found`；门禁单测 12/12、`check_tracked_paths.py` 与逐提交门禁通过。
- CI：run `49837939478` 的 Secret scan 已通过（allowlist 生效），build 随后因 0019 修复的 `C2280` 失败；最终 run `49869185300`（源 commit `8dddc8b`）全部成功，产物校验见 [20261217-0020](20261217-0020-verify-vless-build.md)。
- 实机：仍需在 Windows 验收 VLESS 连接、互斥、上次节点、订阅更新和退出时 Xray 清理。

## 影响与回滚

- 影响：修正门禁误报；退出顺序更安全；Xray 意外退出会在管理面板显示错误而不是继续显示“已连接”；VLESS 模式下若出现无法连接所有地址的情况，可弹出已有的禁用代理提示。
- 风险：gitleaks allowlist 仅针对该公开哈希，不扩大其他密钥豁免；意外退出后不会自动重连或切换官方，需要用户手动切换/重连，这是刻意的 fail-closed 行为；真实运行仍待 Windows 实机验证。
- 回滚：`git revert` 本提交；若仅回滚 allowlist，Secret scan 会重新对公开 Xray 哈希报错。

## 关联提交

- 20261216 VLESS 批次：`de7ec31`（核心/打包）、`f64a568`（界面）；本提交为 CI 与退出收尾修复。
