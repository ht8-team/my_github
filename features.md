# Features

## 项目目标

在 Windows、Android 和 Linux 上使用同一套 C++ 业务逻辑管理多个 GitHub 账号，保留各平台的原生交互。

## 状态说明

implemented 表示已有可运行实现，in progress 表示部分场景待补齐，planned 表示已列入后续范围。

## 当前能力

### v0.176 Windows 从所选分支新建与起点筛选 · implemented

- windows/branch_actions.inc 和 windows/picker.inc 支持右键从此分支新建，在分支列表按 Ctrl+Shift+N 预选原行。windows/branch_start_search.inc 按分支名或提交 ID 前缀筛选，保留原始索引，支持 F1 详情与键盘选择。
- 抓取 Fork 上游后保留手选起点。列表回车回到名称框，按住回车或 Esc 不重复确认或关闭。tests/windows_repository_settings.inc 在本地分支匹配度更高时模拟抓取完成，核对上游选择和草稿。
- windows/new_worktree.inc 传递本地或远程来源，修复同名分支创建工作树时预览选错提交的问题。起点列表和工作树预览均复用已读取的分支，分支确认前核对账号和仓库，写入时由核心核对引用。
- tests/windows_branch_start.inc 和 tests/windows_worktree_source.inc 操作两套同名且提交不同的引用。Actions 核对创建出的分支、原引用、取消后的目录与草稿，并检查两种主题截图。

### v0.175 Windows 仓库置顶与分支选择 · implemented

- windows/picker_list.inc 按档案显示置顶仓库，支持图钉、右键、Ctrl+D 和 Ctrl+Shift+上下键。筛选按路径去重，保留输入选区和原工作区。windows/repositories.hpp 在目录变更或工作树恢复时保留顺序。
- 分支搜索标明同名的本地和远程来源，粘贴分支名时忽略两端空白。core/local.cpp 也能从仅剩离开记录的 HEAD 日志识别最近分支。修改最近提交的说明后，切换仓库、检出或新建分支前会提示先处理编辑。
- tests/windows_repository_pins.inc、windows_picker.inc 和 windows_commit.inc 覆盖双主题交互与草稿保护。tests/windows_vault.cpp 和 tests/local.cpp 核对档案隔离、旧版读取、路径恢复和引用日志。

### v0.174 Windows 跨搁置记录查找与丢弃确认 · implemented

- windows/stash_catalog.inc 在变更和搁置页提供 Ctrl+Alt+H。按新旧路径和 ID 前缀搜索已加载的记录，直接打开匹配的文件层。丢弃前展示全部文件，默认取消，支持复制相对路径。
- core/stash.cpp 每页读取 20 条，复用预览的三层文件清单。按分支内位置和有序对象 ID 复核选中项。windows/desktop.inc 仅在预览成功后更新位置与文件列表，避免读取失败时操作指向其他记录。
- tests/stash.cpp 覆盖重复 ID、跨页、重命名、其他分支插入与过期请求。tests/windows_stash_catalog.inc 核对焦点、搜索、双向切换、草稿保留、复制、取消和确认。Actions 用 Git 独立核对外部记录、索引与工作区。

### v0.173 Windows 切换受阻、搁置重试与恢复预检 · implemented

- core/checkout_conflicts.cpp 通过 libgit2 安全检出回调收集受阻路径。窗口仅显示可能被覆盖的文件，并单独说明搁置范围。选中一行可复制完整路径。回退到原分支后用 Ctrl+H 查看搁置。
- windows/checkout_conflicts.inc 默认聚焦取消。主动确认后在原工作树再次预检，核对账号、目标提交和全部本地更改。若文件在弹窗期间变化、原分支已有搁置或忽略路径阻挡检出，停止重试。不会改写默认切换偏好。
- core/stash.cpp 汇总暂存、工作区和未跟踪文件的恢复障碍。预检窗口可复制路径，关闭时保留所选差异。tests/stash.cpp 覆盖多层冲突去重、中文路径与忽略文件保护，原生窗口回归还会移走同名文件并再次恢复。
- tests/branch_start.cpp 和 tests/stash.cpp 覆盖按起点创建分支、检出历史提交、分离 HEAD、已有记录和过期请求。tests/windows_prompts.inc 在两种主题下核对路径复制、取消、未跟踪文件变化、重新确认和切回恢复。Actions 检查引用日志、暂存与工作区版本。

### v0.172 Windows 外部拣选冲突处理 · implemented

- core/pick_state_win.hpp 核对当前分支、来源提交和 Git 保存的说明，批量操作同时核对起点、当前 HEAD 与待处理队列。core/merge_continue.cpp 复用单文件解决与索引锁，拒绝已过期的编辑和普通合并的完成、中止请求。
- windows/desktop.inc 将编辑结果绑定到预览时的账号、目录、工作树、索引和操作。windows/merge_overview.inc 显示来源标题、冲突及暂存文件，批量时可核对剩余提交。冲突清零后可复制继续命令或打开仓库终端。继续、跳过和中止均由发起工具处理。
- tests/windows_external_pick.inc 在明暗主题下处理单条与批量拣选，覆盖取消、编辑、选择整侧、空拣选、记录变化与只读队列。Actions 复核 Git 状态文件和工作区，再由 Git 继续并检查作者、说明与后续提交。

### v0.171 Windows 合并、更新和变基提示 · implemented

- 工具栏下方显示已核对的合并方向、默认分支更新、已是最新、变基和撤销结果。分支名独立加粗和省略，悬停或按 F1 可查看完整名称和提交号。
- windows/conflict_notice.inc 根据完整索引显示冲突数和目标分支，复用合并及外部变基详情。关闭详情或筛选文件后仍可查看冲突。tests/windows_merge_abort.inc 和 windows_external_rebase.inc 覆盖筛选、键盘、冲突清零和不可处理状态。
- core/merge.cpp 和 core/rebase.cpp 返回实际来源。windows/history_notice_view.inc 按工作树、档案、分支和提交核对结果。无变化时保留之前的撤销记录。变基横幅与菜单共用确认和恢复检查。
- tests/windows_paths.inc 以实际字形核对横幅和工具栏中的长分支名末尾。windows_default_update.inc、windows_merge_continue.inc、windows_rebase.inc、windows_drop.inc 和 windows_screens.inc 覆盖取消、草稿、外部合并、重复操作、同路径替换工作树、快进及重放。Actions 用 Git 复核两次撤销前后的引用日志和文件。

### v0.170 Windows 分支切换进度 · implemented

- 工具栏在切换期间显示目标分支或提交、操作阶段和文件检出进度。悬停查看完整名称。切换期间隐藏旧 PR 标记，刷新后按实际工作区恢复。
- windows/branch_progress_view.inc 读取 core/local.hpp 的单次操作进度。跨分支拣选与撤销只在真正切换时显示进度。写入 HEAD 失败时先核对原引用和仓库状态，再尝试恢复文件。
- tests/windows_checkout_progress.inc 覆盖取消、携带更改、目标失效、分离 HEAD 和恢复搁置。tests/branch_start.cpp、tests/history.cpp、tests/large_files.cpp 和 tests/pick_series.cpp 核对实际步骤与失败路径。

### v0.169 Windows 历史操作结果与拣选撤销 · implemented

- 拣选、压缩和重排后显示可撤销横幅。提示关闭后仍可通过分支菜单撤销上次拣选，确认窗口说明目标、数量及本地分支去留。
- windows/history_notice_view.inc 绑定当前档案及工作区。core/pick_undo.inc 按分支日志、提交范围和工作树状态核对单次操作，支持在原分支撤销、从目标切回和恢复当前分支。
- tests/history.cpp、tests/pick_series.cpp 与 Windows 窗口回归覆盖批量撤销、过期记录、恢复已有分支、删除新建分支及保护草稿。远程状态依据本地跟踪引用判断。

### v0.168 Windows 拖到新分支拣选 · implemented

- 拖动历史提交经过「当前分支」，可直接放到「新建分支…」。支持跳选多条、按 Shift 预选切换，单分支仓库可选择最早所选提交的父提交。
- windows/drop_branches.inc 将新建行与分支滚动区域分开，windows/history_move.inc 复用 windows/pick_destination.inc 与 core/merge.cpp 的预览及确认。保持 PR 目标和原有分支的拖放流程。
- tests/windows_drop.inc 覆盖滚动、切换标签、非法名称、两次取消与真实创建。Actions 再用 Git 检查起点、作者、文件和原工作区。

### v0.167 Windows 多账号提交身份 · implemented

- 从 Git 选项或账号菜单进入，按账号、分组、姓名或邮箱搜索。保留各档案的姓名和邮箱草稿，支持还原单项、定位筛选外的错误和查看当前仓库的 Git 署名示例。
- windows/commit_profiles.inc 按档案 ID 更新外层选项草稿，windows/commit_message.inc 根据编辑对象提供隐私邮箱。只在保存选项时写入本机 DPAPI 设置。
- tests/windows_preferences.inc 和 tests/windows_commit_address.inc 覆盖错号提示、两层取消、加密重读、已有签名和分支设置、真实工作区示例。

### v0.166 Windows 账号仓库管理 · implemented

- 在选项的账号菜单和账号管理窗口为指定账号批量登记或移除本地仓库。默认仅加载目标列表，可显式选择另一档案作为来源。支持保留筛选外的勾选和核对所有更改。
- windows/account_repositories.inc 管理界面和后台检查，core/local.cpp 核对固定磁盘上的工作区身份与 GitHub 来源，windows/membership.hpp 在目标档案锁内复核列表。只保存路径和来源，不修改源档案、工作区和登录状态。
- tests/windows_account_repositories.inc 与 tests/windows_vault.cpp 覆盖真实工作区、跨档案选取、取消、不可用目录、并发修改和加密保存。当前打开和待发布标签的仓库禁止批量移除。

### v0.165 Windows 单个与批量拖入仓库 · implemented

- 从资源管理器拖入子目录可定位工作区根目录。多项拖入先按当前档案预览，确认后默认打开首个有效仓库，可用鼠标或方向键更改打开项。普通目录只有单独操作才提供初始化。
- core/local.cpp 只读解析路径和来源，windows/repository_drop.inc 按工作区身份去重、复查，windows/repositories.hpp 将批量登记与最近使用分开。无法确认本机目录身份时跳过。
- tests/local.cpp、tests/windows_repository_drop.inc 和 tests/windows_vault.cpp 覆盖嵌套路径、中文目录、混合拖放、取消、复核变化、账号隔离和原子保存。

### v0.164 Windows 工作区切页和摘要导航 · implemented

- windows/section_navigation.inc 和 windows/desktop.inc 为视图菜单及 Ctrl+1、Ctrl+2、Ctrl+G 定位列表或摘要。跨页读取前后核对来源，返回变更页时区分同一路径的暂存版与工作区版。
- tests/windows_section_navigation.inc、tests/windows_paths.inc 和 tests/windows_screens.inc 覆盖草稿选区、菜单分发、读取期间改焦点、搁置往返、筛选后路径匹配与分支变化。

### v0.163 Windows 文件和提交的编辑菜单 · implemented

- windows/edit_selection.inc 和 windows/menu_pane.inc 根据焦点提供复制路径、复制提交 ID 和全选已加载提交。执行前复核选择。文件列表及差异标题支持 Ctrl+Alt+C 复制完整路径，编辑菜单也可查找所选代码。
- tests/windows_paths.inc、tests/windows_history_range.inc、tests/windows_move_preview.inc 和 tests/windows_preview_files.inc 覆盖多选去重、原路径、旧菜单失效和预览窗口剪贴板。

### v0.162 Windows 提交文字撤销与重做 · implemented

- core/edit_history.hpp 和 windows/draft_edits.inc 按输入框记录文字与选区，支持连续输入分组、重做和草稿切换时清空。windows/desktop.inc 按当前焦点分发编辑命令，防止剪切和粘贴影响上一次编辑的草稿。
- tests/completion.cpp、tests/windows_draft_edits.inc、tests/windows_completion.inc 和 tests/windows_spelling.inc 覆盖容量上限、键盘、菜单、剪贴板、补全和拼写替换。

### v0.161 Windows 账号提交词典 · implemented

- windows/commit_spelling.inc 可从拼写建议直接收录单词，windows/commit_dictionary.inc 负责筛选、添加、移除和取消。windows/preferences.hpp 随本机账号选项加密保存词条。
- core/commit_spelling.hpp 在调用系统词典前跳过收录词。tests/completion.cpp、tests/windows_spelling.inc 和 tests/windows_vault.cpp 覆盖原文位置、跨账号隔离、存储和窗口操作。

### v0.160 Windows 共同作者在线查找 · implemented

- windows/credit_picker.inc 支持按完整用户名查找仓库候选之外的共同作者。用户主动查询后核对隐私邮箱，再选择是否添加。core/completion.cpp 限制查询字段并核对当前账号和返回用户。
- tests/completion.cpp、tests/proxies.py、tests/remote.cpp 和 tests/windows_commit.inc 覆盖请求参数、账号隔离、旧响应、重试、添加与取消。普通 @ 补全继续使用仓库目录。

### v0.159.1 Windows 差异与补全表情显示 · implemented

- windows/emoji.inc 使用 DirectWrite、Direct2D 和 WIC 绘制系统彩色字形。windows/diff_directions.inc 和 core/patch_text.hpp 在视觉位置与源码偏移间转换，修复组合表情显示拥挤和后续字符定位问题。
- tests/patch_text.cpp、tests/windows_screens.inc 和 tests/windows_diff_text.inc 覆盖混合方向标记、字形像素、查找局部字符、鼠标选区和剪贴板原文。

### v0.159 Windows 差异代码选择 · implemented

- windows/diff_text.inc 支持左右越界拖选、按词和整栏扩选，经过短行时保留原列。windows/diff_stops.inc 让双击、拖选与方向键共用常见组合字符的边界。
- tests/windows_diff_text.inc 在实际 Git 补丁和独立预览中检查选区、复制、滚动、取消和原始行选择。组合字符支持范围见 docs/platforms.md。

### v0.158 Windows 提交历史中的用户与网址 · implemented

- core/history_references.cpp 按原文顺序识别用户、议题和明文 HTTPS 链接。windows/commit_links.inc 使用系统菜单复制网址，保留 Ctrl+C 复制原文，并在打开明文网址前核对目标。
- tests/history.cpp 和 tests/windows_commit_links.inc 覆盖原文位置、非法地址、剪贴板、默认取消、确认和切换提交后放弃旧操作。

### v0.157.1 Windows 搜索结果的长文本 · implemented

- windows/match_label.inc 统一搜索文字的测量和绘制，修复拉取请求长标题带表情符号时末尾关键词被再次省略的问题。windows/path_label.inc 在紧凑侧栏中保留原本隐藏的命中目录。
- windows/picker_list.inc 和 picker_search.inc 在工作树名称下显示匹配的分支、路径或提交号。长分支名和仓库别名按搜索词定位。
- tests/windows_paths.inc、windows_picker.inc、windows_worktrees.inc 与 windows_worktree_details.inc 覆盖不同宽度、实际高亮像素、完整名称、选中行和辅助功能文字。

### v0.157 Windows 拉取请求浏览 · implemented

- windows/pull_list.inc 显示实际目标仓库，分别匹配标题、作者、编号和两侧分支。长文本显示第一个命中位置。core/views.cpp 增加创建时间解析，供列表按日期偏好展示。
- windows/picker.inc 和 pull_quick.inc 让键盘预览跟随选中项，命令执行前重新核对菜单目标，避免异步刷新后操作到其他请求。
- tests/core.cpp、tests/windows_pulls.inc 和 tests/windows_branch_pulls.inc 覆盖时间解析、筛选、分组、预览、上游仓库与过期目标。

### v0.156 Windows 仓库与分支筛选 · implemented

- windows/picker_search.inc 提供清空按钮、自绘的仓库无结果插图和快捷键提示。目录或远程名称优先匹配时，在别名下方显示匹配位置。
- windows/picker.inc 区分关闭详情、清空关键词和关闭面板，保留来源分支范围和其他标签的输入。仓库搜索框为空时按回车不会打开仓库。
- tests/windows_library.inc、windows_picker.inc、windows_worktrees.inc 和 windows_branch_pulls.inc 覆盖原生焦点、按钮边界、长路径、列表命中和分支范围。

### v0.155 Windows 复制 GitHub 行链接 · implemented

- core/local.cpp 记录实际比较的提交与原路径，core/views.cpp 生成固定到提交和行号的文件链接。
- windows/diff_links.inc 和 diff_menu.inc 支持从历史、已同步的 PR 预览及待拉取预览复制单行或连续多行。分栏区分前后版本，复制前复核当前文件。
- tests/preview_files.cpp、windows_reader.cpp、windows_file_menu.inc 和 windows_diff_text.inc 覆盖重命名、反向选择、混合版本、旧菜单目标与原生剪贴板。

### v0.154 Windows 变更筛选和无匹配提示 · implemented

- windows/change_filter.inc 和 desktop.inc 分开处理清空路径和重置所有条件。无匹配时计算只取消一项条件能显示的条数，保留其他条件、勾选和提交草稿。
- windows/theme.inc 和 clean_view.inc 绘制紧凑的筛选按钮、组数徽标和无结果插图。windows/button_tips.inc 统一筛选与历史按钮的悬停、F1、Esc 和回车行为。
- tests/windows_filter.inc 检查空结果间切换、计数、焦点、大字号按钮宽度、筛选外勾选，以及同一路径的暂存与工作区版本。

### v0.153 Windows 从选区查找差异 · implemented

- windows/diff_text.inc、diff_menu.inc 和 diff_rows.inc 将选中的单行代码带入查找栏，保留出现位置。Ctrl+F3 与 Ctrl+Shift+F3 直接跳到下一处和上一处。
- windows/patch.inc 以系统选中色标出当前结果。主窗口、拉取请求和同步预览共用操作，各自保存查询。
- tests/windows_diff_text.inc、windows_context.inc 和 windows_patch_text.inc 覆盖反向拖选、同一行重复和重叠、折叠区恢复、双向控制字符、剪贴板及行勾选隔离。

### v0.152 Windows 提交摘要栏 · implemented

- windows/history_meta.inc 按实际字体和日期格式排列作者、提交 ID、增删行数和标签，栏宽不足时将统计与标签换到第二行。windows/history_input.inc 支持按钮提示、F1、Enter 和复制完整 ID。
- windows/attribution.inc 在展开说明中追加可复制的整次提交统计及本地标签。短标题首次加载前预设原生控件宽度，长标签保留数量标记。
- tests/windows_history_subject.inc 和 tests/windows_screens.inc 覆盖首屏高度、两种日期格式、宽窄布局、剪贴板、悬停、键盘与标签切换。

### v0.151 Windows 历史标题 · implemented

