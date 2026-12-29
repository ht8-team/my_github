// Compare both the outer and the client rectangles. Maximizing to the work
// area, or leaving an invisible non-client frame, must fail this check.
void fullScreenWindows(HWND h) {
    auto visible=[&](int id){return IsWindowVisible(GetDlgItem(h,id))!=FALSE;};
    auto check=[&](bool ok,int line) {
        if(ok)return;
        RECT r{};GetWindowRect(h,&r);
        std::cerr<<"Fullscreen check failed at "<<line<<" window="<<r.left<<","<<r.top<<"-"<<r.right<<","<<r.bottom
                 <<" active="<<fullScreen.active<<" revealed="<<fullScreen.revealed<<" zoomed="<<IsZoomed(h)
                 <<" focus="<<GetDlgCtrlID(GetFocus())<<" menu="<<titleBar.openMenu<<std::endl;
        std::exit(435);
    };
    SetActiveWindow(h);
    SetFocus(GetDlgItem(h,LOCAL_SUMMARY));
    send(h,LOCAL_SUMMARY,EM_SETSEL,1,4);
    auto selection=send(h,LOCAL_SUMMARY,EM_GETSEL);
    auto draft=text(h,LOCAL_SUMMARY),body=text(h,LOCAL_BODY);
    auto picked=patchView.picked();
    auto version=desktop.version;
    auto width=panes.side;
    auto style=GetWindowLongPtrW(h,GWL_STYLE);
    RECT initial{};GetWindowRect(h,&initial);
    MONITORINFO monitor{sizeof(monitor)};
    check(GetMonitorInfoW(MonitorFromWindow(h,MONITOR_DEFAULTTONEAREST),&monitor)!=FALSE,__LINE__);
    auto intact=[&] {
        return text(h,LOCAL_SUMMARY)==draft && text(h,LOCAL_BODY)==body && send(h,LOCAL_SUMMARY,EM_GETSEL)==selection &&
               desktop.version==version && patchView.picked()==picked && panes.side==width && !desktop.task.valid();
    };
    auto covers=[&] {
        RECT frame{},client{},repo{};GetWindowRect(h,&frame);GetClientRect(h,&client);
        MapWindowPoints(h,nullptr,reinterpret_cast<POINT*>(&client),2);
        GetWindowRect(GetDlgItem(h,REPOSITORY),&repo);
        return fullScreen.active && !IsZoomed(h) && EqualRect(&frame,&monitor.rcMonitor) &&
            EqualRect(&client,&frame) && repo.top==client.top && repo.bottom==client.top+px(h,50) &&
            !visible(MENU_FILE) && !visible(ACCOUNTS) && !visible(VIEW_FULLSCREEN) &&
            !visible(FRAME_MINIMIZE) && !visible(FRAME_MAXIMIZE) && !visible(FRAME_CLOSE);
    };
    auto restored=[&] {
        RECT frame{};GetWindowRect(h,&frame);
        return !fullScreen.active && !IsZoomed(h) && EqualRect(&frame,&initial) && visible(MENU_FILE) &&
               visible(ACCOUNTS) && visible(FRAME_CLOSE) && !visible(VIEW_FULLSCREEN) &&
               !visible(FULLSCREEN_HINT) && GetWindowLongPtrW(h,GWL_STYLE)==style && intact();
    };
    auto dispatch=[&](int command) {
        MSG msg{};
        check(PeekMessageW(&msg,h,WM_COMMAND,WM_COMMAND,PM_REMOVE) && LOWORD(msg.wParam)==command,__LINE__);
        DispatchMessageW(&msg);
    };
    check((send(h,LOCAL_SUMMARY,WM_GETDLGCODE,VK_F11)&DLGC_WANTMESSAGE)!=0,__LINE__);
    send(h,LOCAL_SUMMARY,WM_KEYDOWN,VK_F11);
    send(h,LOCAL_SUMMARY,WM_KEYDOWN,VK_F11,1L<<30);
    dispatch(VIEW_FULLSCREEN);
    check(covers() && intact() && GetFocus()==GetDlgItem(h,LOCAL_SUMMARY),__LINE__);
    auto point=MAKELPARAM(monitor.rcMonitor.left+2,monitor.rcMonitor.top+1);
    check(SendMessageW(h,WM_NCHITTEST,0,point)==HTCLIENT && visible(FULLSCREEN_HINT) &&
          send(h,FULLSCREEN_HINT,WM_NCHITTEST,0,point)==HTTRANSPARENT && snapshot(h,L"fullscreen-hint"),__LINE__);
    fullScreen.hintUntil=1;
    SendMessageW(h,WM_TIMER,1,0);
    check(!visible(FULLSCREEN_HINT) && covers() && snapshot(h,L"fullscreen"),__LINE__);
    send(h,LOCAL_SUMMARY,WM_KEYDOWN,VK_F10);
    check(visible(MENU_FILE) && visible(VIEW_FULLSCREEN) && !visible(FRAME_CLOSE) &&
          GetFocus()==GetDlgItem(h,MENU_FILE),__LINE__);
    send(h,MENU_FILE,WM_KEYDOWN,'V');
    dispatch(MENU_VIEW);
    check(titleBar.openMenu==MENU_VIEW && GetCapture()==menuPane.list,__LINE__);
    int row=0;
    for(const auto& entry:menuPane.entries) {
        if(entry.command==VIEW_FULLSCREEN && entry.title==L"退出全屏" && entry.shortcut==L"F11")break;
        ++row;
    }
    check(menuPane.selectable(row),__LINE__);
    menuPane.select(row);
    check(snapshot(h,L"fullscreen-menu"),__LINE__);
    send(h,MENU_PANE,WM_KEYDOWN,VK_RETURN);
    check(restored() && GetFocus()==GetDlgItem(h,LOCAL_SUMMARY) && !GetCapture(),__LINE__);

    // Replay dwell times without depending on the hosted desktop's cursor.
    SendMessageW(h,WM_COMMAND,VIEW_FULLSCREEN,0);
    check(covers(),__LINE__);
    fullScreen.pointer(h,{60,1},1000);fullScreen.pointer(h,{60,1},1200);
    check(!visible(MENU_FILE),__LINE__);
    fullScreen.pointer(h,{60,1},1400);
    check(visible(MENU_FILE) && visible(VIEW_FULLSCREEN) && !visible(FULLSCREEN_HINT),__LINE__);
    fullScreen.pointer(h,{60,200},1500);fullScreen.pointer(h,{60,200},2000);
    check(covers() && intact(),__LINE__);
    SendMessageW(h,WM_DISPLAYCHANGE,0,0);
    check(covers(),__LINE__);
    SendMessageW(h,WM_SYSCOMMAND,SC_KEYMENU,0);
    send(h,VIEW_FULLSCREEN,BM_CLICK);
    check(restored(),__LINE__);

    SendMessageW(h,WM_SYSCOMMAND,SC_MAXIMIZE,0);
    check(IsZoomed(h)!=FALSE,__LINE__);
    SendMessageW(h,WM_COMMAND,VIEW_FULLSCREEN,0);
    check(covers() && intact(),__LINE__);
    SendMessageW(h,WM_SYSCOMMAND,SC_RESTORE,0);
    check(!fullScreen.active && IsZoomed(h) && visible(FRAME_MAXIMIZE),__LINE__);
    SendMessageW(h,WM_SYSCOMMAND,SC_RESTORE,0);
    check(restored(),__LINE__);
    SetFocus(GetDlgItem(h,ITEMS));
    std::cout<<"PASS fullscreen monitor coverage, menu, restored placement and draft"<<std::endl;
}
