struct ShortcutDriver {
    int pass=0;
    bool done=false;
    ULONGLONG deadline=GetTickCount64()+12000;
    static void check(bool ok,int line) {
        if(ok)return;
        std::cerr<<"Shortcut guide failed at "<<line<<" focus="<<GetDlgCtrlID(GetFocus())<<std::endl;
        std::exit(437);
    }
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto self=reinterpret_cast<ShortcutDriver*>(GetPropW(owner,L"ShortcutDriver"));
        if(!self || self->done)return;
        check(GetTickCount64()<self->deadline,__LINE__);
        auto h=GetWindow(owner,GW_ENABLEDPOPUP);
        if(!h || h==owner || !IsWindowVisible(h) || !GetDlgItem(h,SHORTCUT_COUNT))return;
        self->done=true;
        auto guide=reinterpret_cast<ShortcutGuide*>(GetWindowLongPtrW(h,DWLP_USER));
        check(guide && GetFocus()==GetDlgItem(h,QUERY) && text(h,QUERY).empty() &&
              guide->visible.size()==std::size(ShortcutGuide::bindings) &&
              send(h,ITEMS,LB_GETCOUNT)==int(guide->visible.size()),__LINE__);
        if(self->pass) {
            set(h,QUERY,L"Ctrl+Shift+Backspace");
            check(guide->visible.size()==1 && guide->visible.front()->command==DISCARD_ALL,__LINE__);
            send(h,IDOK,BM_CLICK);return;
        }
        check(snapshot(h,L"shortcuts"),__LINE__);
        auto group=[&](int next) {
            send(h,OPT_NAV,LB_SETCURSEL,next);
            SendMessageW(h,WM_COMMAND,MAKEWPARAM(OPT_NAV,LBN_SELCHANGE),LPARAM(GetDlgItem(h,OPT_NAV)));
        };
        group(ShortcutGuide::Branches);
        check(guide->visible.size()>=10 && snapshot(h,L"shortcuts-branch"),__LINE__);
        set(h,QUERY,L"GitHub 比较");
        check(guide->visible.size()==1 && guide->visible.front()->command==BRANCH_COMPARE_WEB,__LINE__);
        set(h,QUERY,L"ctrl + SHIFT + c");
        check(guide->visible.size()==1 && guide->visible.front()->command==BRANCH_COMPARE_WEB,__LINE__);
        send(h,QUERY,WM_KEYDOWN,VK_DOWN);
        check(GetFocus()==GetDlgItem(h,ITEMS),__LINE__);
        send(h,ITEMS,WM_KEYDOWN,VK_RETURN);
        check(text(h,INFO).starts_with(L"已复制") && IsWindowVisible(h) && OpenClipboard(h),__LINE__);
        auto data=GetClipboardData(CF_UNICODETEXT);
        auto value=data?static_cast<const wchar_t*>(GlobalLock(data)):nullptr;
        bool copied=value && std::wstring_view(value)==L"在 GitHub 上比较已发布的分支    Ctrl+Shift+C";
        if(value)GlobalUnlock(data);
        EmptyClipboard();CloseClipboard();
        check(copied && snapshot(h,L"shortcuts-filtered"),__LINE__);
        group(ShortcutGuide::Diff);
        check(guide->visible.empty() && !IsWindowEnabled(GetDlgItem(h,SHORTCUT_COPY)) &&
            IsWindowVisible(GetDlgItem(h,OPT_EMPTY)) && snapshot(h,L"shortcuts-empty"),__LINE__);
        SendMessageW(h,WM_COMMAND,IDCANCEL,0);
        check(IsWindowVisible(h) && !guide->visible.empty() && text(h,QUERY).empty() &&
              GetFocus()==GetDlgItem(h,QUERY),__LINE__);
        group(ShortcutGuide::All);
        set(h,QUERY,L"Ctrl+C");
        check(guide->visible.size()>=3 && snapshot(h,L"shortcuts-contexts"),__LINE__);
        SendMessageW(h,WM_COMMAND,IDCANCEL,0);
        SendMessageW(h,WM_COMMAND,IDCANCEL,0);
    }
};
void shortcutsWindows(HWND h) {
    auto check=ShortcutDriver::check;
    auto title=text(h,LOCAL_SUMMARY),body=text(h,LOCAL_BODY);
    auto checked=patchView.picked();
    auto version=desktop.version;
    auto web=fixtureBrowserUrl;
    SetFocus(GetDlgItem(h,LOCAL_SUMMARY));
    send(h,LOCAL_SUMMARY,EM_SETSEL,1,4);
    auto selection=send(h,LOCAL_SUMMARY,EM_GETSEL);
    for(int pass:{0,1}) {
        ShortcutDriver driver{pass};
        check(SetPropW(h,L"ShortcutDriver",&driver) && SetTimer(h,143,40,ShortcutDriver::tick),__LINE__);
        if(!pass) {
            SendMessageW(h,WM_COMMAND,MENU_HELP,0);
            send(h,MENU_PANE,WM_KEYDOWN,VK_DOWN);
            check(menuPane.current()>=0 && menuPane.entries.at(menuPane.current()).command==SHORTCUT_GUIDE &&
                  menuPane.entries.at(menuPane.current()).shortcut==L"Ctrl+/" && snapshot(h,L"menu-help"),__LINE__);
            send(h,MENU_PANE,WM_KEYDOWN,VK_RETURN);
        } else {
            BYTE saved[256]{},down[256]{};down[VK_CONTROL]=0x80;
            check(GetKeyboardState(saved) && SetKeyboardState(down),__LINE__);
            check((send(h,LOCAL_SUMMARY,WM_GETDLGCODE,VK_OEM_2)&DLGC_WANTMESSAGE)!=0,__LINE__);
            send(h,LOCAL_SUMMARY,WM_KEYDOWN,VK_OEM_2);
            send(h,LOCAL_SUMMARY,WM_KEYDOWN,VK_OEM_2,1L<<30);
            down[VK_MENU]=0x80;
            check(SetKeyboardState(down) && !ShortcutGuide::pressed(VK_OEM_2),__LINE__);
            check(SetKeyboardState(saved)!=FALSE,__LINE__);
            MSG msg{};
            check(PeekMessageW(&msg,h,WM_COMMAND,WM_COMMAND,PM_REMOVE) && msg.wParam==SHORTCUT_GUIDE,__LINE__);
            DispatchMessageW(&msg);
            check(!PeekMessageW(&msg,h,WM_COMMAND,WM_COMMAND,PM_NOREMOVE),__LINE__);
        }
        KillTimer(h,143);RemovePropW(h,L"ShortcutDriver");
        check(driver.done && !titleBar.openMenu && !GetCapture() && GetFocus()==GetDlgItem(h,LOCAL_SUMMARY) &&
            text(h,LOCAL_SUMMARY)==title && text(h,LOCAL_BODY)==body && send(h,LOCAL_SUMMARY,EM_GETSEL)==selection &&
            patchView.picked()==checked && desktop.version==version && fixtureBrowserUrl==web && !desktop.task.valid(),__LINE__);
    }
    SetFocus(GetDlgItem(h,ITEMS));
    std::cout<<"PASS shortcut guide: menu, keyboard, scoped search, copy, no execution and draft preservation"<<std::endl;
}
