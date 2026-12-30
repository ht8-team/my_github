// Use the existing UI timer. Cursor coordinates are checked against the
// foreground client, so an inactive monitor or an open dialog cannot reveal
// the bar behind the user's work.
void FullScreen::tick(HWND h) {
    if(!active || changing)return;
    auto now=GetTickCount64();
    if(hintUntil && now>=hintUntil)hideHint(h);
    if(!IsWindowEnabled(h) || IsIconic(h) || GetForegroundWindow()!=h || GetCapture() ||
       titleBar.openMenu || TitleBar::menuFocused(h) || GetFocus()==GetDlgItem(h,VIEW_FULLSCREEN)) {
        edgeSince=hideAfter=0;return;
    }
    POINT cursor{};
    if(GetCursorPos(&cursor) && ScreenToClient(h,&cursor))pointer(h,cursor,now);
}

void FullScreen::pointer(HWND h,POINT cursor,ULONGLONG now) {
    RECT client{};GetClientRect(h,&client);
    bool inside=PtInRect(&client,cursor)!=FALSE;
    if(!revealed) {
        if(!inside || cursor.y>=px(h,3))edgeSince=0;
        else if(!edgeSince)edgeSince=now;
        else if(now-edgeSince>=300)reveal(h,true);
    } else if(inside && cursor.y<px(h,32))hideAfter=0;
    else if(!hideAfter)hideAfter=now+450;
    else if(now>=hideAfter)reveal(h,false);
}

void FullScreen::toggle(HWND h) {
    if(changing || IsIconic(h))return;
    RECT monitor{};
    if(!active && (!bounds(h,monitor) || !GetWindowPlacement(h,&saved))) {
        set(h,STATUS,L"无法读取显示器或窗口位置");return;
    }
    workspaceZoom.hide(h);
    changing=true;
    if(titleBar.openMenu)menuPane.close(h);
    if(TitleBar::menuFocused(h))titleBar.exitMenu(h);
    auto focus=GetFocus();
    if(focus==GetDlgItem(h,VIEW_FULLSCREEN))focus=titleBar.priorFocus;
    if(focus && (TitleBar::control(GetDlgCtrlID(focus)) || (localMode && focus==GetDlgItem(h,ACCOUNTS))))
        focus=GetDlgItem(h,ITEMS);
    auto capture=GetCapture();
    if(capture && IsChild(h,capture)) {
        SendMessageW(capture,WM_CANCELMODE,0,0);
        if(GetCapture()==capture)ReleaseCapture();
    }
    SendMessageW(h,WM_CANCELMODE,0,0);
    historyDrag.cancel(h);listTips.clear();
    revealed=false;edgeSince=hideAfter=0;
    hideHint(h);
    bool ok=true;
    if(!active) {
        // Restore a maximized frame before changing styles. Otherwise Windows
        // retains its invisible sizing borders and clips the top toolbar.
        if(IsZoomed(h))ShowWindow(h,SW_RESTORE);
        style=GetWindowLongPtrW(h,GWL_STYLE);
        auto borderless=(style & ~(WS_CAPTION|WS_THICKFRAME|WS_MAXIMIZEBOX)) | WS_POPUP;
        active=true;
        ok=SetWindowLongPtrW(h,GWL_STYLE,borderless)!=0 && fit(h,monitor);
        if(ok)hint(h);
    } else active=false;
    if(!ok || !active) {
        active=false;
        SetWindowLongPtrW(h,GWL_STYLE,style);
        SetWindowPos(h,nullptr,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE|SWP_FRAMECHANGED);
        if(!SetWindowPlacement(h,&saved))ok=false;
    }
    arrange(h);
    if(focus && IsChild(h,focus) && IsWindowVisible(focus) && IsWindowEnabled(focus))SetFocus(focus);
    if(!ok)set(h,STATUS,L"窗口模式切换失败，请核对当前显示器和窗口位置");
    RedrawWindow(h,nullptr,nullptr,RDW_ERASE|RDW_INVALIDATE|RDW_ALLCHILDREN);
    changing=false;
}

void FullScreen::draw(HWND h,const DRAWITEMSTRUCT& d,bool hot) const {
    auto r=d.rcItem;
    auto dc=d.hDC;
    auto u=[&](int n){return px(h,n);};
    if(d.CtlID==VIEW_FULLSCREEN) {
        fill(dc,r,hot?RGB(62,68,76):toolbar);
        int x=u(12),y=(r.bottom-u(14))/2;
        for(auto dx:{0,1})for(auto dy:{0,1}) {
            int a=x+dx*u(9),b=y+dy*u(9),size=u(5),stroke=std::max(1,u(1));
            int lineY=b+(dy?0:size-stroke),lineX=a+(dx?0:size-stroke);
            fill(dc,{a,lineY,a+size,lineY+stroke},white);
            fill(dc,{lineX,b,lineX+stroke,b+size},white);
        }
        label(dc,{u(29),0,r.right-u(5),r.bottom},L"退出全屏   F11",uiFonts(h).compactFont,white,DT_CENTER);
        return;
    }
    auto bg=dark?RGB(9,13,18):RGB(49,56,65);
    fill(dc,r,bg);
    int left=u(54),right=u(101),pad=u(9);
    label(dc,{u(13),0,left,r.bottom},L"按",uiFonts(h).bodyFont,white,DT_CENTER);
    auto brush=CreateSolidBrush(RGB(184,195,207));
    RECT key{left,pad,right,r.bottom-pad};
    FrameRect(dc,&key,brush);DeleteObject(brush);
    label(dc,key,L"F11",uiFonts(h).compactBold,white,DT_CENTER);
    label(dc,{right,0,r.right-u(14),r.bottom},L"退出全屏",uiFonts(h).bodyFont,white,DT_CENTER);
}
