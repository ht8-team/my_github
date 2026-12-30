# 平台和依赖审查

## 共享代码与交付边界

| 平台 | 界面和存储 | 链接与检查 |
| --- | --- | --- |
| Windows x64 | Win32、GDI/GDI+、DPAPI | MSVC /MT 和 x64-windows-static，单个 EXE。dumpbin 核对系统 DLL 并排除外置运行库。系统仍提供窗口、字体、加密和网络等 API。 |
| Android ARM64 | Java 系统 View、Keystore、JNI，手机和平板共用 APK | C++ 运行库和第三方库静态链接进 libmygithub.so。Actions 检查 APK 内只有这一份原生库，readelf 检查系统依赖。x86_64 仅用于模拟器。 |
| Linux x86-64 | C++ CLI，档案使用兼容的加密 ZIP | vcpkg 静态库加 GCC -static。readelf 拒绝 INTERP 和 NEEDED，隔离目录中只放程序、DNS 配置和根证书进行连通测试。使用 glibc，企业 NSS 插件和定制证书环境需单独核对。 |
| [macOS](../macos/) | 预留平台代码目录，计划使用 Keychain | 尚无构建或安装包。 |

`mygh` 是自研的 C++20 静态库。GitHub 请求、代理、OAuth、SSH、备份和 WebDAV 都在 core。Windows 和 Linux 还编译本地 Git 模块。Windows 支持使用 libgit2 在拣选确认后创建新目标分支。Android 不直接操作本地工作树。Linux 当前提供只读工作树与 GitHub 查询。可选的 oauth-service 是独立部署的换码服务，未链接到客户端。

Windows 快捷键帮助页使用 Win32 原生列表、编辑框和剪贴板。搜索内容仅留在窗口内，复制时只写入所选操作名和按键。查看网页比较使用现有 GitHub HTTPS origin 和已知跟踪引用，浏览器使用自己的账号与网络设置。Actions 窗口测试在浏览器调用边界记录目标网址，不打开外部网页。

Windows 将工作区缩放比例保存在本机 DPAPI 选项中，沿用版本 1，旧配置和无效数值回退到 100%。主窗口和子控件将显示器 DPI 与缩放比例合并计算，独立资源对话框只使用系统 DPI。缩放不修改系统设置、账号档案和同步内容。设置冲突时保留另一窗口的修改，当前窗口仅临时应用选择。

Windows 全屏沿用主窗口和原有 Win32 控件。保存和恢复使用 `WINDOWPLACEMENT` 的工作区坐标，铺满当前屏幕时使用 `MONITORINFO.rcMonitor` 的屏幕坐标。布局复用当前 DPI，屏幕变化后重新计算覆盖区域。没有增加依赖或修改账号配置。窗口重启后恢复普通启动方式。

Windows 的「从默认分支更新」使用现有 libgit2 和 Win32 对话框。在预览、执行和持有来源引用锁时复核默认分支、来源提交和本地状态。普通仓库只读本地引用，Fork 直接上游经确认后通过已有 libcurl 账号代理抓取到独立引用。未增加外部 Git 依赖。Linux 仅复用核心实现和回归测试，Android 未开放此本地仓库功能。

