# GitHub Mobile 与 MyGitHub 功能对比

评审日期为 2026-12-27。以 GitHub 官方 Android 客户端为主，核对 Google Play 的 8 张截图、官方文档与更新日志。MyGitHub 基线为 [5c6a4a9](https://github.com/ht8-team/my_github/tree/5c6a4a9bbcc177c9aa37ea43bd37dce3276210b4)。本次为公开资料和代码评审，未在真机上登录官方应用，未参考其源代码。商店截图反映部分版本的布局，实际界面可能随版本和账号权限变化。

> 本文记录评审时的历史基线。当前功能状态见 [features.md](../features.md)，使用方法见 [README](../README.md)。

## 2026-12-28 登录与账号切换补充

[GitHub Mobile 官方说明](https://docs.github.com/en/get-started/using-github/github-mobile#managing-accounts)确认可同时登录多个账号，长按底部个人页切换。最初使用 Google 或 Apple 创建的 GitHub Free 或 Enterprise Cloud 账号可通过对应提供商登录。该说明没有公开移动端的令牌交换和存储实现，无法由登录界面判断官方应用是否使用 Device Flow。

[GitHub Mobile 两步验证](https://docs.github.com/en/authentication/securing-your-account-with-two-factor-authentication-2fa/accessing-github-using-two-factor-authentication#verifying-with-github-mobile)要求手机已登录。浏览器发起登录后，手机可以批准或拒绝，有时还需核对两位数字。MyGitHub 使用 [GitHub 公开 OAuth 流程](https://docs.github.com/en/apps/oauth-apps/building-oauth-apps/authorizing-oauth-apps)，不会接收官方专属推送或获取网页密码。

MyGitHub Android 已加入带图标的四栏导航和长按「我的」切换账号。手机与平板的 [Actions 用例](../android/app/src/androidTest/java/team/ht8/mygithub/DeviceChecks.java)覆盖切换、返回、界面重建和关闭后重新打开。用户名、分组和连接类型可在列表中查看。应用请求使用账号代理，系统浏览器的网络由浏览器管理。

[GitHub REST 认证文档](https://docs.github.com/en/rest/authentication/authenticating-to-the-rest-api#authenticating-with-username-and-password)明确说明，直接用用户名和账号密码请求 API 会收到 4xx。MyGitHub 的「账号密码」入口会引导用户在 GitHub 官网完成身份验证，再由客户端使用授权令牌。官网可能复用已有会话。切换应用内账号不会切换系统浏览器的会话，授权前请核对官网显示的用户名。

### MyGitHub 的登录流程

1. 公开版首次登录需要自有或可信 OAuth App 的公开 Client ID。请在 GitHub 应用设置中开启 Device Flow。[Windows 登录窗口](screenshots/light-signin.png)允许直接填写 Client ID，也可先进入「代理与其他方式…」。Android 可从「用 GitHub 账号登录」进入。
2. 在 GitHub 官网输入本次设备码，核对账号和权限，再按官网提示完成授权。设备码用于把这次授权交给客户端。手机上弹出的两步验证请求用于确认登录者身份，两者用途不同。
3. [共享核心](../core/network.cpp)通过 GitHub API 核对身份。Windows 通过 DPAPI 保护本机档案，Android 使用 Keystore 保护密钥。再次打开时恢复上次选择的账号。授权若已撤销或过期，需要重新登录。

## v0.17 首页对照

[Google Play 的官方首页示例](https://play.google.com/store/apps/details?id=com.github.android)用一行工具栏承载标题、搜索、新建和更多操作。工作入口按彩色图标排列，收藏仓库分两行显示所有者与名称，底部选中项带有浅色背景。

[MyGitHub 手机](screenshots/home-phone.png)采用这一布局，顶部保留可点击的账号名。加号可选仓库并新建 Issue。常用项目来自按账号保存在本机的置顶和最近访问记录，不会修改 GitHub Star。[平板](screenshots/home-tablet.png)将仓库移到右栏。仓库图标在设备上绘制，不会额外下载头像。

两张图均来自 [Actions 模拟器](https://github.com/ht8-team/my_github/actions/runs/52223024974)上的虚构账号。当前没有官方客户端的 Discussions、Projects、组织目录和 Copilot 入口。下文仍保留最初评审时的行为记录。

## 最值得先补的操作

如果同事在 PR 中请求审查，官方客户端可以从通知进入 PR，展开变更、逐行评论、查看失败的检查，并按权限提交审查或合并。MyGitHub 当前能显示通知标题、仓库及原因。点进去仍然是文字摘要，用户还要自己找 PR。即使找到了，也只能读正文。

建议先让用户从账号 A 的收件箱打开具体 Issue 或 PR，阅读讨论，以 A 的身份回复并标记已读，返回原筛选条件和滚动位置。之后再扩展代码审查和 Actions。两端应共用对象标识、账号校验、分页和写入逻辑。

## 对照表

| 用户要做的事 | 官方 GitHub Mobile | MyGitHub 当前行为 | 建议 |
|---|---|---|---|
| 首次登录 | 官方应用直接引导登录，支持符合条件的 Google、Apple 账号 | 已有网页授权、设备码和 PAT。当前发布的预览包缺少默认 OAuth 配置 | 先完成自有 OAuth App 配置和真实授权验收 |
| 切换账号 | 可同时登录多个 GitHub.com、GHE.com、企业服务器账号 | 顶部账号菜单切换 GitHub.com 档案，另有 SSH 仓库档案 | 保留明显的账号入口，显示头像、用户名、代理和上次工作位置 |
| 独立网络 | 所查官方资料没有说明按账号配置 HTTP 或 SOCKS5 | API 和 SSH 支持独立代理和测试。系统浏览器有自己的网络与会话 | 以文字标出网页登录与应用请求各自的网络范围 |
| 登录验证 | 可接收 GitHub 登录验证推送并批准或拒绝 | 可在官网完成登录和 2FA，不能充当官方推送验证器 | 区分第三方 OAuth 授权与官方登录验证 |
| 给其他应用授权 | 最终授权取决于 GitHub 与发起方的流程 | 支持传入授权链接或设备码，所选账号用于网页提示，无法强制切换浏览器会话 | 打开前显示目标账号，提醒用户在官网核对实际身份 |
| 打开首页 | 待办、常用仓库、快捷入口，Android 各标签保留位置 | 登录后直达仓库，横向工具栏切换栏目，切换时清空导航历史 | 按账号保存各标签的路径、筛选和滚动位置 |
| 处理通知 | 收件箱筛选、清理、设置推送类型和接收时间 | 未读列表仅显示标题、仓库和原因，无法直达讨论或标记已读 | 打通详情、已读、完成和筛选，再考虑后台通知 |
| 处理 Issue | 阅读、回复、表情、标签、指派、项目整理 | 可新建 Issue，列表限定为本人参与且打开的条目，只显示标题、链接和正文 | 仓库内列表、完整时间线、回复、关闭和重新打开 |
| 审查 PR | 变更文件、行内评论、建议、审查、合并 | 只列本人参与且打开的 PR，正文以文本展示 | 先做 Diff 与评论，再做批准、请求修改和合并 |
| 创建与管理仓库 | 可新建仓库、选择公开性与模板，浏览组织和仓库 | 可查看自己的仓库和已加星列表，也可搜索仓库，点击后进入文件目录 | 新增仓库概览、README、Star 和 Watch 操作，之后支持建仓 |
| 搜索代码 | 支持代码搜索、限定条件和自动建议 | 搜索只请求仓库接口 | 区分仓库、代码、Issue、PR 和用户结果 |
| 编辑文件 | 编辑、提交至当前或新分支，并可创建 PR | 默认分支预览最多 512 KiB 的 UTF-8 文本，有 Git 对象校验。SSH 只读分支与提交 ID | 先补分支切换、高亮和 Markdown，再做编辑及冲突提示 |
| 定位 CI 失败 | 从 PR 进入检查、任务和步骤日志，能取消或重新运行 | 仓库下展示运行标题、状态、分支和网址文本 | 提供失败步骤、日志、对应提交和复跑确认 |
| 社区与项目 | Discussions、Projects、用户与组织资料、探索和动态 | 暂无相应独立页面 | 先补用户与组织页，再按需求扩展项目和讨论 |
| 使用 Copilot | 聊天、任务、会话日志和代码审查，受计划及组织策略影响 | 暂无 | 先确认第三方可用接口和授权条件，不作为首版依赖 |
| 备份并迁移 | 所查官方资料没有说明可导出全部凭据 | Keystore 或 DPAPI 保存，支持密码保护的 AES ZIP 导出，无内置恢复 | 先稳定 APK 签名，恢复时逐账号验证、处理重复和过期凭据 |

## 三个容易混淆的边界

1. **多账号与隔离。** 官方已经支持多账号。我们的独立代理与档案更适合多网络环境，但档案仍在同一应用内，网页登录也可能共享浏览器 Cookie。当前没有独立的浏览器环境或设备指纹。
2. **授权与权限。** 默认 OAuth 只申请 `read:user`。通知需要兼容的凭据以及 `notifications` 或 `repo` 范围，细粒度 PAT 不支持当前通知接口。宜将通知授权与私有仓库读写拆开。缺少权限时解释原因并给出操作入口，不应显示成空收件箱。
3. **菜单与实际操作。** 目前已有 Actions、PR、消息等入口，后续验收应以用户最终完成的操作为准。首页的常用仓库和 GitHub 的 Star 列表也应分别管理。

## 建议的首批验收用例

| 场景 | 通过条件 |
|---|---|
| 新安装与升级 | 预配置版本无需用户注册 OAuth App。取消登录不落盘。使用同一签名覆盖升级后原账号仍可解锁 |
| 账号隔离 | A、B 在同一仓库有不同权限。A 打开通知后切到 B，A 的迟到响应和草稿不会出现在 B。切回 A 可继续原操作 |
| 收件箱与回复 | 从未读通知直达正确仓库、编号和讨论，回复时显示账号与目标，刷新后能读回评论且不会重复提交 |
| 审查与合并 | 展示变更文件、检查状态和当前提交。提交审查或合并前复核账号、权限和最新提交，发生变更时要求重新确认 |
| CI 失败 | 从 PR 点进失败步骤查看日志。复跑前显示账号、仓库、分支和运行编号，复跑后可刷新确认状态 |
| 手机与平板 | 手机在收件箱和仓库之间切换时保留位置。平板左侧选中条目与右侧详情始终属于同一账号和对象 |

## 代码依据

- [请求路由与列表数据](../core/views.cpp#L54) 以及 [通知、PR 与 Actions 的展示字段](../core/views.cpp#L112)。
- [代理配置](../core/network.cpp#L34)、[OAuth 范围与现有写入校验](../core/network.cpp#L154)、[第三方授权链接](../core/oauth.cpp#L14)。
- [Android 的首页和账号切换](../android/app/src/main/java/team/ht8/mygithub/MainActivity.java#L156)、[点击列表项后的行为](../android/app/src/main/java/team/ht8/mygithub/MainActivity.java#L577)。
- [SSH 访问](../core/ssh.cpp)、[导出实现](../core/backup.cpp)、[网页登录部署说明](../oauth-service/README.md)。

## 官方资料

- [Android 商店截图及功能说明](https://play.google.com/store/apps/details?id=com.github.android) · [GitHub Mobile 功能及账号管理](https://docs.github.com/en/get-started/using-github/github-mobile) · [官网产品页](https://github.com/mobile)
- [Android 导航更新](https://blog.github.com/changelog/2026-03-20-a-smoother-navigation-experience-in-github-mobile-for-android/) · [Copilot 标签和会话日志](https://blog.github.com/changelog/2026-04-01-github-mobile-stay-in-flow-with-a-refreshed-copilot-tab-and-native-session-logs/)
- [新建仓库](https://blog.github.com/changelog/2026-05-11-create-repositories-on-the-go-with-github-mobile/) · [文件编辑和创建 PR](https://blog.github.com/news-insights/product-news/file-editing-on-github-mobile-keeps-leveling-up/) · [PR 行内评论](https://blog.github.com/changelog/2026-02-03-github-mobile-comment-on-unchanged-lines-in-pull-request-files/)
- [Actions 移动端操作](https://blog.github.com/news-insights/product-news/bringing-github-actions-to-github-mobile/) · [代码搜索](https://docs.github.com/en/search-github/github-code-search/using-github-code-search#using-github-code-search-on-github-mobile)
- [移动通知设置](https://docs.github.com/en/subscriptions-and-notifications/get-started/configuring-notifications#managing-your-notification-settings-with-github-mobile) · [通知 API 限制](https://docs.github.com/en/rest/activity/notifications) · [OAuth 权限范围](https://docs.github.com/en/apps/oauth-apps/building-oauth-apps/scopes-for-oauth-apps) · [官方 2FA 验证](https://docs.github.com/en/authentication/securing-your-account-with-two-factor-authentication-2fa/accessing-github-using-two-factor-authentication#verifying-with-github-mobile)
