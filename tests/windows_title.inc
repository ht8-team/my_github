// Use the OS window rectangle as well as the printed client. A client-only
// screenshot by itself would also pass with an extra system caption above it.
bool titleWindows(HWND h,bool workspace) {
    auto u=[&](int n){return px(h,n);};
    RECT client{},outer{};
    GetClientRect(h,&client);GetWindowRect(h,&outer);
    POINT origin{};ClientToScreen(h,&origin);
    auto fail=[&](int line) {
        std::cerr<<"Title bar check "<<line<<" client top "<<origin.y<<" outer "<<outer.top
                 <<" zoomed "<<IsZoomed(h)<<" iconic "<<IsIconic(h)<<std::endl;
        return false;
    };
    auto bounds=[&](int id) {
        RECT r{};GetWindowRect(GetDlgItem(h,id),&r);
        MapWindowPoints(nullptr,h,reinterpret_cast<POINT*>(&r),2);return r;
    };
    auto at=[&](int x,int y) {
        POINT p{x,y};ClientToScreen(h,&p);
        return MAKELPARAM(p.x,p.y);
    };
    auto hit=[&](int x,int y){return SendMessageW(h,WM_NCHITTEST,0,at(x,y));};
    if(!titleBar.enabled || origin.y!=outer.top || hit(u(2),1)!=HTTOPLEFT ||
       hit(u(372),1)!=HTTOP || hit(client.right-2,1)!=HTTOPRIGHT ||
       hit(u(372),u(15))!=HTCAPTION || hit(u(372),u(40))!=HTCLIENT ||
       !GetSystemMenu(h,FALSE))return fail(__LINE__);
    int edge=client.right;
    for(int id:{FRAME_CLOSE,FRAME_MAXIMIZE,FRAME_MINIMIZE}) {
        auto b=bounds(id);auto item=GetDlgItem(h,id);
        if(!IsWindowVisible(item) || b.right!=edge || b.left!=edge-u(45) || b.top!=0 || b.bottom!=u(28) ||
           (GetWindowLongPtrW(item,GWL_STYLE)&WS_TABSTOP) || hit(edge-u(12),u(14))!=HTCLIENT ||
           SendMessageW(item,WM_NCHITTEST,0,at(edge-u(12),1))!=HTTRANSPARENT)return fail(__LINE__);
        edge=b.left;
    }
    if(!workspace) {
        send(h,FRAME_MINIMIZE,BM_CLICK);
        if(!IsIconic(h))return fail(__LINE__);
        SendMessageW(h,WM_SYSCOMMAND,SC_RESTORE,0);
        if(IsIconic(h) || IsZoomed(h))return fail(__LINE__);
        return true;
    }
    if(bounds(ACCOUNTS).right!=edge || bounds(MENU_HELP).right>=bounds(ACCOUNTS).left ||
       hit(u(15),u(14))!=HTSYSMENU || hit(u(45),u(14))!=HTCLIENT ||
       hit(edge-u(40),u(14))!=HTCLIENT || bounds(REPOSITORY).top!=u(28))return fail(__LINE__);
    auto draft=text(h,LOCAL_SUMMARY);auto checked=patchView.picked();
    send(h,FRAME_CLOSE,WM_MOUSEMOVE,0,MAKELPARAM(10,10));
    if(!snapshot(h,L"title-hover"))return fail(__LINE__);
    send(h,FRAME_CLOSE,WM_MOUSELEAVE);
    send(h,FRAME_MAXIMIZE,BM_CLICK);
    if(!IsZoomed(h) || text(h,FRAME_MAXIMIZE)!=L"还原" || hit(u(372),1)!=HTCAPTION ||
       !snapshot(h,L"title-maximized"))return fail(__LINE__);
    MONITORINFO monitor{sizeof(monitor)};
    POINT corner{};ClientToScreen(h,&corner);
    if(!GetMonitorInfoW(MonitorFromWindow(h,MONITOR_DEFAULTTONEAREST),&monitor) ||
       corner.y<monitor.rcWork.top || corner.y>monitor.rcWork.top+u(2))return fail(__LINE__);
    send(h,FRAME_MAXIMIZE,BM_CLICK);
    if(IsZoomed(h) || text(h,FRAME_MAXIMIZE)!=L"最大化")return fail(__LINE__);
    SendMessageW(h,WM_NCLBUTTONDBLCLK,HTCAPTION,at(u(372),u(15)));
    if(!IsZoomed(h))return fail(__LINE__);
    SendMessageW(h,WM_NCLBUTTONDBLCLK,HTCAPTION,at(u(372),u(15)));
    RECT after{};GetWindowRect(h,&after);
    if(IsZoomed(h) || !EqualRect(&outer,&after) || draft!=text(h,LOCAL_SUMMARY) ||
       checked!=patchView.picked())return fail(__LINE__);
    SetActiveWindow(h);
    SetFocus(GetDlgItem(h,LOCAL_SUMMARY));
    auto focused=[&](int id){return GetFocus()==GetDlgItem(h,id);};
    auto queued=[&](int id) {
        MSG msg{};
        return PeekMessageW(&msg,h,WM_COMMAND,WM_COMMAND,PM_REMOVE) && LOWORD(msg.wParam)==id;
    };
    SendMessageW(h,WM_SYSCOMMAND,SC_KEYMENU,0);
    if(!focused(MENU_FILE) || !(send(h,MENU_FILE,WM_GETDLGCODE,VK_LEFT)&DLGC_WANTMESSAGE))return fail(__LINE__);
    send(h,MENU_FILE,WM_KEYDOWN,VK_LEFT);
    if(!focused(MENU_HELP))return fail(__LINE__);
    send(h,MENU_HELP,WM_KEYDOWN,VK_RIGHT);
    if(!focused(MENU_FILE))return fail(__LINE__);
    send(h,MENU_FILE,WM_KEYDOWN,VK_RIGHT);
    if(!focused(MENU_EDIT) || !snapshot(h,L"title-keys"))return fail(__LINE__);
    send(h,MENU_EDIT,WM_KEYDOWN,VK_DOWN);
    if(!queued(MENU_EDIT))return fail(__LINE__);
    send(h,MENU_EDIT,WM_KEYDOWN,VK_ESCAPE);
    if(!focused(LOCAL_SUMMARY))return fail(__LINE__);
    send(h,LOCAL_SUMMARY,WM_KEYDOWN,VK_F10);
    if(!focused(MENU_FILE))return fail(__LINE__);
    send(h,MENU_FILE,WM_KEYDOWN,'B');
    if(!focused(MENU_BRANCH) || !queued(MENU_BRANCH))return fail(__LINE__);
    send(h,MENU_BRANCH,WM_KEYDOWN,VK_F10);
    if(!focused(LOCAL_SUMMARY))return fail(__LINE__);
    send(h,LOCAL_SUMMARY,WM_SYSCHAR,'r',1L<<29);
    if(!focused(MENU_REPO) || !queued(MENU_REPO))return fail(__LINE__);
    send(h,MENU_REPO,WM_KEYDOWN,VK_ESCAPE);
    if(!focused(LOCAL_SUMMARY) || text(h,LOCAL_SUMMARY)!=draft || checked!=patchView.picked())return fail(__LINE__);
    SetFocus(GetDlgItem(h,ITEMS));
    return true;
}