Windows 历史页显式请求署名。core/attribution.cpp 使用已有 libgit2 的 `git_message_trailers` 读取末尾的 [Co-authored-by](https://docs.github.com/en/pull-requests/committing-changes-to-your-project/creating-and-editing-commits/creating-a-commit-with-multiple-authors)，不调用外部命令、不远程查询身份，不改变 Linux 默认历史输出。单人姓名或邮箱上限各为 512 字节，过长时提示名单不完整。多条提交按姓名、邮箱原文合并并累计参与次数。GitHub.com 仓库的 GitHub 网页提交者单独标注。

Windows 只读文件比较复用 libgit2 的 `git_diff_find_similar`。重命名和复制的相似度门槛均为 50%，只从本次变化的旧版本中寻找来源。搁置的已暂存、工作区和未跟踪层分别处理。每层原始差异超过 1024 项时保留原始路径。新增数乘其余条目数超过 16384、候选对象超过 2 MiB、合计超过 32 MiB 或无法读取对象头时，仅按对象 ID 精确匹配。检测失败时重新生成原始差异。相似度用于配对，内容是否一致另按对象 ID 核对。统计继续使用未过滤的差异，无新依赖。

Windows 文件定位使用 Win32 Edit、ListBox 和现有路径匹配及 GDI 绘制逻辑。输入时仅检索当前文件列表的内存副本，不执行 Git 操作。确认后按来源行号核对新旧路径、分组和变更类型，再交给原视图读取差异。双击文件仅将可用的工作区路径作为参数传给选定的本地编辑器，不提取历史或搁置内容，也不按文件关联执行程序。未增加依赖。

Windows 同步文件预览使用 libgit2 对比共同祖先与本地或远程跟踪分支的提交树。文件切换和方向切换固定同一远程提交。预览后发起同步时，核心在联网前核对本机跟踪引用，在推送协商时核对服务端原提交，在拉取后核对服务端公布的目标。拉取发现变化时，已抓取的对象和更新的跟踪引用会保留，本地分支不快进。此约束只适用于从预览发起的操作。未增加依赖。

Windows 抓取结果使用原生 Static、Button 控件和 GDI/GDI+ 绘制。提示条只保留显示文字、操作类型和用于复核的本地上下文。Git HTTPS 传输按连接结果和 HTTP 状态返回预设错误信息，不回显响应正文、访问令牌或代理地址。401、403 和 404 均提示检查仓库及访问权限，无法据此断言私有仓库是否存在。用户主动重试时重新构造请求。未新增依赖。

Windows 手动抓取由 C++ 异步任务持有目录、账号与代理快照，界面线程通过原子计数刷新工具栏。libgit2 下载后重新打开工作树核对 origin，开始更新引用前与取消请求互斥。外部工具仍可能在复核之后并发修改仓库。成功后读取分支、可撤销状态和抓取时间，避免重载文件补丁。拉取、推送与 LFS 仍走各自的确认和进度窗口。

Windows 同步工具栏使用 Win32 原生按钮和子对话框。C++ 核心通过 libgit2 定位每棵工作树自己的 Git 管理目录，读取普通非空 `FETCH_HEAD` 的修改时间，忽略目录、符号链接和不可用记录，不解析文件正文。时间描述该工作树最近一次有记录的抓取，不能区分发起工具、账号或远程。切换到提交比较时使用本机缓存的引用，面板打开后会复核当前账号、路径、版本和远程状态。未新增依赖。

Windows 仓库列表用现有 libgit2 异步读取本地状态。只对固定磁盘上的可见行发起查询，一次读取一个仓库，不请求远端。C++ 核心按路径统计工作区和索引改动，复用 LFS 原件判断，只返回分支、计数和状态标志。优先使用实际跟踪的引用。若明确配置的上游已不存在，则不显示提交差距。未配置时可与本机同名 GitHub origin 分支对比。列表结果仅用于展示。未增加依赖。

Windows 同步会独立读取分支的 remote 和 merge 配置，支持标准 origin 抓取映射。推送和快进拉取在网络操作前及推送协商或本地写入前复核目标。推送使用明确的本地和远程引用，异名目标不存在时拒绝创建。显式配置不完整、冲突或目标不受支持时仅允许抓取。分叉合并预览及 PR 比较使用相同的目标。未增加依赖。

Windows 切换仓库账号复用本机 DPAPI 仓库列表和上次选择记录。档案之间各自登记目录、别名和贡献目标。同一路径下的档案共用文件和索引。切换时可新建独立工作树或回到所选档案已登记的工作树。新建时 C++ 核心在预览和确认两次检查目标父目录，禁止嵌入同一仓库的其他工作树。工作树共用对象库、引用及大部分仓库配置，不提供文件访问权限隔离。切换过程不调用 GitHub，后续网络操作使用目标账号的代理。发布窗口允许另选一个仅用于发布的账号。

Windows 新建仓库向导按选中的 Git 档案绑定首次提交的签名操作。预览不调用签名器，确认后在同级临时目录写入签名对象，重新打开仓库核对签名要求和初始分支，再以不覆盖已有目录的方式移动到目标路径。检测到 `includeIf.gitdir` 或 `includeIf.gitdir/i` 时，向导保留未提交文件，以便在最终路径解析 Git 配置。未增加依赖。

Windows 通过现有 OpenSSL EVP 接口生成 Ed25519 专用密钥，按 [OpenSSH SSHSIG](https://github.com/openssh/openssh-portable/blob/master/PROTOCOL.sshsig) 生成 git 命名空间下的 SHA-512 签名。libgit2 构造、写入提交，更新分支前加锁并复核状态。私钥由 DPAPI 按档案 ID 绑定加密，仅保存在本机选项。档案隔离防止误用，无法防御已控制同一 Windows 用户的进程。程序不执行仓库配置中的命令。只有 Actions 测试使用 Git 和 OpenSSH 独立验证签名与指纹。参考 [Git 签名配置](https://git-scm.com/docs/git-config#Documentation/git-config.txt-gpgformat) 和 [GitHub 提交签名说明](https://docs.github.com/en/authentication/managing-commit-signature-verification/signing-commits)。

Windows 的大文件提醒遵循 [GitHub.com 的普通文件限制](https://docs.github.com/repositories/working-with-files/managing-large-files/about-large-files-on-github)。暂存版本按 Git 对象头计算，工作区按磁盘字节计算。勾选提交时重新核对提醒涉及的大小。Git 属性中的 `filter=lfs` 由 libgit2 读取，原件通过 Windows「暂存 LFS」生成指针，不能作为普通文件直接勾选提交。空文件及已有标准指针可普通暂存。按行和按块操作不适用于 LFS 文件。

Windows 的 LFS 暂存使用 256 KiB 缓冲区分块计算 SHA-256，预览和确认时分别核对原件。仅处理普通文件和默认本机存储。写入时保持源文件只读打开，在同目录落盘并无覆盖地发布缓存，重新核对对象后使用现有索引锁提交指针。分支、索引、已有对象或内容变化会使操作停止。已验证的缓存独立于索引保留。Windows 和 Linux 的变更列表按索引内的指针检查同路径、同模式的原件。匹配时仅排除对应的工作区变化，未匹配的修改和已暂存的指针仍可见。无新增依赖。

Windows 的手动 LFS 检出按索引枚举普通文件，要求工作区和索引都配置 `filter=lfs`。预览检查指针字节及缓存大小。确认后锁定分支和索引，重新核对文件是否缺失或仍为相同指针。分块复制到同目录临时文件并校验 SHA-256，通过句柄无覆盖地改名。若发布失败，会尝试放回已保留的指针，目标被占用时会报告备份路径。检出按文件完成，缺失文件可显式恢复。不会跟随重解析点或处理多重硬链接，未实现冲突阶段导出。成功检出后清除对应指针的文件统计缓存，保留暂存内容和模式。

Windows 支持按需从 GitHub HTTPS origin 下载缺失的原件。按 [Batch API](https://github.com/git-lfs/git-lfs/blob/main/docs/api/batch.md) 和 [Basic Transfer](https://github.com/git-lfs/git-lfs/blob/main/docs/api/basic-transfers.md) 分批申请，每批最多 100 个不同的 SHA-256，单个不超过 5 GiB。仅向 GitHub 的 Batch 接口提供账号凭证。下载使用单独的 libcurl 连接和相同账号代理，限制为 GitHub 对象存储地址和原仓库对象路径，不跟随重定向。使用长度受限的临时文件并校验 SHA-256，校验通过才发布到公共 Git 目录。取消或失败会保留已完成对象，工作区不开始检出。不支持自定义 LFS 地址、存储目录和断点续传。

Windows 推送按 [Git LFS pre-push](https://github.com/git-lfs/git-lfs/blob/main/docs/man/git-lfs-pre-push.adoc) 的目的检查待推送历史。在 libgit2 的 push_negotiation 回调中排除远端已公布且本地可解析的历史，对剩余提交和第一父提交做树比较。按完整 SHA-256 去重，只读取标准指针对应的默认缓存。对 Batch 未返回 actions 的对象不要求本地缓存。上传清单只交给 Win32 界面显示文件信息，临时操作地址和请求头留在核心。确认后重新核对分支、索引、标签和推送地址，保持同一文件只读打开，核对 SHA-256 后流式 PUT，按要求执行 verify POST。校验失败会中止 Git 推送。已成功的对象上传和首次创建的远端仓库无法随 Git 引用更新一同回滚。

Windows 自动恢复由 `core/lfs_switch.inc` 处理。切换分支、检出历史、从指定起点创建分支、合并、变基、拣选、还原提交与快进拉取时，先核对本次变动的旧 LFS 原件。需要时用只存在于内存的比较索引向 libgit2 提供原件的 Git 对象 ID，保持安全检出模式。原件不会写入 Git 对象库。HEAD 更新成功后，再核对目标提交、索引、属性和工作区指针，逐个从本机缓存检出。新建工作树时检查其初始索引。目标缓存有问题时保留指针，单独报告数量。

「选项 → Git」中的开关默认开启，保存于本机选项。尊重 [GIT_LFS_SKIP_SMUDGE](https://github.com/git-lfs/git-lfs/blob/main/docs/man/git-lfs-smudge.adoc) 和过滤器的 `--skip`。检测到 `.lfsconfig`、自定义对象目录或包含与排除规则时，保守地跳过自动恢复，不自行解释规则。自定义对象目录也不支持手动检出。自动恢复仅处理本次更新的指针，不扫描或补回其他被用户删除的文件。

[Git LFS 规范](https://github.com/git-lfs/git-lfs/blob/main/docs/spec.md)中的三行 v1 指针使用小写 SHA-256 和十进制字节数。图片读取仅访问公共 Git 目录下的 `lfs/objects/aa/bb/<oid>`，跳过链接与 Windows 重解析点，沿用单侧 16 MiB 上限，通过 OpenSSL 校验内容。未接入自定义存储位置、指针扩展或外部过滤器。

Windows 子模块预览通过 libgit2 的 gitlink 模式识别提交引用。工作区读取已核对目录的 HEAD 和内部文件状态，历史及暂存区保留原始提交号。打开本机子仓库前重新核对工作树身份。支持内嵌 Git 目录或父仓库 modules 下的标准登记，不跟随链接目录，不自动初始化、抓取或递归提交。无法核对本地目录时只展示可读信息。仅从当前登记的 GitHub HTTPS 地址提取仓库名，不将原始 URL 放入预览结果。

Windows 外观页的显示格式保存在当前 Windows 用户的 DPAPI 选项中。每个字段按固定格式标识读取，缺少或无法识别时单独回退默认值。日期用系统本地时区，英文月份、12 小时制和数字分组由 C++20 生成，不修改全局区域设置。格式只影响显示，不改变 Git 数据、账号导出或跨端协议。无新增依赖。

Windows 的检出换行预测只处理未暂存、未截断且不超过 2 MiB 的普通文本。仅在 libgit2 的清理与检出过滤器都只有内置 `crlf` 时读取磁盘内容。重算清理后的对象 ID，与补丁新版核对，再逐字节比较三份内容，跳过含独立 CR、重解析点、二进制、特殊编码、ident、LFS、外部过滤器或内容不一致的文件。模拟阶段与 libgit2 的只读差异一样允许预览严格模式下可能被拒绝的转换。实际暂存和检出仍遵循原始规则。不会启动外部 Git、执行仓库脚本或创建 Git 对象，无新增依赖。

Windows 以 LF 划分 libgit2 补丁记录，仅将紧随代码行的无前缀末行注记视为元数据。单独的 CR 不分行。行尾状态独立于显示文字、选择键和原始补丁。对照行按连续删除与新增的顺序配对，计数不包含未配对或未知行尾。检测范围为已加载正文及可展开的上下文中的 U+202A–U+202E、U+2066–U+2069，提示不会移除原字符。原生 GDI 绘制，不增加依赖。

Windows 从 libgit2 返回的单文件补丁和对应的普通文件对象读取上下文。未过滤的工作区差异复用索引中相同的行，暂存、历史、搁置、PR 和过滤空白后的差异读取新版对象。如果新版尚未写入 Git，过滤后可能无法展开。此功能不会为预览写入 Git 对象。文件上限为 2 MiB、32768 行，省略部分合计最多 512 KiB、12000 行，单行最多 16384 字节。二进制、含单独回车、超限或截断的预览沿用原显示。无新增依赖。

Windows 在原生差异列表中使用 GDI 字宽定位和显示文字选区，通过 CF_UNICODETEXT 写入系统剪贴板。保留整段制表符，只有部分选中的制表符按显示宽度复制为空格。多行以 CRLF 分隔，保留 UTF-16 代理对，不按完整的组合字形分段。文本只来自当前预览已展开的行，复制不重新打开工作区文件，不修改 Git 状态。无新增依赖。

Windows 差异查找使用系统 Edit 和原生按钮，主窗与 PR 预览独立保存本次查询。共享 C++ 行内比较只读取展开制表符后的显示文本，每个补丁最多比较 2097152 个字符对，单次最多 65536 对，递归深度上限为 6。过长或超限时按公共首尾计算范围。保留 UTF-16 代理对边界，未针对组合字形分段。Git 补丁、行号与提交选择保持独立。

Windows 的分组勾选沿用 libgit2 的原始补丁行号。只有补丁与可选行键逐一匹配时，才允许切换连续的增删行。分栏中的空白占位不产生新行键。隐藏空白时使用原生子对话框提示，恢复后只定位行号和显示内容仍匹配的变更，不会重放点击。无新增依赖。

Windows 差异选项采用原生子对话框、单选框和复选框。变更、历史、搁置和 PR 预览分别保存空白过滤偏好。沿用本机 DPAPI 选项记录，旧版本没有这些字段时显示所有差异。不会写入仓库配置，也不随账号备份同步。无新增依赖。

Windows 提交候选使用 GitHub [仓库议题 REST 接口](https://docs.github.com/en/rest/issues/issues#list-repository-issues)和 [Repository.mentionableUsers](https://docs.github.com/en/graphql/reference/objects#repository)。仅传仓库所有者和仓库名及固定的分页、排序参数。应用只保留编号、标题、是否为 PR、登录名、显示名和用户数字 ID，不查询用户邮箱，议题响应的正文不进入候选缓存。共同作者窗口与 @ 提及共享同一份仓库用户列表，缺少有效数字 ID 的记录仍可用于提及。候选在本机生成 ID 格式的隐私邮箱，用户确认的署名会随提交写入 Git 历史。每类候选在当前账号、仓库和贡献目标内复用 60 秒，失败后 15 秒再试或手动刷新。表情直接插入 Unicode，显示依赖系统字体。没有新增第三方依赖。

Windows 在新建分支时读取本地引用。origin 起点以最后抓取结果为准。选择直接上游时，通过当前账号的 Git HTTP 传输单独下载默认分支，按两个数字 ID 和分支名保存在 `refs/mygithub/parents/<originId>-<id>/heads/<branch>`。Git 对象与引用由同一工作区的账号共享，账号偏好和凭据分开保存。更换 origin 时归档这些引用，已发布的历史仍受保护。创建分支与切换 HEAD 依次写入，若磁盘写入失败可能留下新分支，请刷新检查。未增加依赖。

Windows 的 Fork 目标保存在各账号独立的 DPAPI 仓库列表中。通过 GitHub [仓库信息接口](https://docs.github.com/en/rest/repos/repos#get-a-repository)读取直接上游，检查来源名称、两个数字 ID、上游名称和默认分支。只接受 github.com 的仓库名，忽略 API 返回的传输地址。检出上游 PR 时在传输前后重新核对关系，区分同号 PR 引用。跨仓库网页链接按 [GitHub Desktop 上游格式](https://github.com/desktop/desktop/blob/c946f77afcd5a98804cf5ec18c713b106da5f3f7/app/src/lib/stores/app-store.ts#L10713-L10753) 指定两端的所有者、仓库及分支。未新增依赖。

Windows 远程仓库设置只接受 GitHub HTTPS 地址及标准抓取映射。配置事务锁定后重新打开仓库，核对地址以及跟踪分支和 PR 缓存清单。先在 `refs/mygithub/origins` 下创建备份，再清理原引用并提交配置。多引用事务和配置写入不具备跨文件原子性。失败时若原地址仍在，尝试补回缺失的旧引用，不覆盖冲突。其他工具同时抓取仍可能产生新引用。保存本身不请求网络，未新增依赖。

Windows 仓库设置使用 Win32 原生单选按钮和编辑框，异步读取 Git 配置。提交身份接口仅向界面返回身份字段和配置目录，使用 libgit2 本地层配置事务更新姓名与邮箱，提交后重新打开仓库读取实际署名。不写用户全局配置，不改变 GitHub 凭据。关联工作树通常共用仓库配置，启用工作树专属配置时不提供编辑。回滚时按运行库版本处理配置句柄的所有权，依据 [libgit2 1.7.2](https://github.com/libgit2/libgit2/blob/v1.7.2/src/libgit2/transaction.c#L370-L378) 与 [1.8.0](https://github.com/libgit2/libgit2/blob/v1.8.0/src/libgit2/transaction.c) 的事务释放实现。未引入新依赖。

Windows 忽略文件页复用 Win32 原生编辑框和设置侧栏。只读写仓库根目录下的普通 `.gitignore` 文件。编辑上限为 256 KiB，支持统一 LF 或 CRLF 的 UTF-8 文本，保留已有 BOM。保存时核对分支、提交、索引校验值和原文件内容，使用索引锁阻止暂存竞争，写入失败时尝试恢复原字节。清空内容保留文件。各项设置分别保存，不能跨文件原子提交。没有新增依赖。

Windows 支持处理外部 Git 合并后端的普通 pick 冲突。核心固定打开变基身份与队列文件，检查原分支、分离 HEAD、当前提交、步骤、索引和磁盘内容，沿用普通合并的单文件暂存与失败回滚。应用不修改 Git 的队列、分支或重放说明。用户可复制固定命令并另行打开终端，工作区路径仅用作启动目录，命令不会自动执行。继续和中止由原工具负责。

Windows 工作树列表通过 libgit2 查询。打开变更或历史页时，后台读取关联目录、锁定状态与 HEAD，不扫描其他工作树中的变更。只将可核实为同一仓库且管理目录匹配的本地工作树列为切换目标。打开时再核对路径、公共目录、独立管理目录、分支和提交。每个打开过的目录按当前账号写入本地仓库列表。提交草稿按账号、路径和分支保存在本次会话内，工作树切换不创建搁置记录。常驻入口选项随本机选项加密保存，栏宽沿用当前 Windows 用户的布局设置。无新增依赖。

Windows 选择本地分支及从分离 HEAD 返回时，C++ 核心在询问如何处理未提交改动前重新读取工作树，按本地分支全名与提交 ID 核对目标。已有关联目录通过工作树身份检查打开。不可用目录的分支只从 Git 管理目录的 HEAD 读取，缺失且未锁定的登记可经用户确认后移除，再次核对后继续切换。两步独立，后续取消或失败不会自动还原登记。远程跟踪分支、PR 与从指定提交新建分支不走此流程。无新增依赖。

Windows 分支菜单使用原生 Win32 菜单和对话框。核心用 libgit2 配置快照匹配 origin 上游和已抓取引用，用 git_graph_ahead_behind 预览未合入数。改名与删除会核对所选分支提交及工作树登记，包括目录缺失的分支。删除确认后重新检查祖先关系，禁止强制删除和远程删除。引用与配置的更新并非单次原子操作，磁盘写入失败后请刷新并核对分支与上游。没有新增依赖。

Windows 新建工作树使用 C++ 核心和 libgit2 的 git_worktree_add。预览只读取本地对象，确认后复核来源、暂存区、目标目录、分支占用和起点提交，检出时锁定目标分支。支持新分支、已有本地分支与已抓取的 origin 分支。上游设置失败时保留新工作树并提示。创建分支、建立工作树与检出不构成单次原子操作，失败后保留现场供核对，不递归清理用户目录。未新增运行库或外部 Git 命令。

Windows 关联工作树改名只支持普通目录和绝对路径 Git 记录。C++ 核心核对目录身份、Git 双向路径、锁、索引、HEAD、嵌套工作树与子模块。确认时独占创建 index.lock 和 gitdir.lock，使用 MoveFileW 在同一父目录内移动且不覆盖目标，保留管理目录名称，再替换 gitdir 反向链接。更新失败尝试恢复原名。目录移动、记录替换与当前账号的 DPAPI 仓库列表更新不属于同一事务。若断电或目录被外部工具抢占，请保留文件并核对 git worktree repair。未新增依赖。

Windows 移除工作树时仅作同卷、不覆盖的移动。应用先用 DPAPI 保存当前账号的恢复记录，再独占创建 index.lock、HEAD.lock、gitdir.lock，核对目录、分支、提交、索引和状态统计。工作区文件、原 .git 文件与独立管理目录分别保存在公共 Git 目录 mygithub-removed 下的 files、gitlink、registration 中。缺失目录只保留 registration。恢复时复核原目录、分支占用和索引对象可用性。操作不递归删除文件，不修改分支，不创建远端引用。部分移动失败时反向尝试回退，文件系统操作与仓库列表写入没有跨步骤原子性。文件仍为明文，账户隔离限于应用记录。无新增依赖。

Windows 检查浮窗通过当前账号的 HTTP 或 SOCKS5 配置访问 GitHub GraphQL，直连档案仍直连。共享核心 [checks.cpp](../core/checks.cpp) 按贡献目标与 PR 编号查询最新提交和 [CheckRun](https://docs.github.com/en/graphql/reference/objects#checkrun) 步骤，核对来源仓库、精确分支名及提交 ID。列表批量摘要仍取每个提交的前 12 项。浮窗独立读取前 100 项检查及每项前 100 步，并提示截断。客户端不下载本浮窗的日志。整体状态来自 GitHub。失败后停止轮询并标记上次结果，新提交重置展开状态。关闭浮窗后不再发起请求，未完成的请求由主窗口回收。没有新增依赖。

从检查中提取 Actions 链接时，只接受检查套件的应用标识为 github-actions，且详情地址属于 GitHub.com 上当前仓库的标准运行路径。仅保留两个正整数编号。日志页和步骤锚点由客户端重建，系统浏览器使用自身网络与登录状态。重跑需要当前账号具备 Actions 写入权限，OAuth 或经典令牌需要 repo 范围。核对 [GitHub 任务](https://docs.github.com/en/rest/actions/workflow-jobs#get-a-job-for-a-workflow-run)及[工作流](https://docs.github.com/en/rest/actions/workflow-runs#re-run-a-job-from-a-workflow-run)时会重新读取用户、PR 最新检查、任务和运行。仅当任务节点、提交、工作流编号和运行次数一致，且任务和工作流均已结束，才发一次 POST。只有 201 视为已受理。检查与写入分属多个 API 请求，GitHub 未提供原子条件重跑。写入端点仅通过隔离代理服务验证。

Windows 从分支查询时使用 GitHub [拉取请求列表接口](https://docs.github.com/en/rest/pulls/pulls#list-pull-requests)的 head 参数。core/views.cpp 编码来源所有者和远程分支名，逐条匹配完整来源仓库及大小写精确的分支名。来源仓库已删除的请求仍可在普通列表查看。每页最多 30 项，翻页依据过滤前的页长。windows/branch_pulls.inc 仅在内存中按当前账号、工作树目录、origin 与贡献目标保存最多 512 条分支关联，记录编号、数量、提交 ID 和检查状态，不保存正文。有效期最多五分钟。仅显式查询联网，复用当前档案的 libcurl 连接设置，未新增运行库。

Windows 的 PR 工作树复用抓取确认窗口和账号代理。创建时检查当前账号、origin、贡献目标和本地 PR 缓存，锁定缓存引用后核对完整提交 ID。不会按贡献者提供的分支名猜测起点，不新增远程或推送。抓取完成后远端可能继续更新，此时检出的是已确认的本地版本。首次登记新工作树时沿用当前账号在同一 origin 上的 Fork 贡献目标，已登记目录保留原设置。取消创建不会删除抓取缓存。无新增依赖。

Windows 重放队列每页读取最多 50 个步骤的提交信息。原生预览重新计算线性历史，外部变基读取 done 和 git-rebase-todo，各限 1 MiB，合计最多 100000 步。每次翻页重新核对分支、索引、基底和进度。提交标题与作者来自本地 Git 对象。未找到或有歧义的提交无法复制 ID，脚本和引用等指令只显示类型，不显示参数，也不会执行。

Windows 变基冲突草稿只保存在本机 preferences/rebase-drafts 下。目录键取账号、工作区绝对路径和分支的 SHA-256，密文内再次核对这三个值。通过系统 DPAPI 加密并原子替换单条记录，密文上限 1 MiB。每次写入生成新的版本号，更新与清理时在文件锁内比较版本，避免覆盖其他窗口的草稿。不会导出到 ZIP 或 WebDAV。

Windows 变基通过 C++ 和 libgit2 计算共同祖先，使用请求专属的内存对象库预览重放，确认后锁定当前分支、基底、HEAD 和 ORIG_HEAD 并安全检出。仅处理干净工作区中的快进或未受保护的线性本地提交。检出和引用更新是两个操作，若检出后写入引用失败，会提示检查文件与分支。没有增加依赖或调用外部 Git。

Windows 拖放拣选使用 Win32 自绘分支面板，支持鼠标滚轮与边缘滚动。可选已有本地目标或开放 PR，拖动不启动检出。PR 列表按每页 30 项异步读取，复用账号代理和 Fork 目标。用户确认后，libgit2 抓取对应提交到本地 PR 引用。拣选前对照远端返回的提交 ID，再核对并锁定本地缓存引用，防止并发刷新换掉基准。远程在抓取结束后仍可能更新，之后的操作只针对确认过的本地版本。与右键菜单共用 libgit2 预览、冲突解决和确认流程。已推送或带标签的提交可作为拣选来源，仍受历史改写保护。

Windows 历史重排和拖动压缩使用 Win32 列表、鼠标捕获和 GDI 绘制，复用历史压缩的保护范围。插入位置与移动组以完整提交 ID 传入 C++ 核心，按原作者和说明逐条重建。只接受最终文件树不变的重排。确认前可以取消，撤销核对分支、操作类型、引用日志及 ORIG_HEAD。未引入新依赖。

Windows 历史压缩复用 libgit2 和原生冲突窗口。操作前核对从最早选中项到顶端的整段线性历史，确认时锁定 HEAD、当前分支和 ORIG_HEAD 并复核本地引用。没有网络请求，不执行检出，不写索引。分支保护以最近抓取的跟踪引用为准。多个引用的写入并非跨文件原子事务，磁盘异常后请检查分支和 ORIG_HEAD。撤销只在当前会话且分支引用日志可核对时可用。无新增依赖。

Windows 批量拣选复用 libgit2。每次预览用独立的内存对象库，遇到冲突按提交 ID 和前一棵树绑定处理结果。处理冲突后重新预演已选序列，长序列或多次冲突可能需要较长时间。确认后复算并逐项核对树，再锁定引用并一次更新目标分支。确认后的失败可能在对象库留下未被引用的对象。更新当前分支时工作区检出与引用提交是分开的，磁盘异常需检查工作区。无新增依赖。

Windows 历史页使用 libgit2 在后台按页核对 origin 跟踪分支，不发网络请求。没有跟踪分支、读取出错或额外遍历达到 4096 条仍无法确定时，整页暂不提供网页链接。跟踪分支是本地快照，不能保证远程仍保留提交。文件差异锚点由已有的 OpenSSL 对 Git 原始 UTF-8 路径计算 SHA-256，不包含本机目录。

Windows 历史多选使用原生列表和 GDI 高亮。C++ 核心用 libgit2 生成两棵树的净差异，开始于根提交时使用空树。首次预览遍历提交图，列出未计入的选中项和额外提交数。Windows 通过 `rangeMembers` 一并获取额外提交的完整 ID，内存用量随额外提交数增长。切换文件复用统计。比较范围窗口通过只读 `rangeCommits` 请求按固定 ID 每批加载至多 100 条额外摘要。筛选仅覆盖已加载记录，对象已移除时提示重试。按 Ctrl+A 只选择已加载的历史，比较不写工作区或暂存区。无新增依赖。

Windows 检出历史版本会更新工作区、暂存区及 HEAD，保留原分支位置。使用 libgit2 的安全检出并保护被忽略的本地文件。切换前若有变更，允许搁置到原分支或携带更改，分离状态只能携带更改或先创建分支。没有引用日志或原分支已删除时，需手动选择分支。客户端在分离状态下限制提交和暂存操作。此功能不新增依赖。

Windows 历史重置使用现有 libgit2 在后台检查提交图、标签和跟踪引用。写入前锁定 HEAD 及本地分支，复查预览与暂存区，保留 ORIG_HEAD。工作区不执行检出，已有暂存版本时保留索引，否则将索引移到目标树。分支与索引分步更新，若索引写入失败，界面会提示核对。判断已发布范围使用本地引用，不主动联网。

Windows 和 Android 发行包通过构建变量 MYGH_CLIENT_ID 预置公开应用标识。Native CI 在压缩前检查 EXE，并读取 ARM64 APK 中的 JNI 库核对配置。模拟器与集成测试单独使用模拟应用和换码地址。设备码登录不依赖换码服务，令牌过期需重新登录。第三方授权由浏览器完成。Windows 分别提供授权链接和设备码入口。共享核心在本地解析链接，返回原始 Client ID 和带账号提示的网址，不联网验证应用归属。Windows 可将链接复制到指定窗口，Android 请求系统选择浏览器。浏览器网络和 MyGitHub 档案代理相互独立。

两端使用 core/appearance.hpp 的 15 套配色，Windows 保存到选项，Android 存入应用偏好。Windows 新安装在可写程序目录建立 MyGitHub.data，已有用户目录继续可用。本机密文受 DPAPI 或 Keystore 保护。跨端使用 core/backup.cpp 的 AES ZIP，恢复时通过原档案的代理核验账号 ID，成功后使用目标设备的密钥重新保存。浏览器会话和系统密钥不参与传输。

备份密码单独保存在 Windows 数据目录的 backup-key 或 Android 的专用 Keystore 加密记录中，独立于账号与代理目录。Linux 交互终端使用内核会话密钥环，系统不支持时回退到隐藏输入。管道不读写密钥环。没有新增链接依赖。

平台 SDK、编译器、系统组件和 GitHub 服务不属于随程序交付的第三方库。Windows 依赖微软系统 API，无法将整个 Windows 环境静态并入 EXE。Android 需要系统加载器和 ART。独立 EXE 和 ELF **超过 20 MiB** 时，工作流按 SHA-256 核对上游 [UPX 5.3.1](https://github.com/upx/upx/releases/tag/v5.3.1)，压缩后执行完整性检查和启动测试。APK 和 JNI 动态库不使用 UPX。Android 在签名前用固定 NDK 的 llvm-strip 去除调试符号，再通过 APK 标准 ZIP 压缩打包原生库。系统安装时解压，需额外的安装空间。

Windows 按行丢弃使用 libgit2 重读索引与工作区差异，并与当前预览逐字节核对。通过 core/lines.cpp 在内存中重建完整原文和去除所选变更后的内容，不创建临时 Git 对象。工作区字节与原文不同的情况下，仅接受能完整匹配的 LF 到 CRLF 检出转换。按行丢弃及其恢复均锁定索引但不改写索引。Windows 用户的 DPAPI 保护本机恢复记录。无新增依赖。

Windows 的外部合并接续使用 libgit2 和 Win32 文件句柄。core/worktree_win.hpp 提供普通文件检查、索引锁和条件写回，供丢弃恢复与逐文件解决冲突共用。中止合并复用 core/discard.cpp 的 DPAPI 恢复记录和批量回滚，普通暂存文件与未解决冲突分别保存。core/merge_continue.cpp 只编入 Windows 静态库，无需安装 Git。其他平台尚未开放这条写入路径。

## 随包开源依赖

2026-12-28 根据 [vcpkg 基线](https://github.com/microsoft/vcpkg/tree/cc45850c99c93a2e423e923cd99a14096f242258/ports)、CMake、Gradle 和 Actions 安装清单复核。表中列出主要许可，完整文本见安装包 share 和 MD4C-LICENSE.md。没有引入第三方闭源客户端 SDK。仓库热度只是一项参考，本次是来源、许可证和链接方式审查，未逐行审计所有上游代码。

| 源码 | 用途 | 许可证与注意事项 |
| --- | --- | --- |
| [libgit2](https://github.com/libgit2/libgit2) 1.9.8 | Git 对象和工作树 | GPLv2 带链接例外，Git HTTPS 使用本项目的 libcurl 传输 |
| [curl](https://github.com/curl/curl) 8.24.0 | GitHub、WebDAV、代理 | curl license，Windows 使用系统 TLS |
| [OpenSSL](https://github.com/openssl/openssl) 3.5.10 | 摘要、随机数、TLS | Apache-2.0 |
| [libssh](https://gitlab.com/libssh/libssh-mirror) 0.12.2 | SSH 密钥、证书和分支访问 | LGPL-2.1-or-later，保留源码和重新链接路径 |
| [libzip](https://github.com/nih-at/libzip) 1.11.4 | AES 加密 ZIP | BSD-3-Clause |
| [JSON for Modern C++](https://github.com/nlohmann/json) 3.12.0 | 数据模型与序列化 | MIT |
| [MD4C](https://github.com/mity/md4c) 0.5.2 | Markdown 解析 | MIT，固定源码 SHA-256，只编译解析器 |
| [PCRE2](https://github.com/PCRE2Project/pcre2) 10.50 | libgit2 正则后端 | BSD 系列，显式替换默认的旧 PCRE |
| [http-parser](https://github.com/nodejs/http-parser) 2.9.4 | 固定 libgit2 端口的传递依赖 | MIT，上游已归档。升级 libgit2 端口时评估迁移，应用的 HTTP 请求经 libcurl |
| [zlib](https://github.com/madler/zlib) 1.4 | 压缩 | Zlib |

发布包使用固定 vcpkg 基线，集成测试另用 Ubuntu 系统开发包验证兼容性。Android 应用未声明第三方 Java 运行依赖。vcpkg 的 CMake 辅助包仅用于构建。CI 根据实际安装清单检查包名和许可文件，新增依赖需要更新审查记录。重新链接 libssh 时可在派生仓库中替换对应开源端口并使用同一套 Actions，Android 需使用自己的签名。
