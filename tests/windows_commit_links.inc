// Toggle one option through the actual modal and verify the encrypted record.
struct AccessDriver {
    int option;
    bool seen=false;
    ULONGLONG deadline=GetTickCount64()+10000;
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto self=reinterpret_cast<AccessDriver*>(GetPropW(owner,L"AccessDriver"));
        if(!self || self->seen)return;
        auto check=OptionsDriver::require;
        check(GetTickCount64()<self->deadline,__LINE__);
        auto h=GetWindow(owner,GW_ENABLEDPOPUP);
        if(!h || h==owner || !IsWindowVisible(GetDlgItem(h,self->option)))return;
        self->seen=true;
        send(h,self->option,BM_CLICK);
        check(IsWindowEnabled(GetDlgItem(h,IDOK))!=FALSE,__LINE__);
        send(h,IDOK,BM_CLICK);
    }
    void run(HWND owner) {
        auto check=OptionsDriver::require;
        check(SetPropW(owner,L"AccessDriver",this) && SetTimer(owner,287,35,tick),__LINE__);
        int account=-1;
        auto result=openPreferences(owner,account,5);
        KillTimer(owner,287);RemovePropW(owner,L"AccessDriver");
        check(seen && result==IDOK && preferences==prefs::Settings::read(settingsFolder()),__LINE__);
    }
};
void commitLinksWindows(HWND h) {
    auto& refs=commitLinks.links;
    auto check=[&](bool ok,int line) {
        if(ok)return;
        std::cerr<<"History reference failed at "<<line<<" links="<<refs.size()
                 <<" length="<<commitLinks.content.size()<<" body="<<commitLinks.bodyStart<<std::endl;
        std::exit(440);
    };
    auto oldUrl=std::exchange(fixtureBrowserUrl,{});
    auto item=GetDlgItem(h,LOG_MESSAGE);
    auto version=desktop.version;
    auto message=text(h,LOG_MESSAGE);
    auto initialStatus=text(h,STATUS);
    check(refs.size()==2 && refs[0].url=="https://github.com/octo-lab/desktop/issues/128" &&
          refs[1].url=="https://github.com/octo-lab/tools/issues/9" && preferences.underlineLinks,__LINE__);
    SetFocus(item);
    send(h,LOG_MESSAGE,EM_SETSEL,0,0);
    auto selectedRef=[&](int index,bool underline) {
        CHARRANGE range{};send(h,LOG_MESSAGE,EM_EXGETSEL,0,LPARAM(&range));
        CHARFORMAT2W style{};style.cbSize=sizeof style;
        send(h,LOG_MESSAGE,EM_GETCHARFORMAT,SCF_SELECTION,LPARAM(&style));
        check(range.cpMin==LONG(refs[index].start) && range.cpMax==LONG(refs[index].end) &&
            bool(style.dwEffects&CFE_UNDERLINE)==underline && style.crTextColor==accent,__LINE__);
    };
    check(send(h,LOG_MESSAGE,WM_GETDLGCODE,VK_F8)&DLGC_WANTMESSAGE,__LINE__);
    send(h,LOG_MESSAGE,WM_KEYDOWN,VK_F8);
    selectedRef(0,true);
    check(fixtureBrowserUrl.empty() && text(h,STATUS).ends_with(wide(refs[0].url)),__LINE__);
    send(h,LOG_MESSAGE,WM_KEYDOWN,VK_RETURN);
    check(fixtureBrowserUrl==refs[0].url,__LINE__);
    fixtureBrowserUrl.clear();
    send(h,LOG_MESSAGE,WM_KEYDOWN,VK_RETURN,1L<<30);
    send(h,LOG_MESSAGE,WM_KEYDOWN,VK_F8);
    selectedRef(1,true);
    BYTE before[256]{},shift[256]{};shift[VK_SHIFT]=0x80;
    check(GetKeyboardState(before) && SetKeyboardState(shift),__LINE__);
    send(h,LOG_MESSAGE,WM_KEYDOWN,VK_F8);
    check(SetKeyboardState(before) && fixtureBrowserUrl.empty(),__LINE__);
    selectedRef(0,true);
    AccessDriver{OPT_UNDERLINE}.run(h);
    selectedRef(0,false);
    check(text(h,STATUS)==initialStatus,__LINE__);
    SetFocus(item);
    send(h,LOG_MESSAGE,WM_KEYDOWN,VK_F8);
    selectedRef(1,false);
    set(h,STATUS,L"已刷新分支");
    send(h,LOG_MESSAGE,WM_KEYDOWN,VK_LEFT);
    check(text(h,STATUS)==L"已刷新分支" && commitLinks.hint.empty(),__LINE__);
    set(h,STATUS,initialStatus);
    send(h,LOG_MESSAGE,EM_SETSEL,0,0);
    send(h,LOG_MESSAGE,WM_KEYDOWN,VK_F8);
    selectedRef(0,false);
    send(h,LOG_MESSAGE,EM_SCROLLCARET);
    POINTL pos{};send(h,LOG_MESSAGE,EM_POSFROMCHAR,WPARAM(&pos),refs[1].start);
    auto point=MAKELPARAM(pos.x+1,pos.y+px(h,5));
    check(commitLinks.hit(item,{pos.x+1,pos.y+px(h,5)})==1 && snapshot(h,L"commit-links-plain"),__LINE__);
    send(h,LOG_MESSAGE,WM_LBUTTONDOWN,MK_LBUTTON,point);
    send(h,LOG_MESSAGE,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(pos.x+px(h,20),pos.y+px(h,5)));
    send(h,LOG_MESSAGE,WM_LBUTTONUP,0,point);
    check(fixtureBrowserUrl.empty() && text(h,STATUS)==initialStatus && commitLinks.hint.empty(),__LINE__);
    send(h,LOG_MESSAGE,WM_LBUTTONDOWN,MK_LBUTTON,point);
    send(h,LOG_MESSAGE,WM_LBUTTONUP,0,point);
    check(fixtureBrowserUrl==refs[1].url,__LINE__);
    AccessDriver{OPT_UNDERLINE}.run(h);
    check(preferences.underlineLinks && text(h,LOG_MESSAGE)==message && desktop.version==version &&
          (GetWindowLongPtrW(item,GWL_STYLE)&ES_READONLY) && snapshot(h,L"commit-links"),__LINE__);
    fixtureBrowserUrl=std::move(oldUrl);
    std::cout<<"PASS GitHub references: actual commit, Rich Edit, keyboard, mouse, drag and link settings"<<std::endl;
}