- windows/commit_links.inc 与 windows/layout.inc 让收起状态的标题支持换行、选字、复制和打开 GitHub 引用。标题和正文各自响应 F8、Shift+F8、Enter 和编辑菜单。
- windows/formatting.inc 统一历史列表、右侧摘要和提交查找的作者日期及空说明显示。F1 和展开视图可核对两个日期。
- tests/windows_history_subject.inc 和 tests/windows_commit_links.inc 使用 Git 提交和原生窗口覆盖空消息、窄窗、双向控制符、复制和切换提交时的引用清理。

### v0.150 Windows 待发布标签 · implemented

- windows/pending_tags.inc、windows/repositories.hpp 和 core/remote.cpp 支持按账号、工作树和 origin 持久记录本应用创建的标签，历史列表显示待发布标记。仓库菜单提供跨提交的标签选择和单独发布。抓取可按远端直接对象 ID 消除提醒。
- tests/windows_pending_tags.inc、tests/windows_vault.cpp 和 tests/remote.cpp 覆盖历史箭头、单标签发布确认、取消、抓取、同名不同对象、账号隔离及加密记录重读。

### v0.149 Windows 历史提交定位 · implemented

- windows/commit_jump.inc 在历史和分支比较中按摘要、署名、标签或 SHA 前缀查找，支持 Ctrl+J、手动加载下一页、复制完整 SHA 和跳转到差异。
- tests/windows_commit_jump.inc 在 205 条提交的仓库中覆盖多选取消、过期比较目标、菜单和键盘入口、第二页标签、双击、系统剪贴板及差异文件核对。

### v0.148 Windows 工作树详情与提交查找 · implemented

- windows/worktree_details.inc 在原生列表中显示路径、分支、提交、锁定、缺失与本地改动，支持 F1 跟随选择、SHA 前缀筛选和分支名、提交号复制。windows/repository_status.inc 复用单个读取任务，core/local.cpp 在扫描前后核对工作树身份。
- tests/windows_worktree_details.inc、tests/windows_worktrees.inc 和 tests/worktrees.cpp 覆盖键鼠导航、按需读取、已暂存与未暂存改动、分离 HEAD、缺失记录、失效命令和系统剪贴板。

### v0.147 Windows 仓库账号子菜单 · implemented

- windows/repository_profile_menu.inc、windows/repository_actions.inc 与 windows/picker.inc 让当前仓库和筛选后的仓库行直接预选账号，保留完整搜索、署名与工作目录确认。windows/repository_account_picker.inc 按档案数量调整列表高度，搜索时保持按钮位置。
- tests/windows_repository_profiles.inc、tests/windows_repository_account.inc 和 tests/windows_listed_account.inc 覆盖原生菜单、账号与目录变化、取消、本地档案、共用与独立工作树。tests/proxy_pool.cpp 补充查询端口 62345 与同端口双协议裸地址的解析回归。

### v0.146 Windows 标签建议与紧凑确认 · implemented

- core/tags.cpp 在本地索引中匹配名称片段。windows/tags.inc 在创建窗口提供最多三个可编辑的参考名称，复用后选中末尾数字，继续阻止同名创建。标签详情按类型和字体预留高度，标题突出操作与名称，删除按钮使用警示色。
- windows/local_draw.inc、windows/list_tips.inc 在历史列表保留多标签叠层，悬停或按 F1 查看名称和类型。tests/history.cpp、tests/windows_tag_menu.inc、tests/windows_screens.inc 覆盖筛选、复用、窄侧栏、确认位置和深浅色窗口。

### v0.145 Windows 按名称操作历史标签 · implemented

- windows/tags.inc 与 windows/desktop.inc 在提交菜单显示单标签名称，多标签可直接选择目标进行查看、复制、发布或本地删除。保留复制全部和详情区下拉框，长名称或大量标签使用原有完整选择窗口。
- tests/windows_tag_menu.inc 与 tests/windows_screens.inc 检查原生菜单、剪贴板、取消、预览期间切换行、账号与对象失效、打包引用删除和双主题确认窗口。发布仍需确认，未新增远程标签删除或自动查询。

### v0.144 Windows 找回缺失仓库 · implemented

- 仓库列表为不可用的行提供「重新定位仓库…」。windows/add_local.inc 和 windows/clone.inc 提供「重新克隆…」，显示原 GitHub 来源、当前档案和代理。预览支持改用新位置和重名建议。
- windows/repositories.hpp 在写入时核对来源和路径，保留别名、Fork 贡献目标，清除绑定旧目录身份的设置。tests/windows_reclone.inc 和 tests/windows_vault.cpp 覆盖真实匿名 HTTPS 克隆、取消、重试、目标冲突和档案隔离。

### v0.143 Windows 从仓库列表选择账号 · implemented

- windows/picker.inc 将右键菜单和 Ctrl+Shift+K 绑定到筛选后的仓库。windows/repository_account_picker.inc 异步读取目标目录的分支和 Git 署名，可共用所选目录、新建独立工作树或返回目标账号已登记的工作树。筛选账号时保留仍可见的选择。
- core/local.cpp 和 windows/repository_account.inc 复核目录与身份。tests/windows_listed_account.inc 覆盖取消、过期预览、档案、别名和草稿隔离。已知不可用的仓库保留刷新、复制和移除，禁用依赖本地目录的菜单。

### v0.142 Windows 差异文件标题栏 · implemented

- windows/diff_header.inc 在变更、历史、搁置、PR 与同步预览中绘制文件状态、原路径和现路径、行数与复制图标。鼠标悬停或 F1 可看完整路径，点击或按回车复制，右键进入文件菜单。
- windows/file_menu.inc 和 windows/preview_file_actions.inc 在操作前重新解析当前行并检查文件和预览版本。tests/windows_diff_header.inc 配合真实仓库、剪贴板和窗口截图核对长路径、改名与快速切换。工作区多选时沿用列表菜单。

### v0.141 Windows 账号分组和下拉选择 · implemented

- windows/directory.inc 按原始分组名筛选，按数字顺序排列组名，为组内账号数保留独立列。未分组、大小写不同的组和与系统选项同名的组可单独选择。搜索保留仍在结果中的选中账号，代理分配预览沿用筛选范围。
- windows/choices.inc 统一原生下拉框与弹出列表，按当前显示器空间展开长名称。tests/windows_choices.inc 覆盖键盘、展开列表像素、分组范围和代理协议。真实系统高对比度切换仍待人工核对。

### v0.140 Windows 滚动条随主题显示 · implemented

- windows/scrollbars.inc 用系统返回的滑块位置绘制横向和纵向滚动条。主窗口、菜单、原生列表及多行文本控件共用主题色，保留系统的命中范围和滚动操作。高对比度模式沿用系统绘制。
- tests/windows_scrollbars.inc 核对工作树候选、仓库菜单、忽略规则和分栏差异的真实窗口像素，以及滚动前后的焦点、行选择和滑块位置。

### v0.139 Windows 新建工作树时补全分支 · implemented

- windows/worktree_completion.inc 在分支输入框下显示本地和已抓取的 origin 分支。沿用工具栏的模糊排序，标出匹配字符、来源和短提交号。可浏览超过 50 个分支，悬停或按 F1 查看长名称，同名引用按所选行确定起点。
- tests/windows_listed_worktrees.inc 配合 Native CI 的真实 Git 引用，检查键鼠填入、滚动、撤销、输入法组词、同名本地与远程分支，以及填入后预览和确认分离。PR 检出继续使用已核对的请求提交。

### v0.138 Windows 从仓库列表管理工作树 · implemented

- windows/picker.inc 按筛选行处理查看和新建命令。查看时打开目标仓库并展开工作树，创建窗口先显示来源路径、所选分支和提交，成功检出才切换。支持 Ctrl+Alt+W 和 Ctrl+Shift+W。
- core/local.cpp 独立读取来源工作树的版本、本地分支和 origin 引用，确认前重新核对。windows/desktop.inc 从来源仓库继承当前档案的 Fork 目标。tests/windows_listed_worktrees.inc 和 Native CI 检查同名分支、嵌套目录、目录失效、跨档案拦截、取消、远程跟踪关系、草稿和暂存内容。

### v0.137 Windows 仓库列表与工具栏右键菜单 · implemented

- windows/repository_actions.inc 和 windows/picker.inc 让仓库按钮与列表共用原生菜单。可以直接修改另一仓库的设置，保留当前工作区、草稿和最近顺序。账号切换和工作树命令仅放在当前仓库按钮上。
- windows/repository_settings.inc 按档案和路径读取目标，core/local.cpp 核对目录身份。关联工作树与当前仓库共用的 Git 配置只读。tests/windows_listed_settings.inc 和 Native CI 用实际 Git 仓库覆盖取消、档案变化、保存、远程地址变化、目录失效和共享配置。

### v0.136 Windows 拉取请求编号与工作区建议 · implemented

- windows/branch_badge.inc 使用可聚焦的 Win32 按钮展示当前分支关联，支持方向键、F1、复制单个链接及打开检查。长分支名独占第二行，悬停或按 F1 查看完整跟踪信息。windows/branch_pulls.inc 与 windows/clean_pull.inc 联动隐藏重复创建建议，刷新失败保留有效关联。
- tests/windows_branch_badge.inc、tests/windows_branch_pulls.inc 和 tests/windows_check_popover.inc 使用跟踪分支、原生剪贴板和模拟 GitHub 响应覆盖鼠标、键盘、多条关联、失效与重试。

### v0.135 Windows 干净工作区 · implemented

- windows/clean_pull.inc 提供本地预览和网页创建拉取请求的分段按钮，按本机用户记住选择。windows/layout.inc 按字体宽度排列工具按钮和编辑器选项，窄屏保留快捷键。
- tests/windows_clean_pull.inc 覆盖键鼠操作、取消、焦点、保存冲突和分支变化。tests/local_proxy_api.py 补充本机代理地址大小写、空格及地址不匹配的回环 HTTP 用例。

### v0.134 Windows 一键分配本机代理 · implemented

- core/local_proxy_api.cpp 读取本机只读 API，core/proxy_pool.cpp 独立执行节点保留、按出口分散、端口降级和重复分配。windows/proxy_assignment.inc 提供单账号填入、筛选后的批量预览和确认。预览按实测字体为五位端口预留空间，混合监听尊重账号的 SOCKS5 选择。新请求使用保存后的配置。
- tests/proxy_pool.cpp、tests/local_proxy_api.py 和 tests/windows_proxy_assignment.inc 覆盖混合端口、IPv6、真实回环 HTTP、手动配置、无监听、过期档案和 DPAPI 持久化。暂未依赖服务端 /select，也不在应用启动时查询服务。

### v0.134 Windows 最近提交栏 · implemented

- windows/recent_commit.inc 按字号、缩放和侧栏宽度安排标题与操作按钮。悬停或 F1 可查看摘要，Ctrl+C 复制完整提交 ID，Enter 直达历史记录。抓取期间暂停撤销。
- tests/windows_zoom.inc、windows_recent_commit.inc 和 windows_fetch_progress.inc 覆盖窄宽两种布局、剪贴板、定位、过期目标、草稿保留及抓取期间的命令检查。

### v0.133 Windows 主窗口字号适配 · implemented

- 在「选项 → 辅助功能」预览和保存紧凑、标准、较大三档字号。windows/theme.inc 选择本机中文字体并测量实际行高，windows/layout.inc 调整输入框边距。文字大小独立于整体缩放和侧栏宽度。
- tests/windows_zoom.inc、windows_preferences.inc 和 windows_vault.cpp 覆盖小窗口、查找、草稿和勾选保留、缩放、取消与旧设置兼容。独立对话框沿用系统 DPI。

### v0.133 Windows 逐处审阅与键盘导航 · implemented

- core/patch_text.hpp 的 EditIndex 按补丁顺序查找当前、上一处及下一处连续修改。windows/diff_review.inc 在主窗口和独立预览中显示序号、新旧行号和范围边框。F7 循环查看，Tab 依序访问可操作组和折叠行。切换补丁关闭审阅栏。
- tests/patch_text.cpp 核对区间边界及首尾循环。Windows 窗口测试覆盖不等长替换、单侧变化、查找与分栏切换、历史、PR 与同步确认隔离。当前仅导航单个预览，不跨文件。

### v0.132 Windows 差异跨栏拖选 · implemented

- windows/line_input.inc 按 Git 补丁顺序处理跨栏、跨块拖选和 Shift 扩选。core/patch_text.hpp 预计算勾选数量的变化，拖动时同步预览行号、组标记和文件行数。拖动时暂停暂存并显示「松开确认选择」，支持边缘滚动、Esc 取消和失去鼠标捕获后撤销预览。
- tests/patch_text.cpp 对照逐行计算检查正反向选择。tests/windows_diff_groups.inc 和 windows_context.inc 驱动分栏窗口，覆盖不等长替换、空白占位、取消、扩选和长文件滚动。Actions 用 Git 独立检查跨栏选择后暂存的文件。

### v0.131 Windows 折叠区查找与视图恢复 · implemented

- windows/diff_rows.inc 单独统计已加载的折叠区匹配，点击提示可展开全文并定位首处隐藏结果。windows/diff_context.inc 在当前补丁中记住逐段展开范围、滚动位置、光标所在栏和查询未变时的当前结果。
- tests/windows_context.inc、windows_move_preview.inc 和 windows_preview.inc 覆盖混合匹配、分栏切换、重复展开、切换补丁、预览键盘焦点和原始 Git 行选择。超出上下文读取上限时仍只查找已显示的正文。

### v0.130 Windows 提交按钮与操作提示 · implemented

- windows/desktop.inc 统一判断可提交状态和原因。windows/commit_button.inc 绘制分支名、后台写入进度和不抢焦点的提示，兼容父窗口接收禁用控件的鼠标消息。支持悬停、F1、Ctrl+Enter 和 Esc。
- tests/windows_commit_button.inc、windows_screens.inc 和 windows_commit.inc 覆盖缺少摘要、未勾选、未修改、空工作区、长分支名、选区与草稿保留、真实提交中的按钮状态。

### v0.129 Windows 提交拼写检查 · implemented

- core/commit_spelling.hpp 提取英文词并保留原文位置。windows/spelling.hpp 在后台调用 Windows 拼写 API。windows/commit_spelling.inc 支持波浪线、右键建议、忽略、撤销和 F7 定位。开关保存在本机偏好中。
- tests/completion.cpp、windows_spelling.inc 和 windows_vault.cpp 覆盖中英混排、代码片段、输入法、过期结果、原生编辑与设置回读。Windows Actions 单独报告系统词典可用性，窗口测试使用可重复的候选词。

### v0.128 Windows 提交邮箱提醒 · implemented

- core/completion.cpp 按 GitHub 隐私邮箱类型比较账号，Windows 提交头像、身份卡和提交确认窗口显示不匹配提示。windows/preferences.inc 支持按档案保存建议邮箱，确认窗口可只改本次。普通邮箱不做归属判断。
- tests/completion.cpp、windows_commit_address.inc 和 windows_preferences.inc 覆盖改名、旧式邮箱、忽略非 GitHub 域名、档案隔离、取消与签署预览。Actions 用 Git 对照作者、提交者、Signed-off-by、历史及原仓库配置。

### v0.127 Windows 预览文件操作 · implemented

- windows/preview_file_actions.inc 支持 PR 和同步预览中的右键、三点菜单、双击编辑、复制路径、拖动及键盘调宽。core/views.cpp 按比较的完整提交 ID 生成已同步 PR 和待拉取文件的快照链接。
- windows/file_menu.inc 在多选中保留单文件入口。常见文档和媒体可交给系统默认应用。tests/windows_preview_files.inc、windows_tools.inc 和 windows_panes.inc 覆盖菜单、剪贴板、磁盘变更及宽度独立保存。外部程序的调用参数由窗口测试记录。

### v0.126 Windows 二进制文件预览 · implemented

- core/preview_files.cpp 和 windows/binary_preview.inc 展示文件变更前后的大小和净变化。变更页支持定位工作区文件，历史、搁置、PR 与同步预览支持复制相对路径。保持整文件操作。
- tests/preview_files.cpp 覆盖空文件、Git 属性、2 MiB 边界和拒绝局部写入。tests/windows_binary.inc 操作原生窗口及剪贴板，Actions 用 Git 核对索引、工作区、搁置和提交。

### v0.125 Windows 隐藏方向字符审阅 · implemented

- core/patch_text.hpp 识别 12 个双向控制字符，维护原文位置和显示列的对应关系。windows/diff_directions.inc 和 diff_notice.inc 绘制标记，支持按编号、含义和行号逐处核对，并按需展开折叠区。
- tests/patch_text.cpp、windows_patch_text.inc、windows_preview.inc 和 windows_sync_preview.inc 覆盖原文复制、搜索、键盘与反向定位、PR 和同步预览。只检查已加载的文本。

### v0.124 Windows 分支切换与摘要提示 · implemented

- windows/preferences.hpp 和 preferences.inc 按当前账号保存普通分支切换策略和提交摘要提醒，默认每次询问并提示超长摘要。windows/desktop.inc 仅在分支列表发起切换且工作区与账号一致时应用自动选择。
- tests/windows_prompts.inc 覆盖携带、冲突停止、搁置和恢复，工作流再用 Git 核对索引和磁盘。tests/windows_commit.inc 核对 50 和 51 个字符、保留勾选和草稿。特殊检出仍单独确认。

### v0.123 Windows 分栏与跨行代码着色 · implemented

- core/diff_syntax.hpp 识别 Go、Rust、跨行注释和多行字符串。windows/patch.inc 分别跟踪新旧文件，在已加载的折叠行间延续状态，展开时复用着色结果。windows/diff_panel.inc 允许主窗记住着色开关，预览窗口可独立切换。
- tests/diff_syntax.cpp 覆盖分隔符、转义、嵌套和复杂行回退。tests/windows_context.inc、windows_diff_options.inc、windows_preview.inc 覆盖真实分栏、折叠、查找和设置保存。尚未解析字符串插值内部表达式。

### v0.122 Windows 分支详情与本地比较 · implemented

- windows/branch_details.inc 在悬停或 F1 时读取一行，显示作者、摘要、独有提交数和工作树。windows/branch_actions.inc 支持复制完整提交 ID 和 Ctrl+Shift+B 直接进入比较。
- core/local.cpp 复核当前和所选引用，按来源区分同名分支。tests/merge.cpp、windows_picker.inc 和 windows_branch_actions.inc 覆盖快照失效、换行后返回、键盘比较与草稿保留。

### v0.121 Windows 变更筛选面板 · implemented

- windows/filter_panel.inc 通过原生复选框显示八个选项、分组计数和清除入口。Alt+↓ 在路径框中展开面板，支持键盘导航、取消和焦点恢复，空间不足时保留系统菜单。
- windows/change_filter.inc、layout.inc、theme.inc 和 local_draw.inc 固定路径框宽度，多组筛选显示数字，空结果显示当前条件。tests/windows_filter.inc 驱动真实面板检查组合、空结果、紧凑布局、筛选外勾选与提交。

