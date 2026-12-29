struct WorktreeDriver {
    enum Action { Inspect,Linked,Detached,Main,Refresh } action;
    bool seen=false;
    ULONGLONG deadline=GetTickCount64()+8000;
    static void CALLBACK tick(HWND h,UINT,UINT_PTR,DWORD) {
        auto self=reinterpret_cast<WorktreeDriver*>(GetPropW(h,L"WorktreeDriver"));
        if(!self || self->seen)return;
        auto dlg=pickerTestPopup(h);
        auto require=[&](bool condition,int line) {
            if(condition)return;
            std::cerr<<"Worktree picker failed at "<<line<<" action "<<self->action<<" "
                     <<localView.worktrees.dump()<<std::endl;std::exit(416);
        };
        require(GetTickCount64()<self->deadline,__LINE__);
        if(!dlg || dlg==h || !IsWindowVisible(dlg) || !GetDlgItem(dlg,PICKER_LIST))return;
        auto picker=reinterpret_cast<Picker*>(GetWindowLongPtrW(dlg,DWLP_USER));
        require(picker && picker->trees() && picker->current>=0 && picker->current==picker->selectedRow(dlg) &&
            IsWindowVisible(picker->foldout.worktree) && send(dlg,PICKER_LIST,LB_GETCOUNT)==4 &&
            picker->headings.front()==L"主工作树" && picker->headings.at(1)==L"关联工作树",__LINE__);
        self->seen=true;
        require(std::any_of(localView.worktrees.begin(),localView.worktrees.end(),[](const Json& row){
            return row.value("locked",false) && row.contains("identity") && row.at("identity").value("branch","x").empty();
        }),__LINE__);
        if(self->action==Refresh) {send(dlg,QUERY,WM_KEYDOWN,VK_F5);return;}
        if(self->action==Inspect) {
            require(snapshot(h,L"foldout-worktrees"),__LINE__);
            set(dlg,QUERY,L"not-a-registered-folder");
            require(!IsWindowEnabled(GetDlgItem(dlg,IDOK)) && !IsWindowVisible(GetDlgItem(dlg,PICKER_LIST)) &&
                snapshot(dlg,L"worktrees-empty"),__LINE__);
            set(dlg,QUERY,L"offline-");
            require(send(dlg,PICKER_LIST,LB_GETCOUNT)==1,__LINE__);
            SendMessageW(dlg,WM_COMMAND,IDOK,0);
            require(IsWindowVisible(dlg) && picker->repoTips.visible &&
                picker->repoTips.content.find(L"目录不可用")!=std::wstring::npos,__LINE__);
            set(dlg,QUERY,L"侧栏预览");
            send(dlg,QUERY,WM_KEYDOWN,VK_F1);
            require(picker->repoTips.visible && picker->repoTips.content.find(L"feature/sidebar")!=std::wstring::npos,__LINE__);
            send(dlg,QUERY,WM_KEYDOWN,VK_ESCAPE);
            require(!picker->repoTips.visible,__LINE__);
            SendMessageW(dlg,WM_COMMAND,TREE_COPY_PATH,0);return;
        }
        set(dlg,QUERY,self->action==Linked?L"feature/sidebar":self->action==Detached?L"inspect-copy-":L"atlas-");
        require(send(dlg,PICKER_LIST,LB_GETCOUNT)==1 && picker->selectedRow(dlg)>=0,__LINE__);
        if(self->action==Linked) {
            require(snapshot(dlg,L"worktrees-filter"),__LINE__);
            send(dlg,QUERY,WM_KEYDOWN,VK_DOWN);
            require(GetFocus()==GetDlgItem(dlg,PICKER_LIST),__LINE__);
            send(dlg,PICKER_LIST,WM_KEYDOWN,VK_RETURN);
        } else {
            RECT r{};require(send(dlg,PICKER_LIST,LB_GETITEMRECT,0,(LPARAM)&r)!=LB_ERR,__LINE__);
            auto point=MAKELPARAM(30,r.bottom-10);
            send(dlg,PICKER_LIST,WM_LBUTTONDOWN,MK_LBUTTON,point);
            send(dlg,PICKER_LIST,WM_LBUTTONUP,0,point);
        }
    }
};
bool worktreeWindows(HWND h,bool night,const auto& settle) {
    using Driver=WorktreeDriver;
    auto fail=[&](int line) {
        std::cerr<<"Worktree window failed at "<<line<<" "<<toUtf8(text(h,STATUS))<<" "
                 <<localView.worktrees.dump()<<std::endl;return false;
    };
    auto run=[&](Driver::Action action) {
        Driver driver{action};
        if(!SetPropW(h,L"WorktreeDriver",&driver) || !SetTimer(h,125,40,Driver::tick))return false;
        SendMessageW(h,WM_COMMAND,WORKTREE_PICK,0);
        KillTimer(h,125);RemovePropW(h,L"WorktreeDriver");
        return driver.seen && settle();
    };
    auto folder=std::filesystem::absolute(night?"atlas-dark":"atlas-light");
    auto linked=std::filesystem::absolute(night?L"侧栏预览-dark":L"侧栏预览-light");
    if(IsWindowVisible(GetDlgItem(h,WORKTREE_PICK)))return fail(__LINE__);
    RECT previous{};GetWindowRect(h,&previous);
    MONITORINFO monitor{sizeof monitor};
    if(!GetMonitorInfoW(MonitorFromWindow(h,MONITOR_DEFAULTTONEAREST),&monitor))return fail(__LINE__);
    auto area=monitor.rcWork;
    SetWindowPos(h,nullptr,area.left,area.top,std::min<int>(960,area.right-area.left),
                 std::min<int>(680,area.bottom-area.top),SWP_NOZORDER);
    desktop.open(h,utfPath(folder));
    if(!settle() || localView.worktrees.size()!=4 || !IsWindowVisible(GetDlgItem(h,WORKTREE_PICK)) ||
       text(h,WORKTREE_PICK)!=folder.filename().wstring() || desktop.staged || rows.size()!=1)return fail(__LINE__);
    auto before=desktop.version;
    set(h,LOCAL_SUMMARY,L"主工作树的草稿");
    BYTE saved[256]{},keys[256]{};
    keys[VK_CONTROL]=keys[VK_MENU]=0x80;
    if(!GetKeyboardState(saved) || !SetKeyboardState(keys))return fail(__LINE__);
    send(h,ITEMS,WM_KEYDOWN,'W');
    if(!SetKeyboardState(saved))return fail(__LINE__);
    auto posted=[&] {
        MSG message{};
        return PeekMessageW(&message,h,WM_COMMAND,WM_COMMAND,PM_REMOVE) && LOWORD(message.wParam)==WORKTREE_PICK;
    };
    if(!posted() || !run(Driver::Refresh) || !posted() || !run(Driver::Inspect) || !OpenClipboard(h))return fail(__LINE__);
    auto memory=GetClipboardData(CF_UNICODETEXT);
    auto value=memory?static_cast<const wchar_t*>(GlobalLock(memory)):nullptr;
    bool ok=value && std::filesystem::equivalent(std::filesystem::path(value),linked);
    if(value)GlobalUnlock(memory);
    EmptyClipboard();CloseClipboard();
    if(!ok || !run(Driver::Linked) || desktop.version.at("branch")!="feature/sidebar" ||
       desktop.staged!=1 || rows.size()!=1 || !text(h,LOCAL_SUMMARY).empty() ||
       text(h,WORKTREE_PICK)!=linked.filename().wstring())return fail(__LINE__);
    set(h,LOCAL_SUMMARY,L"仅留在侧栏分支");
    SetWindowPos(h,nullptr,0,0,840,560,SWP_NOZORDER);
    if(!snapshot(h,L"worktrees-compact") || !run(Driver::Detached) || !localView.detached ||
       desktop.version.at("head")!=before.at("head") || !rows.empty())return fail(__LINE__);
    SetWindowPos(h,nullptr,previous.left,previous.top,previous.right-previous.left,previous.bottom-previous.top,SWP_NOZORDER);
    if(!run(Driver::Main) || desktop.version!=before || text(h,LOCAL_SUMMARY)!=L"主工作树的草稿" ||
       !run(Driver::Linked) || text(h,LOCAL_SUMMARY)!=L"仅留在侧栏分支" || !run(Driver::Main))return fail(__LINE__);
    std::cout<<"PASS worktree picker, detached HEAD, missing folder and independent drafts"<<std::endl;
    return true;
}
