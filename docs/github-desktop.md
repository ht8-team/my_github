# GitHub Desktop 与 Win32 实现对照

对照 [desktop/desktop 的 c946f77](https://github.com/desktop/desktop/tree/c946f77afcd5a98804cf5ec18c713b106da5f3f7)，上游采用 [MIT 许可](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/LICENSE)。MyGitHub 是独立客户端。上游用于核对交互、布局与模块边界。本仓库未引入上游源码、品牌图形、Electron 或打包的 Git。Windows 应用使用 C++20、Win32、GDI+ 和 Rich Edit。

| 官方模块 | MyGitHub 的对应实现 | 当前差异 |
| --- | --- | --- |
| [工具栏](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/app.tsx) | [布局](../windows/layout.inc)、[绘制](../windows/theme.inc)、[菜单](../windows/desktop.inc) | 仓库、分支、抓取、拉取、推送与账号。F5 单独刷新本地状态。 |
| Git 同步 | [原生对话框](../windows/sync.inc)、[Git 操作](../core/remote.cpp)、[HTTPS 传输](../core/git_http.cpp) | 支持 GitHub HTTPS、origin 同名分支、快进拉取和非强制推送。暂不支持自定义远程、SSH 传输和自动合并。 |
| [状态与索引](https://github.com/desktop/desktop/tree/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/lib/git) | [本地接口](../core/local.cpp) | 通过 libgit2 直接读取 Git 数据。同一文件的已暂存和未暂存差异分开显示，普通文本修改可按块暂存和撤回。 |
| [变更与提交](https://github.com/desktop/desktop/tree/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/changes) | [工作区](../windows/desktop.inc)、[按行差异](../windows/patch.inc) | 勾选文件后从 HEAD 构造提交树，保留未选中的暂存内容。可在确认框填写本次身份，暂不执行钩子和 GPG 签名。 |
| [历史](https://github.com/desktop/desktop/tree/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/history) | git_revwalk、git_diff_tree_to_tree、原生列表和文本着色 | 从 HEAD 读取最近 100 次提交，合并提交与第一父提交比较。 |
| GitHub 服务 | [网络层](../core/network.cpp)、[业务视图](../core/views.cpp) | 保留多账号、代理、Issues、PR、Actions 和在线文件编辑。在线账号不会自动成为本地提交身份。 |

## 三轮复核

| 范围 | 官方依据 | 原生实现及验证 |
| --- | --- | --- |
| 尺寸与绘制 | [窗口变量](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/styles/_variables.scss) 和 [默认栏宽](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/lib/stores/app-store.ts) | 菜单行 28、工具栏 50、标签和文件行 29、提交行 50、默认侧栏 250，按 DPI 缩放。保留系统标题栏、中文标签和右上角账号菜单。 |
| 导航与选择 | [菜单快捷键](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/main-process/menu/build-default-menu.ts) 和 [历史列表](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/history/commit-list.tsx) | 可搜索仓库与分支、三栏历史、复制提交 ID、按文件查看增删行和比较本地分支。覆盖明暗主题和 840 × 560 窗口。 |
| Git 写入语义 | [变更页](https://github.com/desktop/desktop/tree/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/changes) | 勾选只改变本次提交范围。临时仓库验证排除已暂存文件、部分暂存、选中删除和新增文件，原生窗口验证勾选、切换和草稿隔离。 |

[Windows Actions](../.github/workflows/native.yml) 用 MSVC dumpbin 检查 EXE 的直接 DLL 导入，要求 USER32、GDI32、GDI+，并排查 Electron、WebView2、Qt、CLR 和动态 VC 运行库。检查范围限于直接导入。构建工具和自动化测试脚本不随客户端分发。

## 数据和写入边界

- 在本机选择已有工作区的根目录，或确认在普通文件夹中初始化 main 分支。最近 10 个路径按账号通过 DPAPI 在本机保存，可在文件菜单清空。提交说明草稿按账号、仓库、分支在进程内保存。Windows 同一系统用户可从不同在线账号访问同一工作区。Git 索引和文件由该工作区共享。
- 仓库操作在后台串行执行。预览期间连续选择多个文件会合并请求。预览最多显示约 256 KiB，超过 2 MiB 的文件按二进制处理。大于一万项的变更列表会提示缩小范围。
- 写入前核对当前分支、HEAD 和索引校验值。暂存采用操作时磁盘上的文件内容。取消暂存只更新索引，不改工作区文件。检测到冲突、分离 HEAD 或未完成的操作时拒绝写入。
- 分支切换要求工作区干净，使用安全检出。提交默认采用本机 Git 身份，已配置强制签名的仓库会拒绝提交。需要钩子、LFS 过滤器或签名的工作流，请用原有 Git 工具完成写入。

## 远程操作与差异块

- libgit2 处理协议协商和 Git 对象。每次 Git Smart HTTP 请求单独创建 libcurl 连接，复用账号代理策略，显式验证 TLS，禁用跨地址重定向。仅允许 github.com 的标准仓库路径。令牌与代理密码不会进入仓库配置或命令行。传输数据写入临时文件，关闭时删除。
- 远程操作与本地读取分开。工具栏依据上次抓取的同名分支计算领先和落后数。推送前调用 GitHub 用户接口复核账号 ID，再由 libgit2 协商回调确认目标引用和提交 ID。服务器拒绝更新时不得报告成功。
- 拉取只用本次抓取实际公布的分支，锁定 HEAD 和当前分支后复核本地状态，再安全检出并快进。抓取不会自动清理远程已删除的跟踪引用。切换未在本地创建的 origin 分支会核对所选提交，再设置上游。
- 按块操作只更新索引。工作区暂存按最新完整差异和预览逐字核对，取消暂存用反向差异。仅接受同路径、同文件模式的普通文本修改。未支持按任意连续行暂存。

## 验证与剩余范围

文档中的截图由 [Windows Actions 任务](https://github.com/ht8-team/my_github/actions/runs/52150934229) 在临时仓库和虚构账号下生成。

[临时仓库测试](../tests/local.cpp)覆盖首次提交、删改、部分暂存、过期快照、历史与分支切换。[截图测试](../tests/windows_screens.inc)在 Actions 创建真实窗口，用临时 Git 仓库和虚构账号检查两种外观。运行期间不会打开用户的账号库。

[远程回归](../tests/remote.cpp)通过 [两种代理](../tests/proxies.py) 与隔离的 Git HTTP 服务往返，使用虚构身份验证读写、拒绝分叉、脏工作区保护、跟踪分支检出和服务器拒绝。Windows 在主分支构建中以匿名方式克隆公开仓库，未使用真实账号推送。

后续优先补冲突解决、stash、rebase、cherry-pick、签名、钩子和 LFS。Windows 本地工作区尚未接入 Android。