### v0.120 Windows 新建与克隆位置 · implemented

- windows/repository_locations.inc 和 repositories.hpp 复用按档案加密的本机仓库清单，提供最近五个父目录与文档入口。跟随打开仓库的账号，保留用户手填的父目录。
- core/new_repository.cpp 在预览时查找可用的同级名称。克隆只改本地目录，在路径栏上方单独展示最终文件夹名。新建会改仓库名称。确认时仍独占安装，防止预览后被占用。
- tests/new_repository.cpp、windows_vault.cpp、windows_clone.inc、windows_new_repository.inc 和 windows_library.inc 覆盖目录冲突、旧记录、账号切换、实际克隆、返回窗口重新检查和清空历史。

### v0.119 Windows 仓库列表详情 · implemented

- windows/repository_tip.inc 按仓库全名、别名、本地路径、分支、跟踪和改动展示状态，按监视器工作区定位。显示空间不足时使用系统提示。Windows 原生窗口复用列表的状态快照，无额外读盘或网络请求。
- windows/picker.inc 和 picker_list.inc 区分鼠标悬停与 F1 打开的详情。方向键移动时更新详情，F5 刷新后按原始仓库索引更新，筛选和退出时关闭。
- tests/windows_repository_status.inc 与 windows_foldout.inc 验证真实仓库、焦点、长路径、回退、窗口销毁和明暗主题截图。

### v0.118 Windows 高级选项与仓库状态按需检查 · implemented

- windows/preferences.inc 将启动重开、切回刷新及仓库列表自动检查集中到高级页。状态示例复用实际列表的计数与改动标记，旧配置默认开启自动检查。
- windows/repository_status.inc 在手动模式下按原始索引排队，F5 仅检查选中项。windows/picker.inc 支持在列表用 F2、Ctrl+C、Delete 设置别名、复制路径和确认移除。
- tests/windows_repository_status.inc、windows_preferences.inc、windows_library.inc 与 windows_vault.cpp 覆盖筛选切换、重复请求、关闭重开、保存取消、键盘入口及旧配置。

### v0.117 Windows 提交说明预览与展开阅读 · implemented

- windows/commit_links.inc、layout.inc 和 local_draw.inc 在单条历史中按实际栏宽和 Rich Edit 行距预览正文，编辑菜单与 Ctrl+A、Ctrl+C 操作当前说明，展开后以整个右栏显示可选取的标题、说明和署名。多选列表仍可同时查看差异。
- windows/main.cpp、desktop.inc 和 attribution.inc 保留原文件与差异查找，支持 Enter、Esc、双击和引用定位。tests/windows_commit_links.inc、windows_screens.inc 和 windows_commit.inc 验证真实提交、长文滚动、署名和返回状态。沿用原有说明长度上限。

### v0.116 Windows 辅助功能和提交引用 · implemented

- windows/preferences.inc 和 windows/accessibility.inc 新增辅助功能页，原生选项预览链接下划线及行号勾选标记。windows/reader.inc、patch.inc、diff_groups.inc 保留正文格式、行键和鼠标键盘操作。
- windows/reader.inc 处理剪贴板短暂占用，tests/windows_reader.cpp 用另一个原生窗口验证限时重试，tests/windows_file_menu.inc 分别检查菜单、复制结果和原文。
- core/history.cpp 和 windows/commit_links.inc 为单条提交的 GitHub 议题与 PR 引用提供鼠标和 F8 导航。tests/history.cpp、windows_preferences.inc、windows_commit_links.inc、windows_diff_groups.inc 覆盖输入边界、取消、保存、按键和定位。暂不解析普通网址和用户提及。

### v0.115 Windows 切换差异文件 · implemented

- windows/diff_transition.inc 和 windows/patch.inc 短暂重绘同一视图内的可见代码，约 150 毫秒后改用居中提示。windows/desktop.inc 和 windows/pull_preview.inc 立即更新选中文件，清除旧的行键、选区和查找结果。
- tests/windows_diff_transition.inc、windows_history_range.inc、windows_screens.inc 和 windows_preview.inc 覆盖连切、慢加载、旧行隔离和返回原文件。超大视口、图片和子模块不保留上一屏。

### v0.114 Windows 提交后推送 · implemented

- windows/commit_push.inc 在确认提交时显示账号、连接方式、仓库和远程目标。windows/commit_push_action.inc、windows/repositories.hpp 按账号和工作树保存选项，支持本次仅本地提交。
- windows/sync.inc 和 core/remote.cpp 在传输前复核刚提交的 ID、档案和工作树。tests/windows_commit_push.inc、tests/windows_vault.cpp、tests/remote.cpp 覆盖取消、设置撤回、代理、远程拒绝与同名分支冲突。修改最近提交及无 origin 的仓库不自动推送。

### v0.113 Windows 提交选项 · implemented

- windows/commit_message.inc 和 windows/desktop.inc 增加齿轮菜单、提交者署名预览和仅本次允许空提交。切换分支、工作树或账号重置开关，提交确认可单独选择 SSH 签名。
- core/local.cpp 和 core/history.cpp 核对空提交请求并在更新引用前复查版本。tests/local.cpp、tests/windows_commit.inc 和 tests/signing.py 覆盖空根树、暂存与磁盘内容、取消、署名去重和 Git 验签。暂不支持自动推送或运行 Git 钩子。

### v0.112 Windows 按档案定时抓取 origin · implemented

- windows/repository_settings.inc 在远程仓库页显示当前档案、代理和开关。windows/repositories.hpp 绑定本机工作树与来源，默认关闭，切换账号不继承。windows/automatic_fetch.inc 只调度当前窗口，复用已有抓取进度、取消和提交比较。
- core/remote.cpp 在传输前和更新引用前核对工作树。tests/windows_automatic_fetch.inc、windows_vault.cpp、windows_clone.inc 覆盖时序、隔离、关闭、草稿、真实公开仓库与 DPAPI 回读。固定一小时，暂不按服务端提示调整周期。

### v0.111 Windows 返回历史记录时恢复位置 · implemented

- windows/history_position.inc 按账号、工作树、分支和比较方向核对视图，按提交 ID 找回单选及列表顶部。切换标签、刷新和抓取后保留文件与说明展开状态。重开仓库清空记录，多选不恢复。
- core/local.cpp 复用同一次遍历，最多重读 2,000 条，后续仍按 100 条分页。tests/windows_focus_refresh.inc 覆盖第二页文件、标签变化、失效或移位的提交和未变化时避免重绘。超出范围的历史定位暂不支持。

### v0.110 Windows 切回窗口时自动刷新 · implemented

- windows/focus_refresh.inc 合并焦点事件，在后台读取变更和历史。核对目录和档案，保留文件、提交和草稿，避免无变化时重绘。选项的集成页可关闭此行为。
- core/large_files.cpp 读取普通文件的写入时间及大小。tests/windows_focus_refresh.inc 和 tests/windows-startup.ps1 覆盖外部分支更名、同长度保存、草稿、按行选择、标签和延迟结果。仅检查本机可核验的工作区。

### v0.109 Windows 启动时恢复本地仓库 · implemented

- windows/vault.hpp 按档案保存本机工作区引用。core/worktrees.cpp 核对固定磁盘、目录身份和关联工作树登记，windows/desktop.inc 异步读取并丢弃过期结果。账号选项支持关闭。
- tests/windows-startup.ps1 驱动打包后的程序多次启动，核对分支、暂存和未暂存内容、失效路径、同名替换及关联工作树。tests/windows_vault.cpp 和 tests/windows_preferences.inc 覆盖档案隔离、旧记录和开关保存。

### v0.108 Windows 快捷键帮助与分支网页比较 · implemented

- windows/shortcuts.inc、windows/shortcut_view.inc 和主菜单共享固定按键。离线按分类、操作名和按键查找，按回车只复制说明。windows/branch_actions.inc 支持打开与复制已发布分支的比较链接。
- tests/windows_shortcuts.inc、tests/windows_menu.inc、tests/windows_branch_actions.inc 和 tests/windows_discard.inc 检查菜单、筛选、草稿、剪贴板、异名跟踪和丢弃全部的确认与取消。浏览器交接以调用网址为验证边界。

### v0.107 Windows 工作区缩放 · implemented

- windows/workspace_zoom.inc 与 windows/workspace_zoom_view.inc 支持十档缩放、视图菜单、快捷键、短时提示及本机保存。小窗口自动降低显示比例，扩大后恢复目标值。
- tests/windows_zoom.inc 与 tests/windows_vault.cpp 覆盖选区和勾选、行高、独立对话框、设置冲突及旧配置兼容。混合 DPI 多显示器仍待实测。

### v0.106 Windows 全屏工作区 · implemented

- windows/fullscreen.inc、windows/fullscreen_view.inc 及标题栏布局支持 F11 和「视图」菜单切换全屏，临时显示菜单、账号和退出入口，切换后保留原始窗口状态。中央提示不截获点击。
- tests/windows_fullscreen.inc 和 tests/windows_clone.inc 覆盖窗口外框与客户区、菜单访问键、上沿停留、退出恢复、克隆进度和提交草稿。跨实体显示器及混合 DPI 仍待实测。

### v0.105 Windows 从默认分支更新 · implemented

- windows/default_update.inc 和 windows/merge.inc 在「分支」菜单及 Ctrl+Shift+U 提供更新预览，区分本地跟踪分支、上次抓取的远程版本与 Fork 直接上游。确认前可取消，外观快捷键改为 Ctrl+Shift+Y。
- core/local.cpp 和 core/merge.cpp 解析来源并在写入前复核。tests/merge.cpp、tests/remote.cpp、tests/windows_default_update.inc 及 Actions 的独立 Git 检查覆盖引用迁移、上游隔离、取消、快进和双亲合并。

### v0.104 Windows 按连续修改分组勾选 · implemented

- core/patch_text.hpp 对核验过的增删行分组。windows/diff_groups.inc 和 windows/line_input.inc 支持单栏、分栏及键盘三态选择。右键或 Shift+Delete 可对一组未暂存修改发起丢弃确认。windows/whitespace_hint.inc 提供恢复空白变更的提示，恢复后不代选。
- tests/patch_text.cpp、tests/windows_diff_groups.inc 与 Actions 的独立 Git 检查覆盖同块多组、两边行数不同、切换布局、过滤、按组丢弃与恢复、部分暂存。没有普通文本行键的预览不显示分组操作。

### v0.103 Windows 检出换行预测 · implemented

- core/checkout_endings.cpp 使用 libgit2 在内存中模拟清理和检出，校验当前差异的对象 ID 与换行以外的字节。windows/checkout_notice.inc 提供提示和只读详情，按阶段展示换行数量、属性与配置。
- tests/checkout_endings.cpp、tests/windows_patch_text.inc 和 Actions 的独立 Git 索引覆盖双向转换、混合换行、特殊文件跳过及预览不写入。预测针对完整工作区文件，部分暂存及未来规则变动不在预测范围内。

### v0.102 Windows 核对行尾与隐藏字符 · implemented

- core/patch_text.hpp 按 Git 补丁行读取末尾换行注记，core/diff_context.cpp 保留可展开末行的换行状态。windows/diff_rows.inc 对齐旧版与新版，windows/diff_notice.inc 标明换行差异并提醒检查双向控制字符。
- tests/patch_text.cpp、tests/windows_patch_text.inc 和独立 Git 回读覆盖末行配对、查找与复制、部分暂存。PR 与同步预览复用同一套绘制。只显示已读取的差异，不推断检出策略。

### v0.101 Windows 区分授权链接和设备码 · implemented

- windows/authorize.inc 将两种 GitHub 网页入口分开。用户可核对链接中的 Client ID，清空筛选时保留仍可见的账号。设备码页忽略暂存的授权链接。
- core/oauth.cpp 一次解析生成目标网址和公开标识。tests/core.cpp 与 tests/windows_signin.inc 覆盖无效输入、账号选择、切换方式与剪贴板。尚未接入跨应用身份服务。

### v0.100 Windows 识别文件重命名和复制 · implemented

- core/preview_files.cpp 用 libgit2 配对树差异中的变动路径，统一历史、合计范围、PR、同步和搁置分层预览。按 Git 对象 ID 判断内容是否相同。工作区暂存和提交仍使用各自的原始条目。
- windows/move_preview.inc 展示原路径、新路径与未修改说明。定位窗口按两侧名称查找，右键可复制旧路径。tests/preview_files.cpp、tests/windows_move_preview.inc 与 Actions 的 Git 回读覆盖复制、改名后编辑、统计及大文件降级。

### v0.99 Windows 核对比较范围 · implemented

- windows/history_range.inc 和 windows/range_details.inc 让用户在历史页高亮或查看计入与未计入的提交，区分额外计入的提交。可按作者、摘要和 ID 筛选已读取的记录，复制单个完整 ID。
- core/history.cpp 复用首次差异的提交图遍历，按需分批读取额外摘要。tests/history.cpp 与 tests/windows_range_details.inc 覆盖分叉、合并、跨页、剪贴板与原选择保留。

### v0.98 Windows 定位变更文件与双击编辑 · implemented

- windows/file_jump.inc 为单条或多条历史、搁置、PR 和同步预览提供共用的文件定位窗口。Ctrl+L 按路径匹配，保留 Git 原始行号与搁置分组。选择后沿用原来的差异加载请求，取消不切换文件。
- windows/file_menu.inc 支持在变更、历史和搁置文件上双击打开当前工作区版本。冲突、勾选框、组合选择和空白区保留原有行为。tests/windows_file_jump.inc 覆盖 607 文件提交、中文路径、重名、空结果、取消和编辑器启动请求。

### v0.97 Windows 预览待同步文件 · implemented

- windows/pull_preview.inc 支持从同步菜单或仓库菜单按方向查看全部已提交文件的净变化。分叉时从共同祖先分别对比两端。单向同步仍需独立确认，分叉时转到历史比较。
- core/pull_preview.cpp 和 core/remote.cpp 在切换文件、推送协商和快进前核对预览提交。tests/pull_preview.cpp、tests/remote.cpp 和 tests/windows_sync_preview.inc 覆盖跟踪引用变化、异名分支、方向切换和取消。预览不会自动抓取。

### v0.96 Windows 抓取结果与恢复操作 · implemented

- windows/fetch_notice.inc 在工具栏下显示可关闭的原生提示。抓取失败可重试、核对本地状态、进入仓库设置或处理账号问题。发现跟踪分支有更新且存在待拉取提交时可直接查看历史比较。切换账号、路径或目标会清除过期操作。
- core/git_http.cpp 和 core/remote.cpp 返回固定的错误分类。tests/proxies.py 与 tests/remote.cpp 通过 HTTP、SOCKS5 测试六类 HTTP 状态码及错误信息隔离。tests/windows_fetch_progress.inc 覆盖键盘、账号和仓库窗口、重试及异名跟踪目标。操作由用户主动发起，不自动重复网络请求。

### v0.95 Windows 在工具栏显示抓取进度 · implemented

- windows/fetch_progress_view.inc 让用户能在手动抓取期间看差异、浏览历史、编辑草稿和取消下载。切换目录或账号后丢弃旧界面结果。同步写操作和仓库设置等到抓取结束。
- core/remote.cpp 在下载后复核 origin，core/local.cpp 提供单独读取跟踪状态的入口。tests/remote.cpp 与 tests/proxies.py 覆盖下载期间改地址，tests/windows_clone.inc 和 tests/windows_fetch_progress.inc 覆盖公开仓库与原生窗口。未启用定时联网。

### v0.94 Windows 同步菜单与双向提交比较 · implemented

- windows/sync_panel.inc 将抓取、查看远程或本地新增提交和本地刷新放在同步按钮旁。按当前账号、目录、版本和 origin 校验菜单上下文。windows/desktop.inc 沿用已有历史比较，优先标明异名跟踪目标。
- core/local.cpp 只从当前工作树非空 FETCH_HEAD 的元数据读取抓取时间，时间不按账号或远程区分。tests/worktrees.cpp、tests/remote.cpp、tests/windows_sync_panel.inc 和 tests/windows_panes.inc 覆盖关联目录、真实抓取、键盘焦点、过期账号、双向比较和宽度调整。远程更新仍需手动抓取。

### v0.93 Windows 按实际跟踪分支同步 · implemented

- core/remote.cpp、core/merge.cpp 和 core/pull_preview.cpp 核对本地分支及 origin 目标。windows/sync.inc 分开显示来源、目标、本地提交和账号线路。分叉合并、PR 预览与比较链接沿用远程分支名。
- tests/remote.cpp 和 tests/proxies.py 通过 HTTP 与 SOCKS5 双向验证异名推拉。tests/merge.cpp、tests/pull_preview.cpp 和 tests/windows_tracking_sync.inc 覆盖目标变更、来源选择与取消。暂限标准 origin 映射，异名目标删除后需手动处理。

### v0.92 Windows 仓库列表显示各工作区状态 · implemented

- core/local.cpp 提供轻量状态摘要，按路径统计文件并计算本地跟踪分支差距。windows/repository_status.inc 在后台优先读取选中仓库和其他可见行，按档案和本次面板请求匹配结果。windows/picker_list.inc 显示变更圆点、提交数量和不可用状态，支持 F1 详情和 F5 刷新。
- tests/local.cpp、tests/large_files.cpp、tests/worktrees.cpp 和 tests/windows_repository_status.inc 覆盖部分暂存、LFS、跟踪引用丢失、异名上游、旧面板与刷新。只自动检查固定磁盘，不自动更新远端引用。

### v0.91 Windows 切换账号时选择工作树 · implemented

- windows/repository_account_picker.inc 支持共用当前目录、新建工作树或返回目标档案已登记的关联目录。windows/new_worktree.inc 预填分支和同级路径，显示目标账号与代理类型。创建和打开均复核档案，目标工作树通过检查且仓库列表保存成功后才切换。
- core/worktrees.cpp 和 tests/worktrees.cpp 检查独立工作树的嵌套路径和预览一致性。tests/windows_account_worktree.inc 覆盖创建、取消、过期身份和往返草稿，Actions 使用 Git 回读暂存区、文件和工作树。分支及对象仍然共享。

### v0.90 Windows 在当前仓库切换账号 · implemented

- windows/repository_account_picker.inc 从仓库菜单、头像和快捷键进入，按账号、分组、备注、连接方式及档案专用邮箱搜索。windows/repository_account.inc 复核本地仓库和身份，登记目标档案后恢复其草稿。新建向导可选创建后切换，发布窗口从本地或 SSH 档案进入时要求明确选择账号。
- tests/windows_repository_account.inc 和 tests/windows_new_repository.inc 覆盖两种创建后打开方式、错误恢复、账号选择持久化、草稿及代理隔离。同一目录的磁盘文件和 Git 索引共享。

### v0.89 Windows 新建仓库时选择档案和签名 · implemented

