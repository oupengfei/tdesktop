# 20261217-0020 VLESS Windows 构建与产物校验

## 变更摘要

VLESS 代理批次（0016–0019）在 GitHub Actions run `49869185300` 成功（源 commit `8dddc8b`）。下载并校验了 x64 便携包，确认 Xray-core v26.11.9 和固定发布包哈希、三个 VLESS 源文件均编译通过；本提交只补写验证记录和 `HANDOFF.md`，不再修改源码。

## 修改内容

- 新增本记录，并更新 0016–0019 的验证小节与 `HANDOFF.md`，写入 run ID、构建时间、artifact、内部 ZIP 大小与 SHA256、Xray 文件校验和待实机验收事项。
- 记录源码构建点：核心/打包 `de7ec31`、界面 `f64a568`、CI 误报与退出收尾修复 `f8c7bdd`、核心结果所有权移动修复 `8dddc8b`。
- 不改变构建产物、源码、workflow 或缓存 key；最终 `BUILD-INFO.txt` 仍记录源 commit `8dddc8b`。

## 验证

- 本地：门禁脚本单测 12/12、`check_tracked_paths.py`、YAML 解析通过；gitleaks v8.30.1 用仓库 `.gitleaks.toml` 扫描无泄露。
- CI：run `49869185300`（源 commit `8dddc8b`）的 Docs gate / Secret scan / Decide build / Prepare libraries / Build portable package 全部成功；`xray.exe version` 在 Stage Xray core 中成功，构建日志没有 `error C` / `warning C`。Build job 时长 2 小时 50 分 33 秒，其中 Configure and build 2 小时 39 分 43 秒。
- 产物：
  - 外层 GitHub artifact `Telegram-portable-x64`（ID `17049955840`）108,875,646 字节。
  - 内层 `dist/Telegram-portable-x64.zip` 109,413,004 字节，SHA256 `8751aa26a605fd180cd4a6d992c5b42f855c3a5206f9a6b559b92edfa5af1a2e`；`SHA256SUMS.txt` 校验 OK。
  - ZIP 内 7 个条目：`Telegram.exe`、`BUILD-INFO.txt`、空的 `TelegramForcePortable/`、`xray/xray.exe`、`xray/geoip.dat`、`xray/geosite.dat`、`xray/LICENSE`；无 `Updater.exe`。
  - `Telegram.exe` 278,339,072 字节，PE32+ x86-64 GUI；`xray/xray.exe` 34,864,640 字节，PE32+ x86-64 console。
  - `xray.exe`、`geoip.dat`、`geosite.dat`、`LICENSE` 与 Xray-core v26.11.9 Windows 发布包（归档 SHA256 `1262522266337b824f07beb8e1375786b437683b3890105469088f8e17e0a69d`）中的文件逐一 SHA-256 一致；`BUILD-INFO.txt` 记录 Xray 版本/哈希和 run `49869185300`。
  - 旧产物备份：本地 `dist/previous-af00b25/`（上一成功批次）和 `dist/previous-b11055e/`。
- 运行时验收（Windows 实机，尚需用户执行）：真实 VLESS 节点连接、手动导入、订阅更新、官方/VLESS 互斥、上次节点记忆/恢复、节点改名/删除及 Xray 退出清理；界面与交互检查见 0017。本环境无法登录/使用真实节点，连通性需实机验证。

## 影响与回滚

- 影响：最终文档补充构建证据；产物已可在 Windows 使用便携包路径启动。VLESS 功能本身的运行时验收仍未完成。
- 风险：Xray 首版支持的传输/安全组合有限（见 0016）；真实节点或订阅服务器兼容性需实机验证。未签名便携包的 SmartScreen 提示属预期。
- 回滚：回滚本提交仅撤销文档证据；如需撤销功能，按 0016–0019 的回滚说明执行。

## 关联提交

- 源码/构建：`de7ec31`、`f64a568`、`f8c7bdd`、`8dddc8b`；本验证提交为最终 docs-only commit。
