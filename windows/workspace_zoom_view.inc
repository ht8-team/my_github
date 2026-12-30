void WorkspaceZoom::resize(HWND h) {
    if(window!=h)return;
    if(until)hide(h);
    int next=fit(h);
    if(percent==next)return;
    percent=next;
    listTips.clear();
    fonts(h,false);
    patchView.measure(h);
    patchView.extent(h);
    compareSearch.resizeRows(h);
    RedrawWindow(h,nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE|RDW_ALLCHILDREN);
}

void WorkspaceZoom::change(HWND h,int command) {
    if(IsIconic(h))return;
    auto& levels=prefs::zoomLevels;
    auto pos=std::find(levels.begin(),levels.end(),requested);
    if(command==VIEW_ZOOM_RESET)requested=100;
    else if(command==VIEW_ZOOM_IN && pos!=levels.end()-1)requested=*std::next(pos);
    else if(command==VIEW_ZOOM_OUT && pos!=levels.begin())requested=*std::prev(pos);

    if(requested!=preferences.zoom && !optionsUnavailable) {
        try {
            auto next=preferences;
            next.zoom=requested;
            next.save(settingsFolder(),preferences);
            preferences=std::move(next);
        } catch(const std::exception&) {
            // Keep the last known disk state for the next compare-and-save.
        }
    }
    if(titleBar.openMenu)menuPane.close(h);
    if(TitleBar::menuFocused(h))titleBar.exitMenu(h);
    auto captured=GetCapture();
    if(captured && IsChild(h,captured)) {
        SendMessageW(captured,WM_CANCELMODE,0,0);
        if(GetCapture()==captured)ReleaseCapture();
    }
    SendMessageW(h,WM_CANCELMODE,0,0);
    historyDrag.cancel(h);
    fullScreen.hideHint(h);
    resize(h);
    arrange(h);
    auto message=caption();
    if(requested!=preferences.zoom)message+=L"  ·  仅本次";
    set(h,ZOOM_HINT,message);
    auto item=GetDlgItem(h,ZOOM_HINT);
    auto dc=GetDC(item);
    int width=std::max(px(h,96),labelWidth(dc,message,uiFonts(h).heading)+px(h,40));
    ReleaseDC(item,dc);
    int height=px(h,46),radius=px(h,16);
    auto shape=CreateRoundRectRgn(0,0,width+1,height+1,radius,radius);
    if(shape && !SetWindowRgn(item,shape,FALSE))DeleteObject(shape);
    RECT r{};GetClientRect(h,&r);
    SetWindowPos(item,HWND_TOP,(r.right-width)/2,(r.bottom-height)/2,width,height,SWP_SHOWWINDOW|SWP_NOACTIVATE);
    InvalidateRect(item,nullptr,TRUE);
    until=GetTickCount64()+750;
}
