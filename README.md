# MyGitHub

[![Native CI](https://github.com/ht8-team/my_github/actions/workflows/native.yml/badge.svg)](https://github.com/ht8-team/my_github/actions/workflows/native.yml)

MyGitHub 是面向 Windows、Android 手机和平板、Linux 终端的第三方 GitHub 客户端。三端共享一套 C++20 核心，通过 libcurl 访问 GitHub REST 和 GraphQL API，通过 libgit2 计算并核对文件的 Git blob ID。Windows 还使用 libgit2 处理本地仓库与 Git 协议，用 libcurl 传输 Git HTTPS 数据。无需安装 Git 或 GitHub CLI。设备码、Token 和 SSH 可直接连接 GitHub。自动回调登录需要项目维护者配置 OAuth App 以及可信的 HTTPS 换码服务。

[Linux CLI](#linux-cli) · [WebDAV 同步](#webdav-同步) · [平台与开源依赖审查](docs/platforms.md) · [macOS 预留](macos/README.md)

## 公开下载

[最新版本和更新记录](https://github.com/ht8-team/my_github/releases/latest) · [历史版本](https://github.com/ht8-team/my_github/releases) · [SHA-256 校验文件](https://github.com/ht8-team/my_github/releases/latest/download/SHA256SUMS)

以下链接始终指向最新公开版本，下载无需登录 GitHub。

| 下载 | 适用平台 | 使用方式 |
| --- | --- | --- |
| [MyGitHub.apk](https://github.com/ht8-team/my_github/releases/latest/download/MyGitHub.apk) | Android 8.0 及以上的 ARM64 手机和平板 | 安装前请查看发布页的签名说明。另附 [Android 依赖许可](https://github.com/ht8-team/my_github/releases/latest/download/MyGitHub-android-notices.zip) |
| [MyGitHub-x64-windows.zip](https://github.com/ht8-team/my_github/releases/latest/download/MyGitHub-x64-windows.zip) | Windows 10/11 x64 | 解压后打开 MyGitHub.exe。程序未做商业代码签名 |
| [MyGitHub-x64-linux.tar.gz](https://github.com/ht8-team/my_github/releases/latest/download/MyGitHub-x64-linux.tar.gz) | Linux x86-64 | 解压后运行 `./mygithub -h`。HTTPS 需要系统根证书 |

**调试签名预览包可能无法覆盖升级。** 卸载会删除本机账号，请先导出并核对加密备份。建议先用权限受限的测试账号。可使用 PowerShell 的 `Get-FileHash .\MyGitHub.apk -Algorithm SHA256` 核对下载文件，Windows 压缩包请换成对应文件名。

[Native CI](https://github.com/ht8-team/my_github/actions/workflows/native.yml?query=branch%3Amain) 仍提供按提交构建的临时测试包。这些 Artifacts 需要登录 GitHub 且有保留期限。

## Linux CLI

解压后直接运行。Windows 在标题栏或欢迎页上方、Android 在顶部标题下方显示版本。Linux 支持 `--version`、`--verison` 和 `-V`。

```sh
./mygithub --version
./mygithub status
./mygithub history /path/to/repo
./mygithub --proxy socks5://127.0.0.1:1080 probe
./mygithub --vault ./work.zip login
./mygithub --base ./work.zip --vault ./both.zip --proxy http://127.0.0.1:8080 login
./mygithub --vault ./both.zip accounts
./mygithub -d -color --vault ./both.zip --account 123 repos
./mygithub --vault ./both.zip --account 123 export ./one.zip
./mygithub --vault ./restored.zip import ./one.zip
```

- `login` 在终端隐藏输入 PAT，验证后首次输入一次备份密码。使用 `--base` 时先解锁原档案，新增账号后另存到新文件。代理需要认证时加 `--proxy-user 用户名`，先输入代理密码。默认直连。账号请求沿用该档案的代理。
- 默认档案是 `~/.config/mygithub/profiles.zip`。可直接把 Windows 或 Android 导出的加密 ZIP 传给 `--vault`。新文件权限为 0600，不覆盖已有文件。交互终端通过 Linux 会话密钥环复用密码，导入导出默认沿用原密码。密钥环不可用、会话结束或重启后需重新输入。用 `--new-password` 给新文件换密码，`mygithub forget-password` 清除会话记录。管道保持原有输入顺序，创建新文件时仍要求两行相同的新密码，不使用密钥环。多账号用 `accounts` 查 ID，再用 `--account` 指定。
- `probe` 测试到 GitHub 的连接，`check` 验证身份，`repos`、`stars`、`issues`、`pulls`、`inbox` 读取第一页。SSH 档案的 `repos` 显示绑定仓库的分支。命令结果写到标准输出，诊断写到标准错误。运行 `-h` 查看完整选项。令牌和密码不要放到命令行、脚本或历史记录中。

## WebDAV 同步

Windows 在欢迎页选择「备份与同步」或打开右上角账号菜单。Android 在首屏或「我的」选择「WebDAV 同步」。这是手动同步，范围与[加密 ZIP](#导出加密-zip)相同，包含登录令牌、绑定代理、SSH 私钥与口令、备注和分组，不包含浏览器登录状态、独立代理库、本地仓库和界面偏好。

1. 在自己的可信 WebDAV 服务中先创建目录。填写完整的 HTTPS 文件地址，例如 `https://dav.example.org/backups/mygithub.zip`。服务需支持 Basic 认证、GET 和条件 PUT。WebDAV 直连，不跟随重定向，不使用账号代理。
2. 输入 WebDAV 用户名、应用密码和**另一个独立的备份密码**。WebDAV 应用密码仅本次使用，备份密码与本机 ZIP 共用。首次上传请先妥善保管备份密码，建议使用随机长密码。
3. 上传时先读取远端。新文件仅在不存在时创建。已有文件必须能解密且提供强 ETag。按 ID 合并，同一账号以本机为准，远端独有账号保留。删除本机账号不会删除云端副本。若遇并发修改，请先重新下载核对。
4. 下载预览后逐个选择档案，核对身份和代理再保存。更新已有账号需确认。令牌或证书过期时仍须重新授权。服务端需正确执行条件请求，云端历史版本的保留策略由服务端决定。

```sh
./mygithub --vault ./both.zip dav-push https://dav.example.org/backups/mygithub.zip alice
./mygithub --vault ./received.zip dav-pull https://dav.example.org/backups/mygithub.zip alice
```

CLI 在没有记住备份密码时先输入备份密码，再输入 WebDAV 应用密码。上传沿用本地 ZIP 密码。下载写入新的加密文件，可先用 `accounts` 核对，再逐个用 `check` 验证。服务器登录信息不会写入 ZIP。

## Windows 本地工作区

![Windows 本地工作区，左侧显示文件变更和提交区，右侧显示带双行号的差异](docs/screenshots/light-changes.png)

[欢迎页](docs/screenshots/light-welcome.png) · [克隆仓库](docs/screenshots/light-clone-github.png) · [深色历史记录](docs/screenshots/dark-history.png) · [提交确认](docs/screenshots/light-commit.png) · [账号与代理](docs/screenshots/dark-account.png) · [在线仓库](docs/screenshots/light-repo.png) · [内嵌分支搜索](docs/screenshots/light-compare-search.png) · [比较分支](docs/screenshots/dark-compare-behind.png) · [干净工作区](docs/screenshots/light-clean.png) · [分支列表](docs/screenshots/light-branches.png) · [紧凑历史页](docs/screenshots/dark-history-small.png)

1. 按 `Ctrl+O` [选择或粘贴仓库根目录](docs/screenshots/light-repository-add.png)，也可以直接拖入文件夹。选中普通文件夹后，点「初始化…」并核对初始分支才会创建仓库。
2. 在「变更」中单击文件查看差异，点击复选框或按空格切换是否包含在本次提交中。顶部复选框只切换可见且允许勾选的文件。没有已暂存文件时默认选中可提交项，已有暂存时默认只勾选暂存版本。外部修改后按 `F5` 刷新。
3. **只有勾选的文件会进入本次提交。** 勾选本身不会改动 Git 索引。「暂存文件」和「取消暂存」则立即更新索引。同一路径存在两种版本时，只能直接勾选暂存版本，若需提交工作区完整内容请先显式暂存。未暂存文件会读取提交时的磁盘内容。
4. 只勾选一个文件时可直接使用建议摘要。也可以手写摘要和说明，按 `Ctrl+Enter` 核对文件、分支和本次提交身份。未勾选的暂存文件仍留在索引中。不会自动推送、修改全局 Git 身份或执行钩子。需要签名、LFS 或钩子时请用原有 Git 工具完成写入。
5. 在「历史记录」中选择一条提交，再选中间栏的文件查看补丁。滚动到列表底部附近会自动加载更早的记录，每次 100 条。双击提交或点「展开说明」查看作者、完整 ID 和多行正文。拖动文件与差异之间的分隔线可调整栏宽。可复制完整提交 ID，或选择另一条本地分支，查看领先、落后数量和当前分支独有的提交。新建分支会保留本地更改。

[历史操作](docs/screenshots/dark-history.png) · [撤销提交](docs/screenshots/light-undo.png) · [选择拣选目标](docs/screenshots/dark-pick-target.png)

### 窗口和菜单

在本地仓库中，菜单、账号和窗口按钮位于同一行。拖动菜单与账号之间的空白处可移动窗口，双击可[最大化或还原](docs/screenshots/dark-title-maximized.png)。按 `Alt+空格` 打开 Windows 系统菜单。应用启动时如果已开启高对比度，将保留系统标题栏。

按 `Alt` 或 `F10` 将焦点移到[菜单栏](docs/screenshots/light-title-keys.png)，左右键切换菜单，回车或向下键打开。菜单栏获得焦点时，按 `Esc` 可以回到原来的编辑框或列表。也可以按 `Alt+F`、`Alt+E`、`Alt+V`、`Alt+R`、`Alt+B`、`Alt+H` 分别打开文件、编辑、视图、仓库、分支和帮助。

打开[文件菜单](docs/screenshots/light-menu-file.png)后，把指针移到[分支](docs/screenshots/dark-menu-branch.png)等其他标题上就能切换。也可以用左右键切换，使用上下键跳过灰色命令和分隔线。按 `Home` 或 `End` 跳到首尾，按回车或空格执行。按 `Esc` 或点击菜单外部可以取消。[小窗口中的仓库菜单](docs/screenshots/light-menu-compact.png)可以用滚轮浏览。

### 提交摘要和共同作者

- 点击摘要旁的[头像](docs/screenshots/light-commit-identity.png)，查看这次提交使用的 Git 姓名、邮箱和配置来源。可直接进入「Git 选项…」修改。切换 GitHub 登录账号后，请核对这里的署名。没有设置账号专属身份时，多个账号可能使用同一份 Git 配置。
- 按 `Ctrl+G` 聚焦摘要。只勾选一个文件时，输入框会[显示建议](docs/screenshots/light-commit-suggestion.png)，例如 `更新 workspace.cpp`。留空即可使用。手写摘要优先，切换勾选不会覆盖它。多文件提交需要填写摘要。
- 提交按钮显示全部待提交文件数，包括筛选外已选中的文件。摘要超过 50 个字符时会出现[小灯泡提示](docs/screenshots/dark-commit-length.png)，仍可正常提交。
- 点说明框底部的[添加共同作者](docs/screenshots/light-co-authors.png)，逐个填写姓名、邮箱，点「添加」，最后点「完成」。点击已有姓名可再次打开列表，选择要移除的人。**请先征得对方同意，邮箱会写入 Git 历史。** 可使用对方 GitHub 设置里的 `noreply` 邮箱。
- 在[确认窗口](docs/screenshots/dark-co-authors-confirm.png)核对主作者、`Co-authored-by` 署名和文件。取消会保留草稿。提交成功后清除当前草稿。修改已有提交时，原有署名仍在说明文本中，可直接编辑。

应用只在当前进程内按账号、仓库和分支保留草稿及共同作者。退出程序后不会恢复未提交的草稿。

### 仓库设置

从「仓库 → 仓库设置…」进入「远程仓库」。输入 `owner/repo` 或 `https://github.com/owner/repo.git`，核对目标并勾选确认后保存。尚未关联远程时，已有提交的仓库也可点「发布新仓库…」进入独立的发布向导。

- **保存不会联网或推送**。地址写入本地仓库，所有使用该仓库的账号和 Git 工具都会受影响。保存后先核对账号和代理，再点「抓取」。请勿同时在其他工具中同步此仓库。
- 更换地址前，原有的 origin 跟踪分支和 PR 缓存引用会保留在 `refs/mygithub/origins/<标识>/` 下。可用 `git for-each-ref refs/mygithub/origins` 查看。备份保留引用目标，不复制引用日志。已发布的历史仍受保护。
- 仅编辑标准 GitHub HTTPS origin。SSH、含凭据的 URL、多地址、独立推送地址或自定义抓取规则请用 Git 管理。窗口不提供删除远程或更改 Fork 目标的操作。

从变更页点击提交头像可直接进入「Git 配置」。在「Git 配置」中选择「为此仓库指定姓名和邮箱」，填写后查看提交预览并保存。例如，工作项目可填写公司邮箱，个人项目仍用 Git 默认邮箱。切换回「沿用 Git 默认配置」并保存，会移除仓库里的 `user.name` 和 `user.email`。

仓库设置会影响使用同一仓库的其他 Git 工具、账号、关联工作树和附注标签。**如果只想为一个账号改署名**，请用「选项 → Git」。该档案的提交身份优先于仓库设置。两处设置都不会切换 GitHub 登录账号，也不会改写已有提交。

打开「忽略文件」可直接编辑仓库根目录的 `.gitignore`。例如，输入以下两行会忽略日志，同时保留示例文件。

```gitignore
*.log
!example.log
```

- 可切换三个页面后一起保存。依次写入忽略文件、提交身份和远程地址。保存中途失败时窗口会保留草稿，已完成的步骤不会撤销。
- 保存后自动刷新变更列表。已跟踪文件不受忽略规则影响。已有暂存版本保持不变，新增的规则不会自动加入本次提交。
- 支持不超过 256 KiB 的 UTF-8 文本，保留已有 BOM 和统一的 LF 或 CRLF。清空文字会保留文件。其他程序改过文件时，请复制草稿并重新打开设置。

### Windows 选项

按 `Ctrl+,`，或在「文件 → 选项」、右上角账号菜单、欢迎页底部打开。左侧可用方向键切换页面。

| 页面 | 可以做什么 |
| --- | --- |
| [账号](docs/screenshots/light-options-accounts.png) | 点右上角「添加账号」可登录 GitHub.com 或使用 Token、SSH。双击切换账号，点行末的「···」或按 `Shift+F10` 打开编辑和移除入口。 |
| [Git](docs/screenshots/dark-options-git.png) | 为当前账号设置提交姓名、邮箱及初始分支。默认沿用 Git 身份和 `main`。未登录时单独保存本地档案。 |
| [外观](docs/screenshots/light-options-appearance.png) | 按 Ctrl+Shift+U 直达外观，15 套配色可自由组合浅色、深色或跟随系统。选择制表符宽度、默认分栏和历史日期格式。点「取消」或按 Esc 恢复原主题。 |
| [网络](docs/screenshots/dark-options-network.png) | 选择任一已保存账号测试 GitHub API 连通性。测试不会切换账号，也不会发送 GitHub 令牌。要改连接方式，点「编辑代理」。 |
| [集成](docs/screenshots/light-options-tools.png) | 选择默认编辑器和终端。此 Windows 用户下的所有账号共用这两个选项。 |

Git、外观和集成选项点「保存」后生效，保存在这台电脑的 Windows 用户档案中，不随账号 ZIP 导出。姓名和邮箱会写入提交历史，提交前可以再次核对。选项不会修改全局 Git 配置、重命名已有分支或更改附注标签使用的 Git 身份。

### 在外部工具中打开工作区

[没有本地更改](docs/screenshots/dark-clean-small.png)时，顶部会按仓库状态推荐发布、同步、查看搁置或预览拉取请求。下方可直接打开编辑器、资源管理器，或在浏览器中查看关联的 GitHub 仓库。

- 按 `Ctrl+Shift+A` 打开整个仓库。要临时换一个编辑器，按 `Ctrl+Alt+Shift+A`，在[打开方式](docs/screenshots/dark-open-with.png)中选择程序。要更改默认值，点编辑器旁的「选项」。
- 自动检测常见安装位置中的 Visual Studio Code、VS Code Insiders、Cursor、Sublime Text、Zed 和 Notepad++。如果[未找到编辑器](docs/screenshots/light-open-with-missing.png)，可浏览选择可信的本机 `.exe`。打开整个仓库需要编辑器支持文件夹参数。
- 右键单击变更、历史或搁置列表中的文件可单独打开。**打开的是工作区磁盘上的当前文件**，历史版本和搁置内容仍在应用中预览。已删除或路径不可用的文件无法打开。
- 按 Ctrl + 反引号，在仓库根目录启动 Windows PowerShell 或命令提示符。从变更页打开编辑器或终端后，切回原工作区会自动刷新一次。也可以按 `F5` 手动刷新。

从旧版本升级时请留意，`Ctrl+Shift+F` 现在打开资源管理器，抓取改用 `Ctrl+Shift+T`。差异页改用 `Ctrl+Shift+Space` 清空行选择。

### 新建本地仓库

1. 在[欢迎页](docs/screenshots/light-welcome.png)点「新建仓库」，或在[当前仓库列表](docs/screenshots/light-repositories.png)中点「添加 → 新建仓库」，也可以按 `Ctrl+N`。无需登录 GitHub。
2. 填写名称和本地父目录，在[窗口底部](docs/screenshots/light-new-repo.png)核对完整路径。比如名称填 `desktop-notes`，父目录选 `D:\Code`，仓库就会建在 `D:\Code\desktop-notes`。如果[目录已存在](docs/screenshots/dark-new-repo-existing.png)，请关闭新建窗口，按 `Ctrl+O` 打开或初始化。
3. 默认生成 `.gitattributes`。可添加 README、选择忽略规则和 MIT 或 ISC 许可证。描述会写入仓库说明，勾选 README 后也会写入正文。选择许可证时请确认版权所有者姓名。
4. 勾选「创建首次提交」会将本次生成的文件提交到所选初始分支（默认 `main`），姓名和邮箱将写入 Git 历史。也可[取消勾选](docs/screenshots/dark-new-repo-uncommitted.png)，创建后在变更页检查文件再提交。开启 Git 提交签名时，请使用支持签名的工具提交。

如果右上角提示「嵌套仓库」，说明父目录在另一个 Git 仓库内。继续会创建独立的 Git 仓库，不会将它注册为子模块。想让两个项目完全分开，可以选择与原仓库同级的目录。

创建成功后自动打开仓库，加入当前账号的最近列表。本次操作不会新建 GitHub 远程仓库或上传文件。

### 发布到 GitHub

1. 在普通分支上完成首次提交。没有 `origin` 配置且没有残留的同名跟踪引用时，点击[工具栏中的「发布仓库」](docs/screenshots/light-publish-worktree.png)，也可按 `Ctrl+P`。
2. 在[发布窗口](docs/screenshots/light-publish-repo.png)选择 OAuth 或 Token 账号，核对连接方式。可以发布到个人账号或[组织](docs/screenshots/dark-publish-org.png)。这里的账号只用于本次发布。切换后会恢复私有设置并清空组织选择。
3. 填写名称和可选描述。空格等字符会替换为短横线，底部显示实际名称。默认私有。取消勾选后，仓库及推送的提交历史将[公开可见](docs/screenshots/dark-publish-public.png)。
4. 核对所有者、可见性、分支和提交。**当前分支的完整历史都会上传**，包括过去提交后又删除的内容。未提交文件不会上传。推送可能触发 Actions。请先检查敏感信息。

OAuth 登录请勾选「仓库读写和通知」。使用 Token 时需要建仓和推送权限，组织还可能限制成员建仓。组织列表只显示 API 返回的前 100 个可见组织。若建仓结果未确认，请先在 GitHub 核对同名仓库。若已创建并设置 `origin`，但推送中断，请先抓取并检查远程分支。应用不会自动删除远程仓库或强制推送。

### 切换仓库与分支

[展开仓库面板](docs/screenshots/light-foldout-repositories.png) · [最近使用](docs/screenshots/dark-repositories-recent.png) · [展开分支面板](docs/screenshots/dark-foldout-branches.png) · [模糊搜索](docs/screenshots/dark-branches-filter.png) · [合并预检](docs/screenshots/dark-merge-source.png)

按 `Ctrl+T` 打开仓库面板，按 `Ctrl+B` 打开分支面板。在两个面板之间切换时，可以直接点击另一个工具栏按钮。按 `Esc`、再次点击当前按钮或点击面板旁的暗色区域可关闭面板。

- 在筛选框按 ↓ 跳到列表首项，按 ↑ 跳到末项。在首项按 ↑ 或末项按 ↓ 可返回筛选框。单击列表项或按回车确认。
- 点「当前仓库」查看当前账号的全部本地仓库。输入别名、原名、本地路径或 GitHub 的所有者和仓库名即可筛选。悬停或按 F1 查看完整路径。右上角「添加」可克隆、新建或添加已有仓库。
- 右键单击仓库可[设置别名](docs/screenshots/light-repository-alias.png)、复制真实名称或路径、打开资源管理器或前往 GitHub。[移除仓库](docs/screenshots/dark-repository-remove.png)只移除当前账号的记录，磁盘文件和远程仓库都会保留。
- 每个账号的完整列表与最近 10 条记录在本机用 Windows DPAPI 加密保存。仓库超过 7 个时，顶部列出最近用过的 3 个其他仓库。「文件 → 清空最近记录」保留完整列表和别名。
- [找不到原目录](docs/screenshots/dark-repository-missing.png)时，可重试原路径或[选择移动后的仓库](docs/screenshots/light-repository-locate.png)。请核对新位置，打开成功后会保留原别名。重新定位不会初始化新仓库。
- 点「当前分支」查看默认分支、最近使用、其他本地分支和可新建跟踪的 origin 分支。输入名称的一部分即可筛选。[没有匹配项](docs/screenshots/light-foldout-create.png)时按 Enter 会把输入内容带入[新建分支窗口](docs/screenshots/light-branch-proposed.png)，取消不会创建分支。
- 需要合并时，在列表底部选「选择分支合并到…」，核对目标分支和冲突预览。
- 分支名显示不全时，可拖动「当前分支」右边缘[加宽按钮](docs/screenshots/dark-toolbar-wide.png)。同步按钮也可单独调整。双击边缘恢复默认宽度，临时缩小窗口会保留设置。

### 创建拉取请求前先看差异

1. 在本地仓库中按 `Ctrl+Alt+P`，或选择「分支 → 预览拉取请求」。[工作区没有本地更改](docs/screenshots/light-clean-pull.png)时，应用会根据搁置、同步和分支状态推荐下一步操作。
2. [预览窗口](docs/screenshots/light-preview-pull.png)优先选中 origin 的默认分支。若默认分支未知，点击[选择目标分支](docs/screenshots/light-preview-pull-choose.png)并搜索名称。箭头从当前分支指向目标分支。差异从两者的共同祖先算起，只包含当前分支已提交的更改。
3. 点击文件查看差异，可切换[左右分栏](docs/screenshots/dark-preview-pull-split.png)或隐藏空白。顶部显示提交数量，较大的变更可能省略增删统计。底部显示本地合并预检结果、目标提交短 ID 和分支名。即使存在冲突，也可以先在 GitHub 发起讨论。
4. 「在 GitHub 创建」会复核分支后打开浏览器，在官网核对账号和分支并提交。若按钮不可用，请检查当前分支是否有独有提交、是否已推送并与 origin 同步。

预览从本地读取，不会自动联网、切换分支或上传文件。若列表缺少远程分支或数据过旧，关闭预览，按 `Ctrl+Shift+T` 抓取 origin 后再打开。窗口内的「刷新」只重新读取本地记录。最终合并状态和分支保护规则以 GitHub 为准。

### 在本地查看拉取请求

1. 打开带 GitHub HTTPS `origin` 的仓库，按 `Ctrl+B`，选择[拉取请求](docs/screenshots/light-pulls.png)。只有打开这个标签时才联网。未登录时可匿名读取公开仓库，已登录时使用当前 OAuth 或 Token 账号及其代理。
2. 输入 `#42`、作者、标题或分支名[筛选已加载的请求](docs/screenshots/dark-pulls-filter.png)。每页最多 30 条，点「加载更多」继续。右键可复制链接或在浏览器查看。浏览器使用自己的登录状态和网络。
3. 悬停在列表项上，或用方向键选择后按 `F1`，[快速查看说明、目标分支和检查结果](docs/screenshots/light-pull-quick.png)。按 `Esc` 关闭预览，搜索词和选中行都会保留。空间不足时可以直接打开详情。
4. 点击一条请求或按 Enter，在[详情窗口](docs/screenshots/dark-pull-detail.png)核对提交、来源、账号和代理。点检查摘要查看[前 12 项检查](docs/screenshots/dark-pull-checks.png)。确认检出后才会从 origin 抓取代码。同名本地分支指向其他提交时不会覆盖。未提交的更改可以留在原分支或带到审查分支。

检查结果需要登录并有权读取仓库的检查和提交状态。总结果由 GitHub 汇总。未登录、没有检查和读取失败会分别提示，按 `F5` 可重新查询。

[没有开放的请求](docs/screenshots/light-pulls-empty.png)时，可以从默认分支新建分支。已知 origin 默认分支且当前非默认分支与本地记录的远程分支同步时，按 `Ctrl+R` 可在浏览器比较并创建 PR。若同步状态过旧，请先抓取。应用不会自动推送或提交 PR。

审查分支不会自动跟踪贡献者的 fork。检出不会运行项目，请先审查代码。若远端已更新或关闭，按 `F5` 刷新列表后再选。

### 查看提交和文件统计

在[历史页](docs/screenshots/light-history.png)，上方摘要显示整次提交相对第一父提交的增删行数。切换到[另一个文件](docs/screenshots/dark-history-file.png)时，只有文件名旁边的行数跟随变化。隐藏空白只影响文件预览。纯二进制变更、没有行变化或无法完整统计时会省略数字。

点击短 ID 旁边的复制图标，或在提交列表按 `Ctrl+C`，可以复制完整提交 ID。悬停在提交上或按 `F1` 查看作者、本机时区的提交时间、提交 ID 和标签。在文件列表中，同样的操作会显示路径和变更类型。按 `Esc` 关闭提示。

### 分享某次提交或单个文件的差异

按 `Ctrl+2` 打开历史记录，单选一条提交。右击提交可「复制提交链接」，在中间文件列表右击某个文件可「复制文件差异链接」。两处的「在 GitHub 上查看」都会打开对应的网页。文件链接指向提交里的差异，即使工作区中的文件已删除也可以分享。

向上箭头表示本地记录的 `origin` 分支尚未包含该提交。悬停或按 `F1` 可查看详情。链接仅对已确认包含该提交的 GitHub HTTPS `origin` 启用。若刚换过设备或分支，先抓取再按 `F5` 刷新。复制链接不会推送代码，访问私有仓库仍需要网页端有相应权限。

### 双向比较分支

在变更页或历史页按 `Ctrl+Shift+B`，或点击历史页左栏的分支搜索框。直接输入名称的一部分即可筛选本地分支和已抓取的 `origin/分支名`。右侧保留原来的提交差异。分支旁的 ↓ 表示当前分支落后多少次提交，↑ 表示领先多少次。

用上下键选中分支，按回车或单击开始比较。按 `F1` 查看完整名称。搜索框内的 `Ctrl+Backspace` 可删除选中文字或光标前一段分支名。移开焦点保留原来的比较，按 `Esc` 或点击 × 返回完整历史。默认的「落后」列出对方独有的提交，「领先」列出当前分支独有的提交。点击方向按钮或聚焦后按左右键切换。

「落后」有提交时，左栏底部会提示是否可快进或存在冲突。点击合并按钮或旁边的下拉菜单，可预览普通合并、压缩合并或将当前分支变基到比较分支。确认前会检查分支位置、索引和工作区。远程比较只读取本机跟踪引用，应先抓取最新状态。不会自动推送。

### 调整工作区布局

拖动分隔线，或在对应的列表中按 `Ctrl+8` 缩窄、`Ctrl+9` 加宽。双击分隔线恢复默认宽度，也可使用「视图」菜单。侧栏、历史文件栏和搁置文件栏分别记住上次设置。窗口变窄时会临时收窄，放大后恢复。

### 多选变更文件

**高亮行用于批量操作，勾选框决定提交范围。** 例如[这张截图](docs/screenshots/light-changes-multiple.png)中有两行蓝色高亮，提交按钮显示三个文件。另一个已勾选的文件在筛选范围外，黄色提示可以带你查看它。

| 在文件列表中操作 | 效果 |
| --- | --- |
| `Ctrl` + 单击文件名 | 逐项加入或移出多选范围 |
| `Shift` + 单击、方向键或 Home / End | 从起点连续选择一段 |
| `Ctrl+A` | 高亮全部可见行，保留原有勾选 |
| 空格或回车 | 逐项切换可提交行的勾选状态。部分勾选的文件会先取消勾选 |
| 右键已高亮的行 | 批量勾选、取消勾选、丢弃变更、添加忽略规则或复制路径 |
| `Ctrl+C` | 按显示顺序复制相对路径，每行一条。同一路径的两个版本只复制一次 |
| `Esc` 或单击文件名 | 回到单文件差异 |

多选时点击某一行的复选框只切换该行。右键「勾选选中项」会包含对应文件的全部可提交更改，包括先前只勾选了部分行的文件。需要保留部分行时，请在提交前检查[带横线的复选框](docs/screenshots/dark-changes-multiple-lines.png)。

[长路径和不同版本](docs/screenshots/light-changes-paths.png) · [窄栏下的匹配文字](docs/screenshots/dark-changes-paths-compact.png)

### 丢弃和找回变更

在「变更」列表中选中文件，按 `Delete` 或右键选择「丢弃变更…」。[确认窗口](docs/screenshots/light-discard-selected.png)列出实际会移除、重建、还原或保留的工作区文件。默认选中「取消」，按 `Esc` 可以退出。

**按整份文件处理。** 同一路径的暂存版和工作区版会一起还原，即使只选中其中一行，或只勾选了部分差异。未跟踪的新文件会从工作区移除。要处理列表中的全部变更，在空白处右击或选择「仓库 → 丢弃全部变更…」。[全部丢弃](docs/screenshots/dark-discard-all.png)也会包含筛选外文件，窗口会单独标出。

误操作后，使用**同一 Windows 用户和应用账号**打开原工作区，在原分支和原提交下选择「仓库 → [恢复上次丢弃](docs/screenshots/light-discard-restore.png)…」。可按从新到旧的顺序逐次恢复。遇到同名新编辑时会停止。恢复后请重新勾选需要提交的文件。

恢复记录由 Windows DPAPI 加密存放在[当前数据目录](#本机存储与跨端迁移)的 `recovery` 子目录中，成功恢复后移除对应记录。未恢复的记录会继续占用磁盘空间。清除这些文件会失去恢复能力。记录不随 Git 同步，也不在账号备份中。每批原始文件和需另存的暂存内容合计最多 64 MiB，检出内容也最多 64 MiB。暂不处理链接、子模块或冲突状态。

### 忽略文件和文件夹

在「变更」列表右击文件，或按 `Shift+F10`。选择操作后，先核对仓库名和准备写入的规则，再点「添加规则」。按 `Esc` 取消。

| 想忽略的内容 | 选择的操作 | 写入仓库根目录 `.gitignore` 的示例 |
| --- | --- | --- |
| 一个或多个具体文件 | [忽略文件](docs/screenshots/light-ignore-files.png)，可先按 Ctrl 或 Shift 多选 | `/tmp/readme.txt` |
| 某个目录下的所有文件 | 右击单个文件，展开[忽略文件夹](docs/screenshots/dark-ignore-folder.png)，选择对应层级 | `/tmp/cache/` |
| 仓库各处的同扩展名文件 | [忽略所有 .log 文件](docs/screenshots/light-ignore-extension.png) | `*.log` |

**忽略规则只影响未跟踪的文件。** 已跟踪的文件仍会显示变更。所有文件都留在磁盘上。多选时会跳过 `.gitignore` 自身。新增规则不会自动暂存或提交。要与协作者共享规则，请单独检查并勾选 `.gitignore`。要撤销，删除对应规则后按 `F5` 刷新。

### 筛选变更文件

在「变更」页按 `Ctrl+L`，或点文件计数右侧的筛选图标。输入路径的一部分即可查找，支持 `/` 和 `\`。也可以按顺序输入不连续的字符，例如 `cch` 能找到 `src/cache.cpp`。匹配不区分大小写，连续匹配优先。

- 点「筛选」可按已勾选或未勾选、变更类型、暂存或工作区版本缩小范围。不同组的条件同时生效。同组内再点一次当前选项即可取消。
- **筛选不会取消已勾选的文件。** 例如先勾选 README，再筛选 `src/` 并勾选全部，README 也会提交。列表下方的黄色提示可以切换到全部待提交文件，确认窗口会给隐藏项加上「筛选外」标记。点「查看已勾选」会返回列表，保留提交草稿。
- 在筛选框中按回车转到文件列表。按 `Esc` 清除条件，再按一次收起筛选栏。查看历史后返回变更页会保留筛选，打开其他仓库会清空条件。

[路径筛选](docs/screenshots/light-filter-path.png) · [模糊匹配](docs/screenshots/dark-filter-fuzzy.png) · [紧凑窗口](docs/screenshots/dark-filter-compact.png) · [无匹配文件](docs/screenshots/light-filter-empty.png) · [提交确认](docs/screenshots/dark-filter-confirm.png) · [复核已勾选的文件](docs/screenshots/light-filter-included.png)

### 查看多次提交的合计差异

1. 按 `Ctrl+2` 打开「历史记录」，单击一条提交，再按住 `Shift` 单击另一条。也可按 `Shift+↑/↓` 调整范围，或用 `Ctrl+A` 全选已加载的提交。列表有更多历史时，可先滚动加载。
2. 选择中间栏的文件，查看整个范围的净变化。比如先添加一行再删除，合计差异中不会出现这一行。点「提交列表」核对选中的作者、摘要及比较基准。合并历史可能包含其他分支的提交，标题会提示额外计入或未计入的数量，列表会标出未计入的条目。
3. 按住 `Ctrl` 单击可逐条增减选择。选择不连续时，点「补齐中间提交」再查看差异。`Ctrl+C` 在历史列表中按显示顺序复制所有选中的完整提交 ID，每行一个。按 `Esc` 回到当前行。
4. 批量拣选可以跳过中间提交，无需补齐。要修改或重置单个提交，可在选中行右击「仅选择此提交」。

### 拖到分支拣选

1. 在「历史记录」中拖动一条提交，也可先按住 Ctrl 跳选多条。将鼠标移到顶部「当前分支」，保持按下，等待分支列表展开。滚轮可浏览更多本地分支。
2. 拖到目标分支上松开，核对预览后再确认。默认保留当前分支和工作区。若希望完成后切换，开始拖动后按住 Shift 再松开鼠标。按 Esc 或在面板标题处松开可取消。
3. 例如将 main 上的两个修复拖到 stable，跳过中间的实验提交。确认时会按从旧到新的顺序列出两个修复。不会推送，也不会移动 main。需要新建目标分支时请使用右键拣选菜单。

在比较历史的「落后」列表中，可以把对方独有的提交拖到当前分支，确认后将更新当前工作区。拖动单条合并提交时先选择父提交，批量拣选使用第一父提交。

### 拖动提交与键盘重排

按 `Ctrl+2` 打开普通历史记录。可拖动单条提交，也可先按住 `Shift` 连选或按住 `Ctrl` 跳选，再从选中的行开始拖动。

- **两行之间出现插入线**时松开即可预览重排。移动的提交保持原来的先后关系。拖到列表上、下边缘可以滚动，松开前请将光标移回列表内。
- **行中央出现「压缩」**时松开会把目标提交加入压缩范围，并采用它的位置和摘要。按 `Esc` 或在提交列表与分支面板之外松开可以取消。
- **使用键盘**时，右击选择「重排此提交…」或「重排 N 个提交…」。用上下键移动插入线，`Home` 和 `End` 可跳到已加载列表的开头和末尾，`Enter` 预览，`Esc` 退出。

确认窗口按新顺序从新到旧列出改写范围，标出原行号、移动项、空提交及已解决的冲突。核对后点「确认重排」。如需恢复，右击最新提交，选择「撤销上次重排…」。重排和压缩使用下述相同的历史保护和会话内撤销条件。

### 把多条本地提交压缩为一条

1. 建议先抓取远程更新。按 `Ctrl+2` 进入普通历史记录，按住 `Shift` 连选或按住 `Ctrl` 跳选，右击希望保留其位置和摘要的那一条，选择「压缩 N 个提交…」。
2. 例如从旧到新依次有 A、B、C、D，选 A 和 C 并右击 C，结果为 B、AC、D。右击 A 则为 AC、B、D。B 和 D 保留独立提交及原作者，提交 ID 可能变化。跳选出现冲突时，按提示逐项处理。若最终文件内容发生变化，操作会停止。
3. 编辑摘要、说明和提交者。默认保留最早所选提交的作者，其他作者会列在说明末尾，可在确认前修改。确认后只更新本地历史，磁盘文件、已暂存内容和未提交的修改保持不变。
4. 要恢复原历史，在本次会话中右击最新提交，选择「撤销上次压缩…」。该操作需要分支引用日志和未被覆盖的 `ORIG_HEAD`。切换仓库、分支或移动分支顶端后，撤销入口会消失。

从最早选中项到分支顶端的整段历史都要检查，包括未选中的提交。浅克隆、合并提交、签名、特殊编码、已有标签和本地远程跟踪分支覆盖的提交会阻止操作。应用不会自动推送或强制更新远程。

### 把多次提交拣选到另一个分支

1. 按 `Ctrl+2`，用 `Shift` 连选或用 `Ctrl` 逐个选择。例如选中第 1 和第 3 行后，右击其中一行，选择「拣选 2 个提交…」。应用会先应用第 3 行，再应用第 1 行，跳过第 2 行。
2. 选择目标分支，或输入新分支名并选择起点。普通历史可以从最早所选提交的第一父提交开始。比较分支的「落后」列表也可直接拣选到当前分支。取消勾选「拣选成功后切换到目标分支」可留在原分支并保留本地修改。
3. 如有冲突，按窗口里的提交序号逐文件处理。后面的提交可能再次修改同一文件。每次预览只在内存中进行，取消后不会创建分支或移动目标分支。
4. 核对清单、目标、提交者和邮箱，再点「拣选 N 个提交」。每条提交保留原作者和说明。合并提交按第一父提交计算，结果为空的提交也会保留，并在清单中标明。若需要为合并提交指定其他父提交，请单独拣选该条。

更新当前分支或自动切换前，请先提交或搁置工作区更改。整个操作只在本地执行，不会自动推送。如果目标已更新但切换失败，按提示直接切换分支即可，无需重复拣选。

### 修改、撤销、重置、还原与拣选

- **修改最近提交**　在「变更」左下角点「修改」，或在历史中右击最近提交。若只改说明，先取消所有文件勾选。确认前可查看原作者、本次提交者及选中的文件。完成或取消修改后会恢复之前的普通草稿。
- **撤销最近提交**　将分支移回第一父提交，保留磁盘文件。有暂存内容时保留整个索引。没有普通草稿时，自动恢复提交说明。撤销首次提交会让分支回到尚未提交的状态。
- **重置到此提交**　在普通历史中右击希望保留的那次提交，选「重置到此提交…」。例如 A、B、C 依次提交后，重置到 A 会从当前分支移除 B、C，保留磁盘上的最新内容和提交草稿。已有暂存内容时会保留整个暂存区，否则改动回到未暂存状态。确认前可核对分支、目标、移除数量，默认选中「取消」。
- 重置只更新本地分支，原位置记入 `ORIG_HEAD`，后续 Git 操作可能覆盖它。建议先抓取。可以落在已推送或已打标签的提交上。如果将移除的任何提交带有本地标签或已包含在远程跟踪分支中，操作会被阻止。比较分支时请先退出比较。
- **检出此提交**　在普通历史中右击较早的提交，选择「检出此提交…」。确认后，磁盘文件会切换到该版本，原分支仍停在原来的位置。若有未提交的更改，可将它们搁置在原分支，或尝试带到旧版本。有覆盖风险时会停止切换。
- **返回或继续开发**　工具栏显示「分离 HEAD」和短提交 ID。工作区干净时可点「返回原分支」，有修改时可从「分支」菜单返回。没有可用的切换记录时按 `Ctrl+B` 选择本地分支。要保留在旧版本上做的修改，点左下角「从此提交新建分支…」或按 `Ctrl+Shift+N`，再提交。切回原分支后，原来的提交草稿仍在；按 `Ctrl+H` 可查看并恢复搁置的变更。
- **从此提交创建分支**　在历史中右击选定提交，输入新名称并确认切换。原分支仍指向原来的提交。有未提交的更改时，可选择留在原分支或带过去。
- **还原此提交的更改**　在当前分支创建新的反向提交，原历史保留。还原前先提交或搁置本地更改。
- **拣选比较分支的提交**　在「历史记录」按 `Ctrl+Shift+B`，选中已抓取的 `origin/分支名` 或本地分支。在「落后」列表右击某次提交，选「拣选提交…」。默认目标为当前分支。核对来源、目标和提交说明后确认，工作区会更新，来源分支保持原样。只复制这次提交的改动，提交 ID 通常会改变，原提交仍可能列在「落后」中。
- **拣选到其他分支**　输入分支名的一部分筛选本地目标，用上下键选定，按回车预览。取消勾选「拣选成功后切换到目标分支」可留在当前分支。保留原作者。拣选或还原合并提交时可指定父提交，遇到冲突时先逐文件处理再确认。
- **拣选到新分支**　在目标窗口输入新名称（例如 `backport/issue-42`）。搜索无结果时自动显示新建选项，仍有匹配结果时可点「新建分支…」。按下方向键进入起点列表，核对分支名（例如 `release/preview`）和短提交 ID，点「预览拣选到新分支…」。普通历史也可选该提交的父提交作为起点。核对起点、分支名和说明，点「新建并拣选」。取消不会新建分支，成功后不会自动推送。

修改和撤销仅针对没有本地标签、且本地远程跟踪分支尚未包含的分支顶端提交。请先抓取以更新判断依据。修改将生成新的提交 ID，签名提交不提供修改入口。两项操作都会用原提交更新本地 `ORIG_HEAD`，不会自动推送。

### 在历史记录中管理 Git 标签

1. 按 `Ctrl+2` 打开历史记录，右击目标提交，选择「创建标签」。留空附注可创建轻量标签。填写附注后，先核对窗口中的本地 Git 姓名和邮箱。附注作者与右上角的在线账号可以不同。
2. 点击提交详情右侧的标签查看对象、作者和附注。名称旁的 `+N` 表示还有其他标签。可以逐个查看和复制，也可以在提交菜单选择「复制全部标签名」，名称之间用空格分隔。
3. 如需分享，选择「提交操作 → 发布标签到 origin」，核对 GitHub 仓库、账号、代理和关联提交。**发布会上传标签及其依赖的 Git 对象，可能触发 Actions。** 需要使用有写权限的 OAuth 或 Token 账号和 GitHub HTTPS 类型的 origin。普通分支推送不会自动发布标签。
4. 「删除本地标签」只删除选中的本地引用，保留提交和远程标签。删除后附注或签名可能无法恢复。在其他工具里修改了标签，可按 `F5` 刷新。

[历史页标签](docs/screenshots/dark-history-tags.png) · [多标签选择](docs/screenshots/light-tag-multiple.png) · [发布前核对](docs/screenshots/dark-tag-publish.png)

### 切换分支与保留更改

按 `Ctrl+B` 切换分支。有未提交的文件时，可以把更改留在原分支，或带到目标分支。选择「留在」会搁置已暂存、未暂存和未跟踪的文件，忽略文件留在磁盘上。选择「带到」时，遇到可能覆盖文件的情况会停止切换。

按 `Ctrl+Shift+S` 可以单独搁置。回到原分支后，按 `Ctrl+H` 逐个查看文件差异。多条记录用「较新」「较早」切换。清空当前变更后点「恢复」，恢复成功会从列表移除该条记录。**「丢弃」会移除整条记录，应用内无法撤销。** 搁置记录保存在本地 Git 仓库中，同一工作区的不同账号都能看到。

「分支」菜单可重命名当前本地分支，或删除已完整合入当前分支的其他本地分支。操作前先处理对应分支的搁置记录。不会修改远程分支。重命名后，请在推送前核对新的同名目标。

[切换时保留更改](docs/screenshots/dark-switch.png) · [搁置差异](docs/screenshots/light-stash.png) · [紧凑窗口](docs/screenshots/dark-stash-small.png) · [重命名](docs/screenshots/light-rename.png)

### 变基当前分支

例如你在 `feature/layout` 上有两条本地提交，希望先引入 `origin/main` 的更新，再把这两条提交放到它们后面。

1. 切换到 `feature/layout`，提交或搁置本地更改。先抓取远程更新，按 `Ctrl+Shift+E` 或选择「分支 → 变基当前分支…」，筛选并选中 `origin/main`，用右侧的短 ID 核对版本。也可在历史比较页的「落后」列表下方打开合并按钮旁的菜单，选择「将当前分支变基到此分支…」。
2. 如果当前分支已包含基底，程序会提示无需变基。只有落后提交时，可直接快进。分支已分叉时，核对要从旧到新重放的本地提交数量。
3. 依次解决冲突。变基时 `CURRENT` 是新基底加上已重放的提交，`INCOMING` 是正在重放的原提交。可选择一侧完整文件，或编辑合成结果并移除冲突标记。最终确认前取消，不会移动分支或更改工作区。
4. 核对原作者、提交说明和本次提交者，再点「确认变基」。重放会生成新提交 ID，保留空提交。当前分支和工作区将更新，基底分支保持不变，不会自动推送。
5. 要恢复时，在同一会话内选「分支 → 撤销上次变基…」或右击最新提交。需要工作区干净、分支位置未变化，且引用日志与 `ORIG_HEAD` 仍然匹配。

需要完整仓库历史。要重放的范围包含合并提交、带签名或标签的提交、特殊编码、已知已推送的提交时会停止。暂不支持接管其他工具已启动的变基或重启后恢复预览。

### 合并分支与处理冲突

1. 先切换到**接收更改的分支**，提交或搁置当前更改。要合并远程版本时先抓取。预览使用本地已有的提交。
2. 按 `Ctrl+Shift+M` 选择来源，查看新提交数和冲突提示。能快进时直接移到来源提交，分叉时创建保留双方历史的合并提交。按 `Ctrl+Shift+H` 则将来源更改合成一个普通提交，来源分支的各次提交不会成为它的父提交。
3. 遇到冲突时，逐个选择当前文件或来源文件，也可编辑三方文本。`CURRENT` 是当前分支，`BASE` 是共同版本，`INCOMING` 是来源分支。删掉标记行后点「采用编辑结果」。选择已删除的一侧会删除该文件。
4. 核对合并方向、提交说明和身份。最终确认前取消，工作区保持不变。合并只在本地完成，需要同步时再推送。

[浅色冲突编辑器](docs/screenshots/light-conflict.png) · [深色冲突编辑器](docs/screenshots/dark-conflict.png) · [确认合并](docs/screenshots/dark-merge.png)

### 继续其他工具发起的合并

1. 例如在终端执行 `git merge feature/layout` 后遇到冲突，在 Windows 打开同一仓库，或按 `F5` 刷新「变更」。冲突排在文件列表前面，底部显示还剩几个。
2. 双击冲突行，或选中文件按 Enter。编辑器读取磁盘上的实际内容，保留你之前手工修改的部分。移除标记后点「保存并暂存」。采用任一侧的完整文件或删除结果前会再次确认。
3. 每次保存只暂存当前文件，重新打开仓库可继续。取消编辑不会撤销之前已解决的文件。全部解决后点「继续合并」，核对双方提交 ID、合并说明、提交者及全部暂存项，即可创建本地双亲提交。未暂存和未跟踪的文件保留原样。
4. 在侧栏底部点「合并详情」，或用「分支 → 合并详情」。即使筛选了变更列表，窗口仍列出所有冲突和暂存项。选择冲突可直接解决或在外部编辑器中打开，双击已暂存的行可回到变更页核对差异。
5. 仅支持单一来源的普通合并。涉及自动搁置、冲突复用（rerere）、变基、拣选、多来源或特殊文件时，请回到发起操作的工具。不要在两个工具中同时写入。

### 中止进行中的合并

在「合并详情」或「分支」菜单点「中止合并…」。确认窗口列出要还原、重建或移除的文件，默认选中「取消」。确认后会放弃列出的冲突和**全部暂存结果**，包括你在合并时手动暂存的文件。当前分支不移动，不会创建提交。其他未暂存和未跟踪的文件保持原样。

如果暂存后同一文件又被编辑，或确认期间合并内容发生了变化，操作会停止。请先保留新内容，再刷新核对。中止前会按[丢弃和找回变更](#丢弃和找回变更)的规则保存本机加密记录。在原分支和提交上点「仓库 → 恢复上次丢弃」可找回文件和暂存结果。原冲突文件会作为工作区内容找回，合并状态不会重启。

### 查看和搜索差异

在「变更」「历史记录」或搁置预览右上角打开「差异」。选择「左右分栏」可并排阅读旧版和新版。成对替换的行会加深显示改动部分。按左右方向键选择一侧，按空格切换该侧的变更行。切回统一视图会保留行选择。

查看 [C++ 差异](docs/screenshots/light-changes.png)时，可以通过文字颜色区分关键字、函数调用、字符串、数字和注释。红绿底色仍表示删除和新增。[深色模式](docs/screenshots/dark-changes.png)和拉取请求的本地预览也支持着色。可识别 C/C++、Java、Kotlin、JavaScript、TypeScript、Python 和 JSON 常用语法。仅分析已加载的差异，跨越省略区域的注释和多行字符串可能显示不准。超长行和其他类型的文件使用普通文本。

- 按 `Ctrl+F` 查找当前补丁中的文字，不区分大小写。`F3` 或回车跳到下一处，加 `Shift` 回到上一处，`Esc` 关闭。分栏中两边共用的上下文只计一次。搜索范围限于当前文件已加载的差异。
- 「隐藏空白变更」适合核对夹杂格式调整的代码。过滤期间暂停按行和按块操作，保留已选行。点「显示全部差异」恢复编辑。**整文件暂存和提交仍包含空白变更。**

[分栏查找](docs/screenshots/light-split-search.png) · [历史查找](docs/screenshots/dark-history-search.png) · [按行勾选](docs/screenshots/light-line-selection.png) · [部分提交确认](docs/screenshots/dark-line-confirm.png)

在变更、历史或搁置的文件列表中右键单击文件，可以复制完整路径、复制相对路径，或在资源管理器中选中当前工作区的同名文件。文件列表获得焦点时，按 `Ctrl+C` 复制相对路径。已删除的文件仍可复制路径。历史和搁置记录不会自动还原到磁盘。

### 比较图片

在「变更」、暂存版本、历史或搁置记录中选中图片。新增和删除只显示现有的一侧。修改过的图片有四种查看方式。

| 模式 | 适合检查什么 |
| --- | --- |
| [并排](docs/screenshots/light-picture-two.png) | 左边红框是旧版，右边绿框是新版。核对尺寸、文件大小和体积变化。 |
| [滑动](docs/screenshots/dark-picture-swipe.png) | 在图上左右拖动分隔线，比较同一位置的细节。 |
| [叠加](docs/screenshots/light-picture-blend.png) | 拖动下方滑块改变新版的不透明度，查看轮廓或位置偏移。 |
| [差值](docs/screenshots/dark-picture-difference.png) | 相同的显示颜色呈黑色。图片缩小时，差值取自缩放后的画面。 |

滑块获得焦点后，用左右键每次调整 1 个百分点，按 `Home` 或 `End` 跳到两端。透明区域以棋盘格显示。窗口较小时图片会[等比例缩小](docs/screenshots/light-picture-compact.png)。查看方式不影响 Git 内容，图片按整文件暂存和提交。

支持 PNG、JPEG、BMP、GIF、TIFF、ICO。WebP、AVIF 和 DDS 还取决于 Windows 已安装的解码器和具体编码。只显示第一帧，每个版本限 16 MiB、单边 8192 像素、总计 1200 万像素。Git LFS 指针保留文本预览，不自动下载原图。

### 按行选择、暂存与提交

- 对普通文本的增删行，蓝色行号表示已选中。单击行号切换一行，拖动选择连续范围，单击块标题左侧切换整块。方向键移动后按空格切换，按住 Shift 可从上个选择位置扩展范围。`Ctrl+A` 选中所有变更行，`Ctrl+Shift+Space` 清空行选择。
- **直接提交部分内容**　左侧勾选框显示横线时，确认窗口会标出所选行数。只勾选部分行不会写入暂存区。确认提交后未选的更改留在原处。替换一行时，同时选择旧行的删除和新行的新增。
- **单独更新暂存区**　选中部分行后，使用右上角「暂存 N 行」或「取消暂存 N 行」。同一文件同时有暂存和工作区版本时，两个版本的勾选分别保留。工作区行选择仅供暂存，索引变化后需重新选择。提交前请核对暂存版本。
- 写入前会再次核对原始补丁。文件或索引已变化时请刷新重选。二进制、模式变化和预览截断的文件需整文件处理。

### 按块暂存

在普通文本文件的差异中单击目标代码行，右上角会显示所选块的序号。点「暂存此块」将该块加入索引，或在暂存版本点「取消暂存块」。两种操作都保留磁盘文件。提交前核对已勾选的暂存版本。文件或索引已变化时请刷新后重选。新增与删除文件可按行选择，整块操作适用于已有文件的普通文本修改。

### 克隆 GitHub 仓库

按 `Ctrl+Shift+O`，或在欢迎页和仓库菜单选择「克隆仓库」。

1. **选择来源**　登录后可在 [GitHub 页](docs/screenshots/light-clone-github.png)按所有者浏览仓库，每页最多 100 个。[筛选](docs/screenshots/light-clone-filter.png)只搜索已加载的条目。找不到时点「加载更多」，或在 [URL 页](docs/screenshots/dark-clone.png)输入 `owner/repo` 或 `https://github.com/owner/repo.git`。从在线仓库进入时已预填名称。
2. **核对账号和代理**　未登录可直连克隆公开仓库。已登录可选 OAuth 或 Token 账号，沿用该账号的直连、HTTP 或 SOCKS5 配置。切换账号会清空原来的仓库列表、筛选和路径。私有仓库需要读取权限，推送需要写权限。SSH 只读档案无法用于 HTTPS 克隆。
3. **确认本地路径**　可直接编辑完整的目标路径，或点「选择…」选父目录，程序会自动附加仓库名。请使用已有的父目录，目标文件夹[不能重名](docs/screenshots/light-clone-existing.png)。两个标签分别保留路径。
4. **开始克隆**　[主窗口](docs/screenshots/light-clone-progress.png)显示传输量和当前阶段的进度。成功后才切换到所选账号并打开工作区。取消会清理临时检出并返回原页面。[失败时](docs/screenshots/dark-clone-failed.png)可按原账号、代理和路径重试，也可返回修改设置。

### 抓取、拉取和推送

1. 已有工作区需要 GitHub HTTPS 类型的 `origin`。工具栏根据缓存的同名跟踪分支显示抓取、拉取或推送，以及领先、落后的提交数。可随时在「仓库」菜单单独抓取。抓取更新远程跟踪分支，保留本地文件和已有跟踪记录。按 `Ctrl+B` 选择尚无本地同名分支的 `origin/分支名`，即可创建本地跟踪分支并切换。
2. 拉取会先抓取，仅在工作区干净且可以快进时更新文件。分叉时先抓取，再点工具栏的「预览合并 origin」核对双方提交。推送前核对账号、仓库、分支和提交 ID。只推送当前分支到 origin 的同名分支，可发布新分支，不做强制推送。独立推送地址、其他远程和自定义映射暂不支持。
3. 传输期间会使用系统临时目录缓存 Git 数据，请预留磁盘空间。取消或中断推送后，服务器可能已经接收提交，请先抓取确认。

| 操作 | 快捷键 |
| --- | --- |
| 进入本地工作区菜单栏 / 返回原控件 | `Alt` 或 `F10` / `Esc` |
| 打开选项 | `Ctrl+,` |
| 新建本地仓库 / 打开本地仓库 | `Ctrl+N` / `Ctrl+O` |
| 克隆 GitHub 仓库 | `Ctrl+Shift+O` |
| 在默认编辑器中打开 / 仅本次选择编辑器 | `Ctrl+Shift+A` / `Ctrl+Alt+Shift+A` |
| 在终端中打开 / 在资源管理器中显示 | Ctrl + 反引号 / `Ctrl+Shift+F` |
| 抓取 origin | `Ctrl+Shift+T` |
| 快进拉取 | `Ctrl+Shift+P`，兼容原来的 `Ctrl+Shift+L` |
| 发布新仓库或推送当前分支 | `Ctrl+P` |
| 切换到变更或历史 | `Ctrl+1` / `Ctrl+2` |
| 核对即将丢弃的文件 | 在变更文件列表按 `Delete` |
| 搜索本地仓库或分支 | `Ctrl+T` / `Ctrl+B` |
| 从列表移除当前仓库 / 在 GitHub 上查看 | `Ctrl+Backspace` / `Ctrl+Shift+G` |
| 在分支面板切换分支与拉取请求 / 刷新拉取请求 | `Ctrl+Tab` / `F5` |
| 快速预览拉取请求 / 关闭预览 | `F1` / `Esc` |
| 创建拉取请求前，在本地比较分支和检查冲突 | `Ctrl+Alt+P` |
| 在 GitHub 比较当前分支并准备创建拉取请求 | `Ctrl+R` |
| 新建本地分支 | `Ctrl+Shift+N` |
| 重命名当前分支 / 删除已合并的其他分支 | `Ctrl+Shift+R` / `Ctrl+Shift+D` |
| 搁置全部更改 / 显示或隐藏搁置记录 | `Ctrl+Shift+S` / `Ctrl+H` |
| 选择比较分支 | `Ctrl+Shift+B` |
| 变基当前分支 | `Ctrl+Shift+E` |
| 合并 / 压缩合并 | `Ctrl+Shift+M` / `Ctrl+Shift+H` |
| 复制提交 ID 或文件相对路径，取决于焦点所在列表 | `Ctrl+C` |
| 查看当前提交或文件提示 / 关闭提示 | `F1` / `Esc` |
| 显示或隐藏变更筛选栏 | `Ctrl+L` |
| 查找当前文件的差异 | `Ctrl+F` |
| 下一处 / 上一处匹配 | `F3` / `Shift+F3` |
| 缩窄或加宽当前栏 | `Ctrl+8` / `Ctrl+9` |
| 聚焦变更页提交摘要 | `Ctrl+G` |

[与 GitHub Desktop 的实现对照和限制](docs/github-desktop.md) · 本地仓库和索引由同一 Windows 用户共享，切换在线账号会使用对应档案的提交身份。没有单独设置时沿用 Git 配置。当前的本地刷新不包含远程拉取。

## Android 手机与平板首页

[手机浅色首页](docs/screenshots/home-phone.png) · [平板深色首页](docs/screenshots/home-tablet.png) · [GitHub Mobile 对照说明](docs/github-mobile-review.md)

- 「我的工作」可打开 Issues、Pull requests、我的仓库和已加星仓库。平板在右栏显示置顶和最近访问，左右两栏可以分别滚动。
- 点放大镜搜索仓库。点加号可从当前账号的置顶和最近访问中挑选仓库，也可输入 `owner/repository`，填写 Issue 后仍需确认发布。
- 点顶部用户名或长按底部「我的」切换账号。右上角的更多菜单提供账号设置、代理管理和第三方应用授权。

## 登录与切换

Windows 在欢迎页点「登录 GitHub.com」。在[登录窗口](docs/screenshots/light-signin-ready.png)选择权限，点「获取设备码」。也可以点「Token 登录」，粘贴自己在 [GitHub 生成的个人访问令牌](https://github.com/settings/personal-access-tokens/new)，点「验证并保存」。默认直连，若需使用代理，请在发起登录前点「代理与其他方式…」，配置并测试 HTTP 或 SOCKS5。账号密码、通行密钥和二次验证只在 GitHub 官网输入。

Android 在首页点「用 GitHub 账号登录」，需要先设置代理时点「添加 GitHub 账号 · Token、SSH 或代理」。

**多个浏览器和账号**　每次添加一个账号。Windows 设备码窗口可点「复制设备码」，也可点「复制网址」，后者只复制 `https://github.com/login/device`。在已登录目标账号的浏览器窗口或用户配置中打开，再输入应用显示的设备码。配置了自动回调时，点「打开默认浏览器」或「复制授权链接」，授权链接必须在同一台电脑打开，不要发送给他人。Android 会请求系统选择可打开该链接的应用。核对 GitHub 显示的账号和权限，完成后再添加下一位。客户端不读取浏览器 Cookie，也不会改变浏览器代理。

**首次使用**　从 v0.37.0 起，本仓库发布的 Windows 和 Android 包预置 MyGitHub 的公开 Client ID。无需注册应用或填写 ID。Android 首页登录直接申请设备码。需要使用自有应用时，可从账号表单进入设备码设置。旧安装包不会自动获得新配置。

[欢迎页](docs/screenshots/light-welcome.png) · [完整登录选项](docs/screenshots/light-account.png) · [手动设置](docs/screenshots/light-oauth-setup.png) · [账号代理](docs/screenshots/dark-account-proxy.png) · [账号切换](docs/screenshots/light-account-switch.png) · [Token](docs/screenshots/light-account-token.png) · [SSH](docs/screenshots/dark-account-ssh.png)

- **用 GitHub 账号登录**。已启用自动回调的版本会让你选择用哪个浏览器打开 GitHub。核对域名、账号、应用和权限，按官网提示使用密码、通行密钥或二次验证。已登录浏览器可能只需选择账号并授权。成功后客户端验证身份并加密保存令牌。若浏览器阻止自动切回，在完成页点「返回 MyGitHub」或手动切回。取消或超过 10 分钟需要重新发起。
- **设备码登录**。没有换码服务时默认使用此方式。未预置公开 Client ID 的版本会提示首次设置。使用自己注册或信任的 OAuth App，开启 Device Flow，只填写公开 Client ID。Windows 会在[第二步](docs/screenshots/dark-oauth-code.png)显示设备码和剩余时间。点击「打开 GitHub」，在官网输入设备码，核对账号和权限后确认。应用会自动核验账号。设备码过期后可以重新获取。
- **访问令牌登录**。填写 [个人访问令牌](https://github.com/settings/personal-access-tokens)，Windows 点「验证身份」，Android 点「测试连接」，确认账号和耗时后保存。按需给选定仓库授予 Contents 读取、Issues 读写、Actions 读取等权限。部分接口对细粒度令牌有限制。
- **SSH 私钥与证书**。在 Windows 选择「SSH」标签，在 Android 选择 SSH 模式，填入 `owner/repo`，选择 OpenSSH 私钥，按需填私钥口令并选择匹配的 OpenSSH 用户证书（`*-cert.pub`）。普通公钥文件不能充当证书。单个文件最多 64 KiB。保存时验证访问权限。证书需由目标组织信任的 CA 签发。
- **切换和移除**。Windows 使用右上角账号菜单，Android 长按底部「我的」或点顶部用户名。进入账号设置可以调整代理、重新登录或移除该账号。Windows 重新授权时会核对账号 ID，若官网选错账号，原档案会保留。移除只清除本机记录，若需撤销服务端授权，请在 [GitHub 应用设置](https://github.com/settings/applications) 或令牌设置页操作。

**保持登录**　Windows 使用 DPAPI，Android 使用 Keystore 保护已保存的授权。重新打开应用会按账号 ID 恢复上次选择。若该账号已移除或档案不可用，请在欢迎页选择其他已保存账号。令牌过期或被撤销后需要重新授权。设备码通常 15 分钟有效，只用于当前这次登录。开启过期令牌的 OAuth App 通常签发 8 小时访问令牌。本版本不自动续期。[有效期说明](https://docs.github.com/en/apps/oauth-apps/building-oauth-apps/authorizing-oauth-apps#expiring-access-tokens)。

OAuth 默认仅申请 `read:user`。只需收件箱时可勾选「仅追加通知权限」。GitHub 通知 API 不支持细粒度 PAT。勾选扩展权限会申请 `repo` 和 `notifications`，其中 `repo` 包含私有仓库读写权限。需要更细授权时建议选用细粒度 PAT。令牌失效后请重新登录。[GitHub REST API](https://docs.github.com/en/rest/authentication/authenticating-to-the-rest-api) 不接受账号密码。客户端不保存网页密码，不内置 Client Secret。

自动回调登录会将本次授权码和 PKCE 验证值交给构建时指定的 HTTPS 服务，服务在换码时能看到令牌。请确认信任应用发行方与服务运营者。设备码流程直接向 GitHub 换取令牌。浏览器自行管理会话和网络，换码及身份验证使用所选档案的代理。维护者请参阅[网页登录配置](oauth-service/README.md)。

## 本机存储与跨端迁移

- Windows 新安装优先使用 `MyGitHub.exe` 同目录的 `MyGitHub.data`。请解压到自己独享的可写目录，升级时保留这个文件夹。已存在的便携目录优先。没有便携目录时，已有安装继续使用 `%LOCALAPPDATA%\MyGitHub`，程序目录无法新建文件夹时也使用此位置。可在「选项 → 账号 → 存储位置」查看实际路径。
- 在同一台电脑、同一 Windows 用户下移到便携目录时，先退出所有实例，再把原数据文件夹复制到程序旁并命名为 `MyGitHub.data`。不要覆盖已有目录。两处数据不会自动合并。不要将程序目录放在公用盘、代码仓库或公开同步目录。
- **电脑到手机**　在 Windows 账号菜单选择「导出加密 ZIP」，设置独立备份密码。把加密文件传到自己的手机，在 Android 首页或「我的」选择「恢复加密 ZIP」，输入密码。选择档案后核对账号和代理，点「验证并登录」。代理地址在手机上无法访问时先点「编辑」。有效授权可直接复用，已失效的授权须重新登录。也可通过 [WebDAV](#webdav-同步) 手动传输。不同系统之间请勿直接复制 DPAPI 文件。
- Android 从首屏、「我的」或「更多选项 → 界面风格」选择配色，点击即保存，明暗跟随系统。Windows 按 Ctrl+Shift+U 预览并保存。配色属于本机偏好。
- 设备授权时可点「复制设备码」，只粘贴到本人打开的 GitHub 设备验证页。Windows 请求将内容排除在剪贴板历史与云同步之外，Android 标为敏感内容。系统或其他剪贴板工具仍可能保留副本，已复制的内容不会随设备码过期自动清除。

## 账号和代理管理

- **Android** 长按底部「我的」或点顶部账号名打开列表，按登录名、分组或备注搜索，点选切换，长按编辑。也可从「我的」进入账号设置。首次登录页和「我的」都提供代理管理。
- **Windows** 欢迎页或右上角账号菜单中的「账号管理」提供搜索、分组筛选、切换和编辑。可在未登录时打开「代理管理」。
- **代理模板** 在代理管理中新建 HTTP 或 SOCKS5 配置，先测试 GitHub 公共 API 是否可达。Windows 登录窗口的「测试网络」和 Android 在 Token 留空时的「测试连接」也可匿名检查网络。此类探测不发送 GitHub 令牌，连通成功仅表示可以访问 GitHub API。打开账号设置，选择「从代理库选择」，核对连接信息并保存。每个账号保存独立副本，修改或删除模板不会更改现有账号。
- **档案恢复** 本机档案逐条加载，无法读取的记录会跳过并提示。重新登录或导入同一 ID 并成功保存时，应用保留原加密记录。独立代理模板和异常档案不在导出的 ZIP 内，已保存账号内的代理信息仍会导出。
- **草稿** 关闭编辑窗口后，在同一账号、仓库和目标下重新打开可继续编辑。应用只在内存中保留草稿，提交成功、移除账号或结束进程会清除。Android 界面重建时保留标签和导航，登录、系统文件选择等操作可能需要重试。

## 给其他应用授权

从 Windows 右上角账号菜单的「授权其他应用」或 Android 右上角「更多选项 → 授权其他应用」进入。Windows 可以按账号、分组或备注查找。选择其他账号不会切换 MyGitHub 工作区。列表里的代理仅供辨认档案，浏览器仍需单独配置。

1. **其他应用提供了网页 OAuth 链接**。粘贴原始的 `https://github.com/login/oauth/authorize?…` 链接。Android 也可从系统分享菜单分享纯文本授权链接。程序保留原始回调、state 和 PKCE 等参数，按所选账号设置 login 提示及 prompt=select_account。Windows 可打开默认浏览器，或点击「复制授权链接」并粘贴到本机的指定浏览器配置。Android 使用系统应用选择器。授权链接可能包含一次性状态，请勿发送给他人。
2. **其他应用显示了设备码**。链接留空，前往 [GitHub 设备授权页](https://github.com/login/device)。请在网页切换至目标账号，仅输入自己刚在目标应用中发起的设备码。
3. 在 GitHub 官方页面检查实际账号、应用和权限，确认后返回发起授权的应用。若发起应用依赖原浏览器会话，请在原浏览器中完成。

此入口不向其他应用提供已保存的令牌。账号提示无法强制切换浏览器身份。网页登录状态、代理和回调由浏览器和发起应用管理，设备码页面尤其需要手动核对账号。客户端不能替代 GitHub Mobile 专属的登录推送或二次验证。

### 自研应用能否直接登录

现有「授权其他应用」仍需在 GitHub 网页完成授权。两个应用若共用可信的身份服务，可以另行接入应用间登录。目标应用发起登录，MyGitHub 显示目标应用和可选账号，用户确认后由服务端核验已绑定的身份，签发仅限目标应用兑换的一次性授权码。目标应用用 PKCE 兑换自己的会话，全程不接收 MyGitHub 的 GitHub 令牌。这种流程需要预先建立可信绑定，当前版本尚未实现。

此流程仅适用于自有服务的登录。目标应用如果要直接访问 GitHub API，需获得适用于它的授权。其他服务的 API 访问权限也需单独申请。

## SSH 仓库

每个 SSH 档案绑定一个仓库和一把密钥。登录后查看分支名和最新提交 ID，可刷新、更新同一密钥的证书或修改代理。更换仓库或密钥时新建档案。只读取手动选择的文件，不使用系统 SSH 配置、默认密钥或代理进程。通过 [ssh.github.com 的 443 端口](https://docs.github.com/en/authentication/troubleshooting-ssh/using-ssh-over-the-https-port) 建立 SSH 连接，认证前校验 [GitHub 公布的 Ed25519 主机指纹](https://docs.github.com/en/authentication/keeping-your-account-and-data-secure/githubs-ssh-key-fingerprints)。指纹变化时停止连接。

SSH 只能证明对目标 Git 仓库的访问权限。查看所有仓库、操作 Issue、PR 和授权第三方应用需另加网页或 Token 账号。SSH 私钥和解锁口令保存在同一份加密档案内，建议为本应用单独建立权限有限的密钥。移除本地档案不会撤销 GitHub 上的密钥。

## 导出加密 ZIP

Windows 在右上角账号菜单选「导出加密 ZIP」，Android 在「我的」选「导出加密 ZIP」。首次输入一次独立密码，选择新的保存位置。应用不设密码长度限制。成功导出后，Windows 用 DPAPI、Android 用 Keystore 在本机单独加密保存密码，所有账号的 ZIP 和 WebDAV 共用。下次导出可留空直接复用。恢复时自动尝试已记住的密码，验证失败再提示重输。取消、写入失败或解密失败均不会替换旧密码。

新设备首次使用仍需手动输入同一密码。想换密码时直接在导出窗口输入新密码，或点「忘记本机密码」。改动不影响已有 ZIP，旧文件仍需原密码。建议用密码管理器生成长随机密码并单独保管。没有预设密码或密码找回功能。

归档只包含本应用已保存的全部档案，包含账号标识、PAT 或 OAuth 令牌、代理配置与密码、SSH 私钥、私钥口令和证书。GitHub 网页密码、浏览器 Cookie、系统密钥不会写入。应用在内存中生成 WinZip AES-256 格式的 ZIP，将密文交给所选目录或文档提供方。云盘目录可能会同步文件。导出后请限制访问范围。

用支持 AES ZIP 的工具（如 7-Zip）输入导出时设置的密码即可读取 `profiles.json`。解密后的 JSON 包含明文凭据，请勿分享、提交到仓库或长期保存。在 Android 首屏或「我的」、Windows 欢迎页的「备份与同步」或右上角账号菜单选择本机 ZIP 恢复，按需输入备份密码，再选择一个档案。已有账号会跳过，请逐一确认代理和仓库，点击保存时会重新验证身份。应用只读取本项目格式的单条目 AES-256 ZIP，压缩包上限 64 MiB，解压内容上限 16 MiB，最多 500 个档案，每个档案最多 512 KiB。备份不会延长令牌或证书有效期。

## 仓库浏览与下载

登录 GitHub API 账号后，首页会显示本机置顶和最近访问的八个仓库。打开仓库，选择「置顶到首页」或「取消本机置顶」。这些记录按账号加密保存在本机，移除账号时一并删除，不随凭据 ZIP 导出。置顶不会改变 GitHub 的 Star 状态。

- **仓库栏目**　从概览切换到代码、Issues、PR、Actions、版本或仓库操作。切换分支后，README、文件和提交历史使用所选分支。Issues、PR、版本和仓库操作属于整个仓库。
- **阅读文件**　概览尝试显示 README。打开 README 或 Markdown 文件后可在排版预览和源码之间切换。源码按原始行号显示，自动折行不会增加行号。「复制原文」保留原始文本。查找区分大小写，到结尾后从头继续。远程图片仅展示替代文字，外部链接不自动打开。
- **Windows 快捷键**　拖动列表和预览之间的空隙调整分栏。用 `Ctrl+K` 搜索仓库，`F5` 刷新，`Alt+←` 返回。在文件中按 `Ctrl+F` 查找，按 `Ctrl+G` 输入行号，再按回车定位。
- **仓库操作**　进入「Star、Watch 和 Fork」查看加星和订阅状态。可以加星、取消加星、订阅全部活动、取消订阅，或 Fork 到自己的个人账号。确认前请核对账号和目标仓库。令牌权限和仓库策略会影响操作，Fork 受理后可能需要等待 GitHub 完成创建。
- **下载附件**　打开「发布版本」，选择版本，再选择上传的附件和保存位置。下载沿用当前账号的代理，跳转到受支持的 GitHub 存储域名时不携带账号令牌。应用检查附件长度，GitHub 提供 SHA-256 时还会比对摘要。校验无法证明软件本身可信，应用不会自动运行附件。
- **保存位置**　Windows 请选择新文件名。Android 需要足够的应用缓存空间暂存附件，校验通过后才写入系统文件选择器指定的目标。若下载失败，文档提供方可能留下空文件。

## 协作与在线编辑

以下操作使用当前账号的令牌和代理。确认窗口显示账号及目标，发送前会再向 GitHub 核对账号 ID。账号头像使用在本机绘制的首字母，仓库用书本图标标识。

### 评论 PR 里的某一行

进入 PR 的「变更文件」，选择有文本补丁的文件。Android 可先阅读完整补丁，再选「逐行评论」。Windows 先单击文件查看补丁，再双击进入行列表。选择新增、删除或上下文行，填写评论并核对文件、行号和提交。评论将立即发布。已有评论可在 PR 的「行内评论」查看。

客户端每页展示 60 行，删除行使用旧文件行号，新增和上下文行使用新文件行号。若 PR 的最新提交发生变化，请重新打开变更。二进制文件和 GitHub 未提供的补丁无法逐行评论。

### 提交文本文件

1. 在仓库概览确认分支。选择「＋ 新建文件」并输入相对路径，或从「代码」打开文件并选择「编辑」。
2. 输入提交说明和正文。可编辑不超过 512 KiB、带统一 LF 或 CRLF 换行的 UTF-8 文件。混合换行文件仅可阅读。
3. 核对账号、仓库、分支和文件路径。**确认后会直接提交到所选分支**。修改时带上原文件的 Git blob ID。遇到冲突先复制草稿，再刷新并核对新版本。受保护分支可能拒绝提交。

### 手动运行 Actions

从仓库「Actions」进入「手动运行工作流」，选择已启用的工作流，核对分支或标签。无参数时可留空，有参数时填写 JSON 对象，例如 `{"environment":"staging","dry_run":true}`。参数名和类型以工作流定义为准，请勿填写密码或令牌。只有配置了 `workflow_dispatch` 的工作流可以手动运行，GitHub 的工作流列表也会返回不支持手动运行的项目。

### 筛选和批量处理通知

「消息」支持组合切换未读或全部通知、所有来源或仅自己参与的通知。在列表末尾选择「标记本页 … 条为已读」，确认后只处理当前页列出的未读会话。遇到错误会停止并显示已确认的数量，已成功的操作不会回滚。

## 使用与限制

- Android 从首页进入我的仓库、Issues、Pull requests 和已加星仓库。底部可切换消息、探索和我的。Windows 双击列表项或点「打开」。运行期间按账号记住当前位置，切换后重新请求数据。Android 跟随系统外观，Windows 在启动时读取系统配色并应用到主窗口。
- 仓库概览可切换分支，查看 README、文件和提交。Android 支持在当前已加载目录中筛选文件名，切换标签时保存目录滚动位置和文档阅读位置。两端使用共享的 Markdown 解析器，过于复杂的文档回退到源码。Android 还为不超过 128 Ki 字符的代码和差异提供基础着色。
- 从消息进入 Issue、PR 或关联仓库，按需标为已读。列表可切换进行中和已关闭。详情中可以阅读评论、回复、添加标签或负责人以及开关议题。PR 可查看文件差异、审查记录、批准、请求修改和合并。请先打开当前提交的变更文件列表，返回后才会显示审查和合并操作。提交版本更新后需要重新查看。打开列表不会验证你是否逐个阅读了补丁。GitHub 可能省略大型文件或二进制文件的补丁。
- 从 PR 的「检查与工作流」按提交筛选 Actions，或从仓库查看全部运行。可查看任务、步骤、已完成任务的日志，取消运行或重新运行。日志下载仅允许受支持的 GitHub Actions 或 Azure 存储域名，跨域请求不会携带 GitHub 令牌。
- 支持预览 512 KiB 以内的 UTF-8 文本，普通接口和日志响应上限为 8 MiB，Release 附件单独流式下载。Git blob 校验用于确认文件与 API 返回的 ID 一致，不验证提交者身份。
- 在仓库概览或仓库 Issues 中选择「新建 Issue」。所有写入均需确认目标和账号，提交前复核登录身份，审查和合并还会检查 PR 最新提交。发布遇到网络中断时先到 GitHub 查看结果，避免重复提交。
- 账号可选直连、HTTP CONNECT 或 SOCKS5，支持代理用户名和密码。主机和端口分开填，IPv6 地址加方括号。代理错误时停止请求。代理认证信息可能以明文传至代理，请只使用可信网络。应用的连接测试通过实际 GitHub 身份请求测量总耗时。
- Windows 用当前用户的 DPAPI 独立保存账号，Android 用 Keystore 和 AES-GCM 加密各条记录。每次请求单独创建 libcurl 句柄，不共享 Cookie 或连接池。切换账号会丢弃旧界面请求的返回值。已发送的写请求无法由切换撤销。多个账号仍在同一应用和操作系统用户下运行。
- Windows 暂未支持接管外部冲突、变基和 LFS，Android 未接入本地工作区。两端暂未支持 PR 行内评论回复、自动生成工作流参数表单、发布附件上传和 GitHub Enterprise。详见 [features.md](features.md)。

## Android 构建和升级

主分支推送会编译非调试版本。若维护者已在 Actions 设置 `KEY_JKS`、`ANDROID_STORE_PASSWORD`、`ANDROID_KEY_PASSWORD` 三个 Secret 和 `ALIAS` 变量，ARM64 构建会额外签名并验证 `MyGitHub-arm64.apk`。密钥库仅在临时目录还原，签名步骤结束即删除。未设置时仅提供调试预览。相同包名的覆盖升级要求签名一致，切换签名前请先导出备份并确认密码可用。

## 工程与测试

| 路径 | 内容 |
| --- | --- |
| core | 共享 C++ 请求、OAuth、Git 校验及展示数据模型 |
| oauth-service | 可选的 HTTPS 换码服务及部署说明 |
| linux | C++ 命令行、加密档案和连接测试 |
| macos | 仅预留适配说明 |
| windows | Win32 原生控件、资源脚本、DPAPI |
| android | Java 原生 Views、JNI、Android Keystore。窗口宽度达到 720dp 启用双栏 |
| tests | C++ 回归测试、两种本地 TLS 代理模拟服务、模拟器启动脚本 |
| .github/workflows/native.yml | 所有编译、测试及产物打包 |
| .github/workflows/release.yml | 通过版本标签将同一提交的主分支构建发布到 GitHub Releases |

维护者发布时，先同步 `CMakeLists.txt`、`vcpkg.json` 与 `android/app/build.gradle` 的版本号，推送到 `main`，再为同一提交创建并推送 `vX.Y.Z` 注解标签。发布流程等待该提交的 Native CI 成功，核对产物及包内文件的 SHA-256，优先选用正式签名 APK。发布页自动追加 GitHub 更新记录。发布后工作流会匿名下载并逐一校验附件。

在 [Actions](https://github.com/ht8-team/my_github/actions/workflows/native.yml) 选择 Run workflow，或通过推送和 PR 触发。工作流使用固定的 vcpkg 基线和 Action 提交。Windows 检查窗口启动退出、工作台、本地仓库、整文件和分块暂存、图片解码和差异像素、搁置恢复、原生冲突编辑与合并、分支管理、外部编辑器参数传递和返回工作区后的刷新、原生阅读器，并用虚构账号采集浅色和深色窗口截图，Windows 另用两个虚构账号生成加密 ZIP，同一轮 Android 测试直接读取该文件并检查 Keystore 回读和代理隔离。Android 用 API 34 的 x86_64 模拟器验证两种布局、账号窗口、JNI 和凭据存取。Windows 主分支构建还会用原生窗口匿名克隆公开仓库。Linux 在本地回环模拟网络上通过两种代理访问临时 Git 服务，验证克隆、抓取、快进拉取、推送和远程检出，另验证并发隔离、OAuth 兑换、模拟行内审查、提交冲突、工作流派发、批量已读部分失败、附件下载与摘要校验、SSH 私钥和证书认证及分支读取。使用临时密钥和模拟档案验证主机指纹拒绝与 AES ZIP 解密回读。主分支推送另用临时只读权限校验当前仓库的 README，不发送真实 Issue。

参考 [GitHub Mobile 账号管理](https://docs.github.com/en/get-started/using-github/github-mobile#managing-accounts)、[GitHub OAuth 官方协议](https://docs.github.com/en/apps/oauth-apps/building-oauth-apps/authorizing-oauth-apps) 和 [OAuth App 注册指引](https://docs.github.com/en/apps/oauth-apps/building-oauth-apps/creating-an-oauth-app)。本项目独立开发，与 GitHub 官方无隶属关系。

本项目原创代码采用 [MIT](LICENSE) 协议。Markdown 解析使用 [MD4C 0.5.2](https://github.com/mity/md4c/tree/release-0.5.2)，CMake 校验源码 SHA-256，产物附带 MD4C-LICENSE.md。第三方库遵循各自许可证，包括 libgit2 的链接例外、libzip 的 BSD 许可和 libssh 的 LGPL。可按本仓库源代码、固定基线的 vcpkg 端口和 Actions 工作流替换并重新链接 libssh。依赖清单见 [vcpkg.json](vcpkg.json)。
