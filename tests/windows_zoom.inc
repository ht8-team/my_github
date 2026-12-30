// The hosted desktop caps normal windows at about 1024x768. Allow a larger
// real client rectangle just for the high zoom cases, without changing the
// product's window tracking limits or its fit calculation.
LRESULT CALLBACK largeZoomWindow(HWND h,UINT msg,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR) {
    auto result=DefSubclassProc(h,msg,w,l);
    if(msg==WM_GETMINMAXINFO)reinterpret_cast<MINMAXINFO*>(l)->ptMaxTrackSize={2048,1440};
    return result;
}
void zoomWindows(HWND h) {
    auto& zoom=workspaceZoom;
    auto check=[&](bool ok,int line) {
        if(ok)return;
        RECT r{};GetClientRect(h,&r);
        std::cerr<<"Zoom check failed at "<<line<<" requested="<<zoom.requested<<" visible="<<zoom.percent
                 <<" saved="<<preferences.zoom<<" client="<<r.right<<"x"<<r.bottom<<std::endl;
        std::exit(436);
    };
    auto key=[&](int id,int vk,int command,bool shift=false) {
        BYTE before[256]{},down[256]{};
        down[VK_CONTROL]=0x80;
        if(shift)down[VK_SHIFT]=0x80;
        check(GetKeyboardState(before) && SetKeyboardState(down),__LINE__);
        check((send(h,id,WM_GETDLGCODE,vk)&DLGC_WANTMESSAGE)!=0,__LINE__);
        send(h,id,WM_KEYDOWN,vk);
        check(SetKeyboardState(before)!=FALSE,__LINE__);
        MSG m{};
        check(PeekMessageW(&m,h,WM_COMMAND,WM_COMMAND,PM_REMOVE) && LOWORD(m.wParam)==command,__LINE__);
        DispatchMessageW(&m);
    };
    auto size=[&](int w,int ht) {
        check(SetWindowPos(h,nullptr,0,0,w,ht,SWP_NOMOVE|SWP_NOZORDER)!=FALSE,__LINE__);
    };
    auto height=[](HFONT face) {
        LOGFONTW info{};GetObjectW(face,sizeof(info),&info);
        return -info.lfHeight;
    };
    RECT original{};GetWindowRect(h,&original);
    auto draft=text(h,LOCAL_SUMMARY),body=text(h,LOCAL_BODY);
    auto picked=patchView.picked();
    auto side=panes.side;
    auto base=compactFont;
    auto start=preferences;
    SetFocus(GetDlgItem(h,LOCAL_SUMMARY));
    send(h,LOCAL_SUMMARY,EM_SETSEL,1,4);
    auto selection=send(h,LOCAL_SUMMARY,EM_GETSEL);
    auto intact=[&] {
        return text(h,LOCAL_SUMMARY)==draft && text(h,LOCAL_BODY)==body && selection==send(h,LOCAL_SUMMARY,EM_GETSEL) &&
               side==panes.side && picked==patchView.picked() && send(h,ITEMS,LB_GETCURSEL)==1 && !desktop.task.valid();
    };
    check(zoom.percent==100 && !WorkspaceZoom::shortcut(VK_OEM_PLUS),__LINE__);
    auto fitText=[&](int size) {
        auto& f=workspaceFonts;
        RECT box{};GetClientRect(GetDlgItem(h,LOCAL_SUMMARY),&box);
        check(height(HFONT(send(h,LOCAL_SUMMARY,WM_GETFONT)))==px(h,size) &&
              height(f.mono)==px(h,size+1) && box.bottom>=f.metrics.compact &&
              send(h,PATCH_VIEW,LB_GETITEMHEIGHT)>=std::max(f.metrics.code,f.metrics.compact)+px(h,2) &&
              f.metrics.code>0 && f.metrics.compact>0 && base==compactFont,__LINE__);
    };
    fitText(13);
    size(840,560);
    OptionDriver{OPT_SIZE_LARGE}.run(h,5);
    fitText(14);
    check(intact() && zoom.percent==100 && preferences.textSize==14 && snapshot(h,L"text-large-small-window"),__LINE__);
    auto checkRecent=[&](int width,bool stacked) {
        panes.resize(h,Pane::sidebar,width);
        auto bounds=[&](int id){RECT box{};GetWindowRect(GetDlgItem(h,id),&box);return box;};
        auto title=bounds(LOG_RECENT);
        check(recentCommit.current() && IsWindowVisible(GetDlgItem(h,LOG_RECENT)) &&
              recentCommit.stacked==stacked && title.bottom-title.top>=workspaceFonts.metrics.compact,__LINE__);
        auto dc=GetDC(h);
        auto measured=labelWidth(dc,recentCommit.title,workspaceFonts.compactFont);
        ReleaseDC(h,dc);
        check(measured<=title.right-title.left-2*px(h,4),__LINE__);
        for(int id:{LOG_AMEND,LOG_UNDO}) {
            auto action=bounds(id);
            check(IsWindowVisible(GetDlgItem(h,id)) && (stacked?title.top>=action.bottom:title.right<=action.left),__LINE__);
        }
    };
    checkRecent(220,true);
    check(snapshot(h,L"recent-narrow"),__LINE__);
    panes.resize(h,Pane::sidebar,side);
    SendMessageW(h,WM_COMMAND,DIFF_FIND,0);
    RECT query{};GetClientRect(GetDlgItem(h,DIFF_QUERY),&query);
    check(query.bottom>=workspaceFonts.metrics.body && snapshot(h,L"text-large-find"),__LINE__);
    SendMessageW(h,WM_COMMAND,DIFF_CLOSE,0);
    size(1160,768);
    checkRecent(350,false);
    panes.resize(h,Pane::sidebar,side);
    OptionDriver{OPT_SIZE_COMPACT}.run(h,5);
    fitText(12);
    check(intact() && preferences.textSize==12 && snapshot(h,L"text-compact"),__LINE__);
    OptionDriver{OPT_SIZE_STANDARD}.run(h,5);
    fitText(13);
    check(intact() && preferences==start,__LINE__);
    SetFocus(GetDlgItem(h,LOCAL_SUMMARY));
    key(LOCAL_SUMMARY,VK_OEM_PLUS,VIEW_ZOOM_IN,true);
    key(LOCAL_SUMMARY,VK_ADD,VIEW_ZOOM_IN);
    check(zoom.percent==125 && prefs::Settings::read(fixtureSettings).zoom==125 && intact(),__LINE__);
    fitText(13);
    check(height(base)<height(workspaceFonts.compactFont) && send(h,PATCH_VIEW,LB_GETITEMHEIGHT)>=px(h,19) &&
          send(h,ITEMS,LB_GETITEMHEIGHT)==px(h,29) && unpx(h,px(h,240))==240,__LINE__);
    check(IsWindowVisible(GetDlgItem(h,ZOOM_HINT)) && send(h,ZOOM_HINT,WM_NCHITTEST)==HTTRANSPARENT &&
          snapshot(h,L"zoom-in"),__LINE__);
    Directory directory;
    auto dialog=CreateDialogParamW(app,MAKEINTRESOURCEW(DIRECTORY_DIALOG),h,directoryProc,(LPARAM)&directory);
    check(dialog && uiFonts(dialog).compactFont==base && px(dialog,100)==MulDiv(100,GetDpiForWindow(dialog),96),__LINE__);
    DestroyWindow(dialog);
    zoom.until=1;
    SendMessageW(h,WM_TIMER,1,0);
    check(!IsWindowVisible(GetDlgItem(h,ZOOM_HINT)),__LINE__);
    SendMessageW(h,WM_COMMAND,MENU_VIEW,0);
    int row=0;
    for(auto& entry:menuPane.entries) {
        if(entry.command==VIEW_ZOOM_RESET && entry.shortcut==L"Ctrl+0")break;
        ++row;
    }
    check(menuPane.selectable(row),__LINE__);
    menuPane.select(row);
    check(snapshot(h,L"zoom-menu"),__LINE__);
    send(h,MENU_PANE,WM_KEYDOWN,VK_RETURN);
    check(zoom.percent==100 && !titleBar.openMenu && intact(),__LINE__);
    for(int expected:{90,80,75,67,67}) {
        key(LOCAL_SUMMARY,expected==90?VK_OEM_MINUS:VK_SUBTRACT,VIEW_ZOOM_OUT);
        check(zoom.percent==expected && intact(),__LINE__);
    }
    check(snapshot(h,L"zoom-out"),__LINE__);
    auto patch=GetDlgItem(h,PATCH_VIEW);
    patchView.selectCode(patch,false);
    auto selectedCode=patchView.selectedCode();
    key(LOCAL_SUMMARY,VK_NUMPAD0,VIEW_ZOOM_RESET);
    check(!selectedCode.empty() && patchView.selectedCode()==selectedCode,__LINE__);
    patchView.resetText(patch);
    check(SetWindowSubclass(h,largeZoomWindow,1,0)!=FALSE,__LINE__);
    size(1700,1100);
    RECT large{};GetClientRect(h,&large);
    check(large.right>=1600 && large.bottom>=1000,__LINE__);
    for(int expected:{110,125,150,175,200,200}) {
        key(LOCAL_SUMMARY,VK_OEM_PLUS,VIEW_ZOOM_IN);
        check(zoom.percent==expected && intact(),__LINE__);
    }
    fitText(13);
    check(snapshot(h,L"zoom-maximum"),__LINE__);
    size(840,560);
    check(zoom.requested==200 && zoom.percent==100 && prefs::Settings::read(fixtureSettings).zoom==200,__LINE__);
    size(1700,1100);
    check(zoom.percent==200 && intact(),__LINE__);
    key(LOCAL_SUMMARY,'0',VIEW_ZOOM_RESET);
    check(RemoveWindowSubclass(h,largeZoomWindow,1)!=FALSE,__LINE__);
    size(original.right-original.left,original.bottom-original.top);
    auto other=start;other.tabs=8;
    other.save(fixtureSettings,start);
    key(LOCAL_SUMMARY,VK_SUBTRACT,VIEW_ZOOM_OUT);
    check(zoom.percent==90 && preferences==start && text(h,ZOOM_HINT).find(L"仅本次")!=std::wstring::npos &&
          prefs::Settings::read(fixtureSettings)==other,__LINE__);
    start.save(fixtureSettings,other);
    key(LOCAL_SUMMARY,'0',VIEW_ZOOM_RESET);
    check(zoom.percent==100 && preferences==start && intact(),__LINE__);
    zoom.hide(h);
    SetFocus(GetDlgItem(h,ITEMS));
    std::cout<<"PASS workspace zoom shortcuts, bounds, fonts, drafts, fit and preference conflict"<<std::endl;
}
