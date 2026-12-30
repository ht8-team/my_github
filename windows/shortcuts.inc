// Only unconditional menu bindings have a command id. Context-sensitive
// bindings (e.g. Ctrl+R) are described independently of this repository.
struct ShortcutGuide {
    enum Group { All,General,View,Repositories,Branches,Changes,Diff,History,Online };
    static constexpr const wchar_t* names[]={L"全部",L"常用",L"视图",L"仓库",L"分支",L"变更",L"差异",L"历史记录",L"在线工作台"};
    struct Binding {Group group;int command;const wchar_t* title;const wchar_t* keys;};
    static constexpr Binding bindings[]={
        {General,SHORTCUT_GUIDE,L"查看键盘快捷键",L"Ctrl+/"},
        {General,CREATE_REPO,L"新建仓库",L"Ctrl+N"},
        {General,LOCAL_OPEN,L"添加本地仓库",L"Ctrl+O"},
        {General,GIT_CLONE,L"克隆 GitHub 仓库",L"Ctrl+Shift+O"},
        {General,APP_OPTIONS,L"打开选项",L"Ctrl+,"},
        {General,APP_APPEARANCE,L"选择外观和配色",L"Ctrl+Shift+Y"},
        {General,0,L"聚焦本地仓库菜单栏",L"F10"},
        {General,RELOAD,L"刷新当前视图",L"F5"},
        {View,LOCAL_CHANGES,L"查看变更",L"Ctrl+1"},
        {View,LOCAL_HISTORY,L"查看历史记录",L"Ctrl+2"},
        {View,REPOSITORY,L"切换仓库",L"Ctrl+T"},
        {View,BRANCH_PICK,L"切换分支",L"Ctrl+B"},
        {View,WORKTREE_PICK,L"查看工作树列表",L"Ctrl+Alt+W"},
        {View,VIEW_FULLSCREEN,L"进入或退出全屏",L"F11"},
        {View,VIEW_ZOOM_IN,L"放大工作区",L"Ctrl+="},
        {View,VIEW_ZOOM_OUT,L"缩小工作区",L"Ctrl+-"},
        {View,VIEW_ZOOM_RESET,L"重置缩放为 100%",L"Ctrl+0"},
        {View,PANE_SHRINK,L"缩窄当前栏",L"Ctrl+8"},
        {View,PANE_EXPAND,L"加宽当前栏",L"Ctrl+9"},
        {Repositories,0,L"在仓库列表显示或收起详情",L"F1"},
        {Repositories,0,L"在仓库列表检查本地状态",L"F5"},
        {Repositories,0,L"在仓库列表设置别名",L"F2"},
        {Repositories,0,L"在仓库列表复制本地路径",L"Ctrl+C"},
        {Repositories,0,L"在仓库列表确认移除",L"Delete"},
        {Repositories,GIT_FETCH,L"抓取 origin",L"Ctrl+Shift+T"},
        {Repositories,GIT_PULL,L"快进拉取",L"Ctrl+Shift+P"},
        {Repositories,GIT_PUSH,L"推送分支或发布仓库",L"Ctrl+P"},
        {Repositories,TREE_NEW,L"新建工作树",L"Ctrl+Shift+W"},
        {Repositories,REPO_ACCOUNT,L"切换仓库账号和工作目录",L"Ctrl+Shift+K"},
        {Repositories,LIB_WEB,L"在 GitHub 上查看仓库",L"Ctrl+Shift+G"},
        {Repositories,FORK_ISSUE,L"在 GitHub 上新建议题",L"Ctrl+I"},
        {Repositories,TOOL_SHELL,L"在终端中打开",L"Ctrl+`"},
        {Repositories,LOCAL_INFO,L"在资源管理器中显示",L"Ctrl+Shift+F"},
        {Repositories,TOOL_EDITOR,L"在默认编辑器中打开",L"Ctrl+Shift+A"},
        {Repositories,TOOL_ONCE,L"仅本次选择编辑器",L"Ctrl+Alt+Shift+A"},
        {Repositories,LIB_REMOVE,L"从列表移除仓库",L"Ctrl+Backspace"},
        {Branches,NEW_BRANCH,L"新建分支",L"Ctrl+Shift+N"},
        {Branches,BRANCH_RENAME,L"重命名当前分支",L"Ctrl+Shift+R"},
        {Branches,BRANCH_DELETE,L"选择已合并的分支并核对删除",L"Ctrl+Shift+D"},
        {Branches,BRANCH_UPDATE,L"从默认分支更新",L"Ctrl+Shift+U"},
        {Branches,0,L"在分支列表显示或收起详情",L"F1"},
        {Branches,LOG_COMPARE,L"比较分支（分支列表中直接比较选中项）",L"Ctrl+Shift+B"},
        {Branches,BRANCH_COMPARE_WEB,L"在 GitHub 上比较已发布的分支",L"Ctrl+Shift+C"},
        {Branches,BRANCH_WEB,L"在 GitHub 上查看分支",L"Ctrl+Alt+B"},
        {Branches,PR_PREVIEW,L"本地预览拉取请求",L"Ctrl+Alt+P"},
        {Branches,0,L"查看或创建拉取请求",L"Ctrl+R"},
        {Branches,BRANCH_MERGE,L"合并到当前分支",L"Ctrl+Shift+M"},
        {Branches,BRANCH_SQUASH,L"压缩合并到当前分支",L"Ctrl+Shift+H"},
        {Branches,BRANCH_REBASE,L"变基当前分支",L"Ctrl+Shift+E"},
        {Branches,0,L"分支面板中切换至拉取请求或返回",L"Ctrl+Tab"},
        {Changes,CF_TOGGLE_BAR,L"显示或隐藏变更筛选栏",L"Ctrl+L"},
        {Changes,0,L"在路径筛选框中打开筛选条件",L"Alt+↓"},
        {Changes,0,L"在提交框查看提交条件或完整分支名",L"F1"},
        {Changes,0,L"提交框内选择下一处拼写提示",L"F7"},
        {Changes,0,L"提交框内选择上一处拼写提示",L"Shift+F7"},
        {Changes,0,L"打开提交框的编辑和拼写菜单",L"Shift+F10"},
        {Changes,LOCAL_SUMMARY,L"聚焦提交摘要",L"Ctrl+G"},
        {Changes,0,L"核对并提交勾选的变更",L"Ctrl+Enter"},
        {Changes,FILE_SELECT_ALL,L"选中全部可见文件行",L"Ctrl+A"},
        {Changes,LOCAL_TOGGLE,L"切换所选文件的勾选状态",L"Space"},
        {Changes,0,L"在文件列表复制相对路径",L"Ctrl+C"},
        {Changes,0,L"核对丢弃所选文件的变更",L"Delete"},
        {Changes,DISCARD_ALL,L"核对丢弃全部变更（含筛选外）",L"Ctrl+Shift+Backspace"},
        {Changes,STASH_SAVE,L"搁置全部更改",L"Ctrl+Shift+S"},
        {Changes,STASH_VIEW,L"显示或隐藏搁置记录",L"Ctrl+H"},
        {Diff,DIFF_FIND,L"在当前文件的差异中查找",L"Ctrl+F"},
        {Diff,0,L"跳到下一处匹配",L"F3"},
        {Diff,0,L"跳到上一处匹配",L"Shift+F3"},
        {Diff,0,L"复制选中的代码",L"Ctrl+C"},
        {Diff,0,L"全选代码或勾选所有变更行",L"Ctrl+A"},
        {Diff,0,L"从上次选择处连续勾选或取消",L"Shift+Space"},
        {Diff,0,L"取消正在拖动的行号选择",L"Esc"},
        {Diff,0,L"清空变更行的勾选",L"Ctrl+Shift+Space"},
        {Diff,0,L"在差异区展开整个文件",L"Num +"},
        {Diff,0,L"恢复原视图或收起已展开的行",L"Num −"},
        {Diff,0,L"向下展开折叠的上下文",L"Enter"},
        {Diff,0,L"向上展开折叠的上下文",L"Shift+Enter"},
        {Diff,0,L"核对丢弃一行或整块变更",L"Delete"},
        {Diff,0,L"核对丢弃这组连续修改",L"Shift+Delete"},
        {History,FILE_JUMP,L"在历史或搁置中定位文件",L"Ctrl+L"},
        {History,0,L"在列表展开或收起单条提交说明",L"Enter"},
        {History,0,L"收起提交说明并返回列表",L"Esc"},
        {History,0,L"在提交说明中选择下一条引用",L"F8"},
        {History,0,L"在提交说明中选择上一条引用",L"Shift+F8"},
        {History,0,L"在 GitHub 打开选中的引用",L"Enter"},
        {History,0,L"选中已加载的全部提交",L"Ctrl+A"},
        {History,0,L"在历史列表复制提交 ID",L"Ctrl+C"},
        {History,0,L"显示提交或文件详情提示",L"F1"},
        {Online,0,L"搜索 GitHub 仓库",L"Ctrl+K"},
        {Online,0,L"返回上一页",L"Alt+Left"},
        {Online,0,L"在文件正文中查找",L"Ctrl+F"},
        {Online,0,L"跳到文件行号",L"Ctrl+G"},
    };
    static const wchar_t* keysFor(int command) {
        if(command)for(auto& item:bindings)if(command==item.command)return item.keys;
        return L"";
    }
    static bool pressed(WPARAM key) {
        return (key==VK_OEM_2 || key==VK_DIVIDE) && GetKeyState(VK_CONTROL)<0 &&
            GetKeyState(VK_SHIFT)>=0 && GetKeyState(VK_MENU)>=0;
    }
    std::vector<const Binding*> visible;
    void filter(HWND h);
    void draw(HWND h,const DRAWITEMSTRUCT& d) const;
    static LRESULT CALLBACK input(HWND,UINT,WPARAM,LPARAM,UINT_PTR,DWORD_PTR);
    static INT_PTR CALLBACK proc(HWND,UINT,WPARAM,LPARAM);
};
