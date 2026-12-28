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
    if(!localView.stash || !drag(divider,40) || !drag(fileDivider,65) ||
       panes.side!=290 || panes.stash!=315 || panes.history!=250)return fail(__LINE__);
    if(!drag(fileDivider,-42,true) || panes.stash!=315 || !shortcut(LOG_FILES,'8') ||
       !shortcut(ITEMS,'9') || panes.stash!=310 || panes.side!=295)return fail(__LINE__);
    PaneWidths restored;
    restored.key=panes.key;restored.load();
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