- windows/new_repository.inc 按本次选择的档案预填分支、身份和签名，分开保存各档案的窗口草稿。core/new_repository.cpp 和 core/signing.cpp 复用提交签名策略，预览不签名，失败清理临时目录。默认不变更当前工作区账号。
- tests/new_repository.cpp、tests/windows_new_repository.inc 和 Native CI 覆盖密钥冲突、拒签、模板回滚、切换档案与 Git 独立验签。按目录加载配置时留在变更页提交，后续可扩展到更多签名操作。

### v0.88 Windows 历史记录中的多人署名 · implemented

- core/attribution.cpp 按需读取署名尾注及提交者。windows/people_draw.inc 绘制本地首字头像，windows/contributors.inc 支持搜索、复制、角色合并和多选次数汇总。目标是从历史列表识别参与者，保留原提交说明。
- tests/attribution.cpp、tests/windows_commit.inc 和 tests/windows_screens.inc 覆盖正文误判、重复身份、GitHub 网页提交、分页、窄窗口、剪贴板和双主题截图。人数和消息长度有限制，未接入远程头像或身份核验。

### v0.87 Windows 按档案进行 SSH 提交签名 · implemented

- windows/signing.inc 管理本机专用密钥与默认开关，windows/signing_key.cpp 通过 DPAPI 绑定档案。core/ssh_signature.cpp 和 core/signing.cpp 通过 OpenSSL 和 libgit2 签名选定的提交，保留未选暂存项及修改提交时的原作者与父提交。
- tests/signing.cpp、tests/signing.py 与 tests/windows_preferences.inc 覆盖独立验签、档案隔离、错误设置、取消和双主题窗口。签名密钥仅限本机，暂不扩展至合并或标签。

### v0.86 Windows 推送前核对和上传 Git LFS 原件 · implemented

- core/lfs_upload.inc 从协商时的提交范围提取指针，查询远端缺失项并去重。windows/lfs_upload.inc 展示路径、来源提交和用量。确认后校验与上传，服务端校验通过才允许推送。
- tests/lfs_upload.cpp、tests/lfs_upload.py、tests/windows_large_files.inc 覆盖双代理、分支、首次发布、附注标签、历史文件、取消、篡改、服务器拒绝、引用顺序及双主题窗口。仅支持标准缓存和 GitHub HTTPS origin，未接入外部钩子。

### v0.85 Windows 按需下载 Git LFS 原件 · implemented

- windows/lfs_checkout.inc 区分本机缓存与需要下载的原件，核对流量、仓库和账号后才传输。core/lfs_download.inc 通过 GitHub Batch API 批量申请，按 SHA-256 去重，校验通过才发布本地缓存。
- tests/lfs_download.cpp、tests/lfs_download.py 和 tests/windows_large_files.inc 覆盖双代理、取消、重复引用、内容校验、工作区变化、原生窗口和 Git 独立核对。仅支持标准 GitHub HTTPS origin，未实现上传与断点续传。

### v0.84 Windows 切换版本时自动检出本机 LFS 原件 · implemented

- core/lfs_switch.inc 在安全检出前校验并保留原件，需要时使用内存比较索引。切换、合并、快进或新建工作树后从本机缓存恢复目标版本。windows/preferences.inc 提供持久化开关，状态栏显示实际结果。
- tests/large_files.cpp、tests/windows_large_files.inc 和 tests/windows_preferences.inc 覆盖分支往返、保护编辑和删除、损坏或缺失的缓存、分离 HEAD、快进合并、新工作树和设置回读。存在自定义 LFS 规则时跳过自动恢复，仍未实现对象传输。

### v0.83 Windows 从缓存检出 Git LFS 原件 · implemented

- 仓库菜单打开 windows/lfs_checkout.inc，单独勾选缺失文件，跳过缓存不可用的项目。core/lfs_checkout.inc 按索引核对指针，锁定分支与索引，通过 SHA-256 校验后逐个检出。
- tests/large_files.cpp、tests/windows_large_files.inc 和 Actions 覆盖同大小损坏、硬链接、过期选择、批量检出、双主题、草稿和独立 Git 核对。需已有本机缓存，远程传输和自动检出待补。

### v0.82 Windows 本地 Git LFS 指针暂存 · implemented

- core/lfs_stage.cpp 和 windows/large_files.inc 提供本机对象预览、SHA-256 复制、原子保存与指针暂存。core/local.cpp 识别与索引指针一致的工作区原件，保留已暂存的改动。
- tests/large_files.cpp 和 tests/windows_large_files.inc 覆盖同大小内容变化、缓存冲突、独立暂存项、取消和确认。Actions 用 Git LFS 检查指针并比较原件。当前不支持自定义对象目录、自动还原或 LFS 网络传输。

### v0.81 Windows 大文件检查和 Git LFS 图片预览 · implemented

- core/large_files.cpp 检查暂存对象大小、工作区大小及 LFS 属性。windows/large_files.inc 在勾选提交前区分体积警告和推送限制，允许返回、取消勾选大文件或继续本地确认。
- core/image_diff.cpp 和 Windows 图片视图使用通过 SHA-256 校验的本地 LFS 缓存。tests/large_files.cpp 与 tests/windows_large_files.inc 覆盖大小边界、版本差异、缓存异常、排除操作和草稿。暂未实现 LFS 对象传输或过滤器。

### v0.80 Windows 子模块差异预览 · implemented

- core/local.cpp、worktrees.cpp、stash.cpp 区分父仓库提交引用和子仓库文件变化。windows/module_preview.inc 在变更、历史、搁置和 PR 对比中展示原提交、新提交和完整 SHA 复制入口。主窗口支持核对后切换本机子仓库。
- tests/submodules.cpp 与 tests/windows_submodule.inc 覆盖真实仓库、内部改动、暂存、历史、过期目标、剪贴板和双主题窗口。未初始化时保留历史引用，暂不支持自动初始化和递归操作。

### v0.79 Windows 检查日志与重跑 · implemented

- windows/check_commands.inc 和 check_actions.inc 支持任务及步骤日志、复制链接、三种重跑范围与取消确认。core/checks.cpp 仅提取同仓库 GitHub Actions 编号，core/network.cpp 写入前重新核对身份、提交、任务与运行次数。
- tests/core.cpp、tests/proxies.py 和 tests/windows_check_popover.inc 覆盖 64 位编号、外部链接、过期结果、双代理请求、真实窗口的确认和回读。一次只操作一个工作流，重跑写入使用隔离测试服务，未对真实仓库执行。

### v0.78 Windows 拉取请求检查浮窗 · implemented

- windows/check_popover.inc 从当前分支编号或分支菜单打开，显示检查状态、步骤、耗时和最新提交。支持键盘、手动刷新、进行中自动更新和失败重试。
- core/checks.cpp 与 core/views.cpp 复用来源校验。tests/core.cpp、tests/proxies.py 和 tests/windows_check_popover.inc 覆盖提交更新、来源不符、代理、展开、过期和重试。详情限前 100 项及每项前 100 步。

### v0.77 Windows 分支关联拉取请求 · implemented

- core/views.cpp 支持按来源仓库和真实上游分支筛选。windows/branch_pulls.inc、pull_list.inc 和 picker.inc 提供工具栏 PR 编号、CI 状态、分支右键查询、链接复制、Ctrl+R 和 Ctrl+Alt+B。沿用现有网络与原生窗口，支持 Fork 贡献目标。
- tests/proxies.py、tests/remote.cpp 和 tests/windows_branch_pulls.inc 覆盖编码、跨仓库同名分支、多个目标、延迟响应及主题。标记依赖主动加载的页面，最长五分钟。

### v0.76 Windows 分支右键操作 · implemented

- windows/branch_actions.inc 为分支列表与工具栏提供原生菜单，支持 F2 重命名、复制和查看上游链接、Del 删除预览。非当前分支可改名并迁移当前账号的提交草稿。core/local.cpp 和 core/worktrees.cpp 核对提交、工作树占用、搁置与合入关系。
- tests/windows_branch_actions.inc 和 Actions 临时仓库覆盖亮暗主题、链接、冲突名称、取消、未合入保护与独立 Git 检查。只删除已合入的其他本地分支。远程删除、强制删除和自定义远程不在本版范围。

### v0.75 Windows 通过本地分支切换工作树 · implemented

- 对照 Desktop 选择已检出分支的逻辑，分支列表显示目录、缺失状态、完整分支名和已加载的提交时间，支持复制本地与 origin 分支名。core/worktrees.cpp 在询问更改处理策略前核对占用，windows/desktop.inc 直接打开已有工作树。缺失记录经明确确认后移除，继续原分支切换。
- tests/worktrees.cpp 和 tests/windows_branch_worktree.inc 覆盖锁、替换目录、过期分支、保留草稿、两处取消和恢复。移除与切换是两个操作，后一步失败不自动恢复前一步。跨目录移动仍待补。

### v0.74 Windows 移除与恢复工作树 · implemented

- 对照 Desktop 的工作树菜单和移除确认，支持当前、非当前与目录缺失的关联工作树。core/worktree_archive.inc 负责核对路径、锁、索引和分支，移入仓库内的本地恢复目录。windows/remove_worktree.inc 处理确认、切回主工作树和按账号恢复。
- 验证重点为未提交内容二次确认、锁定记录、缺失目录重新出现、恢复冲突、草稿隔离和独立 Git 检查。恢复目录占用本机空间。恢复窗口可直接打开目录查看保留内容，Actions 通过像素检查核对按钮与选择器的主题色。

### v0.73 Windows 重命名关联工作树 · implemented

- 对照 Desktop 的工作树右键菜单和重命名窗口，增加同级目录预览、占用检查和确认。core/worktrees.cpp 核对双向路径与已选工作树，windows/rename_worktree.inc 负责原生窗口和当前账号记录。保留分支、暂存区和未提交文件。
- 通过 tests/worktrees.cpp、tests/windows_worktrees.inc 和 Actions 的 Git 检查核对过期预览、锁冲突、双主题、当前目录及非当前目录。移除和恢复见 v0.74。

### v0.72 Windows 在新工作树中检出 PR · implemented

- windows/picker.inc 和 windows/pull_dialog.inc 增加右键、Ctrl+Shift+W 与详情复选框。windows/new_worktree.inc 预填目录与本地分支，core/worktrees.cpp 核对并锁定原仓库或 Fork 上游的 PR 引用。打开新目录后保留原目录的草稿和索引。
- tests/windows_pull_worktree.inc、tests/remote.cpp 和 tests/proxies.py 覆盖同号 PR、两类代理、过期引用、锁冲突、取消和目录切换。远端在抓取完成后仍可能变化，重新审查需重新抓取。工作树改名见 v0.73，移除见 v0.74。

### v0.71 Windows 新建工作树 · implemented

- windows/new_worktree.inc 提供仓库菜单、Ctrl+Shift+W、工作树列表与分支右键入口，预览新目录和分支起点。core/worktrees.cpp 复核后用 libgit2 检出并切换，支持新分支、本地分支和 origin 跟踪分支。
- tests/worktrees.cpp 覆盖三种起点、占用、过期预览和目标冲突。tests/windows_worktrees.inc 与 Actions 核对预填、取消、中文目录、草稿、暂存内容和磁盘文件。检出失败保留现场，PR 独立检出见 v0.72，改名见 v0.73，移除见 v0.74，跨目录移动待补。

### v0.70 Windows 工作树列表与切换 · implemented

- core/worktrees.cpp 读取主工作树和关联目录，核对独立管理目录、公共 Git 目录、分支和 HEAD。windows/picker.inc、windows/picker_list.inc 与工具栏共用原生筛选面板，支持切换、刷新、路径提示和复制，标明锁定、分离及失效状态。外观选项可常驻工作树入口，工具栏宽度可拖动、重置和保存。
- tests/worktrees.cpp 验证提交变化、目录移走和旧路径被其他仓库占用。tests/windows_worktrees.inc 与 Actions 验证窗口交互、草稿隔离和实际索引内容。创建操作见 v0.71，同级目录改名见 v0.73，移除与恢复见 v0.74，跨目录移动待补。

### v0.69 Windows 变基重放队列 · implemented

- windows/rebase_queue.inc 在冲突编辑器和外部变基详情中展示进度、原提交、作者与步骤类型，支持翻页、返回当前步骤和复制完整 ID。core/rebase_queue.cpp 只查询本地提交对象，不执行队列命令。
- tests/rebase.cpp 和 tests/windows_rebase_queue.inc 覆盖长短指令、缺失对象、队列变化、跨页定位、真实剪贴板和编辑器状态。外部队列仅在可识别的普通 pick 冲突中提供。

### v0.68 Windows 外部变基冲突处理 · implemented

- core/rebase_state_win.hpp 读 Git 的 rebase-merge 进度、原分支及当前 pick，core/merge_continue.cpp 校验引用、索引、工作区内容和队列，按文件暂存。windows/merge_overview.inc 和 windows/desktop.inc 提供进度、详情、编辑与终端入口。仅复制固定的继续命令。
- tests/windows_external_rebase.inc 与 Actions 通过真实 Git 构造第二步冲突，检查过期信息、删除、取消、手工编辑和暂存。原 Git 负责后续步骤与中止。暂不处理自动搁置、冲突复用或非 pick 指令。

### v0.67 Windows 暂停和继续变基 · implemented

- windows/merge.inc 和 windows/rebase.inc 支持在冲突编辑时暂停、从干净工作区或分支菜单继续，以及确认放弃。windows/rebase_draft.inc 按账号、绝对路径和分支分隔 DPAPI 记录。恢复后重新预演，核对两端提交、索引、冲突基准和文件顺序。保存和清理时检查草稿版本。文字编辑可切换到独立的只读冲突原文，保留选区和编辑器撤销记录。
- tests/windows_rebase.inc 和 Native CI 分进程验证保存、基底变化、取消、正式恢复及撤销。只处理明确保存的本应用预览，单条密文最多 1 MiB。外部变基另见 v0.68，崩溃时未保存的编辑无法恢复。

### v0.66 Windows 拖到拉取请求拣选 · implemented

- windows/drop_branches.inc 和 windows/drop_pulls.inc 支持拖动中切换本地分支与 PR、滚动加载、账号与仓库变化取消。windows/pull_dialog.inc 复用检出前的抓取确认，允许指定本地目标。确认后可保留当前工作区或按 Shift 切换。
- core/merge.cpp 检查 origin、PR 缓存及本地目标，批量预览绑定仓库与 PR。tests/windows_drop.inc 及 Actions 检查真实窗口、取消和 Git 结果，tests/remote.cpp 与 tests/proxies.py 验证 HTTP 和 SOCKS5 下的同编号跨仓库 PR。只更新本地目标，不支持向贡献者分支自动推送。

### v0.65 Windows 日期、时间和数字格式 · implemented

- windows/preferences.inc 在外观页预览 16 种日期、8 种时间和 6 种数字格式，保存后立即刷新历史、变更和搁置。core/formatting.hpp 提供固定格式，windows/formatting.inc 处理本地时区、相对时间和未来提交。
- tests/formatting.cpp 覆盖全部预览、序数、跨午夜、数字舍入和千分位。tests/windows_preferences.inc、tests/windows_screens.inc 和 tests/windows_vault.cpp 覆盖菜单、撤销、保存、旧配置、历史提示与两种主题。当前仅 Windows 提供这些选项。

### v0.64 Windows 差异文字选择与复制 · implemented

- windows/diff_text.inc 为主窗和 PR 预览各自维护文字选区，支持双击、跨行拖选、键盘扩展、单行复制和全选代码。windows/diff_menu.inc 与 windows/desktop.inc 连接菜单，复用 windows/reader.inc 的 Unicode 剪贴板。分栏固定选择一侧，选择文字不改变增删行勾选。
- tests/windows_diff_text.inc 操作真实窗口并读取剪贴板。另在 tests/windows_context.inc 和 tests/windows_preferences.inc 验证折叠区和制表符。切换展示布局或刷新时清除选区，常见组合字符的选择见 v0.159。

### v0.63 Windows 工作区按行丢弃 · implemented

- 差异区右键可撤回单个增删行、整个 Git 变更块或部分勾选的多行，Delete 打开当前行或块的复核窗口。统一和分栏视图都可用。暂存区、冲突处理、空白过滤和只读预览不提供此命令。
- core/lines.cpp 在内存中重建内容，core/discard.cpp 核对磁盘原文、保存 DPAPI 记录并条件写回。windows/diff_menu.inc 和 windows/discard_menu.inc 分离点击目标和提交勾选。tests/windows_discard.cpp 与 tests/windows_context.inc 覆盖版本保护、增删文件、换行转换、取消和恢复。无法核对的检出转换会阻止操作。

### v0.62 Windows 展开差异上下文 · implemented

- 变更、历史、搁置和 PR 预览可以从折叠区两端逐次显示 20 行，也可展开或收起整个文件。统一和分栏视图共用展开状态，查找范围随之更新。补出的行没有暂存标识，文件刷新时清除展开状态。
- core/diff_context.cpp 从对应的 Git 对象读取上下文，保留原补丁。tests/lines.cpp 和 tests/pull_preview.cpp 覆盖版本选择、行号和容量边界。tests/windows_context.inc 在两种主题下操作真实列表，工作流对照 Git 索引核对按块暂存。

### v0.61 Windows PR 预览查找和行内高亮 · implemented

- windows/diff_rows.inc 和 windows/pull_preview.inc 复用查找与定位，主窗和预览保持独立查询。tests/windows_preview.inc 覆盖键盘与按钮、分栏切换、换目标后无匹配和窄窗口。查找只读取已加载的文本差异。
- core/inline_diff.hpp 为成对替换行标出多处改动，超出计算上限退回首尾比较。tests/inline_diff.cpp 与 tests/windows_reader.cpp 检查独立区间和代理对。仅按顺序配对相邻增删行，重新排序的代码可能无法对齐。

### v0.60 Windows 差异选项 · implemented

- windows/diff_panel.inc 在四类文本预览共用原生齿轮面板，支持连续切换、键盘操作、返回焦点和当前补丁查找。单选项跟随明暗主题，文件操作按钮和行数统计随过滤提示宽度调整。PR 预览保留独立布局。
- windows/preferences.hpp 兼容旧选项，四类空白过滤分别保存，主窗口分栏与外观选项同步。tests/windows_diff_options.inc、tests/windows_preview.inc 和 tests/windows_vault.cpp 覆盖实际窗口、跨页隔离、原始行选择、设置回读及并发写入保护。

### v0.59 Windows 共同作者选择 · implemented

- windows/credit_picker.inc 复用 @ 提及的仓库目录，支持按用户名和姓名筛选、预览、手动刷新和重复邮箱检查。无效姓名回退到登录名，长姓名优先让出邮箱预览空间。保留手填入口，取消不改草稿。
- core/completion.cpp 仅用登录名和数字 ID 生成 GitHub 隐私邮箱。仅限首批 100 位可提及用户，旧地址须本人核对。tests/windows_commit.inc 覆盖账号切换和重试，Actions 通过 Git 读取最终署名。

