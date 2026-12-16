# 20261216-0014 受保护内容自动复制重发及临时文件清理

## 变更摘要

受保护内容无法由服务器直接转发，因此按用户选择实现“复制后重发”：受保护文本直接发送为新的普通消息，照片和文档类媒体下载后重新上传为新消息，不带转发来源；普通消息仍走原服务器转发。自动下载的临时文件写入账户专用临时目录，上传终态/失败/取消后删除，下次启动清扫遗留；不写入 Downloads、持久媒体缓存或本地文件位置数据库。

## 修改内容

- `apiwrap.cpp` / `apiwrap.h`：
  - `forwardMessages` 按消息/会话的原始 `NoForwards` 标记分流，混合选择分别处理；受保护项交给新的复制发送流程。
  - `copyProtectedMessages` 顺序逐条处理受保护消息，文本用 `sendMessage` 重发，媒体用 `FileLoadTask` 重新上传；`NoNamesAndCaptions` 时省略媒体说明，其他发送选项沿用目标 `SendAction`。
  - `startProtectedCopy` 处理照片/文档；优先使用已加载的本地缓存或图片字节，否则用独立 `FileLoader`（`LoadToFileOnly`）下载到临时文件；跳过服务消息、投票/位置/联系人等不支持类型、TTL 和付费媒体并显示现有不可用提示；受保护相册逐条发送。
  - 使用预分配的本地消息 ID 兼容转发后回复等调用方；成功/已发送回调按批次汇总并异步触发。
- `data/data_document.{h,cpp}`、`data/data_photo.{h,cpp}`：提供读取远程下载地址的方法，供临时下载使用。
- `storage/localimageloader.{h,cpp}`、`api/api_sending.cpp`：允许上传管线使用调用方预分配的本地消息 ID（默认仍走原逻辑）。
- 临时清理：
  - 临时目录位于 `session->local().tempDirectory()` 下的 `protected_forward/<random>/`，每个任务独占子目录并删除整个子目录。
  - 文件由带自定义删除器的共享路径句柄持有并随上传结果生命周期释放；下载/上传成功、失败、取消后删除；上传管线自身产生的转码临时文件仍按其原逻辑管理。
  - 启动构造 `ApiWrap` 时清扫遗留 `protected_forward` 目录；账户临时目录随账户删除/移除，用户也可直接清理该目录。
- 不写 `DocumentData::save()` 的持久路径，不调用 `writeFileLocation()`，不向媒体缓存写新文件；下载使用 `LoadToFileOnly`。
- 未修改已稳定的 GitHub Actions 构建 workflow、缓存 key、依赖或 Release 配置。

## 验证

- 本地：待本轮提交后执行文档门禁单测、逐提交门禁与凭据扫描；最终编译结果和 artifact SHA256 将补写在本节。
- 运行时验收（构建产物）：
  - 受保护文本/照片/文件转发到普通聊天成功，目标显示为新消息且无转发来源；
  - 不支持类型提示、TTL/付费媒体不复制；
  - 成功后检查 `tdata/temp_<dataName>/protected_forward/` 为空，Downloads 无新增内部文件；失败/取消无残留；强制退出后重启清空遗留目录；
  - 受保护内容的保存/复制/截图限制已解除（见 0013）。

## 影响与回滚

- 影响：受保护转发不再使用服务器 `messages.forwardMessages`，而是下载后重新发送；受保护文本/照片/普通文件支持复制，音视频等按文件/媒体新上传，特殊类型语义（如贴纸/语音条）可能表现为普通文档。
- 风险：大文件复制耗时且耗流量；相册会拆成单条消息且上传顺序不保证；下载失败或服务器拒绝会显示通用错误；文本复制会作为新消息发送，可能触发目标聊天中的 bot 命令语义。临时文件在 Windows 上短暂被占用时删除可能失败，将在下次启动清扫时重试。
- 回滚：`git revert` 本提交及相关依赖提交；该功能依赖 0013 的原始标记辅助。

## 关联提交

- 20261216 客户端功能批次（提交标题：`Resend protected forwards as new messages`）
