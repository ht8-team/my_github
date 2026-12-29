// Save WINDOWPLACEMENT in workspace coordinates. Monitor bounds and the
// temporary borderless rectangle are in screen coordinates, including on
// displays to the left of the primary monitor.
struct FullScreen {
    bool active=false,changing=false,revealed=false;
    LONG_PTR style=0;
    WINDOWPLACEMENT saved{sizeof(WINDOWPLACEMENT)};
    ULONGLONG hintUntil=0,edgeSince=0,hideAfter=0;
    static bool shortcut(WPARAM key) {
        return key==VK_F11 && GetKeyState(VK_MENU)>=0 && GetKeyState(VK_CONTROL)>=0 && GetKeyState(VK_SHIFT)>=0;
    }
    static bool bounds(HWND h,RECT& rect) {
        MONITORINFO monitor{sizeof(monitor)};
        if(!GetMonitorInfoW(MonitorFromWindow(h,MONITOR_DEFAULTTONEAREST),&monitor))return false;
        rect=monitor.rcMonitor;
        return !IsRectEmpty(&rect);
    }
    static bool fit(HWND h,const RECT& r) {
        return SetWindowPos(h,nullptr,r.left,r.top,r.right-r.left,r.bottom-r.top,
            SWP_NOACTIVATE|SWP_NOZORDER|SWP_FRAMECHANGED)!=FALSE;
    }
    void refit(HWND h) {
        RECT r{};
        if(!active || changing || IsIconic(h) || !bounds(h,r))return;
        changing=true;
        fit(h,r);
        changing=false;
    }
    void hideHint(HWND h) {
        hintUntil=0;
        ShowWindow(GetDlgItem(h,FULLSCREEN_HINT),SW_HIDE);
    }
    void hint(HWND h) {
        auto item=GetDlgItem(h,FULLSCREEN_HINT);
        RECT r{};GetClientRect(h,&r);
        int w=px(h,208),height=px(h,44);
        auto shape=CreateRoundRectRgn(0,0,w+1,height+1,height,height);
        if(shape && !SetWindowRgn(item,shape,FALSE))DeleteObject(shape);
        SetWindowPos(item,HWND_TOP,(r.right-w)/2,(r.bottom-height)/2,w,height,SWP_SHOWWINDOW|SWP_NOACTIVATE);
        hintUntil=GetTickCount64()+3000;
    }
    void reveal(HWND h,bool show) {
        if(!active || revealed==show)return;
        revealed=show;edgeSince=hideAfter=0;
        if(show)hideHint(h);
        arrange(h);
        RedrawWindow(h,nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE|RDW_ALLCHILDREN);
    }
    void pointer(HWND h,POINT cursor,ULONGLONG now);
    void tick(HWND h);
    void toggle(HWND h);
    void draw(HWND h,const DRAWITEMSTRUCT& d,bool hot) const;
} fullScreen;