### v0.58 Windows 提交信息补全 · implemented

- windows/completion.inc 在原生摘要和说明框上方显示议题、PR、用户和表情，保留输入焦点与撤销。按当前账号、工作区及 Fork 目标隔离异步响应和短期内存缓存，上游引用包含仓库名。三类弹层按内容分别设置宽度，F1 和悬停提示显示完整仓库名。
- core/completion.cpp 解析词边界、排序、清理响应。core/network.cpp 仅获取仓库目录，草稿不离开本机。tests/completion.cpp、tests/windows_completion.inc、tests/remote.cpp 覆盖输入、旧响应、代理、取消和插入。仅检索首批 100 条记录，表情为常用子集。

### v0.57 Windows 新建分支起点 · implemented

- windows/branch_start.inc 支持默认、当前、其他本地、origin 跟踪及按需抓取的 Fork 上游默认分支。新仓库可直接设置初始分支名，历史和分离 HEAD 仍固定在所选提交。
- core/branch_start.cpp 在引用锁内复核起点与目标，跨提交时复用搁置或携带更改的选择。core/remote.cpp 复核上游身份并单独缓存。tests/branch_start.cpp、tests/remote.cpp 和 tests/windows_branch_start.inc 覆盖过期起点、双代理、工作区与键盘选择。暂不自动刷新 origin。

### v0.56 Windows Fork 贡献目标 · implemented

- windows/fork_settings.inc 与 windows/repositories.hpp 保存当前账号对本地仓库的目标选择。使用直接上游或 origin 查看 GitHub、创建议题、比较 PR、读取检查和检出审查分支。打开设置时不自动联网。
- core/fork.cpp 解析上游元数据，core/remote.cpp 复核两端身份并分开缓存同号 PR。tests/fork.cpp、tests/remote.cpp 和 Windows 窗口及存储回归覆盖无关仓库、错误来源、失效目标、双代理和账号隔离。跨仓库差异在 GitHub 查看。

### v0.55 Windows 远程仓库设置 · implemented

- windows/repository_settings.inc 支持首次关联、更换标准 HTTPS origin、未关联时进入发布向导。保存后刷新当前账号的仓库列表和同步按钮，保留别名与提交草稿。
- core/repository_origin.cpp 在配置和引用锁内复核来源，备份跟踪引用和 PR 缓存后再切换目标。跨配置与引用的写入不能原子提交。tests/repository_origin.cpp、tests/windows_repository_settings.inc 和 tests/remote.cpp 覆盖竞争、归档冲突、打包引用、界面确认和首次抓取。

### v0.54 Windows 仓库忽略文件编辑 · implemented

- windows/repository_settings.inc 与 windows/preferences.inc 共享原生侧栏。支持跨页保留草稿、一起保存、部分成功后重试和查看 Git 规则语法。长规则只在屏幕上折行，按需显示纵向滚动条。浅色下为禁用的空输入框绘制提示。
- core/ignore.cpp 在工作区编辑根目录 .gitignore，保留暂存内容、已有 BOM 和换行方式。tests/windows_ignore.cpp 和 tests/windows_repository_settings.inc 覆盖并发编辑、锁占用、格式保护、创建、清空、部分暂存和失败重试。只处理 256 KiB 内的普通 UTF-8 文件。

### v0.53 Windows 仓库设置 · implemented

- windows/repository_settings.inc 从仓库菜单和提交头像打开，支持沿用 Git 默认设置、保存仓库姓名与邮箱、显示档案优先级和提交预览，保留提交草稿。
- core/repository_identity.cpp 只写 Git 本地配置层，锁内复核身份并成对更新。tests/repository_identity.cpp 和 tests/windows_repository_settings.inc 覆盖部分配置、重复值、引用文件、锁占用、过期设置、取消和恢复默认。工作树专属配置请用 Git 管理。

### v0.52 Windows 合并详情与中止 · implemented

- windows/merge_overview.inc 在原生列表中展示全部冲突类型及暂存结果，复用外部编辑器、差异页和逐文件解决操作。中止确认显示文件清单，默认取消。
- core/merge_continue.cpp 锁定当前分支、索引和合并状态，core/discard.cpp 预览写入范围，核对原提交文件树并保留 DPAPI 恢复记录。tests/windows_merge_abort.inc 覆盖筛选、二次编辑、只读文件回滚、中止与恢复。恢复文件不重新建立冲突阶段，自动搁置等复合操作仍交给原工具。

### v0.51 Windows 继续外部合并 · implemented

- Windows 变更页从真实索引恢复进度，支持检查工作区文本、逐文件暂存、确认整侧覆盖、继续提交及取消。保持其他未暂存文件和普通提交草稿。
- core/merge_continue.cpp 与 core/worktree_win.hpp 复用索引锁和文件写入保护，核对分支、来源与原始内容。tests/windows_merge_continue.inc 和 Actions 通过 Git 创建冲突并检查双亲顺序与工作区。多来源、自动搁置仍交给原工具，中止见 v0.52，外部变基见 v0.68。

### v0.50 Windows 变基当前分支 · implemented

- windows/picker.inc、windows/rebase.inc 和 windows/desktop.inc 支持分支菜单、Ctrl+Shift+E 及比较页。基底列表按整行收紧并显示短 ID，快进与撤销使用不同按钮颜色。可预览本地或 origin 基底，处理重复冲突，核对完整重放列表，确认快进或变基并在会话内撤销。
- core/rebase.cpp 从共同祖先计算当前分支独有的线性提交，复用 core/merge.cpp 内存预演与安全检出。按分支、索引、基底、每步文件树检查预览，撤销核对引用日志和 ORIG_HEAD。tests/rebase.cpp、tests/windows_rebase.inc 和 Actions 独立 Git 检查覆盖核心与窗口。暂无已发布历史改写和合并拓扑保留。暂停续作见 v0.67。

### v0.49 Windows 拖到分支拣选 · implemented

- windows/drop_branches.inc 在拖动提交经过分支按钮时展开本地分支，保留捕获并显示落点。默认留在原分支，支持 Shift 切换。比较历史允许将对方独有的提交拖到当前分支。
- windows/desktop.inc 统一右键与拖放的拣选参数，沿用核心预览及版本检查。tests/windows_drop.inc 覆盖带标签来源、滚轮、取消、单条比较和跳选。拣选到 PR 见 v0.66，暂不直接写入远程分支。

### v0.48 Windows 拖动压缩与重排 · implemented

- windows/history_move.inc 处理捕获、落点、边缘滚动、键盘插入和取消，windows/local_draw.inc 绘制插入线与压缩目标，windows/pick_series.inc 显示新顺序和原行号。压缩正文仅在需要时显示滚动条。
- core/squash.cpp 复用线性历史检查、内存树重放和恢复记录，按完整提交 ID 固定移动组和插入位置。tests/squash.cpp 覆盖根提交、跳选与重复冲突，tests/windows_reorder.inc 覆盖鼠标、键盘、取消和撤销。拖到分支拣选见 v0.49，暂不支持重启后继续操作。

### v0.47 Windows 历史压缩与撤销 · implemented

- windows/squash.inc 和 desktop.inc 支持右击选择压缩位置，编辑摘要、说明、署名，压缩后留在历史页。批量拣选清单按实际行数收紧短列表。
- core/squash.cpp 只改写未受保护的线性历史。使用内存树预演跳选、按提交解决冲突并核对最终树，撤销时核对分支引用日志和 ORIG_HEAD。tests/squash.cpp 与 tests/windows_squash.inc 覆盖跳选、重复冲突、原地撤销和部分暂存。拖动压缩与重排见 v0.48，尚不支持重启后继续撤销。

### v0.46 Windows 多提交拣选 · implemented

- windows/desktop.inc、pick_destination.inc、pick_series.inc 和 merge.inc 支持连续或跳选、已有和新建目标、按提交逐个处理冲突、清单确认与保留工作区。批量按显示历史从旧到新执行，保留空提交，合并使用第一父提交。
- core/merge.cpp 在内存中建立预览链，核对顺序、目标、每一步的树和冲突基准，最后一次移动分支。tests/pick_series.cpp 和 tests/windows_pick_series.inc 验证多次冲突、取消、过期预览、锁、原作者与跳过未选文件。拖放见 v0.49，尚未接入中断续作。

### v0.45 Windows 历史提交与文件链接 · implemented

- core/history.cpp 按页判断提交是否已包含在 origin 跟踪分支，生成提交链接与文件差异锚点。windows/desktop.inc、file_menu.inc 支持打开及复制链接，历史行绘制向上箭头并在 F1 提示中说明状态。没有本地依据时禁用链接。
- tests/history.cpp 覆盖分叉、合并、不同远程及路径摘要。tests/windows_file_menu.inc 和 windows_history_range.inc 覆盖双向比较、剪贴板和多选菜单。tests/windows_screens.inc 核对明暗主题的箭头底色和窄侧栏标签布局。暂不支持 GitHub Enterprise 或仅存在于远程标签的提交。

### v0.44 Windows 历史多选与范围差异 · implemented

- windows/history_input.inc 和 history_range.inc 处理 Shift 连选、Ctrl 增减、跨页全选、复制完整 ID、补齐中间提交和展开列表。非连续选择不显示差异，多选时屏蔽单条历史写操作。
- core/history.cpp、local.cpp 比较范围首尾的树，在首轮预览时核对合并图中的额外及未计入提交。tests/history.cpp 和 tests/windows_history_range.inc 覆盖合并图、从空树开始、跨页、快速切换、剪贴板和明暗主题高亮。

### v0.43 Windows 检出历史提交 · implemented

- core/local.cpp 校验完整提交 ID、祖先关系和工作区快照，锁定 HEAD 与相关分支后安全检出。分离状态允许检出更早版本、返回本地分支和从当前提交新建分支。通过 HEAD 引用日志识别原分支，缺失时仍可手动切换。
- windows/history.inc、desktop.inc、picker.inc 和 clean_view.inc 提供确认、切换策略、分离状态提示和返回操作。tests/history.cpp 覆盖冲突、搁置、锁、分离状态和工作区保留。tests/windows_screens.inc 驱动真实窗口在两种主题下检出、取消、刷新、返回原分支及新建分支。

### v0.42 Windows 重置到历史提交 · implemented

- windows/desktop.inc 和 history.inc 在普通历史中预览回退数量、当前分支、目标和暂存处理，默认取消。确认后回到变更页，保留普通草稿和工作区。
- core/history.cpp 核对目标祖先关系，保护移除范围内所有远程跟踪提交与本地标签。tests/history.cpp 覆盖合并侧支、并发锁、过期预览和部分暂存。tests/windows_screens.inc 驱动明暗主题实窗，Actions 使用独立仓库复核文件、索引与 ORIG_HEAD。离线判断依赖上次抓取的引用。

### v0.41 记住备份密码 · implemented

- Windows 和 Android 首次输入一次，密码分别用 DPAPI 和 Keystore 单独保存，不放入导出档案。恢复主动尝试本机密码，核验失败后允许重输。ZIP 与 WebDAV 共用本机密码，WebDAV 登录密码单独输入。
- Linux 交互终端使用内核会话密钥环，管道保持原输入协议。tests/windows_reader.cpp 和 BackupChecks.java 验证重开、错误重试、长密码和忘记操作。

### v0.40 便携存储、跨端登录与外观 · implemented

- Windows 新安装优先使用程序旁的 MyGitHub.data，保留旧用户目录和 DPAPI。两端恢复 ZIP 或 WebDAV 档案时核对原账号 ID。Android 增加代理摘要与「验证并登录」。
- Windows 与 Android 设备码页可复制短码。core/appearance.hpp 定义 15 套明暗配色，Windows 支持 Ctrl+Shift+Y、预览与回退，Android 切换后保留账号和标签页。
- tests/windows_vault.cpp、windows_preferences.inc、windows_screens.inc、windows_signin.inc 和 DeviceChecks.java 覆盖存储路径、主题、剪贴板标记与导入身份检查。Actions 使用 Windows 临时 DPAPI 档案生成双账号 ZIP，Android 手机和平板模拟器校验密码、代理、中文备注和 Keystore 回读。跨设备仅迁移有效档案，不迁移浏览器会话。

### v0.39 第三方应用授权 · implemented

- windows/authorize.inc 支持筛选可用账号、打开默认浏览器和复制链接。Android 使用系统选择器。设备码页提示客户端连接类型，浏览器需单独配置。tests/windows_signin.inc 和 LoginChecks.java 检查账号提示、原始状态参数和当前工作区保持。第三方服务仍须提供 GitHub 授权入口，设备码授权需手动核对账号。

### v0.38 Windows 拣选到新分支 · implemented

- windows/pick_destination.inc 支持搜索无结果时新建、主动新建和返回列表。可用方向键选择起点，核对短提交 ID。支持选择普通历史的父提交、校验分支路径冲突，以及决定完成后是否切换。
- core/merge.cpp 在确认后直接从拣选结果创建本地分支。tests/history.cpp、tests/merge.cpp、tests/windows_compare.inc 检查取消、冲突、分支移动、并发创建和工作区保留。批量工作流见 v0.46。

### v0.37 多浏览器登录 · implemented

- 本仓库发行版通过 MYGH_CLIENT_ID 为 Windows 和 Android 预置应用标识。快速登录隐藏手填项并保留权限选择。Native CI 核对 EXE 与 ARM64 APK 中的配置，独立的 Verify GitHub Device Flow 仅手动请求一次设备码，不验证用户授权。
- Windows 首次设置可直接切换到 Token。设备码方式可复制公开网址，已配置回调的版本支持将单次链接粘贴到本机其他浏览器窗口。Android 通过系统选择器打开授权页面，重新验证已有档案时校验账号 ID。
- tests/windows_signin.inc 检查剪贴板内容、取消和错误状态，LoginChecks.java 在模拟器拦截选择器并向本机回调发送模拟拒绝。当前一次只发起一个网页授权。自动续期尚未接入。

### v0.37 Windows 分支比较拣选 · implemented

- windows/pick_destination.inc 将原下拉框换成可搜索的本地分支列表。历史页「落后」默认选当前分支，也可选其他已有本地分支。一次一个提交，保留原作者。v0.38 增加新建目标入口。
- core/merge.cpp 在预览与执行时校验所选提交、来源、目标和工作树状态，锁定来源并复核后写入。tests/merge.cpp、tests/windows_compare.inc 和 Actions 中的 Git 检查覆盖非顶端提交、冲突、取消与切换目标。

### v0.36 Windows 历史页内嵌分支搜索 · implemented

- windows/compare_search.inc 与 picker_list.inc 在历史侧栏原位筛选、分组和选择本地及 origin 分支，保留右侧文件预览。支持鼠标、方向键、回车、Esc 和 F1，失焦时恢复原比较。
- core/local.cpp 按当前可见提交分批计算双向计数，打开期间按提交去重。tests/merge.cpp 和 tests/windows_compare.inc 检查分叉和过期数据、空结果、点击分组、键盘选择、40 个跟踪分支的滚动计数与切换账号。比较基于已抓取的引用，远端变动仍需手动抓取。

### v0.35 Windows 双向分支比较 · implemented

- core/local.cpp 用 libgit2 分别遍历两个方向的独有提交，分页绑定分支、方向、两端提交和边界。windows/desktop.inc 复用现有合并预览与确认，core/merge.cpp 在预览时核对来源未移动。合并预检复用 PR 的内存对象库，刷新历史同时更新分支选择器。
- tests/merge.cpp 与 tests/windows_screens.inc 覆盖分叉、相同提交、远程跟踪分支、旧分页失效和取消合并。比较使用已抓取的本地引用。

### v0.34 共享登录档案、WebDAV 和 Linux CLI · implemented

- core/webdav.cpp 复用 libcurl 和 core/backup.cpp。手动上传按 ID 合并，下载不自动覆盖。WebDAV 登录和备份密码分开，服务器须支持强 ETag 才能更新已有文件。tests/webdav.py 覆盖 HTTPS 实际连接和 CLI 文件权限。第三方 WebDAV 服务兼容性待实测。
- linux/main.cpp 复用 GitHub 视图和本地 Git。支持 PAT 新建、组合账号、代理测试、加密导入导出和按 ID 查询。工作树操作只读。Windows 和 Android 显示版本并接入原生同步窗口。
- .github/workflows/native.yml 核对包清单、许可和静态链接，超过 20 MiB 的独立可执行文件使用 UPX。平台约束见 [依赖审查](docs/platforms.md)。

### v0.33 Windows 仓库和分支面板 · implemented

- 按 GitHub Desktop 对齐工具栏与展开面板的尺寸、展开状态、背景和键盘导航。Actions 已检查筛选、切换、取消、草稿保留和双主题窗口。

### v0.32 Windows 主菜单 · implemented

- windows/menu_pane.inc 用 Win32 列表框绘制六个主菜单，支持鼠标悬停切换、方向键循环、首尾定位和滚动。windows/desktop.inc 提供命令与可用状态，高对比度下共用这份列表生成系统菜单。
- tests/windows_menu.inc 和 tests/windows_screens.inc 验证鼠标命中、选中行颜色、禁用项、焦点恢复和紧凑窗口滚动。已复核两种主题的六张实图。小窗口的滚动条沿用系统配色，账号和右键菜单仍由 Windows 绘制。

### v0.31 Windows 标题栏 · implemented

- windows/title_bar.inc 和 windows/title_draw.inc 将本地菜单和窗口按钮合在 28 像素的标题栏中，欢迎页在插画上绘制窗口按钮。保留原生系统命令和高对比度启动时的系统标题栏。
- 本地工作区支持 Alt、F10、菜单访问键、方向键切换和 Esc 恢复焦点。tests/windows_title.inc 检查客户区边界、窗口按钮、顶部缩放区、菜单焦点、命令投递和最大化还原。tests/windows-ui.ps1 通过实际程序的关闭按钮验证退出。已复核双主题和紧凑窗口实图，多显示器切换仍待实机验证。

### v0.30 Windows 差异着色 · implemented

- windows/diff_syntax.inc 对 C/C++、Java、Kotlin、JS/TS、Python 和 JSON 做基础着色。windows/patch.inc 按补丁原有行号渲染，按整行测量字符位置，保留查找结果和暂存选择。复杂行退回普通文本，跨差异块的语法没有完整上下文。
- 变更、历史、搁置与本地拉取请求预览复用着色。tests/windows_reader.cpp 覆盖转义、Unicode 和新旧块注释隔离。窗口测试检查文件类型、颜色分类、制表符重排和分栏切换，已复核浅色和深色实图。

### v0.29 Windows 丢弃与恢复 · implemented

