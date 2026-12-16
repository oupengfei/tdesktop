# 20261216-0015 修复受保护转发批次编译失败

## 变更摘要

run `49728920089`（源 commit `0dc39be`）的 Docs gate、Secret scan、Decide build 与 prepare 均通过，`Configure and build` 在 `apiwrap.cpp` 编译阶段失败：`copyProtectedMessages` 内的局部 `Batch` 含有无默认构造函数的 `SendAction` 成员，但代码用 `std::make_shared<Batch>()` 要求默认构造，导致 `std::construct_at` 找不到匹配重载（C2672）。本提交给 `Batch` 增加显式 `SendAction` 构造函数并传入本次转发的 `SendAction`。

## 修改内容

- `Telegram/SourceFiles/apiwrap.cpp`：为局部 `Batch` 添加 `explicit Batch(SendAction action)`，初始化 `action` 成员；`copyProtectedMessages` 改为 `std::make_shared<Batch>(std::move(action))`，删除后续的 `batch->action = action`。
- 不改变转发、下载、上传或临时文件清理逻辑；不改变 workflow、缓存 key 或依赖。
- 新增本记录并更新 `HANDOFF.md`。

## 验证

- 失败运行：https://github.com/oupengfei/tdesktop/actions/runs/49728920089 ，日志在 `[2491/2516] apiwrap.cpp.obj` 报 `error C2672: 'std::construct_at': no matching overloaded function found`，根因是 `Batch::action` 无法默认构造；其余 2490 个已编译对象无错误。
- 本地：门禁单测 12/12 与 5 个提交的逐提交文档门禁通过。
- 修复后 CI：run `49755547814` **成功**（Docs gate / Secret scan / Decide build / prepare / build 全部通过，源 commit `af00b25`）；`Configure and build` 09:03:15–11:16:54 UTC（约 2 小时 13 分 39 秒），artifact ID `16993228461`。
- 产物校验见 `20261216-0014`：内层 zip SHA256 `f50244b6f8f0fe5f1b0e362257121f1573595e99e33bbe8b61f79507cd4eee63`，`SHA256SUMS.txt` 校验通过，PE32+ x86-64、Release、未签名。

## 影响与回滚

- 影响：仅修复受保护转发批次的构造方式；运行时行为不变。
- 风险：由于首次构建在 2 小时 31 分后才在最后一个编译单元失败，完整复验仍需约 2.5 小时；若修复后还有编译期问题，将按同样流程继续记录。
- 回滚：`git revert` 本提交会恢复无法编译的 `Batch` 默认构造用法，不应单独回滚。

## 关联提交

- 失败构建：https://github.com/oupengfei/tdesktop/actions/runs/49728920089
- 前置记录：[20261216-0014](20261216-0014-protected-content-resend.md)
