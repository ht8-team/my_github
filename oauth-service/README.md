# 启用 GitHub 官网登录

以下设置由发行方完成一次。普通用户只需安装已配置的客户端。不要把 Client Secret、令牌或用户账号密码写入代码、构建变量、应用设置或问题反馈。

## 1. 注册项目自己的 OAuth App

在 [ht8-team 的开发者设置](https://github.com/organizations/ht8-team/settings/applications) 中创建 OAuth App，或在有权限的账号下打开[注册页](https://github.com/settings/applications/new)。

| 表单项 | 建议设置 |
| --- | --- |
| Application name | MyGitHub |
| Homepage URL | `https://github.com/ht8-team/my_github` |
| Authorization callback URL | `http://127.0.0.1/callback` |
| Enable Device Flow | 开启，用于设备码登录 |

按 [GitHub 的回环回调规则](https://docs.github.com/en/apps/oauth-apps/building-oauth-apps/authorizing-oauth-apps#loopback-urls)，客户端运行时选择本机空闲端口。注册时不填端口，不需要通配符。请勿把换码服务地址注册为回调地址。

同一应用的 Windows 和 Android 版本可以共用公开 Client ID。它标识开发者注册的应用，每个用户仍单独批准访问。不要使用其他应用的标识。只需要设备码时，开启 Device Flow 后直接跳到第 3 节，只配置 `MYGH_CLIENT_ID`。已有个人访问令牌的用户无需注册 OAuth App。

### 配额和续期

- [注册限制](https://docs.github.com/en/apps/oauth-apps/building-oauth-apps/creating-an-oauth-app)按所有者计算，每个个人或组织最多拥有 100 个 OAuth App。访问受限制的组织资源可能需要管理员批准。
- [设备码验证](https://docs.github.com/en/apps/oauth-apps/building-oauth-apps/authorizing-oauth-apps#rate-limits-for-the-device-flow)每个应用每小时限提交 50 次。不要在每次切换已保存账号时重新发起授权。[同一用户、应用、权限组合](https://docs.github.com/en/apps/oauth-apps/using-oauth-apps/authorizing-oauth-apps)最多保留 10 个令牌。
- GitHub [公告及续期协议](https://docs.github.com/en/apps/oauth-apps/building-oauth-apps/authorizing-oauth-apps#expiring-access-tokens)说明，2027 年 1 月 5 日起在 GitHub.com 新注册的应用仅支持过期令牌。短期访问令牌有效期为 8 小时。当前客户端和换码服务仅处理访问令牌，过期需要重新授权。自动续期需要同时更新客户端凭据存储、换码服务和多设备同步策略，不能把同一枚轮换令牌当成多台设备可独立使用的长期凭据。

## 2. 部署换码服务

仅需要设备码登录时可以跳过本节。GitHub 网页授权即使使用 PKCE，换码仍需要 Client Secret。此目录提供一个独立的 Cloudflare Workers 模块，不使用数据库。也可以在自有 HTTPS 环境实现相同接口。

1. 在自己的 Cloudflare 账号中创建 Worker，使用 [worker.mjs](worker.mjs) 作为模块入口，或使用本目录的 [wrangler.jsonc](wrangler.jsonc) 进行部署。
2. 在 Worker 的 Settings → Variables and Secrets 中添加文本变量 `MYGH_CLIENT_ID`。将同一 OAuth App 生成的 Client Secret 作为 **Secret** 写入 `MYGH_CLIENT_SECRET`。仅保留在可信服务端。
3. 发布并记录 HTTPS 域名，例如 `https://mygithub-oauth.example.org`。关闭请求体、响应体及敏感头日志。建议在边缘设置限流。服务只允许 POST 到 `/exchange`，不需要开放跨域访问。

客户端直接打开 GitHub，使用随机 state、S256 PKCE 和 10 分钟有效期。验证回调成功后，客户端将授权码、验证值和本机回调地址通过 HTTPS POST 给服务。服务向固定的 GitHub 端点换码，返回令牌并禁止缓存。服务运营者有能力看到本次令牌，部署前应审查代码及平台日志设置。客户端随后直接访问 GitHub 的 `/user` 校验账号。已有账号令牌和代理密码不会作为换码请求正文发送。

## 3. 生成安装包

在[仓库 Actions 变量](https://github.com/ht8-team/my_github/settings/variables/actions)配置公开值。

| 变量 | 值 |
| --- | --- |
| `MYGH_CLIENT_ID` | OAuth App 公开 Client ID |
| `MYGH_EXCHANGE_ORIGIN` | 可信 HTTPS 服务源地址，不含路径、端口或末尾斜杠 |

在 [Native CI](https://github.com/ht8-team/my_github/actions/workflows/native.yml) 选择 main 并运行工作流。配置在构建时生效，旧安装包不会自动改变。只配置 Client ID 时默认走设备码，无需用户手填。两个变量都留空时显示首次设置。不要将 Client Secret 写入仓库或 Actions。

## 验收

应用管理员可在 [Verify GitHub Device Flow](https://github.com/ht8-team/my_github/actions/workflows/device-flow.yml) 选择 main 并手动运行一次。它使用仓库的公开 Client ID 向 GitHub 请求只读身份权限的设备码，只检查返回结构及验证地址，不记录设备码、不轮询，也不换取令牌。正常构建不会自动执行这一步。

用权限有限的账号点击首页登录，确认浏览器进入 github.com 并显示项目自己的应用名。先拒绝一次，确认客户端没有保存账号。重新发起，允许只读身份权限，确认回到正确账号。浏览器拒绝自动打开应用时可以手动切回。GitHub 官网密码、通行密钥和二次验证都由浏览器处理。

Actions 使用模拟上游校验换码协议，测试错误 state、重复回调、取消、拒绝和代理隔离。手机和平板模拟器使用测试配置，不会对真实账号发起授权。真实 OAuth App 的验收需要部署方在可信环境中完成。