- core/discard.cpp 分别保存选中文件的工作区和暂存版本，按账号、工作区和分支隔离 Windows DPAPI 恢复记录。写入前复核内容与索引，遇到新编辑停止。
- windows/discard_menu.inc 支持从右键菜单、Delete 键和仓库菜单进入确认，逐项列出实际动作、暂存内容与筛选外文件。可在同一分支和提交下依次恢复整份文件。
- tests/windows_discard.cpp 与 tests/windows_discard.inc 验证空仓库、暂存与工作区版本、部分失败回滚、同名文件保护、连续恢复和筛选范围。Actions 使用独立 Git 命令复核结果，已检查两种主题的单选、多选、全部丢弃和恢复实图。

### v0.28 Windows 忽略规则 · implemented

- windows/ignore_menu.inc 从变更列表的右键菜单进入文件、文件夹和扩展名规则预览。多选排除 .gitignore，保留可见顺序。
- core/ignore.cpp 复核变更路径、工作区和用户确认的规则，保留既有 UTF-8 内容及换行方式。已跟踪文件、索引和提交历史保持不变。
- tests/windows_ignore.inc 操作原生菜单和对话框，检查短规则与长列表的滚动。tests/windows_ignore.cpp 覆盖文件占用、硬链接、删除、无效编码和暂存区变化。Actions 用 git check-ignore 核对临时仓库，双主题实图已复核。

### v0.27 Windows 变更列表 · implemented

- windows/change_input.inc 将高亮行与勾选范围分开，支持 Ctrl、Shift、Ctrl+A 和 Esc。windows/file_menu.inc 按可见顺序复制选中路径，合并同一路径的暂存与工作区条目。
- windows/desktop.inc 对选中行批量勾选或取消，保留筛选外的提交选择。tests/windows_filter.inc 覆盖键盘、鼠标、剪贴板、混合暂存状态及预览切换。
- windows/path_label.inc 按实际字体宽度省略长路径，保留可见字符的匹配高亮。差异标题为行数预留空间，列表为暂存和工作区文字预留空间。tests/windows_paths.inc 验证 Unicode 显示、拖动分隔线后的宽度、重复路径与右键定位。

### v0.26 Windows 提交区 · implemented

- windows/desktop.inc 对单一勾选文件显示摘要建议，视图筛选不改变实际提交范围。windows/layout.inc 调整说明、共同作者与提交按钮，摘要超过 50 个字符时仅提示。
- windows/commit_message.inc 管理共同作者，保留已有签署行并将新增署名附在 Git 提交说明末尾。摘要旁的头像显示当前 Git 身份、配置来源和账号，允许直接进入 Git 选项。
- tests/windows_reader.cpp 检查摘要、邮箱和署名。tests/windows_commit.inc 操作原生对话框，覆盖重复邮箱、取消、账号与分支切换、修改最近提交、窄窗口和本地提交。Actions 在临时仓库用 Git 核对中文路径、摘要、主作者及两条共同作者署名。

### v0.25 Windows 外部工具与工作区 · implemented

- windows/integrations.hpp 从常见安装目录查找编辑器，使用绝对路径启动应用。外部编辑器只收到目标路径。系统终端通过工作目录定位仓库，不解析仓库名为命令。
- windows/preferences.hpp 将编辑器和终端选择保存在本机 DPAPI 选项中，兼容没有这些字段的旧记录。tests/windows_integrations.cpp 验证真实子进程的 Unicode 参数、含空格路径、盘符根目录和不可用程序。
- windows/external_tools.inc 接入集成选项、默认和单次编辑器、终端、仓库和文件菜单。tests/windows_tools.inc 使用虚构程序验证取消、缺失文件、快捷键和从外部应用返回原变更页后的刷新。
- windows/clean_view.inc 绘制顶部对齐的空工作区。上方按分支状态显示建议，下方提供编辑器、资源管理器和 GitHub 入口。tests/windows_screens.inc 覆盖双主题、820 × 530 窗口和差异行选择快捷键。

### v0.24 Windows 本地仓库管理 · implemented

- core/local.cpp 提供只读的仓库根目录检查，区分普通文件夹、子目录、裸仓库和不可用路径。tests/local.cpp 验证检查不会创建仓库。
- windows/repositories.hpp 将账号的完整仓库列表与最近记录分开，兼容 v0.23 的 DPAPI 文件。tests/windows_vault.cpp 覆盖迁移、跨账号隔离、移动路径和损坏记录。
- windows/picker_list.inc 和 windows/repository_actions.inc 采用单行分组、顶部添加菜单、悬停提示及右键操作。可按路径、别名或远程名称查询。移除仅影响当前账号的本地记录。tests/windows_library.inc 验证别名、筛选、清空最近记录与移除后磁盘文件保留。
- windows/add_local.inc 在后台检查路径，并丢弃编辑前的旧结果。普通文件夹需单独确认和复核后才会初始化。已记录的仓库可以重试或重新定位，成功读取新位置后沿用原别名。tests/windows_add_local.inc 驱动真实窗口进行检查。

### v0.23 Windows 克隆仓库与官网登录 · implemented

- core/views.cpp 从当前账号分页读取仓库、私有状态、派生和归档标记。仅允许规范的 owner/repo 名称进入 Git 传输，不采用列表返回的克隆地址。
- core/new_repository.cpp 和 core/remote.cpp 在同级临时目录完成克隆，关闭 Git 句柄后再移动，避免覆盖传输期间出现的同名目录。tests/new_repository.cpp、tests/remote.cpp 和 tests/proxies.py 检查中断、目录冲突和两类代理下的仓库隔离。
- windows/clone.inc 和 windows/clone_progress_view.inc 支持 GitHub 与 URL 两页、分组筛选、独立路径、所选账号及代理和失败重试。进度条按 libgit2 的对象和文件计数分别显示各阶段完成度。tests/windows_clone.inc 在真实窗口验证匿名克隆、取消、键盘重试和双主题进度。
- windows/signin.inc 在首次登录页接收公开 Client ID，保留代理、Token 和 SSH 入口。tests/windows_signin.inc 检查登录设置、权限传递和重新授权时的账号核对。

### v0.22 Windows 选项 · implemented

- core/new_repository.cpp 和 core/local.cpp 对新建目录、模板预览和已有目录初始化使用相同的初始分支校验。tests/new_repository.cpp 覆盖多级分支、无效引用、首次提交与未提交目录。
- windows/preferences.inc 提供账号、Git、外观和网络页，v0.25 增加集成页。Ctrl+, 打开选项，网络测试只读取所选账号的连接参数。浅色、深色和系统主题可预览并撤销。
- windows/preferences.hpp 使用独立的 DPAPI 文件存放本机选项。提交身份和初始分支按账号隔离，制表符宽度、默认分栏和历史日期格式由本机用户共享。设置不写入全局 Git 配置或账号备份。
- tests/windows_preferences.inc 与 tests/windows_vault.cpp 检查快捷键、双主题、逐行选择、账号切换、存储损坏及并发保存。后续补充自选日期格式。

### v0.21 Windows 发布仓库与设备码登录 · implemented

- windows/main.cpp 将设备码登录分为权限设置和官网验证，显示剩余时间，过期后清除设备码并恢复输入。tests/windows_screens.inc 使用合成响应检查步骤切换和重试。
- core/remote.cpp、core/network.cpp 核对登录身份、目标所有者、可见性和本地状态，按账号代理创建空仓库并尝试首次推送。未确认创建时不会向同名仓库推送。
- tests/remote.cpp 与 tests/proxies.py 使用模拟 GitHub API 和临时 Git 服务，复核个人、组织、远程冲突及部分成功。windows/publish.inc 提供账号、组织、可见性和首次推送确认，tests/windows_new_repository.inc 从工作区打开表单并验证切换账号和取消。

### v0.20 Windows 新建本地仓库 · implemented

- windows/new_repository.inc 提供原生新建窗口。欢迎页、文件菜单、仓库选择器和 Ctrl+N 均可进入。使用异步路径预览，提示嵌套仓库，确认后打开工作区并按账号保存最近记录。
- core/new_repository.cpp 在同级临时目录写入 .gitattributes、可选 README、七种忽略规则之一和 MIT 或 ISC 许可证。可核对并创建首次提交，也可保留未提交文件。目标必须尚不存在，不自动配置远程或发布。
- tests/new_repository.cpp 和 tests/windows_new_repository.inc 覆盖中文路径、并发创建、签名要求、身份及同名冲突改名重试。Actions 使用 Git 独立复查创建结果。

### v0.19 Windows 创建 PR 前预览 · implemented

- core/pull_preview.cpp 按已抓取的 origin 分支和当前 HEAD 计算共同祖先、提交数与本地合并状态。core/local.cpp 复用文件差异与统计，tests/pull_preview.cpp 核对分叉、过期引用、脏工作区及内存合并。
- windows/pull_preview.inc 通过 Ctrl+Alt+P 打开可调整大小的窗口，搜索远程目标、浏览文件、切换分栏及空白选项。切换文件或目标分支时合并排队请求，创建前重新核对来源、提交及跟踪分支。暂不计算跨 fork 的比较结果。
- windows/desktop.inc、layout.inc 和 local_draw.inc 在工作区没有本地更改时按搁置、同步和预览状态提供建议。tests/windows_preview.inc 使用临时分支验证原生控件和取消路径。

### v0.18 Windows PR 检查和快速预览 · implemented

- core/checks.cpp 通过 GraphQL 按当前仓库和提交 ID 批量读取检查。tests/core.cpp、tests/proxies.py 与 Actions 核对真实提交、部分失败、两种代理和返回顺序。汇总采用 GitHub 的结论，明细最多显示 12 项。
- windows/pull_quick.inc 使用不激活的原生预览窗口，支持悬停、F1 和 Esc。windows/pull_checks.inc 按选择器生命周期缓存，翻页后直接打开详情会等待上一批完成，再补查所选提交。F5 丢弃旧结果。暂无后台持续刷新。
- windows/picker.inc 和 pull_list.inc 区分筛选无结果、加载失败、默认分支和已同步分支。Ctrl+R 仅打开浏览器比较页。tests/windows_pulls.inc 覆盖预览焦点、延迟结果、分支名编码及未推送分支。

### v0.17 Android 首页 · implemented

- MainActivity.java 和 HomePanel.java 改为单行工具栏、彩色工作入口、按账号分组的置顶和最近仓库。平板的仓库栏独立滚动，首页加号复用现有 Issue 编辑和二次确认。
- DeviceChecks.java 只在临时模拟器绘制虚构账号首页，核对仓库归属、账号切换、输入校验与窗口保护。GitHub Mobile 的 Discussions、Projects 和官方验证推送尚未实现。

### v0.17 Windows 拉取请求检出 · implemented

- core/views.cpp 和 core/network.cpp 分页读取当前仓库开放的 PR。core/remote.cpp 只从已核对的 GitHub HTTPS origin 抓取指定 PR，检查 Git 公布的目标和 REST 返回的最新状态。core/local.cpp 复核缓存引用和工作区后再创建本地审查分支。
- tests/proxies.py 和 tests/remote.cpp 通过两种代理使用独立 Git 仓库验证 fork、过期提交、关闭、同名分支与本地更改。
- windows/pull_list.inc 和 pull_dialog.inc 按需加载、分页去重、筛选并预览说明。tests/windows_pulls.inc 验证后台返回、重试、分支名校验和取消。暂不支持新工作树或跟踪贡献者远程。

### v0.16 Windows 仓库与分支选择器 · implemented

- windows/main.cpp 区分首次设置和已配置的 GitHub 官网登录。设备码窗口复用核心的 Client ID 格式校验，tests/windows_screens.inc 核对缺失和非法输入不会发起请求。
- windows/picker.inc 和 picker_list.inc 按默认、最近、本地与远程分组。筛选保留原始下标，键盘跳过组标题。没有匹配分支时按 Enter 预填名称，仍需确认创建。
- core/local.cpp 按需读取本地 HEAD 日志和分支提交时间，切换前复核所选目标。windows/main.cpp 在已有的账号独立加密记录中保存最近仓库的所有者。没有可识别的 GitHub origin 时归入本地仓库。超过 7 个仓库时另列最近的 3 个非当前仓库，筛选后去重。
- tests/windows_picker.inc 覆盖筛选、同名仓库、鼠标空白区域、取消创建和明暗主题。

### v0.15 Windows 历史摘要与列表焦点 · implemented

- core/local.cpp 按需计算相对第一父提交的完整增删行数。windows/desktop.inc 复用当前提交的统计，单文件预览可分别忽略空白。超过读取预算时只显示文件数，仍可查看选中的文件。
- windows/local_draw.inc 区分提交与文件的统计、焦点与选中状态、文件名与目录。tests/local.cpp 覆盖首个提交、跨文件汇总、纯空白与大文件，tests/windows_screens.inc 在两栏间移动焦点并核对截图像素。
- windows/list_tips.inc 为鼠标悬停和 F1 共用原生提示。历史列表 Ctrl+C 复制完整提交 ID。切换提交立即更新复制目标，测试在连续切换且旧预览尚未返回时核对剪贴板。

### v0.14 登录、账号恢复与网络 · implemented

- windows/welcome.inc 与 dialogs.inc 重新布局首次登录、网络与本地仓库入口。账号密码由 GitHub 官网验证，Token 和 SSH 使用独立表单。windows/vault.hpp 单独加密保存上次选择的 ID，tests/windows_vault.cpp 覆盖档案顺序变化、缺失和损坏。
- core/network.cpp 提供匿名网络测试。tests/core.cpp 与 tests/proxies.py 核对 HTTP 和 SOCKS5 下的探测请求不带 GitHub 令牌。登录网页仍使用系统浏览器网络。
- Android 使用系统矢量图标，长按「我的」打开账号切换器。DeviceChecks.java 验证两个账号的独立标签、仓库和重新打开时的身份。官方 GitHub Mobile 的推送验证不在第三方客户端范围内。

### v0.14 Windows 工作区栏宽 · implemented

- windows/panes.inc 与 windows/layout.inc 分别记住侧栏、历史和搁置文件栏的宽度。支持拖动、双击重置和 Ctrl+8、Ctrl+9。tests/windows_panes.inc 在临时注册表项中检查窄窗口恢复、拖动取消和偏好读写。

### v0.14 Windows 变更筛选 · implemented

- windows/change_filter.inc 建立可见行与原始变更的一一映射。按路径、勾选状态、变更类型和暂存状态筛选。windows/desktop.inc 保留筛选外的选择，确认提交时标记隐藏文件。
- tests/windows_filter.inc 覆盖快速筛选、中文路径、按行选择、筛选后暂存和提交复核。工作流 `.github/workflows/native.yml` 独立核对提交树、索引与磁盘内容。

### v0.13 Windows 图片差异与文件菜单 · implemented

- windows/file_menu.inc 在变更、历史和搁置的文件列表中提供路径复制与资源管理器定位。tests/windows_file_menu.inc 核对删除状态、菜单与剪贴板。
- core/image_diff.cpp 只为当前所选差异读取图片。历史和搁置从 Git 对象库读取，工作区与索引分开取值。tests/images.cpp 使用不同的 BMP 内容验证新增、修改、删除、部分暂存、历史、搁置和大文件回退。
- windows/image_decode.inc 在工作线程通过系统 WIC 解码第一帧。windows/image_draw.inc 提供并排、滑动、叠加、差值四种模式和透明背景。tests/windows_images.inc 使用临时 PNG 仓库验证按键、拖动、缩放和历史预览。tests/windows_screens.inc 核对实际窗口截图的像素。
- 每个版本上限 16 MiB，单边最多 8192 像素且不超过 1200 万像素。PNG、JPEG、BMP、GIF、TIFF、ICO 已有解码样本。WebP、AVIF、DDS 依赖系统解码器。

### v0.12 Windows 历史标签 · implemented

- core/tags.cpp 支持列出指向提交的本地标签、创建轻量和附注标签、核对对象后删除本地引用。core/remote.cpp 通过账号独立的 HTTPS 传输单独发布指定标签，禁止覆盖远程已有同名标签。tests/history.cpp 与 tests/remote.cpp 覆盖标签保护、重建同名附注和远程拒绝。
- windows/tags.inc 和 desktop.inc 在历史记录中提供标签徽章、创建、查看、复制、发布和本地删除。tests/windows_screens.inc 覆盖输入校验、取消、提交保护、刷新、分页和账号代理提示。tests/proxies.py 在临时远程仓库核对附注对象和轻量标签。
- 打开标签时异步核对对象，显示附注作者和最多 16 KiB 的正文。一个提交关联多个标签时可切换查看、复制全部名称，或只删除选中的本地标签。回归覆盖多标签、打包引用、过期选择和中文截断边界。

### v0.11 Windows 差异显示 · implemented

- core/local.cpp 和 core/stash.cpp 提供忽略空白的只读预览。过滤时不返回可写行号和块编号，拒绝用过滤请求修改索引或提交，tests/lines.cpp 覆盖工作区、暂存区、历史和搁置。
- windows/diff_rows.inc 将统一与分栏视图映射到原始补丁，支持逐侧选行、查找和命中定位。tests/windows_screens.inc 和 Native CI 通过真实控件选择替换行，并用 Git 核对暂存内容。

### v0.11 Windows 按行暂存与提交 · implemented

- core/lines.cpp 通过 libgit2 的原始行号和补丁字节生成所选内容，core/local.cpp 提供按行暂存、撤回与部分提交。tests/lines.cpp 覆盖多块、末行、换行符、增删和过期补丁。windows/patch.inc、line_input.inc、desktop.inc 支持拖选、键盘、文件半选与提交确认。部分暂存路径的工作区行需要先暂存，避免覆盖已有索引内容。待暂存的工作区行与待提交的索引行分别记录，索引变化时清空待暂存选择。

### v0.10 Windows 从历史创建分支 · implemented

- 在 windows/desktop.inc 的提交菜单选择起点，core/local.cpp 核对可达性并复用安全检出与搁置逻辑。不会移动原分支或创建远程分支。tests/history.cpp 与 tests/windows_screens.inc 覆盖无关提交、同名分支、搁置、取消和工作区文件。

### v0.10 Windows 历史浏览 · implemented

- core/local.cpp、windows/desktop.inc 支持按 100 条继续读取历史与分支比较。独立后台任务校验分页位置和界面代次，避免混入其他分支或账号的结果。说明区按需展示原始提交信息和完整 ID，文件栏可拖动。tests/windows_screens.inc 使用 205 条提交检查分页、过期结果与原生控件。深分页仍需重新遍历前缀。

### v0.10 Windows 提交历史操作 · implemented

- core/history.cpp 保护已打标签和能从远程跟踪引用到达的提交，撤销时保留工作区及已有暂存版本。core/merge.cpp 通过内存索引预览拣选与还原，复用三方冲突处理。tests/history.cpp 使用临时仓库检查身份、目标分支、首次提交和部分暂存。windows/desktop.inc、history.inc 通过历史菜单与最近提交栏接入。修改最近提交保留原作者、全部父提交和未选中的暂存内容，支持只修改说明。已签名提交不提供修改入口。

### v0.9 Windows 分支管理 · implemented

