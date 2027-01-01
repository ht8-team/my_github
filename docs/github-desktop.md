# GitHub Desktop 与 Win32 实现对照

对照 [desktop/desktop 的 c946f77](https://github.com/desktop/desktop/tree/c946f77afcd5a98804cf5ec18c713b106da5f3f7)，上游采用 [MIT 许可](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/LICENSE)。MyGitHub 是独立客户端。上游用于核对交互、布局与模块边界。本仓库未引入上游源码、品牌图形、Electron 或打包的 Git。Windows 应用使用 C++20、Win32、GDI+ 和 Rich Edit。

| 官方模块 | MyGitHub 的对应实现 | 当前差异 |
| --- | --- | --- |
| [创建分支时选择起点](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/create-branch/create-branch-dialog.tsx#L425-L520)和[分支菜单](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/branches/branch-list-item-context-menu.tsx) | [新建分支](../windows/branch_start.inc)、[起点筛选](../windows/branch_start_search.inc)、[新建工作树](../windows/new_worktree.inc)、[真实窗口测试](../tests/windows_branch_start.inc) | 保留当前、默认及 Fork 上游起点。Win32 还可从分支行预选任意本地或 origin 起点，按名称或提交号搜索。检出到新工作树时保留同名引用的来源。 |
| [仓库分组](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/repositories-list/group-repositories.ts)和[分支分组](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/branches/group-branches.ts) | [原生列表](../windows/picker_list.inc)、[置顶测试](../tests/windows_repository_pins.inc)、[分支窗口测试](../tests/windows_picker.inc) | 沿用最近仓库和默认分支分组。MyGitHub 增加按档案排序的置顶组。搜索时同一目录只出现一次，同名本地分支与远程跟踪分支标出来源。 |
| [搁置标题](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/stashing/stash-diff-header.tsx)与[丢弃确认](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/stashing/confirm-discard-stash.tsx) | [原生选择与确认窗口](../windows/stash_catalog.inc)、[窗口测试](../tests/windows_stash_catalog.inc) | 保留恢复说明和单独的丢弃入口。分支上有多条记录时可按文件、改名前路径或 ID 查找。每次丢弃都展示完整范围并要求确认，不提供跳过确认的设置。 |
| [合并冲突](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/banners/merge-conflicts-banner.tsx)和[变基冲突](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/banners/rebase-conflicts-banner.tsx) | [原生提示](../windows/conflict_notice.inc)、[详情](../windows/merge_overview.inc)、[筛选回归](../tests/windows_merge_abort.inc) | 保留警告图标、加粗分支和不可误关的「查看冲突」入口。额外显示剩余冲突数。仅用于可核对的工作区冲突，外部变基的继续操作仍交给发起工具。 |
| [合并成功](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/banners/successful-merge.tsx)、[已是最新](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/banners/branch-already-up-to-date-banner.tsx)和[变基成功](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/banners/successful-rebase.tsx) | [工具栏下方的原生结果提示](../windows/history_notice_view.inc)、[合并测试](../tests/windows_default_update.inc)、[变基测试](../tests/windows_rebase.inc) | 采用单行文字、绿色对勾和加粗的分支名。原生版不自动抢走编辑焦点，普通提示保留 5 秒。变基额外提供撤销按钮并延长至 15 秒。按 F1 可读完整名称及提交号。 |
| [检出错误处理](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/dispatcher/error-handlers.ts#L538-L578) 与[本地更改冲突窗口](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/local-changes-overwritten/local-changes-overwritten-dialog.tsx) | [检出通知](../core/checkout_conflicts.cpp)、[文件列表](../windows/checkout_conflicts.inc)、[双主题测试](../tests/windows_prompts.inc) | 上游解析 Git 输出，原生版使用 libgit2 提供的路径。都允许显式搁置后再试，原分支已有搁置时不再提示新建。原生版增加复制路径和确认期间的内容变化检查。这里仅覆盖检出类操作。 |
| [分支切换进度](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/toolbar/branch-dropdown.tsx#L196-L211) 与[完成后刷新](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/lib/stores/app-store.ts#L5430-L5444) | [检出回调](../core/large_files.hpp)、[原生工具栏](../windows/branch_progress_view.inc)、[窗口回归](../tests/windows_checkout_progress.inc) | 检出期间显示目标、阶段、旋转图标和底部进度条。百分比按 libgit2 的实际步骤计算，悬停可读完整目标。恢复文件、恢复缓存中的 LFS 原件和核对工作区分别显示。 |
| [多账号提交身份](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/preferences/git.tsx#L405-L506) | [身份编辑器](../windows/commit_profiles.inc)、[Git 选项和账号菜单](../windows/preferences.inc)、[窗口回归](../tests/windows_preferences.inc) | 使用原生分栏窗口编辑本机档案，支持筛选、还原和集中保存。按所选账号的公开信息建议隐私邮箱，不获取 GitHub 私有邮箱列表。 |
| [账号菜单](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/preferences/accounts.tsx#L137-L152) 与 [批量仓库分配](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/repository-account/manage-account-repositories-dialog.tsx) | [管理窗口](../windows/account_repositories.inc)、[档案更新](../windows/membership.hpp)、[窗口回归](../tests/windows_account_repositories.inc) | 对齐勾选、按名称和路径筛选、仅全选结果与取消勾选。官方为每个仓库指定账号，MyGitHub 允许同一路径登记在多个独立档案中。只在主动选择后显示另一个档案的仓库，保存前列出所有变化。 |
| [单项与批量拖入](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/app.tsx#L1235-L1270) 与 [批量登记](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/lib/stores/app-store.ts#L10091-L10155) | [原生拖放](../windows/repository_drop.inc)、[单项检查](../windows/add_local.inc)、[窗口测试](../tests/windows_repository_drop.inc) | 子目录定位到工作区，已登记项直接打开。批量默认打开首个有效项，也可以在预览时另选打开项。Win32 增加了档案确认和逐项跳过原因，只登记可核对身份的本地工作区，不根据远程地址切换账号。 |
| [分支行](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/branches/branch-list-item.tsx) 与[搜索高亮](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/lib/highlight-text.tsx) | [原生匹配文字](../windows/match_label.inc)、[窗口与像素回归](../tests/windows_paths.inc) | 长名称围绕搜索词省略，按路径、分支或提交号找到工作树时增加一行匹配信息。 |
| [分组筛选框](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/lib/section-filter-list.tsx#L278-L298) 和[仓库空列表](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/repositories-list/repositories-list.tsx#L393-L448) | [原生筛选框和插图](../windows/picker_search.inc)、[仓库窗口测试](../tests/windows_library.inc) | 支持清空按钮、空白回车保护和「添加」的向下键。仓库插图用 GDI+ 独立绘制。路径或远程名称比标题更匹配时，Win32 增加第二行，保留完整的原生列表项名称。 |
| [历史文件菜单](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/history/selected-commits.tsx#L364-L437) 和[差异正文菜单](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/diff/side-by-side-diff.tsx#L1407-L1444) | [文件操作](../windows/file_menu.inc)、[行链接](../windows/diff_links.inc)、[窗口测试](../tests/windows_file_menu.inc) | 对照版提供查看 GitHub 文件、复制代码和全选。按实际提交和连续行号复制链接是 MyGitHub 的扩展。保留原文件菜单和 Ctrl+C。 |
| [提交元数据及展开控件](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/history/expandable-commit-summary.tsx#L398-L569) 和[响应式布局](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/styles/ui/history/_expandable-commit-summary.scss) | [摘要布局](../windows/history_meta.inc)、[键盘与提示](../windows/history_input.inc)、[原生测试](../tests/windows_history_subject.inc) | 单选时依次显示作者、提交 ID、行数和标签，窄窗支持换行。保留中文展开文字和更多操作菜单。展开时通过系统 Rich Edit 选取署名、完整 ID、行数和标签，底部保留快捷操作。 |
| [可展开的提交摘要](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/history/expandable-commit-summary.tsx) 和[历史行](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/history/commit-list-item.tsx) | [只读标题与正文](../windows/commit_links.inc)、[窗口回归](../tests/windows_history_subject.inc) | 标题可选中、复制和点击议题引用。时间优先取作者日期，空消息有占位。原版按字符数折叠长标题，Win32 按实际栏宽换行，标题和正文分开滚动。 |
| [历史列表](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/history/commit-list.tsx) 与分支比较 | [原生查找](../windows/commit_jump.inc)、[窗口测试](../tests/windows_commit_jump.inc) | 在左侧比较框旁增加查找入口。Ctrl+J、按页查找和复制完整 SHA 是 MyGitHub 的扩展。展开分支选择器时，输入框使用整行宽度。 |
| [差异标题](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/diff/diff-header.tsx)与[文件路径](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/lib/path-label.tsx) | [共用标题栏](../windows/diff_header.inc)、[文件操作](../windows/file_menu.inc)、[原生测试](../tests/windows_diff_header.inc) | 文件状态图标放在路径左侧，重命名两端分别省略。标题增加复制、完整路径提示和右键菜单。工作区保留暂存操作与勾选行数。 |
| [选择框](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/styles/ui/_select.scss) | [原生组合框](../windows/choices.inc)、[账号目录](../windows/directory.inc)、[窗口测试](../tests/windows_choices.inc) | 收起时与输入框对齐，展开时按主题显示选中行。弹出位置与键盘行为由 Windows 管理。多账号分组与代理筛选为本项目扩展。 |
| [Windows 滚动条](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/styles/ui/_scroll.scss) | [主题绘制](../windows/scrollbars.inc)、[像素回归](../tests/windows_scrollbars.inc) | 滑块在 100% 缩放下由 4 像素加宽至 8 像素，保留系统轨道宽度、两端按钮和命中区域。高对比度模式沿用系统滚动条。 |
| [提交按钮与提示](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/changes/commit-message.tsx#L1940-L2079) | [按钮和提示](../windows/commit_button.inc)、[操作条件](../windows/desktop.inc)、[窗口回归](../tests/windows_commit_button.inc) | 按钮强调分支名，悬停显示禁用原因或过长的标题，写入时显示进度。原生版增加提交框 F1、不可用时 Ctrl+Enter 提示，保留写入前确认。 |
| [提交框和拼写开关](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/changes/commit-message.tsx#L1305-L1354) | [分词](../core/commit_spelling.hpp)、[Win32 菜单](../windows/commit_spelling.inc)、[窗口回归](../tests/windows_spelling.inc) | 默认启用，右键提供编辑、共同作者和拼写操作。使用 Windows 英文词典，支持 F7 定位。对照 [Desktop 拼写菜单](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/main-process/menu/build-spell-check-menu.ts#L60-L70)支持右键收录单词。[管理窗口](../windows/commit_dictionary.inc)按账号筛选、添加和移除本机词条。暂不支持切换其他语种。 |
| [提交头像的邮箱提醒](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/changes/commit-message.tsx#L1106-L1175) | [本地比对](../core/completion.cpp)、[身份窗口](../windows/commit_message.inc)、[原生回归](../tests/windows_commit_address.inc) | 在提交头像、身份卡、确认窗口和 Git 选项提示隐私邮箱不匹配。可单次填入或按账号保存。只比对本机已有的公开字段，普通邮箱及远程仓库规则未核验。 |
| [二进制文件](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/diff/binary-file.tsx) | [文件信息](../core/preview_files.cpp)、[原生预览](../windows/binary_preview.inc)、[窗口回归](../tests/windows_binary.inc) | 变更页可在资源管理器定位当前文件。另显示两侧大小、体积变化，支持复制路径。历史、搁置及分支比较不定位快照。 |
| [提示](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/preferences/prompts.tsx) | [选项](../windows/preferences.inc)、[分支列表](../windows/picker.inc)、[切换测试](../tests/windows_prompts.inc) | 按账号设置每次询问、携带或搁置，以及摘要超过 50 个字符的提醒。自动策略只用于普通分支列表切换。保留丢弃与历史操作的确认。 |
| [辅助功能](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/preferences/accessibility.tsx) | [原生示例](../windows/accessibility.inc)、[提交引用](../windows/commit_links.inc)、[分组栏](../windows/diff_groups.inc) | 可切换链接下划线、行号和分组勾选标记。提交说明支持议题、PR、用户及明文 HTTPS 链接，支持 F8 选择、回车打开和 Shift+F10 复制地址。Markdown 预览沿用文字展示。 |
| [文件切换和慢加载](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/diff/seamless-diff-switcher.tsx) | [原生过渡绘制](../windows/diff_transition.inc)、[差异列表](../windows/patch.inc)、[窗口测试](../tests/windows_diff_transition.inc) | 切换时立即清除可操作的行和选区，短暂保留同一视图的可见代码。约 150 毫秒后用居中提示替换旧画面。没有渐变动画。 |
| [历史列表位置](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/history/commit-list.tsx#L442-L450) | [位置记录](../windows/history_position.inc)、[历史读取](../core/local.cpp) | 按 SHA 恢复选中项和顶部行，保留单个提交内的文件和说明。仅在当前工作区有效，最多重读最近 2,000 条。 |
| [切回窗口时刷新](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/index.tsx#L367-L379) | [后台读取](../windows/focus_refresh.inc)、[原生窗口回归](../tests/windows_focus_refresh.inc) | 从其他应用返回时合并短时间内的重复通知，只读本地数据。保留文件、草稿和分页内的历史提交，跳过搁置预览。定时抓取独立调度。 |
| [启动时选择仓库](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/lib/stores/app-store.ts#L3232) | [会话记录](../windows/vault.hpp)、[目录身份](../core/worktrees.cpp)、[重启测试](../tests/windows-startup.ps1) | 恢复上次明确选择的本地仓库或关联工作树，重新读取「变更」。可在账号选项中关闭。账号或目录失效时保留首页，不自动挑选其他仓库。 |
| [工具栏](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/app.tsx) | [布局](../windows/layout.inc)、[绘制](../windows/theme.inc)、[菜单](../windows/desktop.inc) | 仓库、分支、抓取、拉取、推送与账号。同步按钮有独立下拉菜单，可查看两个方向的提交和工作树抓取记录。 |
| Git 同步 | [原生对话框](../windows/sync.inc)、[Git 操作](../core/remote.cpp)、[HTTPS 传输](../core/git_http.cpp) | 支持 GitHub HTTPS、origin 同名和异名跟踪分支、快进拉取和非强制推送。暂不支持自定义远程、SSH 传输和自动合并。 |
| [状态与索引](https://github.com/desktop/desktop/tree/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/lib/git) | [本地接口](../core/local.cpp) | 通过 libgit2 直接读取 Git 数据。同一文件的已暂存和未暂存差异分开显示，普通文本修改可按块或按行暂存和撤回。 |
| [子模块变更](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/diff/submodule-diff.tsx) | [子模块预览](../windows/module_preview.inc)、[工作树核验](../core/worktrees.cpp) | 可复制前后 SHA、查看内部文件状态及打开本机子仓库。PR 比较窗口只读，不切换仓库。暂不提供初始化与递归更新。 |
| [修改组的键盘焦点](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/diff/side-by-side-diff-row.tsx#L650-L680)和[展开后的焦点](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/diff/side-by-side-diff.tsx#L480-L552) | [原生导航](../windows/diff_review.inc)、[折叠区](../windows/diff_context.inc)、[窗口测试](../tests/windows_diff_groups.inc) | Tab 在修改组与折叠行间移动，回车展开后优先保留可用的折叠控件。Win32 额外提供 F7 审阅栏，在只读预览中也可定位新旧行。 |
| [连续变更的分组控件](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/diff/side-by-side-diff-row.tsx#L610-L685) | [分组绘制](../windows/diff_groups.inc)、[过滤提示](../windows/whitespace_hint.inc)、[窗口测试](../tests/windows_diff_groups.inc) | 单栏左侧、分栏中央显示分组勾选框，支持 Enter、组内部分勾选和右键或 Shift+Delete 丢弃。原来的整个 Git 差异块仍可独立选择。隐藏空白时先提示恢复完整预览。 |
| [代码字体](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/styles/_variables.scss#L73-L75)和[表情候选](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/styles/ui/_autocompletion.scss#L75-L87) | [系统彩色字形](../windows/emoji.inc)、[代码列映射](../windows/diff_directions.inc) | 补全列表使用 20 逻辑像素的图标区域。差异区沿用等宽代码字体，为常见表情切换系统字体，查找、选区和复制保留原始偏移。 |
| [差异文字选择和复制](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/diff/side-by-side-diff.tsx#L305-L398) | [选区和剪贴板](../windows/diff_text.inc)、[绘制](../windows/patch.inc)、[窗口测试](../tests/windows_diff_text.inc) | 分栏选择锁定起始列，拖过栏边可横向滚动。Win32 支持按标识符和常见组合字符扩选，Ctrl+Shift+Home 或 End 选到本栏首尾。统一视图按显示顺序复制代码，排除 Git 标记、标题和折叠行。点击正文后 Ctrl+A 全选文字，行号区域继续用于提交勾选。 |
| [恢复展开前的差异](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/diff/side-by-side-diff.tsx#L1470-L1530)与[差异查找](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/diff/side-by-side-diff.tsx#L2057-L2106) | [视图状态](../windows/diff_context.inc)、[搜索](../windows/diff_rows.inc)、[PR 窗口测试](../tests/windows_preview.inc) | 展开全文后可恢复各段的展开范围。Win32 还单列已加载的折叠区匹配数，点击后才把隐藏结果纳入 F3 导航。分栏共享行只计一次。 |
| [展开差异](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/diff/text-diff-expansion.ts) | [Git 对象读取](../core/diff_context.cpp)、[原生折叠行](../windows/diff_context.inc)、[窗口测试](../tests/windows_context.inc) | 每次展开 20 行，可从两端展开或通过右键一次展开和收起。展开后保留原始 `@@` 块标题和各自的暂存入口。只支持[容量限制](platforms.md)内可以读取对应对象的普通文件。 |
| [创建分支与选择起点](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/create-branch/create-branch-dialog.tsx) | [Win32 对话框](../windows/branch_start.inc)、[分支核心](../core/branch_start.cpp) | 默认优先上游、仓库默认分支或当前分支。扩展列表提供其他本地和 origin 起点，显示短提交号。上游需手动抓取，首次提交前仅设置分支名。 |
| [从默认分支更新](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/lib/find-default-branch.ts) | [Win32 分支入口](../windows/default_update.inc)、[来源核对与合并](../core/merge.cpp) | Ctrl+Shift+U 先找跟踪默认分支的本地分支，再找同名本地或远程跟踪分支。已指定 Fork 直接上游时先确认抓取，独立缓存避免同名混淆。保留最终确认，默认焦点在取消。 |
| [分支菜单](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/main-process/menu/build-default-menu.ts) | [分支右键菜单](../windows/branch_actions.inc)、[分支操作](../core/local.cpp) | 可从当前分支或历史中的指定提交创建分支，支持重命名所选分支和复制上游链接。仅允许删除已合入的其他本地分支，不提供强制或远程删除。 |
| [带更改切换](https://github.com/desktop/desktop/tree/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/stash-changes) 与 [搁置恢复](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/stashing/stash-diff-header.tsx#L95-L110) | [切换窗口](../windows/stash.inc)、[搁置记录](../core/stash.cpp)、[恢复回归](../tests/stash.cpp) | 允许每个分支保留多条应用创建的记录，分别查看暂存、工作区和未跟踪文件。恢复预检受阻时列出路径，与上游一样不提供再次搁置按钮。关闭后保留所选记录和文件差异。 |
| [合并来源与状态](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/multi-commit-operation/choose-branch/merge-choose-branch-dialog.tsx) | [选择器](../windows/picker.inc)、[冲突编辑器](../windows/merge.inc)、[合并核心](../core/merge.cpp) | 后台预检提交和冲突，支持快进、双亲或压缩合并。在写入真实索引前解决冲突。 |
| [提交信息补全](https://github.com/desktop/desktop/tree/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/autocompletion) | [原生候选列表](../windows/completion.inc)、[解析与排序](../core/completion.cpp) | 摘要和说明均支持 #、@ 和表情。保留编辑焦点，以方向键、Tab、回车和鼠标选择，每次最多 25 项。按[上游样式](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/styles/ui/_autocompletion.scss)分别使用 300、220 和 200 逻辑像素宽度，行高为 29。标题优先显示贡献目标，F1 可查看完整引用。网络候选限首批 100 条，表情为内置子集。共同作者可从同一用户目录中选取。 |
| [变更与提交](https://github.com/desktop/desktop/tree/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/changes) | [工作区](../windows/desktop.inc)、[按行差异](../windows/patch.inc) | 勾选文件后从 HEAD 构造提交树，保留未选中的暂存内容。可核对本次身份与按档案保存的 SSH 签名密钥，暂不执行钩子和 GPG 签名。 |
| [历史](https://github.com/desktop/desktop/tree/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/history) | git_revwalk、git_diff_tree_to_tree、原生列表和文本着色 | 每批加载 100 次提交，支持展开说明和拖动文件栏。合并提交与第一父提交比较。 |
| [重命名和复制检测](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/lib/git/log.ts#L231)和[双路径显示](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/lib/path-label.tsx) | [只读比较](../core/preview_files.cpp)、[路径展示](../windows/move_preview.inc)、[窗口回归](../tests/windows_move_preview.inc) | 识别内容相同及带修改的重命名和复制，双路径可搜索。libgit2 与 Git 的相似度算法存在差异，候选数量和体积有上限。工作区继续分别选择删除与新增。 |
| [历史署名](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/models/avatar.ts)和[头像堆叠](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/lib/avatar-stack.tsx) | [本地解析](../core/attribution.cpp)、[署名窗口](../windows/contributors.inc)、[头像绘制](../windows/people_draw.inc) | 按作者、共同作者、提交者排序，最多叠放三个首字头像。支持点击、按 F1、按角色搜索及多选汇总。未请求远程头像，不推断 GitHub 身份。 |
| [最近提交栏](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/changes/undo-commit.tsx) | [原生布局](../windows/recent_commit.inc)、[摘要提示](../windows/commit_button.inc) | 保留相对时间、历史入口和抓取期间的撤销限制。额外保留修改按钮，标题按实际字宽在并排和独占一行之间切换。 |
| [修改最近提交](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/changes/commit-message.tsx)与撤销 | [提交核心](../core/history.cpp)、[原生交互](../windows/desktop.inc) | 修改保留原作者与父提交。改写前锁定分支并复核标签与远程跟踪引用。签名、带 mergetag 或显式编码、说明超过 60000 字节的提交不提供修改入口。 |
| [重置到此提交](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/reset/warning-before-reset.tsx) | [历史菜单](../windows/desktop.inc)、[回退范围](../core/history.cpp) | 普通历史可回退到最后一次已推送的提交。每次都确认数量，保护本地标签及合并侧支。上游使用 mixed reset，本客户端有暂存内容时保留整个索引，以免丢失仅存在于暂存区的版本。 |
| [检出历史提交](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/checkout/confirm-checkout-commit.tsx) | [确认窗口](../windows/history.inc)、[检出与返回](../core/local.cpp)、[分支面板](../windows/picker.inc) | 普通历史可检出旧版本，工具栏标识分离 HEAD。支持返回原分支和从此版本创建新分支。每次检出都确认，不提供跳过警告的选项。 |
| [多条提交的文件差异](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/history/selected-commits.tsx)和[范围基准](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/lib/git/diff.ts) | [历史选择](../windows/history_input.inc)、[范围摘要](../windows/history_range.inc)、[提交图](../core/history.cpp) | 连续选择比较最早条目的第一父提交与最新条目，支持空树。非连续选择提供补齐入口。多选可拣选、压缩或重排。 |
| [比较范围详情](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/history/unreachable-commits-dialog.tsx)和[悬停标记](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/history/expandable-commit-summary.tsx) | [原生窗口](../windows/range_details.inc)、[合并历史测试](../tests/windows_range_details.inc) | 两个页签按可达性区分计入与未计入的提交。选中项按原历史顺序显示，额外计入项单独标识并按遍历顺序追加。文件仍显示两端净差异。 |
| 拣选与还原 | [历史菜单](../windows/history.inc)、[合并核心](../core/merge.cpp)、[回归](../tests/history.cpp) | 拣选支持多选和保留工作区，单条拣选或还原可指定合并基准。 |
| [待推送标签](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/lib/stores/git-store.ts#L413-L448) 与[历史标记](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/history/commit-list.tsx#L288-L303) | [待发布记录](../windows/pending_tags.inc)、[历史列表](../windows/local_draw.inc)、[原生回归](../tests/windows_pending_tags.inc) | 已有远程跟踪提交也可显示待发布箭头。按账号、工作树和 origin 保存直接对象 ID。历史页的仓库菜单提供逐个确认发布，普通分支推送不会附带标签。 |
| [创建标签](https://github.com/desktop/desktop/tree/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/create-tag)与[历史菜单](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/history/commit-list.tsx) | [本地引用](../core/tags.cpp)、[原生窗口](../windows/tags.inc)、[单标签发布](../core/remote.cpp) | 支持轻量和附注标签。上游按待推送集合限制删除，本客户端明确区分单独发布和本地删除，不推断远程状态。 |
| [仓库列表菜单](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/repositories-list/repository-list-item-context-menu.ts) 与 [指定目标的设置窗口](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/app.tsx#L3475-L3492) | [工具栏菜单](../windows/repository_actions.inc)、[列表选中路径](../windows/picker.inc) 和 [仓库设置](../windows/repository_settings.inc) | 编辑其他仓库时保留原选择。工具栏和列表均支持选账号、切换或新建工作树。已知不可用的目录保留刷新、复制和移除入口。 |
| [远程仓库](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/repository-settings/remote.tsx)与[未关联状态](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/repository-settings/no-remote.tsx) | [原生仓库设置](../windows/repository_settings.inc)、[远程配置](../core/repository_origin.cpp) | 首次关联或切换 GitHub HTTPS origin，空仓库地址提供发布入口。确认后备份旧引用，手动抓取新目标。 |
| [Fork 目标与影响范围](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/repository-settings/fork-contribution-target-description.tsx) | [目标设置](../windows/fork_settings.inc)、[元数据与链接](../core/fork.cpp) | 可选择当前仓库或直接上游。查看仓库、新建议题、PR 列表、检查和检出跟随目标。新分支可从上游默认分支创建，提交摘要与说明按贡献目标补全用户和议题。 |
| [仓库设置中的 Git 身份](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/repository-settings/git-config.tsx) | [原生设置窗口](../windows/repository_settings.inc)、[配置核心](../core/repository_identity.cpp) | 在沿用默认值与仓库专属身份之间切换，显示账号档案优先级。提交头像直接进入此页。 |
| [仓库设置中的忽略文件](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/repository-settings/git-ignore.tsx) | [设置侧栏和文本编辑](../windows/repository_settings.inc)、[文件与版本核对](../core/ignore.cpp) | 根目录规则全文编辑、Git 语法帮助和跨页草稿。保存后刷新变更，保留暂存版本。冲突、未结束操作与分离 HEAD 期间只读。 |
| GitHub 服务 | [网络层](../core/network.cpp)、[业务视图](../core/views.cpp) | 保留多账号、代理、Issues、PR、Actions 和在线文件编辑。在线账号不会自动成为本地提交身份。 |

## 同步按钮与提交比较

参照 Desktop 的[后台抓取周期](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/lib/stores/helpers/background-fetcher.ts#L9-L26)和[最近抓取时间判断](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/lib/stores/app-store.ts#L2630-L2663)。[Windows 调度器](../windows/automatic_fetch.inc)为多账号场景提供独立开关，只在前台启动抓取，使用固定一小时间隔，暂不查询服务端建议周期。首次进入等待 30 秒，保留手动抓取和取消入口。[原生窗口测试](../tests/windows_automatic_fetch.inc)核对档案、代理与时序，[公开仓库测试](../tests/windows_clone.inc)核对持久化开关和真实抓取。

参考 Desktop 的[同步方向和计数](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/toolbar/push-pull-button.tsx#L608)与[多提交文件差异](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/history/selected-commits.tsx#L138)，MyGitHub 将两者整合进[原生预览窗口](../windows/pull_preview.inc)。按方向查看从共同祖先开始的净变化，复用代码搜索、分栏、图片和子模块视图。分叉时仅跳到提交比较。单向更新仍需单独核对同步目标。[窗口测试](../tests/windows_sync_preview.inc)检查键盘操作、两种主题、异名跟踪和取消，[传输测试](../tests/remote.cpp)检查预览后目标改变的处理。

参考 Desktop [抓取重试信息](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/lib/stores/git-store.ts#L1188)、[重试分发](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/dispatcher/dispatcher.ts#L2508)和[可关闭提示条](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/banners/banner.tsx)。[Win32 抓取提示](../windows/fetch_notice.inc)结合多档案场景提供重试、账号与远程设置入口。错误提示不会抢走编辑框焦点。仅当跟踪目标有新变化且当前分支有待拉取提交时显示比较入口，沿用远程跟踪名称与历史页的只读比较。

对照 [Desktop 的工具栏进度](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/toolbar/push-pull-button.tsx#L510)，[Windows 手动抓取](../windows/fetch_progress_view.inc)在后台执行，工具栏显示当前阶段和对象计数。右侧按钮改为取消，进入更新引用阶段后禁用。切换档案或工作树后丢弃旧任务的界面结果。[窗口回归](../tests/windows_fetch_progress.inc)覆盖重复操作、历史切换、草稿、失败与取消，主分支另用公开仓库验证真实克隆和抓取。

参照 [Desktop 同步按钮](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/toolbar/push-pull-button.tsx#L590)、[键盘交互](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/toolbar/push-pull-button-dropdown.tsx)和[抓取时间来源](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/lib/stores/git-store.ts#L1612)。[原生面板](../windows/sync_panel.inc)采用独立的 39 逻辑像素箭头按钮，主按钮首行显示操作和提交数，第二行显示抓取时间，异名分支优先显示实际目标。面板提供单独抓取、本地刷新和有差异方向的提交列表，复用历史比较与合并预览。默认仅手动联网，不提供强制推送。没有 GitHub HTTPS origin 时沿用发布或本地刷新入口。

## 工作树列表与切换

参考 [Desktop 工具栏](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/toolbar/worktree-dropdown.tsx)、[主工作树和关联工作树分组](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/worktrees/worktree-list.tsx)与[快捷键](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/main-process/menu/build-default-menu.ts#L206)。[Win32 面板](../windows/picker_list.inc)沿用仓库与分支列表的键盘、鼠标和悬停交互。多工作树时在仓库和分支之间显示目录名。单个工作树可从查看菜单或 Ctrl+Alt+W 进入。对照 [Desktop 外观选项](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/preferences/appearance.tsx#L287)和[宽度约束](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/lib/stores/app-store.ts#L3027)，支持常驻入口、拖动调宽、双击重置与键盘微调。

参照 [Desktop 工作树行与详情提示](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/worktrees/worktree-list-item.tsx)。[工作树详情卡](../windows/worktree_details.inc) 复用仓库列表的非激活窗口，按行展示完整路径、分支或分离状态、提交、锁定和缺失提示。支持 F1 跟随选择、复制分支或完整 SHA，以及按需查看工作区改动和本地跟踪进度。[原生测试](../tests/windows_worktree_details.inc) 对照主工作树、已暂存的关联目录、锁定的分离 HEAD 和缺失目录。

对照 [Desktop 切换分支前核对工作树](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/lib/stores/app-store.ts#L5248) 和 [移除缺失记录后继续切换](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/lib/stores/app-store.ts#L7566)。[分支选择器](../windows/picker_list.inc)标出已有目录和失效记录。参考 [Desktop 分支提示](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/branches/branch-list.tsx#L325)和[分支菜单](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/branches/branch-list-item-context-menu.tsx)，显示完整名称、已加载的最后提交时间与工作树路径。列表右键及 Ctrl+C 可复制分支名。打开已有工作树时略过搁置询问。若目录缺失，先确认移除，随后重新检查分支并走正常切换流程。[双主题窗口测试](../tests/windows_branch_worktree.inc)覆盖两处取消、继续切换、草稿与恢复。

对照 [Desktop 移除确认](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/worktrees/delete-worktree-dialog.tsx)和[当前工作树及缺失记录处理](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/lib/stores/app-store.ts#L7501)。[Win32 确认框](../windows/remove_worktree.inc)按工作树状态显示改动数量和去向，取消为默认按钮。移除当前工作树后切回主工作树。MyGitHub 每次都要求确认，并将文件和 Git 记录移至本地恢复目录，支持从仓库菜单恢复。[窗口测试](../tests/windows_remove_worktree.inc)覆盖两个主题下的取消、脏工作区、主目录回退、移除缺失记录、多记录选择和恢复。

参照 [Desktop 工作树右键菜单](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/worktrees/worktree-list-item-context-menu.ts)和[重命名窗口](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/worktrees/rename-worktree-dialog.tsx)。[原生对话框](../windows/rename_worktree.inc)预填并选中目录名，禁用主工作树、锁定或失效条目。另支持 F2、后台冲突检查与同级路径预览。改名保留当前账号的已有别名、贡献目标、最近访问顺序和分支草稿，不会切换到另一个工作树。

[仓库列表入口](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/repositories-list/repositories-list.tsx#L489-L500)和[创建后的切换](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/lib/stores/app-store.ts#L7355-L7372)分开处理。查看工作树先选中仓库。新建只在检出成功并核对新目录后切换，预览或取消保留原工作区。Win32 另显示来源目录，并按当前档案分别登记各工作树。

对照 [Desktop 新建工作树](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/worktrees/add-worktree-dialog.tsx)、[分支预填](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/toolbar/branch-dropdown.tsx#L407)与[仓库菜单](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/main-process/menu/build-default-menu.ts#L398)。[Win32 对话框](../windows/new_worktree.inc)支持 Ctrl+Shift+W、分支右键预填、工作树名称推导、已有分支筛选与后台路径预览。支持本地、已抓取的 origin 引用和已核对的拉取请求。

对照 [Desktop 分支补全](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/autocompletion/branch-autocompletion-provider.tsx)和[键盘交互](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/autocompletion/autocompleting-text-input.tsx#L693-L751)。[Win32 原生候选列表](../windows/worktree_completion.inc)保留编辑框焦点，输入时用工具栏的规则查找有序字符并标出匹配位置。支持方向键、翻页、Tab、Enter、Esc 和鼠标单击，悬停或按 F1 显示完整分支名。列表在固定对话框内临时占用预览区域。填入分支后重新核对目录与起点，不会直接创建工作树。

[核心测试](../tests/worktrees.cpp)在两个实际目录间核对分支和提交，覆盖目录被移动和替换。[窗口回归](../tests/windows_worktrees.inc)使用中文路径、分离 HEAD、失效目录与两份独立的提交草稿。Native CI 通过 Git 核对切换前后的工作树注册信息、分支、索引和磁盘文件。

## 历史中的 GitHub 链接

对照上游的[文件菜单](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/history/selected-commits.tsx)和[提交链接](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/lib/commit-url.ts)，单选时支持在 GitHub 打开整次提交或指定文件的差异。额外提供复制链接，工作区文件已删除时仍允许查看历史网页。当前只使用 GitHub.com 的 HTTPS origin，依据上次同步的跟踪分支显示未推送箭头，不判断远程标签。网页可能折叠大型差异或合并重命名的文件，能否滚动到对应位置取决于 GitHub 页面。

## 三轮复核

| 范围 | 官方依据 | 原生实现及验证 |
| --- | --- | --- |
| 尺寸与绘制 | [窗口变量](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/styles/_variables.scss) 和 [默认栏宽](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/lib/stores/app-store.ts) | 标题和菜单共用 28 像素，工具栏 50、标签和文件行 29、提交行 50、默认侧栏 250，按 DPI 缩放。保留中文标签和右上角账号菜单。 |
| 导航与选择 | [菜单快捷键](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/main-process/menu/build-default-menu.ts) 和 [历史列表](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/history/commit-list.tsx) | 可搜索仓库与分支、三栏历史、复制提交 ID、按文件查看增删行和双向比较本地分支及 origin 跟踪分支。覆盖明暗主题和 840 × 560 窗口。 |
| Git 写入语义 | [变更页](https://github.com/desktop/desktop/tree/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/changes) | 勾选只改变本次提交范围。临时仓库验证排除已暂存文件、部分暂存、选中删除和新增文件，原生窗口验证勾选、切换和草稿隔离。 |

[Windows Actions](../.github/workflows/native.yml) 用 MSVC dumpbin 检查 EXE 的直接 DLL 导入，要求 USER32、GDI32、GDI+、Direct2D 和 DirectWrite，并排查 Electron、WebView2、Qt、CLR 和动态 VC 运行库。检查范围限于直接导入。构建工具和自动化测试脚本不随客户端分发。

对照官方的[滚动加载](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/history/compare.tsx)和[可展开说明](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/history/expandable-commit-summary.tsx)，原生列表接近末尾时在后台读取下一页，也可手动加载。继续读取时核对分支、HEAD、比较对象和上一页末尾的提交。保留列表选中项，切换仓库或账号时丢弃旧结果。分页还核对比较方向和本地或远程引用类型。深分页会重新遍历已经过的提交。说明预览最多 256 KiB。

对照官方[文本识别](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/lib/text-token-parser.ts)和[富文本交互](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/lib/rich-text.tsx)，[Win32 提交说明](../windows/commit_links.inc)保留原始文字和选区，提供用户、议题与链接操作。明文网址只支持受限的 HTTPS 格式，打开前核对域名和完整网址。Ctrl+C 复制原文，右键菜单可复制目标地址。

## 双向比较与合并预检

| 历史侧栏分支搜索 | 模糊匹配远程分支 |
| --- | --- |
| ![分组显示本地和远程分支，右侧保留差异](screenshots/light-compare-search.png) | ![在深色主题搜索 origin/main](screenshots/dark-compare-filtered.png) |
| [没有匹配的分支](screenshots/light-compare-no-match.png) | [落后列表和冲突提示](screenshots/dark-compare-behind.png) |

以上实图来自 [Windows Actions](https://github.com/ht8-team/my_github/actions/runs/52320327013)，使用临时仓库和虚构账号。[窗口测试](../tests/windows_compare.inc)还使用 40 个指向不同提交的跟踪分支，检查滚动到底部后才计算末行，回到顶部复用已有结果。

| 当前分支独有的提交 | 当前分支已包含对方的提交 |
| --- | --- |
| [浅色](screenshots/light-compare.png) · [深色](screenshots/dark-compare.png) | [浅色](screenshots/light-compare-empty.png) · [深色](screenshots/dark-compare-empty.png) |

[紧凑历史页浅色](screenshots/light-history-small.png) · [紧凑历史页深色](screenshots/dark-history-small.png)

- 按照 [Desktop 分支比较](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/history/compare.tsx)的顺序，左侧先列「落后」，右侧列「领先」。选择本地或 origin 跟踪分支后默认查看对方的提交。[内嵌搜索](../windows/compare_search.inc)复用工具栏分支分组、模糊排序、匹配高亮与鼠标命中规则。焦点进入原生输入框后，分支列表替换左侧提交列表，右侧差异保持原位。从「落后」列表可直接选择一条或多条提交进行拣选。
- 对照 [Desktop 分支计数](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/history/compare-branch-list-item.tsx)，只为可见行发起后台计算，每批最多 16 个不同的提交。结果绑定打开列表时的分支和 HEAD，关闭或切换仓库后丢弃。相同提交的多个引用复用计数。无法读取时留空，选择后重新读取实际分支。
- [历史读取](../core/local.cpp)对当前分支和所选分支分别计算独有提交。首屏在后台检查已提交的树，给出快进、无冲突、有冲突或待确认提示。与[拉取请求预览](../core/pull_preview.cpp)共用[合并检查](../core/merge.cpp)，中间对象留在本次请求的内存中。预检不包含工作区改动，执行前仍需通过索引、工作区和来源提交校验。
- [窗口回归](../tests/windows_screens.inc)从分叉仓库选择与当前分支同名的 origin 跟踪分支，切换方向后预览合并，在冲突编辑后取消，检查工作区和分支保持原状。另用 205 条提交覆盖并发分页和切换。首轮[双主题检查](https://github.com/ht8-team/my_github/actions/runs/52315976150)覆盖新导航和取消操作。

## 继续外部合并

参照 GitHub Desktop 的 [冲突提示](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/banners/merge-conflicts-banner.tsx)与[冲突对话框](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/multi-commit-operation/dialog/conflicts-dialog.tsx)，Win32 将持续提示放在变更页底部，在文件列表区分冲突、暂存与工作区版本。双击或按 Enter 解决当前冲突，Ctrl+Enter 进入下一项或最终确认。侧栏和分支菜单可打开[合并详情](../windows/merge_overview.inc)，按完整索引列出冲突与暂存项，双击暂存文件可清除筛选并定位差异。

[继续合并](../core/merge_continue.cpp)从索引阶段读取冲突，使用工作区实际内容，最多编辑 512 KiB UTF-8 文本，编辑结果限 1 MiB，整文件读取限 64 MiB。覆盖或删除前复核工作区摘要。锁内只改所选路径，逐阶段核对其余文件，最后从全部暂存内容建树，按当前分支、来源的顺序创建双亲提交。合并说明采用默认的井号注释规则，可在确认时编辑。其他工具的自动搁置、变基和多来源合并需在原工具中完成。

### 中止合并

对照 [Desktop 中止确认](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/multi-commit-operation/dialog/confirm-abort-dialog.tsx)，中止前显示影响范围，取消回到详情。两步请求在同一分支、提交、索引和合并来源下核对工作区原文、目标内容及合并状态文件。对暂存后另有改动的路径拒绝覆盖，未暂存的其他文件不进入清单。

[文件恢复模块](../core/discard.cpp)在临时索引中解决全部冲突并还原至 HEAD，写入前核对文件树相同，复用 DPAPI 快照和失败回滚，仅移除当前合并元数据。恢复记录保存磁盘文件与普通暂存内容，恢复时不会启动合并。Actions 在两种主题下检查取消、只读失败、中止和文件找回，最终由 Git 检查分支与索引。

## 变基当前分支

对照 [Desktop 分支菜单](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/main-process/menu/build-default-menu.ts#L478)、[变基基底选择](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/multi-commit-operation/choose-branch/rebase-choose-branch-dialog.tsx)和[比较页的操作选择](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/history/merge-call-to-action-with-conflicts.tsx)。[原生选择器](../windows/picker.inc)按可用分支数调整初始高度，显示短 ID 并异步预览，按 Ctrl+Shift+E 选择本地或 origin 基底，也可直接从比较历史发起。[确认流程](../windows/rebase.inc)区分无需变基、快进与逐条重放，冲突窗口标出新基底和重放侧。

[核心](../core/rebase.cpp)读取整个当前分支独有的线性范围，按旧到新重放，保留原作者、说明和空提交。最终确认时核对冲突基准、结果树、索引及两端引用。拒绝浅仓库、已有工作区变更、带标签或签名、已知已发布及合并历史的改写。撤销会检查分支日志与 ORIG_HEAD，并恢复原文件。暂不支持保留合并拓扑或强推。外部 Git 的冲突处理见下节。

参照 [Desktop 继续和中止变基](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/multi-commit-operation/base-rebase.tsx)，冲突编辑器允许显式暂停。[草稿](../windows/rebase_draft.inc)保留已解决提交、同一步已处理的文件和未完成文本。重新进入时由核心根据当前仓库重新计算预览。只有提交、基底树、路径及处理顺序匹配才恢复编辑，最终确认仍需用户操作。放弃仅清理本地草稿。编辑器另有一块只读 Rich Edit 用于对照三方原文，切换时保留当前文本、选区和撤销栈。仅文本和选区随草稿保存。Actions 在一个进程保存，在另一个进程验证基底变化后拒绝恢复，最后还原基底并在新进程中继续。

[核心用例](../tests/rebase.cpp)覆盖快进、重复冲突、过期请求、引用锁和撤销保护。[原生窗口](../tests/windows_rebase.inc)走快捷键、预览取消、远程比较、编辑冲突和撤销。Actions 用 Git 读取中间引用日志，核对基底、作者、提交正文、文件内容及恢复后的工作区。

## 重放队列

参照 [Desktop 进度窗口](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/multi-commit-operation/dialog/progress-dialog.tsx)和[变基进度读取](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/lib/git/rebase.ts)。[Win32 队列窗口](../windows/rebase_queue.inc)显示当前步骤和基底，区分预演与外部 Git 已处理的步骤。窗口独立读取提交，关闭后回到原编辑器。[核心](../core/rebase_queue.cpp)仅将十六进制对象 ID 交给 libgit2，队列中的命令参数不会作为标题显示。

[窗口测试](../tests/windows_rebase_queue.inc)在原生和外部冲突中检查中文标题、作者、当前行与剪贴板。临时扩展的 52 步队列验证跨页定位和无提交步骤，随后恢复原始文件交给 Git 校验。

## 外部变基

对照 [Desktop 的变基状态](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/lib/git/rebase.ts#L140)和 [Git 对两侧的定义](https://git-scm.com/docs/git-rebase#Documentation/git-rebase.txt---merge)。[Windows 核心](../core/rebase_state_win.hpp)读取当前工作树 Git 目录的 rebase-merge 状态，用 REBASE_HEAD、stopped-sha 和最后一个已执行的 pick 确定重放提交，校验原分支头和分离 HEAD。[详情窗口](../windows/merge_overview.inc)区分变基和合并，不显示合并提交或中止合并入口。

[原生用例](../tests/windows_external_rebase.inc)覆盖中间步骤的文本与删除冲突、残缺状态、旧队列、冲突标记、文件内容、剪贴板和终端启动参数。Actions 独立校验队列校验和、索引和原分支未移动，再由 Git 执行后续步骤并核对作者、提交数量、已暂存与未跟踪文件。libgit2 [不支持打开交互式重放队列](https://github.com/libgit2/libgit2/blob/main/src/libgit2/rebase.c#L401)，应用只处理当前冲突，不代替发起工具完成或清理队列。

## 外部拣选

参照 [Desktop 读取单次和批量拣选](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/lib/git/cherry-pick.ts#L216-L365)、[拣选冲突横幅](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/banners/cherry-pick-conflicts-banner.tsx)和 [Git 拣选手册](https://git-scm.com/docs/git-cherry-pick)。[原生核心](../core/pick_state_win.hpp)以 CHERRY_PICK_HEAD 确定来源，批量时核对队列首项和目标分支当前提交。Git 保存的 todo 从冲突项开始，[队列](../windows/rebase_queue.inc)按剩余项显示，不推测整批原有多少条。

[拣选详情](../windows/merge_overview.inc)与变基、合并共用文件列表。[编辑器](../windows/merge.inc)区分当前分支与来源提交，采用整侧前确认覆盖。应用只解决并暂存，继续和中止由发起工具执行。[窗口用例](../tests/windows_external_pick.inc)覆盖批量第二项冲突及单次拣选，Actions 通过 Git 复核继续前后的引用、状态文件、作者和说明。

## 拖到分支拣选

参照 [Desktop 分支按钮悬停](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/toolbar/branch-dropdown.tsx#L289)和[分支落点](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/branches/branches-container.tsx#L466)。[原生面板](../windows/drop_branches.inc)由历史列表保留鼠标捕获，按 DPI 计算分支行与滚动位置。默认留在来源分支，按住 Shift 松开可在完成后切换。普通历史排除当前分支，比较历史允许将对方独有的提交拣选到当前分支。

对照 [Desktop 新建分支落点](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/branches/branches-container.tsx#L301-L345)，Win32 在本地分支页顶部固定「新建分支…」。松开后打开[名称与起点选择](../windows/pick_destination.inc)。普通历史允许从最早所选提交的父提交开始，比较历史选择本地分支。输入和预览阶段均可取消。切换到 PR 页时清除新建行的悬停状态。

拖放与菜单共用[目标筛选和请求构造](../windows/desktop.inc)。[窗口测试](../tests/windows_drop.inc)从有标签的历史跳选提交，检查高亮、取消和最终工作区，也覆盖只有一条记录的比较来源。不直接写入远程分支。

### 历史操作完成与撤销

对照 [Desktop 拣选成功提示](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/banners/successful-cherry-pick.tsx)和[撤销流程](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/lib/stores/app-store.ts#L11820-L11937)，[原生横幅](../windows/history_notice_view.inc)显示实际所在分支和短提交 ID。拣选、压缩、重排后可直接打开确认窗口，撤销结果短暂显示。横幅关闭后可从「分支」菜单撤销上一次拣选。

[核心](../core/pick_undo.inc)根据拣选结果恢复已有分支，或删除这次新建且仍符合条件的本地分支。留在来源分支时无需改写工作区。已切到目标分支时先安全返回。[多提交回归](../tests/pick_series.cpp)覆盖同名分支重建、受保护的历史和其他工作树。[窗口回归](../tests/windows_drop.inc)检查取消、超时、草稿保护和实际分支恢复。

### 拖到拉取请求

对照 Desktop 的[悬停切换标签](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/branches/branches-container.tsx#L207)、[PR 落点](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/branches/pull-request-list.tsx#L261)和[目标分支解析](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/dispatcher/dispatcher.ts#L3411)。[原生标签](../windows/drop_pulls.inc)按需读取开放 PR，显示编号、作者、草稿状态和来源分支。切换标签可保留当次拖动的结果，关闭面板后丢弃。账户、仓库或版本变化时取消，当前提交不能作为 PR 目标。

[确认窗口](../windows/pull_dialog.inc)允许选择未占用的分支名，或复用指向同一提交的本地分支。抓取和普通 PR 检出共用仓库及身份校验。[拣选核心](../core/merge.cpp)锁定本地 PR 缓存引用并检查目标提交。不会为贡献者创建远程连接或自动推送。[窗口测试](../tests/windows_drop.inc)使用模拟列表和预置 Git 引用，覆盖分页重试、取消、跳选和实际分支创建。[代理集成测试](../tests/remote.cpp)使用临时 Git 服务检验 origin 和上游同编号 PR 的实际抓取与拣选。

| [核对 PR 和本地分支](screenshots/light-drop-pull-review.png) | [检查拣选顺序和作者](screenshots/dark-drop-pull-confirm.png) |
| --- | --- |
| ![选择本地分支](screenshots/light-drop-pull-review.png) | ![确认两个提交](screenshots/dark-drop-pull-confirm.png) |

截图来自 [Win32 窗口测试](https://github.com/ht8-team/my_github/actions/runs/52443456737)，使用虚构账号与本地临时仓库。

## 拖放与键盘重排

参考 [Desktop 列表与键盘行为](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/history/commit-list.tsx#L635)、[提交落点](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/history/commit-list-item.tsx#L87)和[组内顺序](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/lib/git/reorder.ts)。[Win32 交互](../windows/history_move.inc)在行边缘绘制插入线，中央高亮压缩目标。右键进入键盘模式，方向键定位、Enter 预览、Esc 取消。没有启动外部 Git 或脚本。

[重放核心](../core/squash.cpp)将插入线转换为未选行的完整 ID，保留移动组及其他提交各自的顺序。预览从新到旧显示原行号，实际从旧到新计算文件树。[窗口回归](../tests/windows_reorder.inc)验证捕获丢失、列表外松开、跳选拖放、键盘预览与撤销。Actions 从 Git 引用日志核对重排前后的提交和文件树。仅允许改写未受保护的线性历史，不自动强推。

## 压缩所选提交

参照 [Desktop 右键菜单](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/history/compare.tsx#L672)与[提交顺序](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/lib/git/squash.ts)，连选或跳选后按被右击行的位置合并，保留其他提交的相对顺序。用[原生窗口](../windows/squash.inc)填写摘要、说明及身份，确认后右击最新提交可撤销。也可拖到目标行中央发起压缩。

[本地实现](../core/squash.cpp)用 libgit2 直接计算每一步的文件树。对比最终树，保留索引和磁盘文件。对已知已推送的历史、带标签或签名的提交采取保护，不提供强制推送。[核心测试](../tests/squash.cpp)检查初始提交、重复冲突和过期恢复记录。[窗口测试](../tests/windows_squash.inc)覆盖确认、取消和撤销，Actions 使用 Git 引用日志独立检查中间结果。

## 多提交拣选

对照 [Desktop 按历史排序](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/lib/stores/app-store.ts)和[拣选语义](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/lib/git/cherry-pick.ts)。从历史列表下方向上处理选中的行，跳过未选中的提交，保留空提交，合并提交以第一父提交为基准。支持普通历史及比较历史的右键菜单。也可以拖到本地分支。尚不支持暂停和恢复。

[原生确认窗口](../windows/pick_series.inc)列出每一步的摘要、作者和短 ID，标记冲突、空提交和合并基准。冲突可逐次编辑，最终确认前可以放弃整组操作。[内核测试](../tests/pick_series.cpp)比较预览前后的对象集合，[窗口回归](../tests/windows_pick_series.inc)使用 Ctrl 跳选，在第 2 条处理冲突后分别取消和完成批量操作。Actions 再用 Git 核对父链、作者、正文和文件。

## 从比较历史拣选提交

| [选择当前分支](screenshots/dark-pick-incoming.png) | [筛选其他目标](screenshots/light-pick-filtered.png) |
| --- | --- |
| ![目标分支选择器](screenshots/dark-pick-incoming.png) | ![按分支名筛选](screenshots/light-pick-filtered.png) |

[新分支起点](screenshots/dark-pick-new.png) · [合并主线](screenshots/light-pick-new-parent.png) · [确认拣选](screenshots/dark-pick-confirm.png) · [编辑新分支冲突](screenshots/light-pick-new-conflict.png) · [确认新分支和起点](screenshots/dark-pick-new-confirm.png) · [双主题 Actions 记录](https://github.com/ht8-team/my_github/actions/runs/52336181121)

对照上游的[提交菜单](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/history/commit-list.tsx)和[拣选目标窗口](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/multi-commit-operation/choose-branch/choose-target-branch.tsx)。[原生目标窗口](../windows/pick_destination.inc)按分组展示可用分支，支持筛选、方向键和回车预览。单击只选择目标。普通历史排除当前分支。上游目标窗口禁用当前分支，本项目在「落后」列表以比较分支为来源，因此允许直接拣选到当前分支。

- [核心实现](../core/merge.cpp)核对所选提交能从来源到达且未包含在当前分支历史中。预览在内存中计算，确认时复核目标和来源，锁定引用后再写入。当前分支和需要切换的目标要求工作区干净。单条合并提交可指定主线父提交。
- 和上游的无结果操作一致，输入未命中的名称时显示新建入口。这里在同一窗口选择起点，支持主动切换到新建模式和返回列表。比较历史默认从当前分支开始，普通历史允许使用所选提交的父提交。合并提交以选定的主线父提交为准。
- [上游样式](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/styles/ui/dialogs/_cherry-pick.scss)将窗口宽度设为 450 像素。原生窗口按对话框单位缩放，分支列表占满可用宽度。新分支起点可用方向键选择，显示本地分支名与短提交 ID。
- 确认时复核起点提交，锁定当前分支、起点和比较来源，用 libgit2 直接从拣选结果创建本地分支，禁止覆盖同名引用。切换单独执行，若切换失败会提示保留的结果。
- [核心回归](../tests/merge.cpp)使用本地和 origin 跟踪引用，检查非顶端提交、过期来源、来源锁冲突及保留工作区。[原生回归](../tests/windows_compare.inc)分别取消和确认一次冲突拣选，再由 Git 命令核对父提交、作者、提交者及没有修改的分支。

## 主窗口标题栏

| 菜单访问键 | 最大化后的还原按钮 |
| --- | --- |
| ![浅色工作区中的菜单字母提示](screenshots/light-title-keys.png) | ![深色工作区最大化](screenshots/dark-title-maximized.png) |

对照上游的[标题栏布局](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/styles/ui/window/_title-bar.scss)、[窗口按钮](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/window/window-controls.tsx)和[键盘导航](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/app-menu/app-menu-bar.tsx)。[Win32 主窗口](../windows/title_bar.inc)保留系统窗口样式，通过 `WM_NCCALCSIZE` 把菜单移入原来的标题区域。窗口移动、最大化边界和还原位置由系统管理。非最大化时顶部留出 3 像素供调整大小。

- [绘制代码](../windows/title_draw.inc)按 96 DPI 下每个按钮 45 × 28 像素布局，[关闭按钮悬停时变红](screenshots/dark-title-hover.png)。[欢迎页](screenshots/light-welcome.png)在原插画上绘制窗口按钮。在线工作台和克隆进度页上方保留可拖动的应用名区域。
- 本地工作区按 Alt 或 F10 进入菜单栏。[深色菜单](screenshots/dark-title-keys.png)显示访问键。左右键在六个入口之间循环，Esc 返回进入菜单前的控件。普通对话框和以高对比度模式启动的主窗口保留系统标题栏。
- [原生测试](../tests/windows_title.inc)同时读取客户区与窗口外框坐标，核对顶部缩放区、菜单和拖动区，检查最小化、最大化、双击还原和原始窗口位置。测试还检查菜单焦点、命令投递、草稿及逐行选择。[启动测试](../tests/windows-ui.ps1)通过实际应用的关闭按钮退出。[Actions 记录](https://github.com/ht8-team/my_github/actions/runs/52291061353)包含两种主题的实图。尚未在实体多显示器和不同缩放比例之间拖动验证。

## 工作区缩放

上游[基础字号](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/styles/_variables.scss#L89-L92)为 12 像素。原生窗口默认采用 13 个逻辑像素，在「辅助功能」可切换为 12 或 14。界面文字优先使用系统中文无衬线字体，代码使用 Consolas。根据字体实际行高调节编辑框内边距和代码行高，独立对话框保留系统缩放。

参考 Desktop 的[缩放档位和视图菜单](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/main-process/menu/build-default-menu.ts#L667)和[百分比提示](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/window/zoom-info.tsx)。[Win32 实现](../windows/workspace_zoom.inc)支持 67%、75%、80%、90%、100%、110%、125%、150%、175%、200%。快捷键为 Ctrl+=、Ctrl+-、Ctrl+0，也支持数字键盘。中央提示显示约 750 毫秒，点击可穿透。

为了保留文件列表和差异栏的可用空间，超过 100% 的档位要求客户区能容纳至少 800 × 500 个逻辑像素。不足时临时使用较低档位，提示和菜单同时标出当前比例与目标比例。[原生窗口回归](../tests/windows_zoom.inc)覆盖缩放上限、窗口大小变化、独立对话框、草稿、文本选择和偏好冲突。

## 全屏工作区

参考 Desktop 的[视图菜单](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/main-process/menu/build-default-menu.ts#L236)、[Windows 全屏标题栏](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/app.tsx#L1463)和[退出提示](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/window/full-screen-info.tsx)。[Win32 全屏控制](../windows/fullscreen_view.inc)保存窗口原有位置和最大化状态，使用当前显示器的完整区域。全屏隐藏系统按钮，仓库工具栏起点上移。中央提示不接收点击，约 3 秒后消失。

- 本地仓库按 F10、Alt 或菜单访问键临时显示菜单。鼠标在上沿停留约 300 毫秒也可显示退出按钮，移开后自动收起。主窗口和克隆进度页均可使用 F11，独立对话框仍保留自身的布局。
- [原生窗口回归](../tests/windows_fullscreen.inc)直接比较显示器、客户区与窗口外框，执行 F11、菜单、鼠标停留和最大化还原，检查摘要选区、草稿、差异勾选及仓库版本。[克隆回归](../tests/windows_clone.inc)检查传输期间切换全屏不会取消任务。托管环境未验证多台实体显示器之间的 DPI 切换。

## 快捷键和分支网页比较

参照 Desktop 的[帮助菜单](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/main-process/menu/build-default-menu.ts#L554)和[分支菜单](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/main-process/menu/build-default-menu.ts#L433)。官方帮助打开在线文档，MyGitHub 使用[本机快捷键表](../windows/shortcuts.inc)和[原生筛选窗口](../windows/shortcut_view.inc)，主菜单也从表里读取固定组合键。帮助页支持分组、查询、复制及空结果提示，「视图」菜单增加仓库和分支列表。

- [网页比较](../windows/branch_actions.inc)采用[上游的跟踪分支规则](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/app.tsx#L730)。Ctrl+Shift+C 指向 origin 仓库的 `/compare/<远程分支名>`，保留已发布的版本。Ctrl+Shift+B 在本机比较，Ctrl+R 处理关联拉取请求或创建入口。用户可复制链接到其他浏览器。
- Ctrl+Shift+Backspace 仅在有变更的普通分支工作区发起核对，保留默认取消和写入前复核。编辑框、合并、分离 HEAD、搁置和历史视图不响应此快捷键。
- [快捷键窗口测试](../tests/windows_shortcuts.inc)、[分支操作测试](../tests/windows_branch_actions.inc)和[丢弃确认测试](../tests/windows_discard.inc)检查键盘、剪贴板、不同名上游、跟踪引用缺失、筛选外文件及取消。未使用真实浏览器账号测试。

## 工作区键盘导航

对照 Desktop 的[提交摘要跳转](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/app.tsx#L655-L658)和[切页后的列表焦点](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/repository.tsx#L691-L699)，[Win32 工作区导航](../windows/section_navigation.inc)让视图菜单与 `Ctrl+1`、`Ctrl+2`、`Ctrl+G` 共用焦点处理。切页后的变更列表按路径、暂存状态和原来的可见行偏移恢复。历史页继续沿用 MyGitHub 的提交、文件和分支比较位置记忆。[窗口测试](../tests/windows_section_navigation.inc)覆盖真实菜单和快捷键、异步切页、用户移开焦点、草稿选区和返回位置。

## 展开主菜单

参照 Desktop 的[变更文件复制](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/changes/filter-changes-list.tsx#L615-L665)和[历史文件操作](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/history/selected-commits.tsx#L398-L428)，[编辑菜单](../windows/edit_selection.inc)按焦点提供复制路径、复制提交 ID、全选已加载的提交和查找所选代码。MyGitHub 额外提供 `Ctrl+Alt+C`，从文件列表或差异标题复制完整路径。[文件回归](../tests/windows_paths.inc)和[历史回归](../tests/windows_history_range.inc)核对菜单实际写入剪贴板的内容及顺序。

参照 [Desktop 编辑菜单](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/main-process/menu/build-default-menu.ts#L155-L175)，摘要和说明支持独立的多步撤销、重做与全选。菜单按打开前的焦点、选区、剪贴板和历史可用性显示操作，执行时重新检查目标。差异正文与历史文字保留各自的复制、全选命令，筛选框沿用系统撤销。[窗口回归](../tests/windows_draft_edits.inc)覆盖菜单、快捷键、输入法消息、跨账号失效和剪贴板。

| [浅色文件菜单](screenshots/light-menu-file.png) | [深色分支菜单](screenshots/dark-menu-branch.png) |
| --- | --- |
| ![方向键选中克隆仓库](screenshots/light-menu-file.png) | ![鼠标悬停在切换分支上](screenshots/dark-menu-branch.png) |

对照上游的[菜单尺寸](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/styles/ui/_app-menu.scss)、[展开状态](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/styles/ui/window/_app-menu-bar.scss)和[键盘选择](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/app-menu/menu-pane.tsx)。[Win32 菜单](../windows/menu_pane.inc)使用可变行高的原生列表框。按 96 DPI 计算，命令高 30 像素，文字左边距 20 像素，快捷键右边距 10 像素。菜单按实际字宽布局，打开的标题与菜单底色一致。每次展开都按最终行高和可用高度更新滚动条。窗口测试会重开历史菜单检查文字与快捷键的可用宽度，同时在紧凑窗口验证长菜单仍可滚动。

- 鼠标移到相邻标题或按左右键直接换菜单。上下键循环并跳过禁用项，回车或空格执行选中命令。点击外部或按 Esc 取消，保留原来的草稿与文件选择。
- [紧凑窗口](screenshots/dark-menu-compact.png)中可以使用滚轮或按 End 查看最后一项。以高对比度启动时使用系统菜单。两种模式共用[命令列表与处理逻辑](../windows/desktop.inc)。滚动条、账号菜单和文件右键菜单仍沿用系统样式。
- [窗口用例](../tests/windows_menu.inc)在虚构仓库中分别用键盘和鼠标执行「转到提交摘要」，并核对悬停、禁用项、滚动、取消及失焦行为。[Actions 实图](https://github.com/ht8-team/my_github/actions/runs/52297226374)覆盖浅色和深色。另见[深色文件菜单](screenshots/dark-menu-file.png)和[浅色分支菜单](screenshots/light-menu-branch.png)。

## 克隆仓库

| [GitHub 仓库列表](screenshots/dark-clone-github.png) | [仓库 URL](screenshots/light-clone.png) |
| --- | --- |
| ![按所有者分组，区分私有、派生和归档仓库](screenshots/light-clone-github.png) | ![输入 GitHub 地址和完整本地路径](screenshots/dark-clone.png) |
| [筛选结果](screenshots/light-clone-filter.png) | [切换克隆账号](screenshots/dark-clone-switch.png) |
| ![接收对象的阶段进度](screenshots/light-clone-progress.png) | ![失败后按同一账号和路径重试](screenshots/dark-clone-failed.png) |

对照上游[克隆窗口](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/clone-repository/clone-repository.tsx)和[分组逻辑](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/clone-repository/group-repositories.ts)。[原生窗口](../windows/clone.inc)在 96 DPI 下宽 500 像素。GitHub 和 URL 各自保留路径。个人仓库排在前面，其他仓库按所有者分组。筛选框支持方向键选中结果，只检索已加载的分页。切换账号会丢弃旧账号的延迟响应。

- [尚未登录](screenshots/dark-clone-signin.png)时可从 URL 页匿名克隆，或在 GitHub 页登录。所选账号的连接方式同时用于加载列表和 Git 传输。只支持 GitHub.com HTTPS。原版的企业服务器与其他主机地址尚未接入。
- [路径校验](../core/new_repository.cpp)在后台运行。确认后重新检查目标，在同一父目录内临时检出，关闭 Git 句柄后移动到目标路径。即使在下载期间出现同名目录，也不会覆盖。
- 对照[上游进度布局](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/styles/ui/_cloning-repository-view.scss)，[主窗口](../windows/clone_progress_view.inc)在约 40% 高度展示克隆状态，标题使用[上游的 32 像素和 300 字重](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/styles/_variables.scss#L85-L93)。网络阶段显示传输量，收到 libgit2 的总数后按接收对象、索引对象、检出文件分别计算百分比。取消后恢复原页面和焦点。失败时可按 Enter 重新克隆，也可按 Esc 返回。查看[深色进度页](screenshots/dark-clone-progress.png)。
- [Windows 测试](../tests/windows_clone.inc)在 [Actions](https://github.com/ht8-team/my_github/actions/runs/52251061101) 中从欢迎页匿名克隆 `octocat/Hello-World`，检查打开的工作区、origin 和本地状态。截图采用虚构账号和可重复的进度数据。另以临时 Git 服务测试 HTTP 与 SOCKS5、目录冲突和实际传输计数。

## Windows 选项

| [账号](screenshots/dark-options-accounts.png) | [外观](screenshots/light-options-appearance.png) |
| --- | --- |
| ![账号、分组和当前连接方式](screenshots/light-options-accounts.png) | ![浅色、深色和系统主题预览](screenshots/dark-options-appearance.png) |
| [Git 身份和初始分支](screenshots/dark-options-git.png) | [按账号测试代理](screenshots/light-options-network.png) |
| ![仅对选中账号生效的提交身份](screenshots/light-options-git.png) | ![查看代理并测试连接](screenshots/dark-options-network.png) |

对照 [Desktop 选项](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/preferences/preferences.tsx)、[600 像素窗口](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/styles/ui/_dialog.scss#L530)和[外观页](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/preferences/appearance.tsx)。[Win32 窗口](../windows/preferences.inc)保留系统标题栏，左侧列表支持方向键。按 `Ctrl+,` 默认打开账号页。三张主题图按当前 DPI 绘制，系统主题以左右各半的明暗工作区表示。

- 参照[上游账号页](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/preferences/accounts.tsx)，[未登录](screenshots/light-options-empty.png)时右上角可添加账号。登录后可通过行末菜单编辑或切换，保留本机头像缩写和连接类型。切换账号会退出选项窗口。网络页选择测试账号只改变测试对象。「编辑代理」打开该账号的设置，代理库中的模板不会自动覆盖已有账号。测试只访问 GitHub API，不校验令牌或 SSH 仓库权限。
- [本机选项](../windows/preferences.hpp)与凭据分开加密存放。提交身份和初始分支按账号 ID 保存，未登录时使用独立档案。外观由同一 Windows 用户共享。保存时检查其他进程是否修改了选项，写入失败时保留原记录。
- 外观页在保存前预览主题。制表符重排沿用原始补丁和 Git 行号，保留逐行选择。Git 钩子设置尚未实现。
- 对照 [Desktop 格式选项](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/models/formatting-preferences.ts)和[相对时间](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/relative-time.tsx)，提供 16 种日期、8 种时间及 6 种数字格式。日期、时间按本机时区显示，新旧安装均默认使用 `yyyy-MM-dd HH:mm`、点号小数且不分组。过去一周内按分钟、小时或天数显示相对时间，满七天显示日期，超过当前时间一分钟则显示完整时间。勾选完整日期可始终显示两者，窄列表中可按 F1 查看。
- [格式化核心](../core/formatting.hpp)使用固定选项。[窗口适配](../windows/formatting.inc)将选项用于提交列表、摘要、分支、搁置和历史提示。数字分隔符用于文件和提交计数、增删行统计、图片大小与尺寸。差异行号、端口、提交 ID 与剪贴板正文保持原样。
- [窗口测试](../tests/windows_preferences.inc)在 [GitHub Actions](https://github.com/ht8-team/my_github/actions/runs/52244951285) 的两个主题下打开真实选项窗口，使用临时 DPAPI 目录、虚构账号和模拟网络响应。[连接结果](screenshots/dark-options-connected.png)中的耗时来自模拟响应。[存储测试](../tests/windows_vault.cpp)验证并发修改及损坏记录保护。

## 新建本地仓库

| 模板和首次提交 | 保留未提交文件 |
| --- | --- |
| ![创建仓库并核对首次提交身份](screenshots/light-new-repo.png) | ![创建后手动检查](screenshots/dark-new-repo-uncommitted.png) |

对照 [Desktop 新建仓库](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/add-repository/create-repository.tsx)和[文件菜单](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/main-process/menu/build-default-menu.ts)。[Win32 表单](../windows/new_repository.inc)从欢迎页、文件菜单、仓库选择器和 Ctrl+N 打开。编辑期间合并连续输入，后台检查目录，只使用最新结果。创建操作开始后，关闭按钮和重复确认都不会打断写入。

- [仓库核心](../core/new_repository.cpp)只接受尚不存在的子目录。保留中文名称和中间空格，拒绝路径分隔符和 Windows 保留名称。先在同级临时目录初始化指定分支（默认 main） 并写入用户选择的文件，释放 Git 句柄后再移动到目标路径。若此时出现同名目录，保留原目录及内容。
- 默认写入 `* text=auto`。内置精简的 C++、Visual Studio、Android、Java、Node、Python 和 Rust 忽略规则，以及 MIT 和 ISC 许可证。没有引入上游模板库。新建操作只处理本地文件，不会设置远程地址。
- 对照 Desktop 在首次提交前选择账号的流程，表单默认选中当前档案。切换档案会更新初始分支、身份、SSH 签名开关与公钥指纹，分别保留窗口内各档案的编辑。没有完整身份时，默认保留未提交文件。默认只应用于本次创建，不写入 Git 配置。勾选「创建后切换到此档案」后，用目标档案打开新仓库。
- 强制签名且公钥匹配时不能取消签名，仍可取消首次提交。无法在临时目录准确解析最终路径的 Git 条件配置时，在仓库创建后另行提交。双主题测试从一个账号发起，选另一个档案签名，使用 Git 和 OpenSSH 核对实际创建的分支、作者和签名。
- 在其他仓库内部创建时会提示嵌套关系，不会注册为子模块。不能在 `.git` 元数据目录中创建。选择已有目录时可改用 Ctrl+O，原来的初始化流程会保留已有文件，不自动生成模板。
- [核心测试](../tests/new_repository.cpp)检查中文路径、并发创建同一目录、已有文件保护、签名设置和未提交文件。[原生交互](../tests/windows_new_repository.inc)用虚构身份操作对话框，模拟预览后同名目录被占用并改名重试，再由 Git 独立核对首次提交、工作区、忽略规则和远程列表。

[Windows Actions 实图](https://github.com/ht8-team/my_github/actions/runs/52236142116) · [深色新建窗口](screenshots/dark-new-repo.png) · [同名目录](screenshots/dark-new-repo-existing.png) · [紧凑欢迎页](screenshots/dark-welcome-small.png)

## 切换仓库账号

对照 [Desktop 仓库设置的账号选择](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/repository-settings/repository-settings.tsx)。MyGitHub 允许同一路径分别加入多个账号的仓库列表。通过 [Win32 档案选择窗口](../windows/repository_account_picker.inc) 搜索账号和预览有效 Git 署名、代理类型及签名设置。可从账号菜单、仓库菜单、提交头像或 Ctrl+Shift+K 进入。

- 对照 [Desktop 仓库列表的账号菜单](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/repositories-list/repository-list-item-context-menu.ts)。[原生子菜单](../windows/repository_profile_menu.inc) 在当前仓库按钮和筛选后的仓库行提供账号预选，标出当前档案、代理类型和 SSH 只读状态。Ctrl+Shift+K 直接进入全部档案搜索。确认署名与目录后在目标档案登记，原档案保留记录。列表只显示该档案自己的别名。[列表账号回归](../tests/windows_listed_account.inc) 覆盖取消、目录标识或署名过期、共用、新建和返回已登记工作树。
- 参考 Desktop 的[工作树创建交互](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/worktrees/add-worktree-dialog.tsx)，在账号选择窗口增加「工作目录」。沿用当前目录、为目标账号创建新工作树或打开它已登记的关联目录。再次选择账号会重置目录选择。只有新建流程会写入新目录和 Git 工作树记录。
- [切换逻辑](../windows/repository_account.inc) 在后台重新读取工作区，比对 HEAD、分支、索引、GitHub 来源、Git 身份和签名策略。目标账号的加密列表保存成功后再切换，保留原账号的仓库条目。跨目录切换时，另行核对目标工作树目录、Git 管理路径、分支和提交。已有工作树还需在保存时复核目标档案中仍有该目录。
- 不恢复目标账号此前的在线页面，避免请求其他仓库。丢弃旧页面的后台结果、PR 徽标和历史改写撤销信息，按档案、目录和分支恢复内存中的提交草稿。切换后回到变更页，重新计算文件选择。
- [账号工作树测试](../tests/windows_account_worktree.inc) 覆盖真实窗口中的取消、创建、过期目标、往返切换和草稿恢复。Git 独立核验两个目录的文件、索引和分支。
- [窗口回归](../tests/windows_repository_account.inc) 使用临时 DPAPI 目录核对账号、别名和草稿，覆盖身份已变化、仓库列表被锁定、未选择在线账号以及两种创建后打开方式。发布窗口始终在确认前取消，测试不会创建远程仓库。

## 发布仓库

| 个人账号 | 组织与代理 |
| --- | --- |
| ![默认私有的发布窗口](screenshots/light-publish-repo.png) | ![使用独立 SOCKS5 代理发布到组织](screenshots/dark-publish-org.png) |

对照 [Desktop 发布表单](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/publish-repository/publish-repository.tsx)、[450 像素的窗口宽度](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/styles/ui/dialogs/_publish-repository.scss)和[工作区建议](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/changes/no-changes.tsx)。[Win32 窗口](../windows/publish.inc)依次展示账号、名称、描述、私有选项和组织。底部补充最终仓库名和分支，确认时显示所用代理及历史上传范围。保留中文、系统标题栏和独立图标。

- [工具栏](screenshots/light-publish-worktree.png)、仓库菜单和 Ctrl+P 复用同一个操作。空仓库需要先提交。已有 SSH 地址、非 GitHub 地址、独立推送地址或残留的 origin 跟踪引用都不会触发首次发布。
- [网络层](../core/network.cpp)按所选账号读取前 100 个可见组织。换账号会丢弃未完成的旧查询，恢复私有和个人所有。组织列表读取失败时仍可发布到个人账号。组织登录名和数字 ID 在创建前再次核对。
- [远程操作](../core/remote.cpp)要求建仓请求返回 201，再读取仓库核对数字 ID、所有者和可见性。重新打开本地仓库核对状态后才配置 GitHub HTTPS origin。首次推送必须新建目标分支，服务器已有同名分支时停止。成功后仅在没有现有分支上游设置时尝试建立跟踪关系。
- [回环测试](../tests/proxies.py)使用模拟 API、临时 Git HTTP 服务和两个虚构账号，覆盖 HTTP CONNECT、SOCKS5、仓库重名、身份变化、并发设置 origin、推送被拒和同名分支保护。[Windows 测试](../tests/windows_new_repository.inc)操作真实窗口，切换私有与公开、账号和组织后取消，并核对本地未新增远程。没有使用真实账号创建 GitHub 仓库。

## 仓库与分支下拉菜单

| 当前仓库 | 当前分支 |
| --- | --- |
| ![仓库面板跟随侧栏宽度](screenshots/light-foldout-repositories.png) | ![分支面板下方的合并入口](screenshots/dark-foldout-branches.png) |
| [深色仓库面板](screenshots/dark-foldout-repositories.png) | [浅色分支面板](screenshots/light-foldout-branches.png) |

对照 Desktop 的[工具栏布局](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/app.tsx)、[分支下拉面板](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/toolbar/branch-dropdown.tsx)、[展开后的遮罩](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/toolbar/dropdown.tsx)和[宽度限制](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/lib/stores/app-store.ts)。

- [Win32 面板](../windows/toolbar_foldout.inc)从工具栏按钮下方延伸至客户区底部，受显示器工作区限制。仓库面板与侧栏同宽，分支和拉取请求共用同一面板，宽度至少为 365 个逻辑像素。点击旁边的遮罩可关闭，点击另一个入口可直接切换。高对比度启动时省略遮罩。
- [工具栏](../windows/panes.inc)的分支和同步按钮默认各宽 230 个逻辑像素。拖动右边缘时优先保证同步按钮可见。双击可复位，键盘聚焦按钮后可用 Ctrl+8 和 Ctrl+9 调整。[加宽示例](screenshots/light-toolbar-wide.png)使用测试注册表项，不读取实际偏好设置。
- 搜索框的上下键分别跳到末项和首项，从列表两端可返回搜索框。分支面板底部保留合并操作。[筛选没有结果](screenshots/dark-foldout-create.png)时可按回车将输入名称带到创建窗口。只有确认后才会创建分支。
- [Windows 窗口测试](../tests/windows_foldout.inc)检查实际按钮、选择器和两侧透明窗口的位置与关闭行为。上方工作区图由[同一轮 Actions](https://github.com/ht8-team/my_github/actions/runs/52308555561)中虚构账号与临时仓库的原生窗口生成。测试通过 PrintWindow 分别获取主窗口和选择器，再按系统报告的位置和透明度合成遮罩，不截取桌面。多显示器跨屏和实体触摸操作尚待验证。

对照 [Desktop 分支分组](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/branches/group-branches.ts)和[仓库分组](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/repositories-list/group-repositories.ts)。[Win32 选择器](../windows/picker_list.inc)使用原生可变行高列表，组标题和首条记录共享一行，点击标题或空白处不执行操作。筛选结果与分组前的原始下标对应。

- [本地核心](../core/local.cpp)从 HEAD 日志的最近 2500 条记录中寻找至多 5 个仍存在的非默认分支，按提交 ID 去重读取至多 256 个分支尖端的作者时间。日志缺失时仍可选分支。没有 origin/HEAD 时，显示和更新使用本地存在的 init.defaultBranch，其次是 main 或 master。此回退不修改远程默认分支或推送目标。
- [本地仓库列表](../windows/repositories.hpp)按账号分别保存全部已添加仓库和最近 10 条记录。可直接读取 v0.23 的最近列表，旧版未保存的路径需要重新添加。超过 7 个仓库时，顶部另列最近的 3 个非当前仓库，各组按显示名称排序。清空最近记录会保留仓库和别名。
- [仓库默认列表](screenshots/dark-repositories-alias.png)使用 29 个逻辑像素的行高。斜体表示别名。对照 [Desktop 仓库状态提示](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/repositories-list/repository-list-item.tsx)，[后台读取器](../windows/repository_status.inc)按当前可见行逐个读取本机固定磁盘上的仓库。圆点表示有未提交的改动，箭头和数字表示相对本地跟踪引用的提交差距。悬停或按 F1 查看完整路径、分支和改动文件数。
- 先读选中行。最近使用和分组中的同一仓库共享结果。刷新、重新打开或切换档案时丢弃旧请求。按 F5 或右键刷新不改变筛选、选择和提交草稿。[窗口回归](../tests/windows_repository_status.inc)同时覆盖本地分支跟踪异名上游、重新筛选、未完成的旧读取、失效目录和实际文件变化。
- 输入名称、别名、路径或远程名称可[筛选仓库](screenshots/light-repositories-filter.png)。搜索时同一路径只出现一次。右键或 Shift+F10 打开[仓库菜单](../windows/repository_actions.inc)。别名只影响本机当前账号的显示，不修改目录或远程名称。
- [窗口用例](../tests/windows_picker.inc)核对分组与筛选后选中的原始条目、表头和行外鼠标操作，并在新建窗口取消后复查工作区。合并来源仍需异步预检和二次确认。

## 添加、移动和移除本地仓库

| [添加已有工作区](screenshots/light-repository-add.png) | [找不到原目录](screenshots/dark-repository-missing.png) |
| --- | --- |
| ![原生添加本地仓库窗口](screenshots/light-repository-add.png) | ![原生重新定位窗口](screenshots/dark-repository-missing.png) |

对照 Desktop 的[添加现有仓库](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/add-repository/add-existing-repository.tsx)、[找不到仓库](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/missing-repository.tsx)与[移除确认](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/remove-repository/confirm-remove-repository.tsx)。

- 按 Ctrl+O 打开[本地路径窗口](../windows/add_local.inc)。支持粘贴带引号的绝对路径，输入后在后台检查，只接收当前内容对应的结果。普通文件夹可在二次确认后初始化，写入前重新检查。子目录、裸仓库和所有权异常的路径不提供初始化。应用不会代为添加 Git 信任例外。
- 已记录的仓库失效时，可以重试原路径、选择新位置或移除。重新定位前请核对目标是否为原仓库。应用会检查目标是否为有效工作区以及是否已在列表中，无法证明两个目录的历史相同。成功读取并保存新记录后才切换工作区。
- 对照上游的 Clone Again 操作，仓库列表里的「不可用」项提供重新定位和重新克隆。复用[克隆路径检查](../windows/clone.inc)与[传输进度](../windows/clone_progress_view.inc)，只克隆当前账号记录的原始来源。用户确认路径后才联网。[恢复回归](../tests/windows_reclone.inc)覆盖筛选、已占用的路径、代理变化、重试和取消，并在主分支实际移走匿名克隆的公开仓库后重新下载，检查旧文件与新工作区。
- [移除](screenshots/dark-repository-remove.png)只清理当前账号的记录，取消为默认操作。这里没有上游的移入回收站选项，也不会删除远程仓库。重新添加同一路径后，本次会话中同一分支的普通提交草稿仍可用。
- [Windows 回归](../tests/windows_add_local.inc)覆盖旧检查结果、取消、移除当前仓库、路径失效与迁移。[列表回归](../tests/windows_library.inc)覆盖别名、提示、筛选、非当前仓库移除与清空最近记录。[加密存储回归](../tests/windows_vault.cpp)使用临时目录验证升级、账号隔离和损坏记录保护。

## 没有本地更改时的操作

| 本地仓库 | 已同步的 GitHub 分支 |
| --- | --- |
| ![没有本地更改](screenshots/light-clean.png) | ![预览拉取请求入口](screenshots/light-clean-pull.png) |

对照 [Desktop 工作区建议](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/changes/no-changes.tsx)。[工作区](../windows/desktop.inc)优先显示当前分支的搁置记录，其次按分叉、领先、落后和发布状态提供操作。已同步的非默认分支可进入本地 PR 预览。[发布仓库](screenshots/light-publish-repo.png)和推送仍有确认步骤。新建分支和历史记录可从菜单或通过 `Ctrl+Shift+N` 和 `Ctrl+2` 进入。

对照 [Desktop 建议操作下拉菜单](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/suggested-actions/dropdown-suggested-action.tsx)，[Win32 分段按钮](../windows/clean_pull.inc)在可用的拉取请求建议中提供本地预览和网页创建。默认预览，选择后更新本机偏好，主按钮才执行。没有可用比较地址时保留原有建议，派生仓库继续走上游比较。[窗口回归](../tests/windows_clean_pull.inc)核对方向键、取消、鼠标、保存冲突和过期分支，浏览器调用由测试替身记录。

参照[上游建议操作样式](https://github.com/desktop/desktop/tree/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/styles/ui/suggested-actions)，[原生绘制](../windows/clean_view.inc)使用上对齐的 600 像素内容区、轻字重标题和独立绘制的纸叠插图。推荐操作单独显示。下方的工具按编辑器、资源管理器和 GitHub 排列。[820 × 530 窗口](screenshots/dark-clean-small.png)缩减外边距与行高。

### 编辑器与终端

| [选项 → 集成](screenshots/dark-options-tools.png) | [仅本次选择编辑器](screenshots/light-open-with.png) |
| --- | --- |
| ![本机默认编辑器和终端](screenshots/light-options-tools.png) | ![打开方式和目标路径](screenshots/dark-open-with.png) |

- 对照[集成选项](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/preferences/integrations.tsx)和[单次打开](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/open-with-external-editor/open-with-external-editor.tsx)。[程序选择](../windows/external_tools.inc)支持自动检测和本机浏览。只在选项中保存默认值，所有账号共用。历史和搁置的右键菜单打开磁盘上的当前文件，不提取旧版本。
- [Windows 启动逻辑](../windows/integrations.hpp)向指定编辑器传一个路径参数。终端只使用系统目录下的 Windows PowerShell 或命令提示符，通过工作目录定位仓库。未提供自定义参数模板、自定义终端或 Copilot。外部工具自行管理账号与网络。
- [窗口测试](../tests/windows_tools.inc)在 [GitHub Actions](https://github.com/ht8-team/my_github/actions/runs/52261611567) 中用虚构的编辑器路径记录启动请求，检查快捷键、取消、[缺失程序](screenshots/light-open-with-missing.png)和文件删除。测试在临时工作区写入文件，确认返回原变更页后列表刷新，手动刷新后不再重复加载。[进程测试](../tests/windows_integrations.cpp)启动真实测试子进程，核对 Unicode、空格、特殊字符和盘符根目录。测试没有启动第三方编辑器。

## 创建 PR 前的本地预览

![选择远程目标分支并查看完整差异](screenshots/light-preview-pull.png)

[深色工作区](screenshots/dark-clean-pull.png) · [手动选择目标](screenshots/light-preview-pull-choose.png) · [左右分栏](screenshots/dark-preview-pull-split.png) · [窄窗口](screenshots/light-preview-pull-small.png) · [没有独有提交](screenshots/dark-preview-pull-empty.png)

对照 [Desktop 创建 PR 对话框](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/open-pull-request/open-pull-request-dialog.tsx)和[目标分支选择](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/open-pull-request/open-pull-request-header.tsx)。

- [本地比较](../core/pull_preview.cpp)只接受当前 GitHub HTTPS 仓库的 origin 跟踪分支。独有提交数来自提交图，文件列表和差异比较共同祖先与 HEAD。目标分支自己的改动不会被误列为本次删除。已分叉时在该请求的专用对象库上添加内存后端，避免合并预检留下临时对象。
- [Win32 对话框](../windows/pull_preview.inc)复用原生文件列表、补丁和图片绘制。预览窗口沿用主窗口初始分栏，独立切换布局，空白过滤记在单独的 PR 偏好中。连续选择时只继续处理最新请求。取消后由主窗口回收在途任务。文件切换和打开网页前都核对当前提交、目标提交及 origin。
- 本地预检不检查 GitHub 权限、分支保护、必需检查和已存在的 PR。仅支持同一仓库的分支。未配置 origin/HEAD 时可以手动选择目标。当前分支未发布或未同步时可先查看差异。打开浏览器需要当前分支与实际跟踪的 origin 分支一致，最终由 GitHub 处理创建或查看已有 PR。
- 参照 GitHub Desktop 的 [PR 文件操作与栏宽](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/open-pull-request/pull-request-files-changed.tsx#L115-L232)和[多选文件菜单](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/changes/filter-changes-list.tsx#L797-L862)，用 [Win32 消息和原生菜单](../windows/preview_file_actions.inc)实现右键、双击和独立调整栏宽。多选时可单独操作右击行。工作区文件和 GitHub 提交快照分别标明，已删除或未发布的快照禁用链接。[窗口测试](../tests/windows_preview_files.inc)对比 PR、待拉取和待推送的菜单状态、实际剪贴板、编辑器参数与拖动取消。
- [核心回归](../tests/pull_preview.cpp)覆盖分叉、冲突、过期引用、工作区隔离与磁盘对象数量。[窗口回归](../tests/windows_preview.inc)使用临时仓库，核对快捷键、快速切换文件、筛选目标分支、缩放窗口和取消操作。
- 两节截图均来自 [Windows Actions](https://github.com/ht8-team/my_github/actions/runs/52232307183)。测试从 `main` 切换比较目标到 `release/next` 和 `release/current`，独有提交数依次为 2、1、0。退出后用 Git 复核当前分支、HEAD 和工作区，没有创建线上 PR。

## 拉取请求与检出

| 按更新时间排列的 PR | 按标题筛选 |
| --- | --- |
| ![拉取请求列表](screenshots/light-pulls.png) | ![标题匹配高亮](screenshots/dark-pulls-filter.png) |

对照 [Desktop 分支标签](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/branches/branches-container.tsx)和[拉取请求行](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/branches/pull-request-list-item.tsx)。[Win32 列表](../windows/pull_list.inc)在首项上方显示贡献目标仓库。标题和副标题占 47 个逻辑像素，分支命中时另加 19 个逻辑像素显示来源和目标。长标题会优先显示首个命中位置。创建时间沿用日期偏好，草稿使用虚线图标。刷新或翻页时按编号恢复选择，更改关键词后选中最佳匹配。第二页起按编号去重，计数后的加号表示可能还有下一页。

参考 [Desktop 的列表分组与刷新](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/branches/pull-request-list.tsx)和[单条请求菜单](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/branches/pull-request-list-item-context-menu.tsx)。本地使用 Win32 列表和独立的[非激活预览窗口](../windows/pull_quick.inc)。按 F1 后预览跟随选中项，鼠标掠过其他行时保留键盘选择。搜索框内仍能通过 Shift+F10 操作当前请求。

[详情窗口](screenshots/dark-pull-detail.png)先显示 Markdown 和目标分支，需要明确确认才检出。[传输层](../core/remote.cpp)从所选贡献目标的 `refs/pull/<编号>/head` 下载，核对 Git 公布的提交、最新 API 状态、工作区和 origin。成功后更新本仓库的 `refs/mygithub/pulls/<编号>`，上游请求另存于 `refs/mygithub/pulls/parents/<来源 ID>-<上游 ID>/<编号>`，不写 FETCH_HEAD。缓存引用不随删除本地分支自动清理，同一 PR 再次成功抓取时会更新它。

[本地切换](../core/local.cpp)复查缓存与仓库，创建新分支或复用已指向同一提交的本地分支。不会增加 fork 远程。窗口操作使用[模拟响应](../tests/windows_pulls.inc)，HTTP 和 SOCKS5 的 [Git 检出测试](../tests/remote.cpp)使用临时仓库。

### 在新工作树中检出拉取请求

参照 [Desktop 拉取请求右键菜单](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/branches/pull-request-list-item-context-menu.tsx)和[工作树名称预填](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/toolbar/branch-dropdown.tsx#L417)。Win32 还支持在列表按 Ctrl+Shift+W，或在详情页勾选独立检出。沿用 pr-编号 和 upstream-pr-编号 的审查分支命名，用户可修改。新目录默认使用当前目录名和请求编号，上游另加 upstream。

[窗口测试](../tests/windows_pull_worktree.inc)通过模拟响应核对筛选、详情、快捷键、取消、切换和 Fork 贡献目标，实际读写 Git 临时仓库。[代理集成](../tests/proxies.py)核对两个账号各自的同号 PR，检查提交、索引内容和远程列表。

### 快速预览与提交检查

| 键盘预览 | 鼠标悬停在草稿上 |
| --- | --- |
| ![开放的 PR 和检查总结果](screenshots/light-pull-quick.png) | ![深色主题下的草稿与等待中状态](screenshots/dark-pull-quick-draft.png) |

对照 [Desktop 快速预览](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/pull-request-quick-view.tsx)和[检查图标](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/branches/ci-status.tsx)。

- [原生预览](../windows/pull_quick.inc)在悬停 250 毫秒后打开，允许鼠标在 500 毫秒内移到卡片。按 F1 查看选中行，Esc 先关卡片。窗口优先出现在列表右侧，靠近屏幕边缘时切到左侧或缩窄。两侧都放不下时可打开详情。
- [核心查询](../core/checks.cpp)使用 GraphQL 的 `statusCheckRollup`，包括 Check Run 与旧式提交状态。每批最多 30 个不同提交，按返回的完整 ID 复核。总结果取自 GitHub，遇到权限错误或 ID 错位时显示不可用。[检查明细](screenshots/dark-pull-checks.png)展示前 12 项。
- [结果缓存](../windows/pull_checks.inc)跟随本次选择器和详情窗口。快速翻页后打开详情会补查对应提交。未登录时只加载公开 PR。已登录时沿用当前账号和代理，不自动轮询远程变化，按 F5 刷新。

### 从分支查看 PR

对照 [Desktop 分支菜单](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/branches/branch-list-item-context-menu.tsx)、[当前分支工具栏](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/toolbar/branch-dropdown.tsx#L500)与 [PR 编号和 CI 状态](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/branches/pull-request-badge.tsx)。[Win32 实现](../windows/branch_pulls.inc)使用用户主动查询得到的开放请求，在工具栏和分支行显示关联。匿名或多个关联时，点击编号打开按分支筛选的原生列表，按 F1 查看请求预览。

[编号按钮](../windows/branch_badge.inc)是独立的 Win32 控件，名称包含 PR 编号或数量及已知检查状态。支持 Tab 聚焦、左右键切换、F1 提示和单个链接复制。长分支名称旁空间不足时编号上移，名称可使用完整的第二行。对照 [Desktop 的开放请求判断](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/changes/no-changes.tsx#L387-L395)，已知存在开放 PR 时，工作区不再推荐创建。发布、推送、拉取、处理分叉及查看搁置仍优先显示。用户可从分支菜单发起面向其他目标的请求。仅依据当前账号、目录、贡献目标和已加载的跟踪分支结果判断，刷新失败保留有效缓存。[窗口测试](../tests/windows_branch_badge.inc)覆盖单个、多个、来源不匹配、过期及空结果。

### 当前分支的检查浮窗

对照 [Desktop CI 浮窗](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/check-runs/ci-check-run-popover.tsx)，[Win32 浮窗](../windows/check_popover.inc)从工具栏的单个 PR 编号打开。按显示器可用空间定位，宽度最多 440 逻辑像素。圆环和数量展示已读取的结果，标题采用 GitHub 的整体状态。失败项优先显示。单击、空格、回车或左右键控制展开，Esc 或点到外面可关闭。

[窗口用例](../tests/windows_check_popover.inc)模拟 GitHub 响应，操作真实控件，检查刷新、保留选择、错误后重试和新提交替换。进行中的检查和刚提交的重跑会在浮窗内自动更新。

参照 [Desktop 重跑确认](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/check-runs/ci-check-run-rerun-dialog.tsx)和[步骤链接](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/lib/ci-checks/ci-checks.ts#L570)，[原生操作](../windows/check_commands.inc)支持右键、Ctrl+C 复制和 Ctrl+Enter 打开任务或步骤。选择已完成的 GitHub Actions 任务可打开[确认窗口](../windows/check_actions.inc)，默认焦点为取消。重跑范围限所选任务关联的一次工作流运行，不跨工作流批量提交。外部 CI 和无法核对的任务统一返回 PR 检查页。

[窗口回归](../tests/windows_branch_pulls.inc)覆盖异名跟踪、同名 Fork、多个目标分支、搜索恢复、检查状态、快捷键、链接复制和过期结果。Ctrl+R 已知一个关联时查看该请求，多个时打开筛选列表，未加载到关联时保留创建入口。Ctrl+Alt+B 打开远程分支网页。

### 没有开放的 PR 时

| 默认分支 | 已和 origin 同步的其他分支 |
| --- | --- |
| ![新建分支](screenshots/light-pulls-empty.png) | ![在浏览器比较](screenshots/dark-pulls-compare.png) |

对照 [Desktop 空列表](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/branches/no-pull-requests.tsx)。[筛选无结果](screenshots/light-pulls-missing.png)时可以清除条件。加载错误时可以重试。默认分支上的新建入口会打开对话框。通过 Ctrl+R 创建 PR 时需要本地已有 origin/HEAD，且实际跟踪的 origin 分支不是默认分支，双方既不领先也不落后。浏览器打开带有两个分支名的比较页，实际账号、远程状态及创建操作均由用户在 GitHub 核对。

以上 PR 窗口来自 [Windows Actions](https://github.com/ht8-team/my_github/actions/runs/52227383726)，使用虚构账号和请求。另有[真实 API 用例](../tests/core.cpp)使用 Actions 只读令牌查询本仓库当前构建提交，以及[代理用例](../tests/proxies.py)验证 HTTP 和 SOCKS5 下的批量响应。

## 变更页的提交区

| [单个文件的建议摘要](screenshots/light-commit-suggestion.png) | [窄窗口和共同作者](screenshots/dark-commit-small.png) |
| --- | --- |
| ![填写共同作者姓名与邮箱](screenshots/light-co-authors.png) | ![确认最终提交说明、文件与身份](screenshots/dark-co-authors-confirm.png) |

对照 [Desktop 的文件选择](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/changes/filter-changes-list.tsx)、[提交表单](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/changes/commit-message.tsx)与[说明框内的操作栏](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/styles/ui/changes/_commit-message.scss)。

- 对照 [Desktop 的作者头像](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/changes/commit-message-avatar.tsx)，点击摘要旁的头像可查看[当前 Git 身份](screenshots/light-commit-identity.png)和[配置来源](screenshots/dark-commit-identity.png)，或直接进入 Git 选项。修改最近提交时保留原作者，弹窗显示本次提交者。头像在本机绘制，不向外部服务发送邮箱。
- [工作区](../windows/desktop.inc)按完整勾选集合决定文件数和默认摘要。新增、删除和其他改动分别使用「创建」「删除」「更新」加文件名。建议通过原生提示文字显示，只有在新建提交、摘要留空且恰好选中一个文件时才采用。仅输入空格不能提交。
- [原生布局](../windows/layout.inc)将共同作者操作放进说明框底部。较矮的窗口缩短说明框，给文件列表留出空间。摘要超过 50 个 Unicode 码点时显示长度建议，未设置 50 字的硬限制。
- 对照 [Desktop 提交选项](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/changes/commit-message.tsx#L1457-L1555)，说明框右下角使用原生齿轮按钮和带勾选状态的菜单。可追加提交者的 `Signed-off-by`，也可仅为下一次提交允许零文件。确认窗口会重新显示最终署名，避免和共同作者、SSH 签名混淆。不执行 Git 钩子。
- 上游[保存提交后推送偏好](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/lib/stores/helpers/commit-push-storage.ts)，在[提交后复核分支](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/lib/stores/app-store.ts#L6132-L6165)。[原生提交窗口](../windows/commit_push.inc)合并展示待推送数量、账号、代理方式与远程目标，可临时取消推送。[提交后操作](../windows/commit_push_action.inc)按账号和工作树分开保存，复核新提交和跟踪关系。无 origin 时仍需单独发布仓库。
- [提交后推送回归](../tests/windows_commit_push.inc)在临时仓库读写真实本地提交和 DPAPI 记录，模拟最后的传输响应，核对取消、仅本地、推送拒绝和另一窗口关闭选项。[传输回归](../tests/remote.cpp)通过独立的测试 Git 服务核对同名冲突和新建分支。
- [共同作者](../windows/credit_picker.inc)支持手动输入和按用户名、姓名筛选，参考 [Desktop 的共同作者候选](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/autocompletion/user-autocompletion-provider.tsx)。以独立的原生窗口预览 ID 格式的隐私邮箱，不查询公开或私人邮箱。最终确认时可查看 Git 署名。对话框检查邮箱与添加过的署名是否重复，保留手写说明。主作者和共同作者不会相互替代。仓库用户列表外的共同作者可按完整用户名点「在线查找」。输入过程只在本地筛选，查找结果由用户确认添加。暂未实现 Copilot 和远程仓库规则提示。保留了写入前的确认步骤。
- [窗口用例](../tests/windows_commit.inc)在临时仓库中操作原生控件，覆盖取消、重复邮箱、账号与分支切换、修改提交、紧凑布局和最终写入。[测试流程](../.github/workflows/native.yml)通过 Git 读取实际提交作者、摘要、两条署名和中文文件名。所有测试身份均为虚构数据。

[共同作者和最终确认截图](https://github.com/ht8-team/my_github/actions/runs/52418305029)由 Actions 在测试仓库生成，Git 回读核对手填地址和 ID 格式的隐私邮箱。提交输入框还支持[议题](screenshots/light-completion-issues.png)、[用户](screenshots/dark-completion-mentions.png)、[表情](screenshots/dark-completion-emoji.png)和[上游引用](screenshots/light-completion-upstream.png)，见[补全测试截图来源](https://github.com/ht8-team/my_github/actions/runs/52415629969)。

[其他提交区截图来源](https://github.com/ht8-team/my_github/actions/runs/52267220187) · [深色摘要建议](screenshots/dark-commit-suggestion.png) · [超过 50 字的提示](screenshots/dark-commit-length.png) · [含筛选外文件的提交确认](screenshots/dark-filter-confirm.png)

## 历史摘要和列表焦点

对照 [Desktop 提交摘要](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/history/expandable-commit-summary.tsx)、[文件表头](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/styles/ui/_commit-details.scss)和[列表焦点](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/styles/ui/_list.scss)。对比[提交列表获得焦点](screenshots/light-history.png)与[文件列表获得焦点](screenshots/dark-history-file.png)。两张图中整次提交均新增 8 行，两个文件各新增 7 行和 1 行。图片取自 [Windows Actions](https://github.com/ht8-team/my_github/actions/runs/52215138548) 的临时仓库。

- [本地核心](../core/local.cpp)从第一父提交计算未过滤的 Git 统计。初始提交与空树比较。只在选择提交时请求一次，文件切换和空白过滤复用结果。文件超过 512 个、单个对象超过 2 MiB、新旧对象合计超过 32 MiB、遇到子模块或无法读取对象时，省略整次提交的增删行数。此限制不影响按文件预览。
- [原生窗口](../windows/desktop.inc)先更新所选提交、标题与复制目标，再等待异步预览。[列表提示](../windows/list_tips.inc)按筛选后的实际行号取值，展示上限为 2048 个 UTF-16 代码单元和省略号。悬停不移动选择。键盘使用 F1、Esc 显示或关闭提示。
- [窗口用例](../tests/windows_screens.inc)在明暗两种主题下检查列表背景像素、切换文件后的两组数字、快速切换时的剪贴板内容和原生提示窗口。核心用例另测纯空白提交和大文件回退。

## 历史中的 Git 标签

- 对照 Desktop 的[历史标签标记](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/history/commit-list-item.tsx#L251-L267)，列表将多标签绘制为叠层，窄侧栏优先保留末端标记。详情按钮仍显示数量，悬停或 F1 提示按顺序显示至多六个名称和类型，沿用提示总长度上限。
- 对照[已有标签建议](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/create-tag/create-tag-dialog.tsx)和[删除确认](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/delete-tag/delete-tag-dialog.tsx)，[原生窗口](../windows/tags.inc)将建议做成可点击的名称，复用后选中末尾数字。删除确认标题突出具体名称，在窗口显示前缩短轻量标签预览。切换标签后确认位置保持不变，删除使用红色，发布和复制使用主题强调色。
- 对照 Desktop 的[按名称选择标签](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/history/commit-list.tsx#L896-L934)，[原生菜单](../windows/tags.inc)在单个标签时显示名称，多标签时提供按名称查看、复制、发布和本地删除。直接选中名称后，确认窗口只显示该标签。保留详情区的完整列表。Desktop 依据未推送标签列表限制删除，本客户端允许单独移除本地引用，不从提交可达性推测远程是否有同名标签。
- [菜单回归](../tests/windows_tag_menu.inc)核对原生子菜单、中文与 &、剪贴板、过期的账号与标签对象、预览期间换行取消、删除打包引用。Actions 另用 Git 检查剩下的标签与提交。
- 首次载入历史时建立本地标签索引，继续分页时复用。只显示能解析到提交的直接引用。标签详情按需读取，切换选择后旧结果不能开启确认按钮。附注预览按 UTF-8 字符边界截取最多 16 KiB，发布仍使用原始对象。当前不验证签名。
- 创建时核对选定提交仍在当前分支历史中。附注使用仓库的 Git 身份，核对后发生变更会中止。要求标签签名的仓库不能通过应用创建未签名标签。删除时锁定本地引用，重新比较标签对象和最终提交，防止同名重建的附注被误删。
- 发布窗口默认取消。确认后核对账号 ID 和 origin，协商时只接受新建选中的同名远程标签。发布不会移动远程分支，常规抓取也不会同步标签。应用不提供覆盖或删除远程标签的操作。
- [本地测试](../tests/history.cpp)覆盖标签保护、身份变化和附注替换。[窗口测试](../tests/windows_screens.inc)在临时仓库创建、切换、复制和删除标签，发布窗口只检查内容并取消。[模拟远程](../tests/proxies.py)通过 HTTP 和 SOCKS5 两条路线核对轻量引用与附注对象，拒绝远程同名和受保护的引用。

## 数据和写入边界

- 在本机选择已有工作区的根目录，或确认在普通文件夹中初始化所选分支。仓库列表、别名和最近 10 条记录由 DPAPI 在本机按账号加密保存。文件菜单可以单独清空最近记录。提交说明草稿按账号、仓库、分支在进程内保存。Windows 同一系统用户可从不同在线账号访问同一工作区。Git 索引和文件由该工作区共享。
- 仓库操作在后台串行执行。预览期间连续选择多个文件会合并请求。文字补丁最多显示约 256 KiB，超过 2 MiB 的文件按二进制处理。图片采用独立的预览上限。大于一万项的变更列表会提示缩小范围。
- 写入前核对当前分支、HEAD 和索引校验值。暂存采用操作时磁盘上的文件内容。取消暂存只更新索引，不改工作区文件。检测到冲突、分离 HEAD 或未完成的操作时拒绝普通暂存与提交。
- 分支切换使用安全检出。可以携带未提交的更改，或将它们搁置在原分支。提交默认采用当前档案的专用身份或本机 Git 身份，确认窗口按仓库设置提示 SSH 签名要求。新建仓库的首次提交、普通提交与允许的修改提交支持本机专用 Ed25519 密钥。需要外部程序、指定密钥文件、动态密钥、OpenPGP 或 X.509 时，请使用相应的 Git 工具。

## 分支、搁置与合并

- 对照 Desktop 的[分支右键菜单](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/branches/branch-list-item-context-menu.tsx)、[工具栏](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/toolbar/branch-dropdown.tsx#L295)、[改名](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/rename-branch/rename-branch-dialog.tsx)和[删除窗口](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/delete-branch/delete-branch-dialog.tsx)。[原生窗口测试](../tests/windows_branch_actions.inc)覆盖 F2、Del、改名后复制上游链接、草稿重名、取消与未合入保护。未配置 origin 上游的本地分支不推测网页地址。
- 重命名会保留当前提交、工作区、现有上游配置和窗口内的提交草稿。同步沿用已有的 origin 跟踪分支。重命名和删除都会检查分支搁置记录。删除前复核所选提交必须是当前提交或其祖先，保护当前分支、main、master、已知的 origin 默认分支及其他工作区正在使用的分支。
- 搁置保存在仓库的 `refs/stash`。只展示有当前分支 MyGitHub 标记的记录。没有配置 Git 姓名和邮箱时，仅为搁置使用 `MyGitHub <local@mygithub.invalid>`，不修改 Git 配置。预览、恢复与丢弃按分支内位置定位，核对分支、HEAD、索引和有序的对象 ID。写入时锁定搁置引用，再根据最新日志定位，其他分支插入记录不会选错目标。恢复会预检两层内容和未跟踪路径。写入遇到磁盘或权限错误时，请先检查工作区再重试。
- 合并选择器在选中分支后显示新提交数及冲突文件数，筛选切换后忽略过期结果。预览不会自动抓取。确认时再次检查分支、来源提交、工作区和索引。选择完整文件会保留该侧原始内容，选择删除会从合并结果中移除对应路径。
- 普通文本三方编辑要求每侧不超过 256 KiB，合成预览不超过 512 KiB，编辑结果不超过 1 MiB。二进制、非 UTF-8、过大的文件和修改与删除冲突可选择一侧。子模块冲突或涉及不同路径的复杂重命名请交给其他 Git 工具处理。外部普通合并使用独立的[继续合并流程](#继续外部合并)。

## 远程操作与差异块

- libgit2 处理协议协商和 Git 对象。每次 Git Smart HTTP 请求单独创建 libcurl 连接，复用账号代理策略，显式验证 TLS，禁用跨地址重定向。仅允许 github.com 的标准仓库路径。令牌与代理密码不会进入仓库配置或命令行。传输数据写入临时文件，关闭时删除。
- 远程操作与本地读取分开。工具栏按上次抓取的实际跟踪分支计算领先和落后数。对照 [Desktop 推送目标](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/lib/git/push.ts#L111)，本地来源与远程目标可异名。未设置上游时使用同名目标。快进拉取只移动当前本地分支。推送前调用 GitHub 用户接口复核账号 ID，再由 libgit2 协商回调确认目标引用和提交 ID。服务器拒绝更新时不得报告成功。
- 拉取只用本次抓取实际公布的分支，锁定 HEAD 和当前分支后复核本地状态，再安全检出并快进。抓取不会自动清理远程已删除的跟踪引用。切换未在本地创建的 origin 分支会核对所选提交，再设置上游。
- 按块操作只更新索引。工作区暂存按最新完整差异和预览逐字核对，取消暂存用反向差异。仅接受同路径、同文件模式的普通文本修改。按行操作还支持普通文件的新增和删除。
- 参考 Desktop 的[分栏行映射](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/diff/side-by-side-diff.tsx#L1176-L1190)和[拖动确认](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/diff/side-by-side-diff.tsx#L1246-L1354)。按原始补丁顺序跨栏选择，单侧新增或删除仍能通过另一侧的空白占位延伸选择。Win32 在[变更标题](../windows/desktop.inc)中预览结果行数，[分栏窗口测试](../tests/windows_diff_groups.inc)检查正反拖选、取消和实际暂存。
- 对照[官方差异行与拖动选择](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/diff/side-by-side-diff.tsx)，[原生行号栏](../windows/line_input.inc)可跨块勾选增删行。[行选择核心](../core/lines.cpp)按原始行号处理补丁，旧行使用负数，新行使用正数。选择状态与原始补丁绑定，提交时只对勾选版本构造新树，撤回暂存则从 HEAD 重建未撤回的内容。[回归](../tests/lines.cpp)直接比较 Git 对象、索引与磁盘版本。

## 文件定位与双击编辑

对照 Desktop [历史文件](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/history/selected-commits.tsx#L113)、[搁置文件](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/stashing/stash-diff-viewer.tsx#L68)和[变更列表](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/changes/filter-changes-list.tsx#L1261)的双击操作。[Win32 文件操作](../windows/file_menu.inc)沿用外部编辑器设置，打开磁盘上当前版本。勾选框、Ctrl 或 Shift 多选、空白区域和冲突处理均不触发此操作。

MyGitHub 另在历史、搁置、PR 和同步预览中提供[快速定位](../windows/file_jump.inc)。列表按文件名和路径打分，同分保持原序。显示变更类型、搁置分组和匹配片段。按 Ctrl+L 进入，回车接受，Esc 取消。[原生窗口回归](../tests/windows_file_jump.inc)和 Actions 的独立 Git 回读覆盖大提交与取消。编辑器用测试启动参数核对，未启动第三方编辑器。

## 差异视图和查找

### 行尾和双向控制字符

参照 Desktop 的[末行提示](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/diff/side-by-side-diff-row.tsx#L456)和[内容警告](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/diff/diff-contents-warning.tsx)，[补丁解析](../core/patch_text.hpp)将无换行标记附在旧行、新行或共同上下文。统一视图和分栏共用[行尾标记与提示条](../windows/diff_notice.inc)，查找、复制、字内高亮和按行选择都跳过标记。上游提示含有双向控制字符。MyGitHub 在[差异正文](../windows/diff_directions.inc)直接标出控制字符，按提示条可逐处查看编号、方向和行号。若目标在折叠区，只展开距离更近的一端。普通中文、阿拉伯文和希伯来文本身不触发提示。

[上游](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/lib/git/diff.ts#L762-L777)从 Git 警告中读取换行转换方向。这里由[共享核心](../core/checkout_endings.cpp)模拟整文件暂存后再检出，比对磁盘、清理后和检出后的字节。工作区的[换行转换详情](../windows/checkout_notice.inc)保留各阶段 LF 和 CRLF 计数，还显示路径属性和 `core.autocrlf`、`core.eol`、`core.safecrlf`。即使 Git 配置不输出警告，模拟结果发生转换时也会提示。预测使用当前规则，切换分支后规则可能改变。已暂存、历史、搁置和远程比较不做这项预测。

当前补丁中的行尾标记只统计可以确定且不同的配对行。隐藏空白后被过滤掉的变化不参与统计。[窗口测试](../tests/windows_patch_text.inc)在同一文件中保留未暂存的 CRLF 修改、暂存无换行末行的替换，再由 Actions 用 Git 逐字节检查。

### 显示和查找

[Win32 子窗口](../windows/diff_panel.inc)对照 [Desktop 的 250 像素面板](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/styles/ui/_diff-options.scss)与[分页面设置](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/lib/stores/app-store.ts#L9467-L9510)。齿轮下方显示空白过滤和两种布局。仅在可编辑的工作区说明行操作限制。主窗口和 PR 预览都提供查找入口。搁置也有独立的过滤偏好。主窗口与外观选项共享布局，PR 内切换布局只在当前预览生效。[窗口测试](../tests/windows_diff_options.inc)覆盖焦点、查找、按键、选中行和跨进程选项冲突。

参照[差异选项](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/diff/diff-options.tsx)与[查找交互](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/diff/diff-search-input.tsx)，原生列表在[行映射](../windows/diff_rows.inc)中把连续删除和新增依次配对。缺失的一侧留空。[行内比较](../core/inline_diff.hpp)在共同前后缀之间寻找相同的连续片段，分别标记左右修改区间。多处改动可单独着色，原版的[首尾比较](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/diff/changed-range.ts)在计算超限时仍作为回退行为。切换显示方式只更新行映射，不重建 Git 补丁。

[PR 预览](../windows/pull_preview.inc)与主窗共用查找栏。输入框右侧可清空文字，箭头和回车前后移动，Esc 先关闭查找，保留预览。窗口之间的查询互相独立。为避免挡住首个匹配，查找栏在代码上方占一行，点击差异时继续保留。查找按显示顺序遍历增删和上下文行，圈定当前匹配，跳过差异块标题。切换文件重新定位，打开其他仓库时清空查找词。隐藏空白时，通过 libgit2 的 `GIT_DIFF_IGNORE_WHITESPACE` 重新生成预览，暂停行选择与块操作。已保留的部分提交仍按未过滤的原始补丁校验。预览上限和二进制限制保持不变。

对照 Desktop 的[查找结果样式](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/styles/ui/_side-by-side-diff.scss#L556-L566)，当前命中使用 Windows 系统选中色与文字色，其余命中以黄色提示。分栏中的共同上下文只有阅读侧显示当前命中。Win32 另提供[选区查找](../windows/diff_text.inc)，支持 Ctrl+F、右键、视图菜单和差异选项。Ctrl+F3 与 Ctrl+Shift+F3 直接从选区向前或向后跳转，焦点留在代码区。[原生窗口用例](../tests/windows_diff_text.inc)核对重复词、列位置、菜单、剪贴板和 PR 独立查询。

[主窗分栏](screenshots/light-split-search.png)与[窄窗口搁置查找](screenshots/dark-stash-search.png)来自 [Windows Actions](https://github.com/ht8-team/my_github/actions/runs/52427079410)。[PR 窗口用例](../tests/windows_preview.inc)切换布局、目标分支和查找结果，确认查找时回车不触发创建。

### 代码着色

| 浅色变更 | 深色分栏查找 |
| --- | --- |
| ![浅色统一差异中的函数调用、参数和注释](screenshots/light-changes.png) | ![查找命中和行内改动同时显示](screenshots/dark-split-search.png) |

参照 Desktop 的[新旧文件着色](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/diff/syntax-highlighting/index.ts)和[代码配色](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/styles/ui/_diff.scss#L667-L715)，[原生绘制](../windows/patch.inc)在变更、历史、搁置和本地拉取请求预览中复用同一套文字颜色。按整行测量字符位置，查找命中的词使用正文颜色，保留搜索底色、行内替换和暂存勾选。

[共享着色规则](../core/diff_syntax.hpp)读取已加载的补丁和可展开的上下文。只在实际行号不连续时重新开始。左右分栏分别跟踪旧版和新版，统一视图的公共行采用新版颜色。可识别 C++ 和 Rust 原始字符串、Go 反引号、JavaScript 模板文本、Python 三引号以及 Java 和 Kotlin 多行字符串。Rust 与 Kotlin 支持嵌套块注释。正则字面量和字符串插值内部的表达式仍可能识别不准。

单行超过 4096 个 UTF-16 单元或 128 个着色片段时回退为普通文本。补丁和可展开的上下文分别最多记录 32768 和 16384 个片段。展开、收起或切换布局复用原有着色结果。通过「差异选项 → 代码语法着色」切换时只重绘代码，保留文字选择、搜索位置和 Git 行键。

[Windows 实图和测试](https://github.com/ht8-team/my_github/actions/runs/52286558574)还覆盖[深色变更](screenshots/dark-changes.png)、[浅色分栏查找](screenshots/light-split-search.png)、[历史记录](screenshots/light-history.png)、[历史查找](screenshots/dark-history-search.png)和[拉取请求预览](screenshots/dark-preview-pull-split.png)。

## 欢迎页与登录

对照[欢迎页起始操作](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/welcome/start.tsx)与[布局](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/styles/ui/_welcome.scss)，左侧约占 60%，右侧使用 [GDI+ 矢量插画](../windows/welcome.inc)。保留独立名称、中文界面、Token、SSH 和本地仓库入口。编辑框使用系统输入与选择行为，焦点和边框按当前主题绘制。

| [选择登录权限](screenshots/dark-signin-ready.png) | 在浏览器中验证 |
| --- | --- |
| ![选择权限并获取设备码](screenshots/light-signin-ready.png) | ![演示设备码和有效时间](screenshots/dark-oauth-code.png) |

参照 [Desktop 的浏览器登录](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/sign-in/sign-in.tsx)，账号密码、通行密钥和二次验证均由 GitHub 网页处理。未配置自动回调服务的构建采用公开的 Device Flow。快速登录从请求到过期重试都隐藏应用设置。拿到设备码后显示倒计时和官网入口，过期后清除旧码。[Actions 实图](https://github.com/ht8-team/my_github/actions/runs/52328837412)使用合成响应，没有登录真实账号。

[简洁登录窗口](../windows/signin.inc)在发行版中直接显示权限和登录方式。没有预置或已保存配置时才显示[首次设置](screenshots/light-signin.png)。点「代理与其他方式…」可进入[完整表单](screenshots/light-account.png)，保留已选的权限和有效的 Client ID。[窗口测试](../tests/windows_signin.inc)在 [Actions](https://github.com/ht8-team/my_github/actions/runs/52250351375) 中模拟授权返回其他账号的情况，验证原档案保持不变。

Windows 可从首次设置直接进入 Token 登录。设备码窗口支持复制公开验证网址。配置自动回调时可以打开系统默认浏览器，或将当次授权链接粘贴到本机指定浏览器配置中。仅在主动点击时写入剪贴板，设置 Windows 剪贴板历史和云同步排除标记。其他本机程序仍可能访问当前剪贴板。浏览器由用户选择，客户端不枚举浏览器配置或读取 Cookie。

「授权其他应用」是 MyGitHub 的多账号扩展。在[授权窗口](../windows/authorize.inc)中，「授权链接」只接受 GitHub 授权网址并显示链接中的 Client ID，「设备码」只打开 GitHub 验证页。两者都需在浏览器里确认实际账号，不会切换工作区或把已保存的令牌交给发起方。切换入口会保留本次窗口内填写的链接，关闭窗口后不持久化。

登录窗口可先选择账号专用的连接方式。匿名探测只接收网络参数，测试成功不会保存账号。账号验证成功后，[凭据库](../windows/vault.hpp)以 DPAPI 加密保存档案，另存上次选择的账号 ID。启动时根据 ID 匹配，已选档案缺失或选择记录损坏时停留在欢迎页。首次升级且有多个账号时，请手动选择一次。

[紧凑欢迎页](screenshots/dark-welcome-small.png) · [登录与代理](screenshots/dark-account-proxy.png) · [切换账号](screenshots/light-account-switch.png) · [提交输入框](screenshots/dark-commit-focus.png)

## 工作区栏宽

对照[上游分隔线](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/resizable/resizable.tsx)和[视图菜单](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/main-process/menu/build-default-menu.ts)，[Win32 实现](../windows/panes.inc)允许拖动和双击重置，Ctrl+8 和 Ctrl+9 每次调整 5 个逻辑像素。侧栏、历史和搁置文件栏默认均为 250。考虑中文差异工具栏与查找框，最小文件栏宽度为 145，侧栏最小宽度为 220。

三项宽度按 Windows 用户保存在 HKCU\Software\MyGitHub\Layout。不同 GitHub 账号共用布局。窗口尺寸和 DPI 改变时重新计算可用空间，保留用户首选值。[原生测试](../tests/windows_panes.inc)使用单独的临时注册表项验证读写、取消拖动、键盘调整、窄窗口恢复与异常值回退。

[搁置文件栏](screenshots/dark-stash-widths.png) · [窄窗口查找](screenshots/light-stash-search.png)

## 变更列表多选与路径

| 选中两行，勾选三个文件 | 包含部分勾选的文件 |
| --- | --- |
| ![浅色多选界面](screenshots/light-changes-multiple.png) | ![深色多选界面](screenshots/dark-changes-multiple-lines.png) |
| [深层目录和中文文件名](screenshots/light-changes-paths.png) | [窄栏筛选结果](screenshots/dark-changes-paths-compact.png) |

对照 Desktop 的[行选择与空格键](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/changes/sidebar.tsx)、[多选预览](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/changes/multiple-selection.tsx)和[文件行](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/changes/changed-file.tsx)，多选时用 GDI+ 绘制文件插图和选中数量。单文件差异、暂存和按块操作会暂时隐藏，后台返回的旧预览无法覆盖多选页。

- [鼠标和键盘](../windows/change_input.inc)保留原生列表的焦点行，在当前可见列表中记录额外高亮。筛选结果重排、仓库刷新或切换到历史时清除多选。勾选文件和部分行的记录单独管理。
- [多选菜单](../windows/file_menu.inc)只操作选中项。右击范围外的文件时先恢复单行。复制路径按显示顺序去重，保留 Windows 分隔符。可为选中项添加忽略规则或丢弃整份文件的变更。
- 对照[路径省略](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/lib/path-text.tsx)，[原生绘制](../windows/path_label.inc)用当前字体测宽，优先保留文件名和目录开头。文件名过长时保留两端。省略不改变提示、复制内容或 Git 操作使用的路径。
- [Windows 用例](../tests/windows_paths.inc)检查中文和表情字符、不同宽度、右键选择与切换历史。[筛选用例](../tests/windows_filter.inc)验证剪贴板、键鼠选择、暂存和工作区并存、隐藏文件和部分行。[截图测试](../tests/windows_screens.inc)取样检查多选行与中间未选行的背景色。

[本节截图来源](https://github.com/ht8-team/my_github/actions/runs/52273218125) · [加宽侧栏后保留差异标题和选中行数](screenshots/light-changes-paths-wide.png)

## 变更列表筛选

参照 Desktop 的[筛选按钮和应用标记](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/changes/changes-list-filter-options.tsx#L231-L263)、[路径清空](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/changes/filter-changes-list.tsx#L1418-L1448)与[无结果页面](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/changes/filter-changes-list.tsx#L1555-L1586)，路径框的 × 保留选项，弹出面板可清除所有条件。Win32 用数字表示已启用的组数，鼠标悬停或按 F1 可查看条件。没有结果时用[自绘文件和放大镜](../windows/clean_view.inc)提示，额外提供可恢复匹配的单项调整与预计条数。

对照[变更列表](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/changes/filter-changes-list.tsx)、[条件逻辑](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/changes/filter-changes-logic.ts)和[路径匹配](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/lib/fuzzy-find.ts)，[原生筛选](../windows/change_filter.inc)用列表行号映射回完整变更集，保留同一路径的不同版本。匹配优先考虑完整文件名、连续文字和间隔较小的有序字符。评分与上游可能不同。路径被省略时，保留可见字符对应的命中底色。

勾选状态、文件类型和暂存状态可组合，各组选项数量根据路径与其余组的条件计算。顶部复选框只操作当前可见的可选行。[提交确认](../windows/desktop.inc)列出全部选择并标记隐藏项，允许回到变更页复核。已部分暂存文件的工作区行仅供暂存，直接提交仍以勾选的暂存版本为准。

[原生控件回归](../tests/windows_filter.inc)覆盖查询、排序、菜单条件、勾选、部分行和提交复核。快速切换筛选条件后打开菜单，程序会先加载最后选中的文件。没有匹配项时清空旧预览。[Actions](../.github/workflows/native.yml)使用 Git 独立检查临时仓库的提交、索引和工作区。

[路径筛选](screenshots/light-filter-path.png) · [模糊匹配](screenshots/dark-filter-fuzzy.png) · [紧凑窗口](screenshots/dark-filter-compact.png) · [无匹配文件](screenshots/light-filter-empty.png) · [提交确认](screenshots/dark-filter-confirm.png) · [复核已勾选的文件](screenshots/light-filter-included.png)

## 文件右键菜单

对照[上游文件操作](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/changes/filter-changes-list.tsx)，[原生菜单](../windows/file_menu.inc)支持定位工作区文件、复制完整或相对路径。指针右键按实际行定位，键盘菜单以当前行定位。路径使用 Windows 分隔符。已删除、缺失或经过重解析点的文件禁用定位。调用系统 Shell 选择文件，不执行文件。[测试](../tests/windows_file_menu.inc)核对菜单状态和 Unicode 剪贴板内容，未在无人值守环境中启动资源管理器。

### 丢弃变更与本机恢复

| [单个文件](screenshots/light-discard-single.png) | [包含筛选外文件](screenshots/dark-discard-all.png) |
| --- | --- |
| ![丢弃选中路径的变更](screenshots/light-discard-selected.png) | ![恢复上次丢弃的变更](screenshots/dark-discard-restore.png) |

对照 Desktop 的[文件与空白区菜单](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/changes/filter-changes-list.tsx#L556-L616)、[确认窗口](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/discard-changes/discard-changes-dialog.tsx)和[回收站与索引处理](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/lib/stores/git-store.ts#L1691-L1795)。上游优先使用系统回收站。MyGitHub 保留每次确认，使用本机加密记录分别找回工作区和暂存区的内容。

- 对照[上游差异行和块菜单](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/diff/side-by-side-diff.tsx#L1440-L1606)，[原生差异菜单](../windows/diff_menu.inc)按点击的一侧选择增删行，可单独操作整个原始 Git 块或勾选的多行。已展开的只读行不作为目标。每次都显示确认窗口，保留已暂存的版本。[窗口用例](../tests/windows_context.inc)在统一和分栏视图核对菜单、取消、执行和恢复。
- [原生窗口](../windows/discard_menu.inc)在后台读取预览。单选和多选按照高亮路径处理，全部丢弃重新检查整个变更集合。确认时显示路径、执行动作、是否含暂存变更以及是否在筛选范围外。同一路径的两个版本只列一次。
- [工作区核心](../core/discard.cpp)锁定 HEAD、当前分支和索引，在写入前核对预览。恢复记录使用 DPAPI，按账号、仓库、工作区、分支和 HEAD 区分。备份通过解密回读后才开始修改文件。工作区写入完成后才发布索引。中途失败会尝试回滚，遇到无法回滚的路径时保留记录并提示检查。
- 恢复只还原普通文件的内容和 Git 暂存版本。不会还原原文件时间戳或自定义访问权限。每批原内容和检出内容分别限制为 64 MiB。暂不支持子模块、符号链接、硬链接、稀疏索引条目或跨提交恢复。
- [核心用例](../tests/windows_discard.cpp)覆盖空仓库、二进制数据、暂存后继续编辑、取消、文件占用、过期预览、同名冲突与连续恢复。[窗口测试](../tests/windows_discard.inc)核对 Delete、右键命令、筛选范围和提交草稿。[Actions](https://github.com/ht8-team/my_github/actions/runs/52284062365) 使用 Git 读取暂存区、工作区、提交数和搁置列表。

[深色单文件](screenshots/dark-discard-single.png) · [深色多选](screenshots/dark-discard-selected.png) · [浅色全部丢弃](screenshots/light-discard-all.png) · [浅色恢复](screenshots/light-discard-restore.png)

### 选择忽略范围

| 多选文件 | 所有目录中的同扩展名文件 |
| --- | --- |
| ![核对两个文件的忽略规则](screenshots/light-ignore-files.png) | ![核对扩展名规则](screenshots/dark-ignore-extension.png) |

参照[上游文件菜单](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/changes/filter-changes-list.tsx#L692-L812)，[Win32 菜单](../windows/ignore_menu.inc)在单选时从近到远列出各级父目录。多选按行序合并重复路径，跳过 `.gitignore`。最多列出五种扩展名。历史和搁置预览不提供写入入口。MyGitHub 增加了[写入前预览](screenshots/light-ignore-folder.png)，便于核对整个目录或跨目录的匹配范围。

- [规则生成与写入](../core/ignore.cpp)对具体文件和目录使用根路径，转义方括号等通配符。扩展名规则适用于仓库各层级。已有的反向规则和更深层的 `.gitignore` 仍按 Git 优先级生效。
- 确认后重新检查分支、索引和选中路径。仅向仓库根目录的普通 UTF-8 文件追加，保留既有字节和换行风格。文件超过 8 MiB、带有多个硬链接、是重解析点或已跟踪但从工作区删除时停止写入。
- 已暂存的 `.gitignore` 仍可按原选择提交暂存版本。仅工作区有改动时，追加后会取消该文件的提交勾选，请核对规则后再加入本次提交。

[原生窗口测试](../tests/windows_ignore.inc)在两种主题下选择父目录、多选文件和扩展名，验证取消、重复添加、暂存内容及提交草稿。短规则按实际行数收紧，超过八行可滚动。[文件测试](../tests/windows_ignore.cpp)覆盖空仓库、新建文件、硬链接、占用和旧选择。[Actions](https://github.com/ht8-team/my_github/actions/runs/52278192313)用 Git 独立检查匹配结果和索引，并逐字节核对 CRLF、反向规则和无换行结尾的处理。

[深色多选预览](screenshots/dark-ignore-files.png) · [深色目录预览](screenshots/dark-ignore-folder.png) · [浅色扩展名预览](screenshots/light-ignore-extension.png)

## 大文件提交提醒

对照 [Desktop 的提交前检查](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/changes/oversized-files-warning.tsx)，[原生窗口](../windows/large_files.inc)列出勾选的大文件、体积、版本和筛选外标记。超过 100 MiB 时提醒推送限制，默认返回，可继续本地提交或一次取消勾选。超过 50 MiB 的普通文件也会收到提醒。暂存版本读取对象库大小，不受磁盘版本影响。

[核心](../core/large_files.cpp)检查 Git 属性并保护 LFS 原件。与上游调用 Git LFS 的路径不同，当前仅使用已有的 libgit2 与 OpenSSL，支持标准指针和本机缓存预览。

[Windows 原件暂存](../core/lfs_stage.cpp)提供显式的本地指针转换，核对后以标准 v1 指针暂存，保留工作区原件。[原生窗口](../windows/large_files.inc)支持查看缓存状态并复制 SHA-256。变更列表识别已检出的相同内容。未注册全局过滤器，自动检出使用本机缓存，按需下载需单独确认。Actions 使用 Git LFS 的严格检查独立核对指针及缓存内容。

### 切换分支时更新 LFS 文件

对照 [Desktop 的分支与历史检出](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/lib/git/checkout.ts)，Windows 使用 [libgit2 检出基准和本机缓存](../core/lfs_switch.inc) 切换不同版本的原件。默认开启，可在「选项 → Git」关闭。状态栏分别显示已恢复、待检出和按设置保留的数量。切换本身成功后，缓存问题不会误报为切换失败。

[核心测试](../tests/large_files.cpp)验证原件来回切换、同尺寸编辑、用户删除、损坏缓存、缺失缓存重建、分离 HEAD、快进合并和新工作树。[窗口测试](../tests/windows_large_files.inc)使用 Git LFS 工具创建的真实仓库，检查两套主题、草稿和状态栏。Actions 另用 Git 核对指针、工作区、临时文件与对象库。

### 按需下载缺少的原件

Desktop 使用 Git LFS 过滤器处理传输。MyGitHub 在[检出窗口](../windows/lfs_checkout.inc)单独标出需要下载的文件，按所选账号和代理调用[原生下载实现](../core/lfs_download.inc)，在缓存校验完成后重新核对用户选择。全选本机指针不会触发下载。切换分支仍只读取本机缓存。

### 推送分支与标签前上传原件

[Desktop 的推送入口](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/lib/git/push.ts)处理 pre-push 钩子和 LFS 进度。Windows 版在 libgit2 的推送协商中[检查待发送历史](../core/lfs_upload.inc)，向 GitHub 查询缺失对象，交由[原生窗口](../windows/lfs_upload.inc)确认路径、来源提交和用量。保留已有的同名标签、首次发布和非快进保护，不调用外部 Git 或钩子。普通分支、标签和发布新仓库共用同一流程。

[Actions 端到端测试](../tests/lfs_upload.py)使用临时 Git HTTP 服务和双代理 HTTPS 服务，核对历史指针、重复引用、已有对象、取消、缓存损坏、推送地址变化和服务端校验失败，检查 Git 引用只在全部对象就绪后写入。

### 从缓存检出原件

Desktop 通过 [Git LFS 集成](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/lib/git/lfs.ts)安装过滤器和钩子。MyGitHub 采用[原生检出窗口](../windows/lfs_checkout.inc)和[本地缓存读取](../core/lfs_checkout.inc)，对照 [git lfs checkout 的语义](https://github.com/git-lfs/git-lfs/blob/main/docs/man/git-lfs-checkout.adoc)只替换匹配的指针或恢复用户单独勾选的缺失文件。选取依据是当前索引，因此已暂存的新指针也可检出。现有修改不会被替换，不安装全局过滤器。

[窗口测试](../tests/windows_large_files.inc)在浅色与深色下检查菜单、选择范围、取消、确认和草稿。Actions 使用 Git 读取真实暂存对象，核对缓存缺失的指针没有变化、已选文件还原和临时文件清理。

## 图片差异

对照[上游四种图片视图](https://github.com/desktop/desktop/tree/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/ui/diff/image-diffs)，[核心](../core/image_diff.cpp)只为选中的文件取图。工作区比较索引与磁盘，暂存版本比较 HEAD 与索引，历史比较第一父提交与目标提交。搁置按暂存、工作区、未跟踪三个来源取值。单侧最多读取 16 MiB，工作区跳过符号链接，Git LFS 本地原图需通过大小和 SHA-256 校验，未命中缓存时保留指针文本。

[后台解码](../windows/image_decode.inc)通过 Windows Imaging Component 读取第一帧，尺寸上限为每边 8192 像素和总计 1200 万像素。图片与 Git 结果由同一后台任务返回。快速切换时丢弃过期结果。[原生绘制](../windows/image_draw.inc)使用 GDI+ 等比缩小并缓存，滑动、叠加和差值按屏幕上的像素计算。滑动和叠加默认从 50% 开始。当前不播放动画，DDS、WebP 和 AVIF 依赖系统解码器。

[核心测试](../tests/images.cpp)逐字节核对 Git 版本。[原生控件测试](../tests/windows_images.inc)使用两张带透明区域的 PNG 以及内存编码样本，覆盖图片与文本连续切换、拖动、方向键、紧凑窗口和损坏图片。截图测试从实际窗口取样验证分隔线两侧、混合色和差值，工作流再用 Git 核对提交和搁置内容。

[并排](screenshots/light-picture-two.png) · [滑动](screenshots/dark-picture-swipe.png) · [叠加](screenshots/light-picture-blend.png) · [差值](screenshots/dark-picture-difference.png) · [紧凑历史](screenshots/light-picture-compact.png)

## 验证与剩余范围

截图使用临时仓库与虚构账号，来自 [欢迎页、账号、筛选与工作区](https://github.com/ht8-team/my_github/actions/runs/52212852248)、[图片差异](https://github.com/ht8-team/my_github/actions/runs/52204924830)、[标签与发布确认](https://github.com/ht8-team/my_github/actions/runs/52201781420)、[行内高亮与历史查找](https://github.com/ht8-team/my_github/actions/runs/52197434773)、[按行选择和分栏查找](https://github.com/ht8-team/my_github/actions/runs/52196820150)、[工作区](https://github.com/ht8-team/my_github/actions/runs/52150934229)、[搁置与冲突](https://github.com/ht8-team/my_github/actions/runs/52186418509)、[历史操作](https://github.com/ht8-team/my_github/actions/runs/52191592165)及[分支管理](https://github.com/ht8-team/my_github/actions/runs/52186945186)的 Windows Actions 任务。

[搁置回归](../tests/stash.cpp)覆盖跨分支记录、暂存状态、分支前进后的恢复和忽略文件碰撞。[合并回归](../tests/merge.cpp)覆盖快进、三方文本、二进制、删除、签名要求和压缩合并。Windows 使用真实 Rich Edit 和模态对话框处理临时仓库的分叉，先取消，再提交中文内容，通过 Git 独立核对两个父提交和干净的工作区。

[临时仓库测试](../tests/local.cpp)覆盖首次提交、删改、部分暂存、过期快照、历史与分支切换。[截图测试](../tests/windows_screens.inc)在 Actions 创建真实窗口，用临时 Git 仓库和虚构账号检查两种外观。运行期间不会打开用户的账号库。

[远程回归](../tests/remote.cpp)通过 [两种代理](../tests/proxies.py) 与隔离的 Git HTTP 服务往返，使用虚构身份验证读写、拒绝分叉、脏工作区保护、跟踪分支检出和服务器拒绝。Windows 在主分支构建中以匿名方式克隆公开仓库，未使用真实账号推送。

后续可扩展签名操作范围、钩子与 LFS 断点续传。Windows 本地工作区尚未接入 Android。
