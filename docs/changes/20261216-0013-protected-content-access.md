# 20261216-0013 解除客户端受保护内容限制

## 变更摘要

按用户要求允许保存、下载、复制和转发受保护内容。客户端不再把 `NoForwards` 用作消费侧限制：消息复制/保存菜单、媒体保存、选择、媒体查看器、截图保护和转发入口均放行；同时保留服务器隐私开关的真实状态，避免客户端隐私设置界面被错误声称已开启或关闭。

## 修改内容

- `history/history_item.cpp`：`forbidsForward()` 固定返回 `false`，保留新的原始标记辅助 `hasNoForwardsFlag()`；`forbidsSaving()` 仍保留 TTL 和付费媒体的限制。
- `data/data_channel.cpp`、`data/data_chat.cpp`、`data/data_user.cpp`、`data/data_peer.cpp`：`allowsForwarding()` 放行，新增读取服务器 `NoForwards` 原始标记的 `hasNoForwardsFlag()`。
- `data/data_peer_values.cpp`：`AllowsForwardingValue` 固定返回 `true`，使转发限制、选择/下载限制和截图保护不再因受保护内容触发。
- `window/window_peer_menu.cpp`、`boxes/peers/edit_peer_info_box.cpp`：隐私开关的当前状态改用原始标记判断，保留关闭/开启分享的真实行为。
- 不改写服务器标记的存储和写入逻辑；不触及故事保护、TTL、付费媒体、发票等非 `NoForwards` 限制。
- 受保护消息的服务器转发仍会被服务端拒绝，自动复制重发在 `20261216-0014` 中实现。

## 验证

- 本地：门禁单测 12/12、YAML 解析、`check_tracked_paths.py` 与 4 个提交的逐提交文档门禁通过；CI run `49728920089` 的 Docs gate / Secret scan / Decide build 通过。最终编译结果见 `20261216-0014` 记录。
- 运行时需确认受保护频道/群的照片、文件可保存，文本可复制，截图不被保护层遮挡，转发入口可用。

## 影响与回滚

- 影响：客户端解除 `NoForwards` 消费侧限制；隐私开关状态仍由真实服务器标记驱动。
- 已知取舍：仅解除客户端限制，服务端仍会拒绝普通转发；复制重发由后续提交处理。故事保护、TTL、付费媒体保留。
- 回滚：`git revert` 本提交，恢复原始限制判断与隐私界面读取方式。

## 关联提交

- 20261216 客户端功能批次（提交标题：`Unlock protected content access`）
