// Only open a new, volatile test key. The screen fixture never reads or writes
// the application's real settings, including on failure.
bool paneWindows(HWND h) {
    auto path=L"Software\\MyGitHub-Layout-Fixture-"+std::to_wstring(GetCurrentProcessId())+
        L"-"+std::to_wstring(GetTickCount64());
    HKEY key{};
    DWORD disposition{};
    if(RegCreateKeyExW(HKEY_CURRENT_USER,path.c_str(),0,nullptr,REG_OPTION_VOLATILE,
        KEY_READ|KEY_WRITE,nullptr,&key,&disposition)!=ERROR_SUCCESS)return false;
    RegCloseKey(key);
    if(disposition!=REG_CREATED_NEW_KEY)return false;
    panes.key=path;
    struct Cleanup {
        ~Cleanup() {
            RegDeleteKeyW(HKEY_CURRENT_USER,panes.key.c_str());
            panes.key.clear();panes.load();
        }
    } cleanup;
    auto fail=[&](int line) {
        std::cerr<<"Layout at "<<line<<" failed, sidebar "<<divider.left<<", files "
                 <<localView.filesWidth<<", requested "<<panes.side<<"/"<<panes.history<<"/"<<panes.stash<<std::endl;
        return false;
    };
    panes.pullFiles=311;panes.syncFiles=203;
    panes.save(Pane::pullFiles);panes.save(Pane::syncFiles);
    PaneWidths compare;
    compare.key=panes.key;compare.load();
    if(compare.pullFiles!=311 || compare.syncFiles!=203)return fail(__LINE__);
    panes.pullFiles=250;panes.syncFiles=250;
    panes.save(Pane::pullFiles);panes.save(Pane::syncFiles);compare.load();
    if(compare.pullFiles!=250 || compare.syncFiles!=250)return fail(__LINE__);
    auto drag=[&](RECT area,int delta,bool cancel=false) {
        int x=area.left+1,y=area.top+12;
        SendMessageW(h,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(x,y));
        if(!dividerDrag.active || GetCapture()!=h)return false;
        SendMessageW(h,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(x+px(h,delta),y));
        SendMessageW(h,cancel?WM_CANCELMODE:WM_LBUTTONUP,0,MAKELPARAM(x+px(h,delta),y));
        return !dividerDrag.active && GetCapture()!=h;
    };
    auto reset=[&](RECT area) {
        SendMessageW(h,WM_LBUTTONDBLCLK,MK_LBUTTON,MAKELPARAM(area.left+1,area.top+12));
    };
    auto shortcut=[&](int control,int keyCode) {
        BYTE previous[256]{},keys[256]{};
        keys[VK_CONTROL]=0x80;
        if(!GetKeyboardState(previous) || !SetKeyboardState(keys))return false;
        send(h,control,WM_KEYDOWN,keyCode);
        return SetKeyboardState(previous)!=FALSE;
    };
    auto width=[&](int id) {
        RECT r{};GetWindowRect(GetDlgItem(h,id),&r);
        if(id==RELOAD && IsWindowVisible(GetDlgItem(h,SYNC_MORE))) {
            RECT arrow{};GetWindowRect(GetDlgItem(h,SYNC_MORE),&arrow);
            if(arrow.left!=r.right || arrow.top!=r.top || arrow.bottom!=r.bottom)return -1L;
            r.right=arrow.right;
        }
        return r.right-r.left;
    };
    auto grip=[&](int id,RECT area) {
        POINT p{area.left+1,area.top+px(h,12)};ClientToScreen(h,&p);
        return send(h,id,WM_NCHITTEST,0,MAKELPARAM(p.x,p.y))==HTTRANSPARENT;
    };
    PaneWidths restored;
    restored.key=panes.key;
    if(width(BRANCH_PICK)!=px(h,230) || width(RELOAD)!=px(h,230) ||
       !grip(BRANCH_PICK,panes.branchGrip) || !grip(localView.syncMenu?SYNC_MORE:RELOAD,panes.syncGrip) ||
       !drag(panes.branchGrip,145) || !drag(panes.syncGrip,60) ||
       !drag(panes.branchGrip,-30,true) || !shortcut(BRANCH_PICK,'9') ||
       !shortcut(RELOAD,'8'))return fail(__LINE__);
    restored.load();
    if(restored.branch!=380 || restored.sync!=285 || width(BRANCH_PICK)!=px(h,380) ||
       width(RELOAD)!=px(h,285) || !snapshot(h,L"toolbar-wide"))return fail(__LINE__);
    Picker widePicker{BRANCH_PICK,{L"main",L"feature/pins"},0};
    auto panel=CreateDialogParamW(app,MAKEINTRESOURCEW(PICKER_DIALOG),h,pickerProc,(LPARAM)&widePicker);
    RECT rect{};GetWindowRect(panel,&rect);
    if(!panel || rect.right-rect.left!=width(BRANCH_PICK))return fail(__LINE__);
    DestroyWindow(panel);
    SetWindowPos(h,nullptr,0,0,840,560,SWP_NOZORDER);
    if(width(BRANCH_PICK)>=px(h,380) || width(RELOAD)!=px(h,230) ||
       !shortcut(BRANCH_PICK,'9') || panes.branch!=380 || panes.sync!=285)return fail(__LINE__);
    SetWindowPos(h,nullptr,0,0,1160,768,SWP_NOZORDER);
    if(width(BRANCH_PICK)!=px(h,380) || width(RELOAD)!=px(h,285))return fail(__LINE__);
    reset(panes.branchGrip);reset(panes.syncGrip);
    restored.load();
    if(restored.branch!=230 || restored.sync!=230 || panes.side!=250)return fail(__LINE__);
    preferences.alwaysTrees=true;arrange(h);
    if(!IsWindowVisible(GetDlgItem(h,WORKTREE_PICK)) || width(WORKTREE_PICK)!=px(h,230) ||
       !grip(WORKTREE_PICK,panes.treeGrip) || !drag(panes.treeGrip,36) ||
       !drag(panes.treeGrip,-20,true) || !shortcut(WORKTREE_PICK,'9'))return fail(__LINE__);
    restored.load();
    if(restored.tree!=271 || panes.tree!=271 || width(WORKTREE_PICK)!=px(h,271))return fail(__LINE__);
    reset(panes.treeGrip);restored.load();
    if(restored.tree!=230 || width(WORKTREE_PICK)!=px(h,230))return fail(__LINE__);
    preferences.alwaysTrees=false;arrange(h);
    if(IsWindowVisible(GetDlgItem(h,WORKTREE_PICK)))return fail(__LINE__);
    if(!localView.stash || !drag(divider,40) || !drag(fileDivider,65) ||
       panes.side!=290 || panes.stash!=315 || panes.history!=250)return fail(__LINE__);
    if(!drag(fileDivider,-42,true) || panes.stash!=315 || !shortcut(LOG_FILES,'8') ||
       !shortcut(ITEMS,'9') || panes.stash!=310 || panes.side!=295)return fail(__LINE__);
    restored.load();
    if(restored.side!=295 || restored.stash!=310 || restored.history!=250 ||
       !snapshot(h,L"stash-widths"))return fail(__LINE__);
    SetWindowPos(h,nullptr,0,0,840,560,SWP_NOZORDER);
    if(localView.filesWidth>=px(h,310) || !shortcut(LOG_FILES,'9') || panes.stash!=310)return fail(__LINE__);
    SetWindowPos(h,nullptr,0,0,1160,768,SWP_NOZORDER);
    if(localView.filesWidth!=px(h,310) || divider.left!=px(h,295))return fail(__LINE__);
    reset(fileDivider);reset(divider);
    restored.load();
    if(restored.side!=250 || restored.stash!=250 || localView.filesWidth!=px(h,250) ||
       divider.left!=px(h,250))return fail(__LINE__);
    DWORD invalid=0xffffffff;
    if(RegSetKeyValueW(HKEY_CURRENT_USER,path.c_str(),L"Sidebar",REG_DWORD,&invalid,sizeof(invalid))!=ERROR_SUCCESS)
        return fail(__LINE__);
    restored.load();
    return restored.side==250 || fail(__LINE__);
}