- core/local.cpp、windows/desktop.inc 和 picker.inc 增加当前分支重命名、已合并分支删除和实时名称检查。使用 libgit2 保留提交和索引，删除前核对分支提交、可达性、搁置和工作区占用。只操作本地分支。Windows Actions 验证重命名后的草稿、远程引用与提交关系。

### v0.9 Windows 搁置、切换和合并 · implemented

- core/stash.cpp、windows/stash.inc 和 desktop.inc 可在切换时携带本地更改或留在原分支。按分支浏览多条记录和每个文件的差异，恢复前预检暂存、工作区和同名文件，丢弃需再次确认。tests/stash.cpp 覆盖多条记录、过期对象、脏工作区和分支前进。
- core/merge.cpp、windows/merge.inc 支持预览本地或 origin 跟踪分支、快进、双亲和压缩合并。Rich Edit 处理可编辑的三方文本，逐文件选择版本，最终确认后写入。tests/merge.cpp 与 tests/windows_screens.inc 覆盖二进制、删除、签名限制和原生窗口取消、编辑、确认。尚不接管其他工具已写入的冲突索引。

### v0.8 Windows Git 同步与分块暂存 · implemented

- core/git_http.cpp、core/remote.cpp 使用 libgit2 Smart Transport 和每次请求独立的 libcurl 连接，沿用账号直连、HTTP、SOCKS5 策略。windows/sync.inc、desktop.inc 接入克隆、抓取、快进拉取、同名分支推送、进度与取消。复核推送账号、目标和提交。仅支持 GitHub HTTPS origin，原有 SSH 档案保持只读。
- core/local.cpp、windows/patch.inc、picker.inc 支持创建本地跟踪分支、对已修改文本按块暂存和反向撤回。写入前核对差异与索引。tests/local.cpp、remote.cpp、proxies.py、windows_screens.inc 覆盖临时仓库、代理隔离、拒绝路径和原生控件。真实账号远程写入仍需在测试仓库验收。

### v0.7 GitHub Desktop 交互对齐 · implemented

- 逐项复查本地变更、提交和历史。core/local.cpp 新增按选择构造提交树、保留未勾选的暂存项、分支比较、历史按文件预览。tests/local.cpp 验证部分暂存、删除、新文件与选定提交。Win32 使用文件勾选、三栏历史和可搜索的仓库与分支选择器，支持拖放目录、干净工作区快捷操作和按账号、仓库、分支保留本次会话的提交草稿。按账号在本机加密记住最近仓库。

### v0.6 Win32 本地 Git 工作区 · implemented

- 参照 GitHub Desktop 的工作流，core/local.cpp 通过 libgit2 初始化或打开本地仓库、查看按文件划分的差异和最近 100 次提交、暂存与取消暂存、提交暂存区、切换干净工作区的本地分支。tests/local.cpp 使用临时仓库覆盖首次提交、部分暂存、过期快照和分支切换。
- Windows 端已接入仓库菜单、本地分支创建与切换、变更和历史双栏、虚拟列表差异、核对暂存清单和本次提交身份、独立欢迎页、账号和代理双栏设置。已补充 SSH 提交签名，钩子仍待实现，变基见 v0.50。

### v0.5 协作与在线编辑 · implemented

- 共享核心和双端界面已实现 PR 行内评论、按分支编辑和新建文本文件、手动触发 Actions、参与筛选与本页批量已读。Android OperationForm 和 Windows compose.inc 复用账号确认，按分支、提交、路径和评论行隔离草稿。模拟 API 验证写入及冲突处理。
- 账号与仓库加入本地识别图标，保持浏览时不向额外的图片服务发出请求。

### v0.4 仓库阅读与操作 · implemented

- 共享核心使用固定版本的 MD4C 生成原生文字样式，保留源码。仓库概览附带可选的 README，缺失时仍可浏览仓库。新增 Star、Watch、Fork 及 Release 附件接口。下载沿用账号代理，跨域请求匿名，核对大小和可用的 SHA-256。
- Android 首页按账号加密保存置顶和最近八个仓库，仓库内可切换栏目。SourceView 保留软换行对应的原始行号，提供查找、跳转和复制。附件通过应用私有临时文件完成校验后写入系统文档。
- Windows 使用独立的 DPAPI 记录保存首页，Rich Edit 原生渲染文档，支持切换源码、查找、跳转、复制、拖动分栏与键盘操作。附件使用独占临时文件，校验通过后移动至新路径。两端保留仓库操作的账号确认。

### v0.3 账号管理与可靠性 · implemented

- 两端按记录加载本地账号。异常记录跳过并提示，同 ID 重新验证并保存时保留原密文。PR 文件列表加载前后复核提交，换版本时需要重新查看。加载列表不代表逐行审查完成。
- Android Workspace 按账号保留各栏目位置、编辑草稿和阅读上下文，生命周期限定在当前进程的界面重建。登录和文件选择中断时仍可能需要重试。
- 两端均已增加分组筛选、备注搜索和独立代理库。代理测试请求 GitHub 公共接口，不附加账号令牌。应用配置时复制代理字段，后续修改模板不影响现有账号。Windows 使用 directory.inc 的原生弹窗和单独的 DPAPI 目录，Android 使用 AccountPicker、ProxyLibrary 和独立的加密存储。独立模板不随账号备份导出。

### 账号、代理和连通性 · implemented

- 账号独立保存、编辑、删除和切换。core/network.cpp 显式配置每次请求的凭据、直连或 HTTP / SOCKS5 代理，验证账号 ID 与连接耗时。
- windows/vault.hpp 和 android/app 下的 Vault.java 分别使用 DPAPI 和 Keystore。隔离边界为应用内档案。后续完善凭据失效提示和 Windows 密钥库异常恢复。

### OAuth 与其他应用授权 · implemented

- core/login.cpp、core/network.cpp 和两端首页支持 GitHub 官网授权、PKCE S256、一次性回环回调与自动身份核验。公开 Client ID 和可信服务地址由构建配置注入，应用密钥仅存于独立的 oauth-service。完成后 Android 请求唤起应用，Windows 请求窗口焦点。操作系统可能要求手动切回。
- 未绑定换码服务时使用 Device Flow，保留手动填写公开 Client ID 的入口。自动回调的生产部署与真实账号联调待完成。
- 第三方授权支持选择账号和官方网页确认，设备码由用户在 GitHub 输入。系统浏览器独立于本机账号会话。后续以自有 OAuth App 进行真机授权回归。

### SSH 仓库与加密导出 · implemented

- 两端默认以 GitHub 官网作为账号密码入口，继续支持 PAT。SSH 是独立的只读 Git 仓库档案，支持手选私钥、解锁口令和 OpenSSH 用户证书。core/ssh.cpp 使用账号代理连接固定 GitHub 主机，核对 Ed25519 主机指纹，读取分支及提交 ID。SSH 档案不参与 API 或网页授权。
- core/backup.cpp 通过 libzip 在内存中生成 AES-256 ZIP。两端在用户指定或复用备份密码后，通过系统文件选择器导出本应用保存的所有档案。敏感数据包括令牌、代理密码、私钥和口令。无固定密码，不采集 GitHub 网页密码。两端可选择自有 ZIP 中的单个档案，跳过重复账号，保存前重新核验身份。
- tests/backup.cpp 和 tests/ssh_server.py 验证模拟档案备份、错误密码、回环 SSH 服务和两类代理。实际 GitHub 组织签发证书的联调仍待验证。

### 仓库与协作 · in progress

- core/views.cpp 生成两端列表和导航，支持仓库、收藏、搜索、文件校验、提交、通知、Issues、PR、Actions 和 Release 查询。可确认身份后新建 Issue。
- 共享核心支持分支切换、README 与文件预览（512 KiB）、通知跳转、回复、状态、追加标签与负责人、PR 变更及审查、合并和 Actions 任务与日志。写操作会复核当前 GitHub 身份。两端均已接入，真实写入仍待用户在测试仓库验收。

### 移动端导航 · implemented

- Android 原生四栏导航、账号独立历史、浅色与深色外观、平板双栏、离线 Markdown 基础排版与代码、差异着色。切换账号及 Activity 配置重建保留导航与草稿。进程退出后清空。

### Android 文件浏览 · implemented

- FilePane 使用系统 ListView 回收行控件，支持在已加载目录内按名称筛选。Workspace 分开保存目录位置与文档阅读位置。GitHub Contents API 仍有单目录返回上限。

## 后续功能

- deferred · [macOS](macos/README.md) 预留 mygh、Keychain、文件权限和界面接入边界，暂不构建。

- planned · 增加行内评论回复、Actions 参数表单与 Release 发布。写操作需绑定目标账号、显式确认并处理权限不足。
- planned · 增加更多远程配置选项。Android 接入工作区前需验证存储权限和文件系统语义。
- in progress · 主分支具备 Android 条件签名步骤和递增版本号，尚未配置正式密钥。Windows 主窗口已支持启动时读取系统配色和按账号保留导航，后续完善弹窗配色。

## 技术原则

优先使用系统控件与成熟依赖。网络和凭据不依赖全局登录账号。会话不写日志。浏览器授权必须由用户核对最终身份。三端源码和构建工作流位于同一仓库。

## 交付计划

通过 GitHub Actions 验证核心、Linux 静态 CLI、Win32、Android ARM64 包及 x86_64 模拟器。版本标签触发 release.yml，复用同一提交验证成功的主分支构建。GitHub Releases 提供免登录固定下载地址，附上 Android 签名说明、依赖许可和 SHA-256 校验文件。

## 更新记录

- 2027-01-01 v0.176.0 Windows 新建分支可预选并筛选起点，修正同名本地和远程跟踪分支创建工作树时的来源。
- 2027-01-01 v0.175.0 Windows 支持按账号置顶仓库和调整顺序，分支搜索显示来源，切换前保护修改中的提交说明。
- 2027-01-01 v0.174.0 Windows 可跨当前分支的搁置记录查找文件，丢弃前显示整条记录涉及的更改。

- 2027-01-01 v0.173.0 Windows 切换受阻时列出文件，支持复制相对路径和确认后搁置全部更改再继续。恢复预检受阻时保留当前搁置差异。
- 2027-01-01 v0.172.0 Windows 增加外部拣选冲突详情与批量剩余队列。保存时重新核对预览对应的工作树与 Git 状态，冲突清零后提供继续命令。
- 2027-01-01 v0.171.0 Windows 在工具栏下方展示冲突数量与操作结果，支持查看冲突并核对变基撤销，修复分支名二次截断和同路径替换工作树后沿用旧撤销记录的问题。
- 2027-01-01 v0.170.0 Windows 工具栏显示检出目标和进度，切换结束后核对当前分支，修复 HEAD 写入失败时的文件恢复。
- 2027-01-01 v0.169.0 Windows 为拣选、压缩、重排增加结果横幅，支持确认后撤销整批拣选。
- 2026-12-31 v0.168.0 Windows 支持将历史提交直接拖到新分支，选择起点并预览后创建。
- 2026-12-31 v0.167.0 Windows 可一次编辑多个档案的提交姓名和邮箱，支持按档案填入隐私邮箱和定位无效输入。
- 2026-12-31 v0.166.0 Windows 支持从账号菜单批量管理本地仓库，在独立核对页检查所有新增与移除项。
- 2026-12-31 v0.165.0 Windows 支持从资源管理器拖入多个仓库，显示跳过原因并在确认后打开首个有效工作区。
- 2026-12-31 v0.164.0 Windows 支持从历史或搁置直接回到提交摘要，切页时恢复变更文件及列表焦点。

- 2026-12-31 v0.163.1 Windows 重开编辑菜单时按最终行高判断是否需要滚动条，修复历史菜单的命令文字被截断。

- 2026-12-31 v0.163.0 Windows 编辑菜单补齐文件路径、提交选择和差异查找，增加 Ctrl+Alt+C 复制完整路径。

- 2026-12-31 v0.162.0 Windows 提交摘要和说明支持多步撤销与重做，编辑菜单按焦点和选区启用命令。

- 2026-12-31 v0.161.0 Windows 提交区可记住当前账号常用的英文词，支持在本机词典中筛选、添加和移除。

- 2026-12-31 v0.160.0 Windows 可按完整用户名在线查找共同作者，预览隐私邮箱后添加。
- 2026-12-31 v0.159.1 改善差异区与提交补全列表中的组合表情显示，保留原文位置与复制结果。

- 2026-12-31 v0.159.0 优化差异代码的长行拖选、按词选择和常见组合字符复制。

- 2026-12-31 v0.158.0 在 Windows 提交说明中查看用户、复制链接地址和核对 HTTPS 网址。

- 2026-12-31 v0.157.1 修正长文本筛选时末尾命中被截短的问题，工作树和窄侧栏直接展示匹配内容。
- 2026-12-31 v0.157.0 Windows 拉取请求可按命中字段查看高亮、连续预览和操作当前请求，列表显示目标仓库和本地化时间。
- 2026-12-31 v0.156.0 Windows 仓库列表可显示命中的路径或远程名称，工具栏面板增加清空筛选按钮和分层 Esc 操作。
- 2026-12-31 v0.155.0 Windows 差异正文可右键或按 Ctrl+Shift+Insert 复制 GitHub 行链接，支持修改前后版本和连续多行。
- 2026-12-31 v0.154.0 Windows 变更页可单独清空路径，空结果时可按预计条数放宽一项筛选。
- 2026-12-31 v0.153.0 Windows 差异支持选中代码定位查找，按 Ctrl+F3 或 Ctrl+Shift+F3 跳转。
- 2026-12-31 v0.152.0 Windows 历史摘要支持自适应分行、按钮提示及展开后复制统计和标签。
- 2026-12-31 v0.151.0 Windows 支持直接复制历史标题、打开引用和核对作者日期。
- 2026-12-31 v0.150.0 Windows 增加待发布标签标记、逐个发布入口和抓取后的状态核对。
- 2026-12-31 v0.149.0 Windows 支持在当前历史和分支比较中查找并定位提交。
- 2026-12-31 v0.148.0 Windows 工作树列表支持查看本地改动、搜索提交号、复制分支名和 SHA。
- 2026-12-31 v0.147.0 Windows 可从仓库右键菜单预选账号，核对署名和工作目录后切换。
- 2026-12-31 v0.146.0 Windows 支持沿用已有标签名称，改进历史列表多标签提示和标签确认窗口。
- 2026-12-31 v0.145.0 Windows 历史菜单支持按标签名称查看、复制、发布和删除本地引用。
- 2026-12-31 v0.144.0 Windows 支持从缺失仓库的修复窗口重新克隆原 GitHub 来源，保留别名与贡献目标。
- 2026-12-31 v0.143.0 Windows 支持从仓库列表指定账号打开所选目录或工作树，保留原账号的草稿与仓库记录。
- 2026-12-31 v0.142.0 Windows 五种差异视图共用文件标题栏，支持状态图标、完整路径提示、复制和右键菜单。

- 2026-12-31 v0.141.0 Windows 下拉框跟随明暗主题，账号按原始分组名筛选，新增未分组入口、组内数量和筛选时保留选中项。

- 2026-12-31 v0.140.0 Windows 列表与多行文本滚动条支持主题色、悬停加宽和高对比度回退。
- 2026-12-31 v0.139.0 Windows 新建工作树可模糊搜索、滚动和补全本地与远程分支。
- 2026-12-31 v0.138.0 Windows 仓库列表可查看和新建所选仓库的工作树，支持筛选后直接使用快捷键。
- 2026-12-31 v0.137.0 Windows 可从列表直接编辑其他仓库的设置，工具栏仓库按钮增加上下文菜单。
- 2026-12-31 v0.136.0 Windows 支持聚焦工具栏 PR 编号、查看状态及复制链接，避免为已知开放请求重复推荐创建。
- 2026-12-30 v0.135.0 Windows 新增拉取请求建议下拉菜单，改善窄窗口和大字号排版，区分本机代理无监听与无法核对地址。
- 2026-12-30 v0.134.0 Windows 可从本地只读 API 一键分配代理，支持保留节点、分散出口和复用端口。
- 2026-12-30 v0.134.0 Windows 最近提交栏适配较大字号和窄侧栏，支持查看摘要和跳转历史。
- 2026-12-30 v0.133.0 Windows 支持用 F7 逐处审阅当前差异，Tab 可定位修改组和折叠行。
- 2026-12-30 v0.132.0 Windows 支持从旧行号跨栏拖到新行号，预览将勾选的行并可在松开前取消。
- 2026-12-30 v0.131.0 Windows 查找可提示折叠区中的匹配，展开全文后支持恢复先前的展开范围和阅读位置。
- 2026-12-30 v0.130.0 Windows 提交按钮展示不可用原因、当前操作和长分支名提示。

- 2026-12-30 v0.129.0 Windows 提交摘要和说明支持英文拼写建议、键盘定位和本机开关。

- 2026-12-30 v0.128.0 Windows 增加提交邮箱与当前账号不匹配提醒，支持单次填入隐私邮箱及按账号保存。
- 2026-12-30 v0.127.0 Windows 完善 PR 和同步文件操作、独立栏宽、多选菜单及系统默认应用入口。
- 2026-12-30 v0.126.0 Windows 增加二进制文件体积对照、路径复制和资源管理器定位。
- 2026-12-30 v0.125.0 Windows 直接标出差异中的隐藏方向字符，点击提示条逐处核对，保留原文和 Git 行选择。

- 2026-12-30 v0.124.0 Windows 新增「选项 → 提示」，支持按账号设置分支切换方式和摘要长度提醒。

- 2026-12-30 v0.123.0 Windows 支持 Go 和 Rust 差异着色，修正跨折叠区和分栏的注释与字符串颜色，可在差异选项关闭着色。
- 2026-12-30 v0.122.0 Windows 分支列表可预览最新提交，直接比较所选分支并保留工作区。
- 2026-12-30 v0.121.0 Windows 变更筛选支持明暗主题面板，组合条件保留路径框宽度，空结果显示正在使用的条件。
- 2026-12-30 v0.120.0 Windows 新建和克隆可按账号复用最近位置，目标重名时可选用建议名称。
- 2026-12-30 v0.119.0 Windows 仓库详情分项显示别名、路径和跟踪状态，按 F1 后可用方向键连续查看。
- 2026-12-30 v0.118.0 Windows 高级页可关闭仓库列表自动检查，按 F5 单独检查选中仓库。
- 2026-12-30 v0.117.0 Windows 历史记录支持提交说明预览、整栏阅读及复制，返回后恢复差异选择。
- 2026-12-30 v0.116.0 Windows 增加辅助功能页，可切换下划线和勾选标记，在展开的提交说明里打开议题引用。
- 2026-12-30 v0.115.0 Windows 切换文件时短暂保留只读画面，慢速预览显示加载提示。
- 2026-12-30 v0.114.0 Windows 可按账号和工作树开启提交后推送，确认时可仅提交到本地。
- 2026-12-30 v0.113.0 Windows 可从提交框选择追加 Signed-off-by 和一次性允许空提交。
- 2026-12-30 v0.112.0 Windows 仓库设置可按账号和工作树开启定时抓取，默认关闭。
- 2026-12-30 v0.111.0 Windows 返回历史记录、刷新或抓取后保留分页内的选中提交、文件和滚动位置。
- 2026-12-30 v0.110.0 Windows 从其他应用返回时自动刷新变更和历史，按路径、暂存状态和提交 ID 恢复选择。
- 2026-12-30 v0.109.0 Windows 可在重启时恢复上次打开的本地仓库或工作树，支持关闭和失效回退。
- 2026-12-30 v0.108.0 Windows 加入离线快捷键帮助、分支网页比较、丢弃全部的快捷键和视图菜单入口。
- 2026-12-30 v0.107.0 Windows 支持工作区缩放、恢复比例和分栏同步调整。
- 2026-12-30 v0.106.0 Windows 支持 F11 全屏、临时菜单和恢复窗口位置。
- 2026-12-30 v0.105.0 Windows 新增从默认分支更新，支持异名跟踪、远程缓存和 Fork 直接上游。
- 2026-12-30 v0.104.0 Windows 支持按连续增删行勾选、按组丢弃和就近恢复空白显示。
- 2026-12-30 v0.103.0 Windows 工作区差异新增下次检出换行转换提示和只读详情。

