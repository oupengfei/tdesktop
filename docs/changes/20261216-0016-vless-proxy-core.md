# 20261216-0016 VLESS 代理核心与 Xray 打包

## 变更摘要

为 Windows 便携版加入 VLESS 代理的底层能力：保存节点和唯一订阅、解析 `vless://` 及订阅内容、生成 Xray 配置、通过本机回环 SOCKS5 接入现有 Telegram 代理链路，并让官方代理与 VLESS 严格互斥、记住上次节点。构建任务固定下载并校验 Xray-core，供后续界面和运行使用。界面入口与节点管理在 0017 中完成。

## 修改内容

- 新增 `Telegram/SourceFiles/mtproto/vless_proxy_data.{h,cpp}`：
  - 节点模型（ID、名称、原始链接、来源）、单订阅设置、连接模式、当前/上次节点状态。
  - 解析 VLESS 链接和明文/Base64 订阅，支持 IPv4、域名、IPv6、多节点粘贴，跳过非 VLESS/损坏条目。
  - 生成 Xray VLESS 出口配置，首版支持 tcp、ws、grpc、httpupgrade、xhttp，security 为 none/tls/reality，`xtls-rprx-vision` flow 和常见 TLS/REALITY 参数；不支持的传输或安全类型在导入时报错，不静默忽略。
  - 设置数据序列化为独立版本块，由 `Core::SettingsProxy` 追加到现有代理设置末尾；不改变 `MTP::ProxyData` 和官方代理字段。
- 新增 `Telegram/SourceFiles/mtproto/vless_proxy.{h,cpp}`：
  - 启动/停止 Xray 进程；配置写入临时目录并在启动成功后删除，临时目录和进程在切换、退出时清理。
  - Windows 上为 Xray 子进程创建“句柄关闭即终止”的作业对象，避免客户端异常退出后遗留 Xray。
  - 选择本机回环端口、启动后检查监听，再切换实际代理；切换节点时先启动新进程，成功后再切换和停止旧进程。
  - 订阅通过现有应用网络下载，支持重定向、HTTP(S) 校验和失败提示；一次只保存一个订阅，已有订阅或忙碌时拒绝操作。
  - 更新订阅先删除全部订阅来源节点并清空上次节点；若当前连接正是被删除的订阅节点，只为完成本次下载保留原隧道，结束后停止并回官方代理。失败时订阅节点保持清空、订阅 URL 保留以便重试。
  - 节点改名、删除、激活、记录上次节点和清除上次节点。订阅节点更新后名称重新来自订阅，手动节点名称保留。
  - 节点链接、UUID、订阅 URL 不写日志；订阅错误信息不包含 URL。
- 修改 `Telegram/SourceFiles/core/core_settings_proxy.{h,cpp}`：
  - VLESS 状态和运行时本地代理覆盖层；新增 `activeProxyEnabled` / `activeProxy` 供网络层使用，保留现有官方方法给设置界面和序列化。
  - 已有设置无 VLESS 数据块时默认官方模式；损坏的 VLESS 数据块回退为空状态，不破坏其余代理设置。
- 修改 `Telegram/SourceFiles/core/application.{h,cpp}`：
  - 启动时创建 VLESS 管理器并恢复持久化的活动节点；官方代理激活路径会先停止 VLESS。
  - VLESS 模式切换、节点切换和停止统一走现有代理变更通知、MTP 重启、全局网络代理刷新和代理自动切换暂停逻辑。
- 将网络层读取切换到实际代理：`mtproto/session.cpp`、`mtproto/mtp_instance.cpp`、`core/sandbox.cpp`、`window/window_connecting_widget.cpp`、`data/components/promo_suggestions.cpp`、`settings/sections/settings_advanced.cpp`；`core/proxy_rotation_manager.cpp` 在 VLESS 模式不自动切换。
- `.github/workflows/client.yml`：固定下载 Xray-core v26.11.9 的 Windows x64 包并校验 SHA-256 `1262522266337b824f07beb8e1375786b437683b3890105469088f8e17e0a69d`，把 `xray.exe`、`geoip.dat`、`geosite.dat` 和 `LICENSE` 放入便携包 `xray/` 目录；在构建信息中记录版本与哈希，并执行 `xray.exe version` 检查。不跟踪 Xray 二进制，不在本地编译。
- 更新 `Telegram/CMakeLists.txt` 的 mtproto 源码列表；更正文档中原先过时的编译并发描述；更新区域说明。

## 验证

- 本地：门禁脚本单测 12/12、YAML 解析、`check_tracked_paths.py` 与逐提交文档门禁通过；gitleaks v8.30.1 用仓库配置扫描无泄露。
- CI：最终 run `49869185300`（源 commit `8dddc8b`）的 Docs gate / Secret scan / Decide build / Prepare libraries / Build portable package 全部成功。此前 run `49836331573` 的 Secret scan 误报与 run `49837939478` 的 `StartCore` 结果所有权移动编译错误分别由 0018、0019 修复。Build job 2 小时 50 分 33 秒，Configure and build 2 小时 39 分 43 秒。
- 产物：内层 `dist/Telegram-portable-x64.zip` 109,413,004 字节，SHA256 `8751aa26a605fd180cd4a6d992c5b42f855c3a5206f9a6b559b92edfa5af1a2e`，`SHA256SUMS.txt` 校验 OK；`xray/xray.exe`、`geoip.dat`、`geosite.dat`、`LICENSE` 与固定 Xray-core v26.11.9 Windows 发布包逐一 SHA-256 一致；`xray.exe version` 在构建日志中通过；`Telegram.exe` 278,339,072 字节 PE32+ x86-64，`TelegramForcePortable/` 存在，无 `Updater.exe`；`BUILD-INFO.txt` 记录源 commit `8dddc8b`、源 run `49869185300` 和 Xray 信息。完整校验见 [20261217-0020](20261217-0020-verify-vless-build.md)。
- 已知限制：Xray-core v26.11.9 已移除 QUIC/HTTP 传输，导入这类旧链接会明确报错；首版不支持 TCP HTTP header 伪装、KCP 等其他变体。真实 VLESS 服务器连通性需要 Windows 实机用用户提供的节点/订阅验证。
- 运行时验收：真实 VLESS 连接、节点/订阅更新、官方/VLESS 互斥和上次节点恢复尚待在 Windows 实机上执行；代理设置界面见 0017。

## 影响与回滚

- 影响：VLESS 作为独立模式使用本机 SOCKS5 入口，不把本地端点加入官方代理列表；官方代理列表、系统/自定义模式及其设置格式继续保留。
- 风险：Xray 核心增加约 17 MB 压缩包体积；部分旧式 VLESS 传输参数不受支持；显式切断网络时不会回落直连，若启动失败会留在错误状态；真实连通性尚待 Windows 验收。
- 回滚：`git revert` 本提交及 0017；需同时移除工作流下载与打包步骤、相关源码和 CMake 条目。

## 关联提交

- 20261216 VLESS 代理批次核心提交（标题中说明 VLESS core 与 Xray packaging）。
