std::string repositoryRemote(const std::string& path) {
    if(localMode && path==desktop.path)return desktop.origin.value("repo","");
    auto entry=repoLibrary.origins.find(path);
    return entry==repoLibrary.origins.end()?"":entry->second;
}
std::string repositoryWebUrl(const std::string& path,int command) {
    auto repo=repoLibrary.target(path,repositoryRemote(path));
    if(repo.empty() || mygh::githubRepository(repo)!=repo)return {};
    return "https://github.com/"+repo+(command==FORK_ISSUE?"/issues/new/choose":"");
}
bool canAddWorktree();
bool canSwitchRepositoryAccount(bool listed=false);
void openListedRepositorySettings(HWND h,const std::string& path);
#include "repository_profile_menu.inc"
void switchRepositoryAccount(HWND h,const std::string& folder,const std::optional<RepositoryProfile>& preferred=std::nullopt);
bool pinCommand(int id) {return id==LIB_PIN || id==LIB_UNPIN || id==LIB_PIN_UP || id==LIB_PIN_DOWN;}
bool changeRepositoryPin(HWND h,int id,const std::string& path) {
    if(!pinCommand(id) || !repoLibrary.contains(path))return false;
    bool moved=id==LIB_PIN_UP || id==LIB_PIN_DOWN;
    bool applied=false;
    if(!editLibrary(h,[&](auto& list) {
        // Use the latest library under its per-profile lock. A reorder must
        // still refer to the same neighbours the user saw in this window.
        if(!list.contains(path) || list.pinned!=repoLibrary.pinned)return;
        if(moved)list.movePin(path,id==LIB_PIN_UP?-1:1);
        else list.setPinned(path,id==LIB_PIN);
        applied=true;
    }))return false;
    if(!applied){set(h,STATUS,L"仓库列表已变化，请重新打开列表核对。");return false;}
    set(h,STATUS,(moved?L"已调整置顶顺序    ":id==LIB_PIN?L"已置顶    ":L"已取消置顶    ")+repositoryTitle(path));
    return true;
}
HMENU RepositoryMenu::build(bool toolbar,bool unavailable) {
    profiles.clear();
    auto menu=CreatePopupMenu();
    if(unavailable)AppendMenuW(menu,MF_STRING,LIB_LOCATE,L"重新定位仓库…\tEnter");
    AppendMenuW(menu,MF_STRING,RELOAD,toolbar?L"刷新当前仓库\tF5":preferences.repositoryIndicators?L"刷新仓库状态\tF5":L"检查此仓库状态\tF5");
    AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
    AppendMenuW(menu,MF_STRING|(fetching.job?MF_GRAYED:0),REPOSITORY_SETTINGS,L"仓库设置…");
    bool active=localMode && path==desktop.path;
    appendProfiles(menu,active,unavailable);
    bool switching=!localMode || localView.amendSha.empty();
    AppendMenuW(menu,MF_STRING|(active || switching?0:MF_GRAYED),WORKTREE_PICK,L"查看工作树…\tCtrl+Alt+W");
    AppendMenuW(menu,MF_STRING|((active?canAddWorktree():switching)?0:MF_GRAYED),TREE_NEW,L"新建工作树…\tCtrl+Shift+W");
    AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
    auto pin=std::find(repoLibrary.pinned.begin(),repoLibrary.pinned.end(),path);
    bool pinned=pin!=repoLibrary.pinned.end();
    std::wstring pinLabel=pinned?L"取消置顶":L"置顶仓库";
    if(!toolbar)pinLabel+=L"\tCtrl+D";
    AppendMenuW(menu,MF_STRING|(repoLibrary.contains(path)?0:MF_GRAYED),pinned?LIB_UNPIN:LIB_PIN,pinLabel.c_str());
    if(pinned && !toolbar) {
        AppendMenuW(menu,MF_STRING|(pin==repoLibrary.pinned.begin()?MF_GRAYED:0),LIB_PIN_UP,L"向上移动置顶项\tCtrl+Shift+↑");
        AppendMenuW(menu,MF_STRING|(pin+1==repoLibrary.pinned.end()?MF_GRAYED:0),LIB_PIN_DOWN,L"向下移动置顶项\tCtrl+Shift+↓");
    }
    bool alias=repoLibrary.aliases.contains(path);
    std::wstring rename=alias?L"更改仓库别名…":L"创建仓库别名…";
    if(!toolbar)rename+=L"\tF2";
    AppendMenuW(menu,MF_STRING,LIB_ALIAS,rename.c_str());
    if(alias)AppendMenuW(menu,MF_STRING,LIB_RESET,L"移除别名");
    AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
    AppendMenuW(menu,MF_STRING,LIB_COPY_NAME,L"复制仓库名称");
    AppendMenuW(menu,MF_STRING,LIB_COPY_PATH,toolbar?L"复制本地路径":L"复制本地路径\tCtrl+C");
    AppendMenuW(menu,MF_STRING|(repositoryRemote(path).empty()?MF_GRAYED:0),LIB_WEB,L"在 GitHub 上查看");
    AppendMenuW(menu,MF_STRING,TOOL_EDITOR,menuText(externalTools.editorCaption()).c_str());
    AppendMenuW(menu,MF_STRING,TOOL_SHELL,L"在终端中打开");
    AppendMenuW(menu,MF_STRING,LIB_REVEAL,L"在资源管理器中显示");
    AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
    AppendMenuW(menu,MF_STRING,LIB_REMOVE,toolbar?L"移除仓库…":L"移除仓库…\tDelete");
    if(unavailable)for(int id:{REPOSITORY_SETTINGS,REPO_ACCOUNT,WORKTREE_PICK,TREE_NEW,TOOL_EDITOR,TOOL_SHELL,LIB_REVEAL})
        EnableMenuItem(menu,id,MF_BYCOMMAND|MF_GRAYED);
    return menu;
}
void showCurrentRepositoryMenu(HWND h,LPARAM location) {
    if(desktop.busy() || desktop.path.empty())return;
    const auto path=desktop.path,owner=recentOwner();
    POINT point{short(LOWORD(location)),short(HIWORD(location))};
    if(location==-1) {
        RECT r{};GetWindowRect(GetDlgItem(h,REPOSITORY),&r);
        point={r.left,r.bottom};
    }
    RepositoryMenu popup{path};
    auto menu=popup.build(true);
    int id=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY,point.x,point.y,0,h,nullptr);
    DestroyMenu(menu);
    if(!id || !localMode || desktop.busy() || desktop.path!=path || recentOwner()!=owner)return;
    if(auto it=popup.profiles.find(id);it!=popup.profiles.end())
        switchRepositoryAccount(h,path,it->second);
    else SendMessageW(h,WM_COMMAND,id,0);
}
bool repositoryDivider(WPARAM w,LPARAM l) {
    if(w!=REPO_DIVIDER)return false;
    auto& item=*reinterpret_cast<DRAWITEMSTRUCT*>(l);
    fill(item.hDC,item.rcItem,surface);
    fill(item.hDC,{0,0,item.rcItem.right,1},border());
    return true;
}
struct LibraryForm {
    std::string path,name;
    bool remove;
    void validate(HWND h) {
        auto value=text(h,LIB_NAME);
        auto first=value.find_first_not_of(L" \t　");
        if(first==value.npos)value.clear();
        else value=value.substr(first,value.find_last_not_of(L" \t　")-first+1);
        bool valid=!value.empty() && value.size()<=128 &&
            std::none_of(value.begin(),value.end(),[](wchar_t c){return c<32 || c==127;});
        name=valid?toUtf8(value):"";
        enabled(h,IDOK,valid && value!=repositoryTitle(path));
        set(h,INFO,valid?L"别名只在此账号的仓库列表中显示。本地目录和 GitHub 上的名称保持不变。":
            L"请填写 1 至 128 个字符的别名，不能包含控制字符。");
    }
};
INT_PTR CALLBACK libraryProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    auto form=reinterpret_cast<LibraryForm*>(GetWindowLongPtrW(h,DWLP_USER));
    if(msg==WM_INITDIALOG) {
        form=reinterpret_cast<LibraryForm*>(l);SetWindowLongPtrW(h,DWLP_USER,l);
        styleDialog(h);
        send(h,LIB_TITLE,WM_SETFONT,(WPARAM)heading,TRUE);
        send(h,INFO,WM_SETFONT,(WPARAM)smallFont,TRUE);
        set(h,LIB_PATH,wide(form->path));
        if(form->remove) {
            set(h,HEADING,repositoryTitle(form->path)+L"    ·    "+(selected<0?L"本机":wide(display(accounts.at(selected)))));
            set(h,INFO,L"仅从当前账号的仓库列表中移除。磁盘中的文件、未提交的更改和远程仓库都会保留。");
            SetFocus(GetDlgItem(h,IDCANCEL));return FALSE;
        }
        if(repoLibrary.aliases.contains(form->path)){set(h,LIB_TITLE,L"更改仓库别名");set(h,IDOK,L"保存");}
        set(h,LIB_NAME,repositoryTitle(form->path));form->validate(h);
        SetFocus(GetDlgItem(h,LIB_NAME));send(h,LIB_NAME,EM_SETSEL,0,-1);return FALSE;
    }
    if(msg==WM_DRAWITEM)return repositoryDivider(w,l);
    if(msg!=WM_COMMAND || !form)return FALSE;
    if(LOWORD(w)==LIB_NAME && HIWORD(w)==EN_CHANGE){form->validate(h);return TRUE;}
    if(LOWORD(w)==IDOK && !IsWindowEnabled(GetDlgItem(h,IDOK)))return TRUE;
    if(LOWORD(w)==IDOK || LOWORD(w)==IDCANCEL){EndDialog(h,LOWORD(w));return TRUE;}
    return FALSE;
}
bool repositoryAction(int id) {
    return pinCommand(id) || id==FORK_ISSUE || (id>=LIB_ALIAS && id<=LIB_REVEAL) || id==TOOL_EDITOR || id==TOOL_SHELL;
}
void repositoryCommand(HWND h,int id,std::string path) {
    if(pinCommand(id)){changeRepositoryPin(h,id,path);return;}
    if(id==TOOL_EDITOR || id==TOOL_ONCE || id==TOOL_SHELL) {
        openWorkspaceTool(h,id,path);return;
    }
    if(id==LIB_CLEAR) {
        if(editLibrary(h,[](auto& list){list.recent.clear();list.locations.clear();}))
            set(h,STATUS,L"已清空最近记录，仍可在全部仓库中打开");
        return;
    }
    if(id==LIB_WEB || id==FORK_ISSUE) {
        auto url=repositoryWebUrl(path,id);
        if(!url.empty())browser(h,url);
        else set(h,STATUS,L"此仓库没有可用的 GitHub 地址");
        return;
    }
    if(id==LIB_COPY_PATH || id==LIB_COPY_NAME) {
        Reader copy;copy.original=id==LIB_COPY_PATH?path:toUtf8(folderName(path));
        copy.copy(h,id==LIB_COPY_PATH?L"已复制本地路径":L"已复制仓库名称");return;
    }
    if(id==LIB_REVEAL) {
        std::error_code error;
        if(!std::filesystem::is_directory(wide(path),error) ||
           (INT_PTR)ShellExecuteW(h,L"open",wide(path).c_str(),nullptr,nullptr,SW_SHOWNORMAL)<=32)
            set(h,STATUS,L"无法打开仓库目录，请检查本地路径");
        return;
    }
    if(!repoLibrary.contains(path))return;
    LibraryForm form{path,{},id==LIB_REMOVE};
    if(id==LIB_ALIAS || id==LIB_REMOVE) {
        if(DialogBoxParamW(app,MAKEINTRESOURCEW(form.remove?LIB_REMOVE_DIALOG:LIB_DIALOG),h,libraryProc,(LPARAM)&form)!=IDOK)return;
    } else if(id!=LIB_RESET)return;
    if(!editLibrary(h,[&](auto& list) {
        if(!list.contains(path))throw std::runtime_error("仓库记录已变化");
        if(form.remove)list.forget(path);
        else if(id==LIB_RESET || form.name==toUtf8(folderName(path)))list.aliases.erase(path);
        else list.aliases[path]=form.name;
    }))return;
    if(localMode && desktop.path==path) {
        if(form.remove) {
            desktop.stopAmend(h);
            desktop.messages[desktop.draftKey]=desktop.draft(h);
            desktop.draftKey={};
            retireFetch(h);
            forgetHistory(h);
            imageReview.replace(h);localMode=false;localLog=false;
            send(h,HEADING,WM_SETFONT,(WPARAM)heading,TRUE);
            enabled(h,RELOAD,true);set(h,QUERY,L"");
            if(selected>=0 && !accounts.at(selected).contains("sshRepo"))home(h,WORKBENCH,{{"op","home"}});
            else home(h,NAV,{{"op","repos"}});
        } else set(h,REPOSITORY,repositoryTitle(path));
    }
    if(!localMode)arrange(h);
    set(h,STATUS,form.remove?L"已从列表移除，本地文件已保留":L"已更新仓库显示名称");
}
