// Exercise the actual child window and its command dispatch in both themes.
bool menuWindows(HWND h) {
    auto draft=text(h,LOCAL_SUMMARY);auto checked=patchView.picked();
    auto fail=[&](int line) {
        std::cerr<<"Menu check "<<line<<" menu "<<titleBar.openMenu<<" row "<<menuPane.current()
                 <<" focus "<<GetDlgCtrlID(GetFocus())<<" capture "<<GetDlgCtrlID(GetCapture())
                 <<" top "<<send(h,MENU_PANE,LB_GETTOPINDEX)<<std::endl;
        return false;
    };
    auto shown=[&](int id) {
        return titleBar.openMenu==id && IsWindowVisible(menuPane.list) &&
               GetFocus()==menuPane.list && GetCapture()==menuPane.list;
    };
    auto at=[&](int command) {
        int n=menuPane.current();
        return menuPane.selectable(n) && menuPane.entries[n].command==command;
    };
    auto key=[&](int k){send(h,MENU_PANE,WM_KEYDOWN,k);};
    auto point=[&](int command) {
        int n=0;
        for(auto& entry:menuPane.entries) {
            if(entry.command==command) {
                RECT r{};send(h,MENU_PANE,LB_GETITEMRECT,n,LPARAM(&r));
                return MAKELPARAM(px(h,12),(r.top+r.bottom)/2);
            }
            ++n;
        }
        return MAKELPARAM(-1,-1);
    };
    auto click=[&](LPARAM p) {
        send(h,MENU_PANE,WM_LBUTTONDOWN,MK_LBUTTON,p);
        send(h,MENU_PANE,WM_LBUTTONUP,0,p);
    };
    auto closed=[&](int id) {
        return !titleBar.openMenu && !IsWindowVisible(menuPane.list) &&
               GetCapture()!=menuPane.list && GetFocus()==GetDlgItem(h,id);
    };
    SetFocus(GetDlgItem(h,LOCAL_SUMMARY));
    SendMessageW(h,WM_COMMAND,MENU_FILE,0);
    if(!shown(MENU_FILE) || !at(CREATE_REPO) ||
       !(send(h,MENU_PANE,WM_GETDLGCODE,VK_DOWN)&DLGC_WANTALLKEYS))return fail(__LINE__);
    key(VK_DOWN);
    if(!at(GIT_CLONE) || !snapshot(h,L"menu-file") || !shown(MENU_FILE))return fail(__LINE__);
    key(VK_END);
    if(!shown(MENU_FILE) || !at(IDCANCEL))return fail(__LINE__);
    key(VK_DOWN);
    if(!shown(MENU_FILE) || !at(CREATE_REPO))return fail(__LINE__);
    key(VK_LEFT);
    if(!shown(MENU_HELP) || !at(MENU_HELP))return fail(__LINE__);
    key(VK_RIGHT);
    if(!shown(MENU_FILE))return fail(__LINE__);
    POINT pt{px(h,14),px(h,12)};
    MapWindowPoints(GetDlgItem(h,MENU_BRANCH),menuPane.list,&pt,1);
    send(h,MENU_PANE,WM_MOUSEMOVE,0,MAKELPARAM(pt.x,pt.y));
    if(!shown(MENU_BRANCH) || menuPane.current()!=-1)return fail(__LINE__);
    send(h,MENU_PANE,WM_MOUSEMOVE,0,point(BRANCH_PICK));
    if(!at(BRANCH_PICK) || !snapshot(h,L"menu-branch"))return fail(__LINE__);
    key(VK_LEFT);
    if(!shown(MENU_REPO))return fail(__LINE__);
    click(point(LOG_COPY));
    if(!shown(MENU_REPO) || menuPane.current()!=-1)return fail(__LINE__);
    key(VK_HOME);
    if(!at(GIT_FETCH))return fail(__LINE__);
    key(VK_ESCAPE);
    if(!closed(LOCAL_SUMMARY))return fail(__LINE__);

    SetFocus(GetDlgItem(h,ITEMS));
    send(h,MENU_VIEW,BM_CLICK);
    if(!shown(MENU_VIEW))return fail(__LINE__);
    click(point(LOCAL_SUMMARY));
    if(!closed(LOCAL_SUMMARY))return fail(__LINE__);
    SetFocus(GetDlgItem(h,ITEMS));
    SendMessageW(h,WM_COMMAND,MENU_VIEW,0);
    key(VK_DOWN);key(VK_DOWN);key(VK_DOWN);
    if(!at(REPOSITORY) || menuPane.entries.at(menuPane.current()).shortcut!=L"Ctrl+T")return fail(__LINE__);
    key(VK_DOWN);
    if(!at(BRANCH_PICK) || menuPane.entries.at(menuPane.current()).shortcut!=L"Ctrl+B")return fail(__LINE__);
    key(VK_DOWN);
    if(!at(WORKTREE_PICK))return fail(__LINE__);
    key(VK_DOWN);
    if(!at(LOCAL_SUMMARY))return fail(__LINE__);
    key(VK_RETURN);
    if(!closed(LOCAL_SUMMARY))return fail(__LINE__);

    RECT before{};GetWindowRect(h,&before);
    SetWindowPos(h,nullptr,0,0,px(h,840),px(h,540),SWP_NOMOVE|SWP_NOZORDER);
    SendMessageW(h,WM_COMMAND,MENU_REPO,0);
    if(!shown(MENU_REPO) || !(GetWindowLongPtrW(menuPane.list,GWL_STYLE)&WS_VSCROLL))return fail(__LINE__);
    send(h,MENU_PANE,WM_MOUSEWHEEL,MAKEWPARAM(0,-WHEEL_DELTA));
    if(send(h,MENU_PANE,LB_GETTOPINDEX)<=0)return fail(__LINE__);
    key(VK_END);
    RECT row{},client{};
    send(h,MENU_PANE,LB_GETITEMRECT,menuPane.current(),LPARAM(&row));
    GetClientRect(menuPane.list,&client);
    if(!at(LOCAL_COMMIT) || row.top<0 || row.bottom>client.bottom ||
       !snapshot(h,L"menu-compact"))return fail(__LINE__);
    send(h,MENU_PANE,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(-5,50));
    if(!closed(LOCAL_SUMMARY))return fail(__LINE__);
    SetWindowPos(h,nullptr,0,0,before.right-before.left,before.bottom-before.top,SWP_NOMOVE|SWP_NOZORDER);
    SendMessageW(h,WM_COMMAND,MENU_EDIT,0);
    if(!shown(MENU_EDIT))return fail(__LINE__);
    SetFocus(GetDlgItem(h,ITEMS));
    return (closed(ITEMS) && draft==text(h,LOCAL_SUMMARY) && checked==patchView.picked()) || fail(__LINE__);
}
