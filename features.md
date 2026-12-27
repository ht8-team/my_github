# Features

## 项目目标

在 Windows 与 Android 上使用同一套 C++ 业务逻辑管理多个 GitHub 账号，保留各平台的原生交互。

## 状态说明

implemented 表示已有可运行实现，in progress 表示部分场景待补齐，planned 表示已列入后续范围。

## 当前能力

### 账号、代理和连通性 · implemented

- 账号独立保存、编辑、删除和切换。core/network.cpp 显式配置每次请求的凭据、直连或 HTTP / SOCKS5 代理，验证账号 ID 与连接耗时。
- windows/vault.hpp 和 android/app 下的 Vault.java 分别使用 DPAPI 和 Keystore。隔离边界为应用内档案。后续完善凭据失效提示和 Windows 密钥库异常恢复。

### OAuth 与其他应用授权 · implemented

- core/login.cpp、core/network.cpp 和两端首页支持 GitHub 官网授权、PKCE S256、一次性回环回调与自动身份核验。公开 Client ID 和可信服务地址由构建配置注入，应用密钥仅存于独立的 oauth-service。完成后 Android 请求唤起应用，Windows 请求窗口焦点。操作系统可能要求手动切回。
- 未绑定换码服务时使用 Device Flow，保留手动填写公开 Client ID 的入口。自动回调的生产部署与真实账号联调待完成。
- 第三方授权支持选择账号和官方网页确认，设备码由用户在 GitHub 输入。系统浏览器独立于本机账号会话。后续以自有 OAuth App 进行真机授权回归。

### SSH 仓库与加密导出 · implemented

- 两端默认以 GitHub 官网作为账号密码入口，继续支持 PAT。SSH 是独立的只读 Git 仓库档案，支持手选私钥、解锁口令和 OpenSSH 用户证书。core/ssh.cpp 使用账号代理连接固定 GitHub 主机，核对 Ed25519 主机指纹，读取分支及提交 ID。SSH 档案不参与 API 或网页授权。
- core/backup.cpp 通过 libzip 在内存中生成 AES-256 ZIP。两端在用户确认本次密码后，通过系统文件选择器导出本应用保存的所有档案。敏感数据包括令牌、代理密码、私钥和口令。无固定密码，不采集 GitHub 网页密码。两端可选择自有 ZIP 中的单个档案，跳过重复账号，保存前重新核验身份。
- tests/backup.cpp 和 tests/ssh_server.py 验证模拟档案备份、错误密码、回环 SSH 服务和两类代理。实际 GitHub 组织签发证书的联调仍待验证。

### 仓库与协作 · in progress

- core/views.cpp 生成两端列表和导航，支持仓库、收藏、搜索、文件校验、提交、通知、Issues、PR、Actions 和 Release 查询。可确认身份后新建 Issue。
- 共享核心支持分支切换、README 与文件预览（512 KiB）、通知跳转、回复、状态、追加标签与负责人、PR 变更及审查、合并和 Actions 任务与日志。写操作会复核当前 GitHub 身份。两端均已接入，真实写入仍待用户在测试仓库验收。

### 移动端导航 · implemented

- Android 原生四栏导航、账号独立历史、浅色与深色外观、平板双栏、离线 Markdown 基础排版与代码、差异着色。导航记录只在当前 Activity 存活期间有效。

## 后续功能

- planned · 增加 PR 行内评论、手动派发 Actions 工作流与 Release 发布。写操作需绑定目标账号、显式确认并处理权限不足。
- planned · 通过 libgit2 增加本地 clone、提交和推送。先验证不同平台的文件权限和 Git 传输代理一致性。
- in progress · 主分支具备 Android 条件签名步骤和递增版本号，尚未配置正式密钥。Windows 主窗口已支持启动时读取系统配色和按账号保留导航，后续完善弹窗配色和快捷键。

## 技术原则

优先使用系统控件与成熟依赖。网络和凭据不依赖全局登录账号。会话不写日志。浏览器授权必须由用户核对最终身份。两端源码和构建工作流位于同一仓库。

## 交付计划

通过 GitHub Actions 验证核心、Win32、Android ARM64 包及 x86_64 模拟器。预览产物与正式发布分开管理。

## 更新记录

- 2026-12-27 从 PR 按提交定位 Actions，运行详情刷新时同步状态。Windows 增加双行摘要、主窗口深色外观和分账号工作位置。

- 2026-12-27 增加 ARM64 非调试构建和可选签名。扩展浅色手机、深色平板工作台和匿名日志下载测试。

- 2026-12-27 增加双端协作入口、单独申请通知权限、加密备份恢复和 Android 工作台。

- 2026-12-27 根据官方移动端对照表扩展协作接口，新增双代理下的身份复核、空响应与 PR 版本变化测试。

- 2026-12-27 增加双端首页官网登录、限时回环回调、可选换码服务、配置说明和 OAuth 模拟测试。

- 2026-12-27 增加默认官网账号登录、SSH 私钥及证书档案、分支只读访问和密码保护的 ZIP 导出。
- 2026-12-27 完成原生双端预览、账号及代理隔离、Git 文件校验、OAuth、第三方授权跳转与 Issue 创建，建立 CI 回归测试。