- 2026-12-30 v0.102.0 Windows 差异视图增加行尾标记和双向控制字符提示，修复缺少末尾换行时替换行分离的问题。

- 2026-12-30 v0.101.0 Windows 明确选择网页授权方式，避免空链接误开设备验证页。

- 2026-12-30 v0.100.0 Windows 文件预览合并重命名和复制记录，支持按新旧路径定位。
- 2026-12-30 v0.99.0 Windows 新增历史比较范围详情与悬停高亮。
- 2026-12-30 v0.98.0 Windows 新增跨本地差异视图的文件定位与双击编辑。
- 2026-12-30 v0.97.0 Windows 新增双向同步文件预览，确认同步时复核预览的远程提交。
- 2026-12-30 v0.96.0 Windows 添加抓取失败恢复入口与待拉取提交提示。
- 2026-12-30 v0.95.0 Windows 手动抓取移入工具栏，支持取消和继续浏览，下载后复核 origin。
- 2026-12-30 v0.94.0 Windows 同步菜单新增独立抓取、双向提交历史和本地刷新，按工作树显示抓取时间。

- 2026-12-30 v0.93.0 Windows 工具栏、同步和 PR 比较沿用实际跟踪的 origin 分支，推送及异名拉取时核对来源和目标。

- 2026-12-30 v0.92.0 Windows 仓库列表按可见行显示各自的未提交改动和分支差距，支持 F5 刷新。
- 2026-12-30 v0.91.0 Windows 切换仓库账号时可新建工作树，或返回该档案已登记的关联目录。
- 2026-12-29 v0.90.0 Windows 可在当前仓库切换账号并核对代理、Git 署名和签名，可选创建后切换档案。
- 2026-12-29 v0.89.0 Windows 新建仓库支持选择本次 Git 档案、保留各自草稿及使用专用 SSH 密钥完成首次提交。
- 2026-12-29 v0.88.0 Windows 历史列表和详情展示多人署名，支持按角色搜索、复制和汇总所选提交。
- 2026-12-29 v0.87.0 Windows 普通提交与修改未签名提交支持专用 SSH 密钥，按档案隔离并复核仓库签名设置。
- 2026-12-29 v0.86.0 Windows 支持在推送分支、标签和发布仓库时核对并上传远端缺少的 LFS 原件。
- 2026-12-29 v0.85.0 Windows 支持按账号代理下载缺失的 Git LFS 原件并检出。
- 2026-12-29 v0.84.0 Windows 切换分支时自动恢复缓存中的 Git LFS 版本，支持本机开关和状态提示。
- 2026-12-29 v0.83.0 Windows 仓库菜单支持从本机 LFS 缓存批量检出原件，缺失文件需明确选择。
- 2026-12-29 v0.82.0 Windows 支持核对并暂存本地 Git LFS 原件，匹配指针的原件不再重复显示。
- 2026-12-29 v0.81.0 Windows 增加大文件提交提醒、LFS 原件保护与本地图片缓存预览。
- 2026-12-29 v0.80.0 Windows 支持子模块提交对照、复制 SHA、查看内部改动并打开本机子仓库。
- 2026-12-29 v0.79.0 Windows 检查浮窗可复制步骤日志链接，确认后重跑任务或工作流。
- 2026-12-29 v0.78.0 Windows 当前分支的 PR 编号可打开检查浮窗，展开步骤并跟进运行结果。

- 2026-12-29 v0.77.0 Windows 可从分支查看相关拉取请求，工具栏显示 PR 编号和检查状态。
- 2026-12-29 v0.76.0 Windows 可从分支列表重命名、复制上游链接，并在删除前核对未合入提交。
- 2026-12-29 v0.75.0 Windows 分支选择器可直接切换至已有工作树，支持确认移除缺失登记后继续切换。
- 2026-12-29 v0.74.0 Windows 支持移除和恢复工作树，按账号保存本机记录，未提交内容需另行确认。
- 2026-12-29 v0.73.0 Windows 工作树列表支持右键和 F2 重命名关联目录，保留当前账号的别名、贡献目标与草稿。
- 2026-12-29 v0.72.0 Windows 可在新工作树中检出原仓库或上游拉取请求，按缓存提交隔离审查内容。

- 2026-12-29 v0.71.0 Windows 支持预览和创建独立工作树，保留原目录的工作区、暂存和草稿。

- 2026-12-29 v0.70.0 Windows 顶栏可查看和切换同一仓库的多个工作树，保留各目录的暂存区和提交草稿。
- 2026-12-29 v0.69.0 Windows 可从冲突编辑器和变基详情查看重放队列、定位当前步骤及复制提交 ID。
- 2026-12-29 v0.68.0 Windows 支持检查外部 Git 变基进度、解决冲突并暂存，由原工具继续重放。

- 2026-12-29 v0.67.0 Windows 支持加密保存变基冲突草稿，重启后重新检查并继续预览。

- 2026-12-29 v0.66.0 Windows 历史支持拖到拉取请求，按已核对的 PR 提交创建或更新本地分支。
- 2026-12-29 v0.65.0 Windows 外观页新增日期、时间和数字示例，历史列表与提示使用相同格式。
- 2026-12-29 v0.64.0 Windows 统一与分栏差异可跨行选择正文并复制，主窗口和 PR 预览独立保存选区。
- 2026-12-29 v0.63.0 Windows 支持按行、变更块或勾选范围撤回工作区改动，可从本机加密记录恢复。
- 2026-12-29 v0.62.0 Windows 可展开差异中省略的行，搜索已展开内容，保留逐块暂存边界。
- 2026-12-29 v0.61.0 Windows PR 预览支持查找，四类预览共用紧凑查找栏和多段行内高亮。
- 2026-12-29 v0.60.0 Windows 变更、历史、搁置和 PR 预览共用差异选项面板，分别记住空白过滤。
- 2026-12-29 v0.59.0 Windows 可从 GitHub 仓库用户中选择共同作者，预览隐私邮箱后添加。
- 2026-12-29 v0.58.0 Windows 提交信息支持按贡献目标补全议题、PR 和用户，并可离线插入常用表情。
- 2026-12-29 v0.57.0 Windows 新建分支支持起点和提交预览、按需抓取上游及设置首次提交的分支名。
- 2026-12-29 v0.56.0 Windows 增加按账号保存的 Fork 贡献目标、上游 PR 检出和新建议题快捷键。
- 2026-12-29 v0.55.0 Windows 支持管理 origin，切换后清除旧的同步状态并保留历史保护。
- 2026-12-29 v0.54.0 Windows 仓库设置支持 .gitignore 全文编辑，保留已暂存版本和提交草稿。
- 2026-12-29 v0.53.0 Windows 增加仓库提交身份设置和档案优先级预览。
- 2026-12-29 v0.52.0 Windows 增加合并详情和中止，支持找回操作前的文件与暂存内容。
- 2026-12-29 v0.51.0 Windows 支持继续其他工具发起的普通合并，逐文件解决并提交。
- 2026-12-29 v0.50.0 Windows 支持本地与 origin 基底的变基预览、冲突处理、快进、重放与撤销。
- 2026-12-29 v0.49.0 Windows 支持从普通历史和比较历史拖动提交到本地分支，预览后确认拣选。
- 2026-12-29 v0.48.0 Windows 支持拖放和键盘重排、拖动压缩、预览新顺序及撤销重排。
- 2026-12-29 v0.47.0 Windows 支持连续和跳选压缩、编辑共同作者、恢复压缩前的历史。
- 2026-12-29 v0.46.0 Windows 支持批量拣选到现有或新建分支，以及按提交处理冲突。
- 2026-12-29 v0.45.0 Windows 历史新增未推送标记、提交链接和文件差异链接。
- 2026-12-29 v0.44.0 Windows 增加多提交范围差异、非连续选择提示和批量复制提交 ID。
- 2026-12-29 v0.43.0 Windows 可检出早期提交、返回原分支或基于旧版本新建分支。
- 2026-12-29 v0.42.0 Windows 新增历史重置，支持多次本地提交回退和合并范围检查。
- 2026-12-29 v0.41.0 备份密码可保存在本机，核验失败后允许重输。
- 2026-12-29 v0.40.0 增加便携数据目录、设备码复制、跨端档案验证和 15 套配色。
- 2026-12-29 v0.39.0 Windows 与 Android 可为第三方授权选择账号和浏览器，登录设备码页增加网络提示。
- 2026-12-29 v0.38.0 Windows 拣选提交时支持直接新建目标分支，最终确认前保留原仓库状态。
- 2026-12-28 v0.37.0 支持从比较历史拣选单个提交、搜索本地目标分支和选择登录浏览器。
- 2026-12-28 v0.36.0 Windows 历史页在侧栏搜索比较分支，并异步显示可见分支的双向计数。
- 2026-12-28 v0.35.0 Windows 分支比较增加落后与领先切换、方向空状态和合并预览。
- 2026-12-28 v0.34.1 Android 在签名前移除原生调试符号，使用系统兼容的压缩打包，增加包体和符号检查。

- 2026-12-28 v0.34.0 增加 Linux 静态 CLI、三端版本显示与 WebDAV 同步，切换 PCRE2，记录各端链接边界。
- 2026-12-28 v0.33.0 完成 Windows 工具栏仓库与分支面板以及宽度调整。

- 2026-12-28 v0.31.0 Windows 主窗口合并标题栏与菜单，增加键盘导航和焦点恢复。
- 2026-12-28 v0.30.0 统一和分栏差异支持原生代码着色，保留查找命中与行内增删底色。
- 2026-12-28 v0.29.0 支持按文件丢弃变更与本机加密恢复，确认前显示操作范围和实际动作。

- 2026-12-28 v0.28.0 增加从 Windows 变更列表预览并追加 .gitignore 规则的操作。

- 2026-12-28 v0.27.0 Windows 支持多选变更文件、统一勾选和复制路径。窄栏保留路径两端与差异行数，部分勾选的文件再次切换时先取消勾选。
- 2026-12-28 v0.26.0 Windows 提交区支持单文件建议摘要、实际勾选计数、长度提醒、查看 Git 身份和添加共同作者。
- 2026-12-28 v0.25.0 Windows 重排无本地更改时的工作区，支持默认和单次编辑器、终端、返回后刷新及快捷键。

- 2026-12-28 v0.24.0 Windows 重构本地仓库列表，支持别名、独立的最近记录、路径检查、移除与重新定位。

- 2026-12-28 v0.23.0 Windows 支持按账号浏览和克隆仓库、编辑目标路径、查看传输阶段、取消和重试。精简首次登录，重新授权时校验账号 ID。

- 2026-12-28 v0.22.0 Windows 增加原生选项窗口、分账号 Git 身份和初始分支、主题预览及连接测试。

- 2026-12-28 v0.21.0 Windows 新增发布仓库、独立账号及组织选择，设备码登录增加分步提示、倒计时和过期重试。

- 2026-12-28 v0.20.0 Windows 新增 Ctrl+N 新建仓库与模板选择，更新欢迎页和仓库选择器。

- 2026-12-28 v0.19.0 Windows 增加创建 PR 前的本地差异与冲突预览，并按仓库状态调整干净工作区的操作。

- 2026-12-28 v0.18.0 Windows PR 面板新增检查状态、快速预览、空列表操作与浏览器比较快捷键。

- 2026-12-28 v0.17.0 Windows 分支选择器增加 PR 列表、Markdown 预览和本地检出。Android 重排手机与平板首页，增加仓库搜索与新建 Issue 快捷入口。

- 2026-12-28 v0.16.0 Windows 工具栏增加仓库与分支分组、模糊搜索和合并、克隆入口。修复点击列表空白区域误选末行的问题。

- 2026-12-28 v0.15.0 Windows 历史页增加整次提交的行数摘要、可复制的短 ID 和文件列表表头。变更、历史与搁置列表按焦点区分选中配色。

- 2026-12-28 v0.14.0 Windows 重绘欢迎页、登录与账号切换窗口，记住上次选择的账号和工作区栏宽。Android 支持长按「我的」切换账号。两端均可在登录前测试网络。
- Windows 支持 Ctrl+L 打开变更筛选，按路径模糊匹配并高亮。全选作用于可见项，提交前可查看全部已选内容。

- 2026-12-28 v0.13.0 增加 Win32 图片对比、路径复制和资源管理器定位，覆盖变更、暂存、历史、搁置。支持直接拖动分隔线和键盘微调，快速切换时仅展示最后选择的文件。

- 2026-12-28 v0.12.0 在 Windows 历史页管理 Git 标签。创建附注前显示并复核本地 Git 身份，单独发布时核对 GitHub 账号、代理和目标仓库。删除只影响本地引用。

- 2026-12-28 v0.11.1 修复横向滚动时行号栏与分隔线偏移，截图测试核对分栏中线和行号栏边线的像素位置。

- 2026-12-28 增加差异分栏、行内高亮、空白过滤、查找与匹配跳转。新增跨视图、历史、搁置和紧凑窗口回归。

- 2026-12-28 接入 Win32 差异行勾选、跨页保持选择和按行提交，加入独立 Git 校验。

- 2026-12-28 开始对齐 GitHub Desktop 行选择，增加部分提交与暂存区往返测试。

- 2026-12-28 增加从历史提交创建并切换本地分支，改善修改提交时的空白页和确认焦点。

- 2026-12-28 补齐历史分页、展开提交说明与文件栏调节，加入 205 条提交的 Windows 窗口场景。

- 2026-12-28 接入历史提交菜单、撤销栏和修改最近提交。增加原生确认、取消、恢复草稿和部分暂存回归。

- 2026-12-28 对照 GitHub Desktop 的历史菜单和撤销行为，增加撤销、拣选及还原提交核心和回归。

- 2026-12-28 完成分支管理回归，合并来源选择器增加后台提交数、冲突提示和过期结果过滤。快进确认使用独立的精简窗口。

- 2026-12-28 完成 Win32 搁置和分支合并，加入临时仓库原生窗口回归。继续对齐分支重命名和删除。

- 2026-12-28 增加分支搁置和携带更改切换分支的开发记录。
- 2026-12-28 接入按账号选择代理的 Git HTTPS 传输，完成 Windows 仓库同步、跟踪分支检出和文本分块暂存。

- 2026-12-28 对照官方源码复查 Win32 尺寸、文件勾选和提交行为、历史与分支比较。增加选择提交树的回归、双主题窗口截图和 Windows PE 导入检查。

- 2026-12-28 增加本地仓库初始化、本次提交身份和暂存清单核对。统一 Win32 账号、提交与分支对话框配色。

- 2026-12-28 参照 GitHub Desktop 重构 Win32 工作区和差异视图，Actions 采集亮色与暗色真实窗口，增加分支创建与实际控件暂存往返检查。
- 2026-12-28 增加独立于在线账号的本地 Git 工作区核心和测试。

- 2026-12-27 增加版本标签自动发布、更新记录、匿名下载与校验，保留主分支和 PR 的临时测试包。

- 2026-12-27 Android 保留完整补丁阅读入口，长列表只排版摘要。新增差异跨页、文件原始换行、工作流状态与已读通知回归。

- 2026-12-27 接入 Win32 在线编辑、PR 行内评论和 Actions 分支选择，增加文件加载、草稿恢复与账号切换回归。

- 2026-12-27 Android 接入协作表单、差异行导航及本地绘制的账号和仓库图标，增加文件草稿、换行和分支隔离测试。

- 2026-12-27 开始 v0.5，优先补齐 PR 行级操作、在线编辑和按账号确认的协作流程。

- 2026-12-27 仓库概览与 README 分开加载，切换账号、离开页面或选择其他详情会丢弃过期预览。Windows 文档强制按 Unicode 纯文本流读入。

- 2026-12-27 Windows 增加本机首页、分栏调节、仓库标签和附件保存，使用真实 Win32 控件回归 Markdown、源码、Unicode 定位和账号隔离。

- 2026-12-27 Android 增加工作台仓库快捷入口、分栏预览和附件保存，补充首页隔离与 Unicode 文本定位回归。

- 2026-12-27 增加共享 Markdown、仓库操作与附件下载，扩展模拟代理的状态、二进制内容和错误响应覆盖。

- 2026-12-27 增加目录内搜索和阅读位置恢复，使用千条模拟文件验证行复用、筛选、返回位置和导航目标。

- 2026-12-27 接入 Win32 账号和代理管理、分账号内存草稿。增加 Windows 窗口操作与 Android Activity 重建验证。

- 2026-12-27 增加 Android 账号选择器与代理库、匿名代理测试和本地分类检索验证。

- 2026-12-27 补充两端档案损坏隔离、PR 版本变化和差异加载的回归测试，分离页面刷新与弹窗请求。

- 2026-12-27 从 PR 按提交定位 Actions，运行详情刷新时同步状态。Windows 增加双行摘要、主窗口深色外观和分账号工作位置。

- 2026-12-27 增加 ARM64 非调试构建和可选签名。扩展浅色手机、深色平板工作台和匿名日志下载测试。

- 2026-12-27 增加双端协作入口、单独申请通知权限、加密备份恢复和 Android 工作台。

- 2026-12-27 根据官方移动端对照表扩展协作接口，新增双代理下的身份复核、空响应与 PR 版本变化测试。

- 2026-12-27 增加双端首页官网登录、限时回环回调、可选换码服务、配置说明和 OAuth 模拟测试。

- 2026-12-27 增加默认官网账号登录、SSH 私钥及证书档案、分支只读访问和密码保护的 ZIP 导出。
- 2026-12-27 完成原生双端预览、账号及代理隔离、Git 文件校验、OAuth、第三方授权跳转与 Issue 创建，建立 CI 回归测试。
