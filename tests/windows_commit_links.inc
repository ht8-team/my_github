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
                 <<" length="<<commitLinks.content.size()<<" body="<<commitLinks.messageEnd<<std::endl;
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

// Exercise the same Rich Edit and diff list before and after the layout change.
// The caller has just amended a real repository with a two-line description.
void commitReadingWindows(HWND h) {
    auto visible=[&](int id){return IsWindowVisible(GetDlgItem(h,id))!=FALSE;};
    auto height=[&] {
        RECT rect{};GetWindowRect(GetDlgItem(h,LOG_MESSAGE),&rect);
        return int(rect.bottom-rect.top);
    };
    auto check=[&](bool ok,int line) {
        if(ok)return;
        std::cerr<<"Commit reading check failed at "<<line<<" height="<<height()
                 <<" expanded="<<localView.expanded<<" focus="<<GetDlgCtrlID(GetFocus())
                 <<" links="<<commitLinks.links.size()<<std::endl;
        std::exit(441);
    };
    auto scrollable=[&] {
        send(h,LOG_MESSAGE,WM_VSCROLL,SB_BOTTOM);
        POINT scroll{};
        send(h,LOG_MESSAGE,EM_GETSCROLLPOS,0,LPARAM(&scroll));
        send(h,LOG_MESSAGE,WM_VSCROLL,SB_TOP);
        return scroll.y>0;
    };
    auto revision=patchView.revision;
    auto file=desktop.fileIndex;
    auto message=commitLinks.message;
    auto repo=commitLinks.repo,email=commitLinks.email;
    auto row=rows.at(desktop.cursor);
    auto preview=text(h,LOG_MESSAGE);
    check(visible(LOG_MESSAGE) && visible(PATCH_VIEW) && visible(LOG_FILES) && visible(FILE_JUMP) &&
          preview.starts_with(L"保留置顶仓库的原有顺序。") && preview.find(L"按更新时间排列仓库")==preview.npos &&
          preview.find(wide(localView.summary.sha))==preview.npos && height()<=px(h,80) &&
          commitLinks.links.size()==2 && snapshot(h,L"commit-preview"),__LINE__);
    check(!scrollable(),__LINE__);
    SetFocus(GetDlgItem(h,LOG_MESSAGE));
    send(h,LOG_MESSAGE,WM_KEYDOWN,VK_F8);
    check(text(h,STATUS).ends_with(L"/issues/128"),__LINE__);
    auto entries=menuEntries(h,MENU_EDIT);
    auto available=[&](int id) {
        return std::any_of(entries.begin(),entries.end(),[&](const auto& entry){return entry.command==id && entry.enabled;});
    };
    check(available(LOG_COPY_MESSAGE) && available(LOG_SELECT_MESSAGE) && !available(WM_PASTE) && !available(WM_CUT),__LINE__);
    menuCommand(h,LOG_COPY_MESSAGE);
    check(Reader::acquireClipboard(h),__LINE__);
    auto data=GetClipboardData(CF_UNICODETEXT);
    auto value=data?static_cast<const wchar_t*>(GlobalLock(data)):nullptr;
    bool copied=value && std::wstring_view(value)==L"#128";
    if(value)GlobalUnlock(data);
    CloseClipboard();
    check(copied,__LINE__);
    BYTE old[256]{},ctrl[256]{};ctrl[VK_CONTROL]=0x80;
    check(GetKeyboardState(old) && SetKeyboardState(ctrl),__LINE__);
    send(h,LOG_MESSAGE,WM_KEYDOWN,'A');
    check(SetKeyboardState(old)!=FALSE,__LINE__);
    CHARRANGE selectedText{};send(h,LOG_MESSAGE,EM_EXGETSEL,0,LPARAM(&selectedText));
    check(!selectedText.cpMin && size_t(selectedText.cpMax)>=commitLinks.content.size() && commitLinks.hint.empty(),__LINE__);
    diffCommand(h,DIFF_FIND,0);
    set(h,DIFF_QUERY,L"updated");
    check(visible(DIFF_QUERY) && patchView.hits.size()==1,__LINE__);
    auto match=patchView.currentHit;
    SetFocus(GetDlgItem(h,ITEMS));
    send(h,ITEMS,WM_KEYDOWN,VK_RETURN);
    check(localView.readingCommit() && GetFocus()==GetDlgItem(h,LOG_MESSAGE) && height()>px(h,200) &&
          !visible(PATCH_VIEW) && !visible(LOG_FILES) && !visible(FILE_JUMP) && !visible(DIFF_QUERY) &&
          !visible(DIFF_OPTIONS) && !fileDivider.right && visible(LOG_COPY) && visible(LOG_PEOPLE) &&
          text(h,LOG_MESSAGE).find(wide(localView.summary.sha))!=std::wstring::npos &&
          text(h,LOG_MESSAGE).find(commitTime(row))!=std::wstring::npos,__LINE__);
    entries=menuEntries(h,MENU_VIEW);
    check(available(FILE_JUMP) && !available(DIFF_FIND),__LINE__);
    check(send(h,LOG_MESSAGE,WM_GETDLGCODE,VK_ESCAPE)&DLGC_WANTMESSAGE,__LINE__);
    send(h,LOG_MESSAGE,WM_KEYDOWN,VK_ESCAPE);
    check(!localView.expanded && GetFocus()==GetDlgItem(h,ITEMS) && text(h,LOG_MESSAGE)==preview &&
          visible(PATCH_VIEW) && visible(LOG_FILES) && visible(DIFF_QUERY) && fileDivider.right &&
          text(h,DIFF_QUERY)==L"updated" && patchView.currentHit==match && patchView.hits.size()==1 &&
          patchView.revision==revision && desktop.fileIndex==file && send(h,LOG_FILES,LB_GETCURSEL)==file,__LINE__);
    set(h,DIFF_QUERY,L"");diffCommand(h,DIFF_CLOSE,0);

    // Long notes, a subject-only commit, and a hidden bidi control. Only the
    // visible part of the original message may supply clickable references.
    auto show=[&](std::wstring value) {
        commitLinks.load(h,row,std::move(value),email,repo);
        arrange(h);
    };
    show(L"仅有标题 #3\r");
    check(!visible(LOG_MESSAGE) && commitLinks.links.empty() && visible(PATCH_VIEW),__LINE__);
    show(L"标题\u202e\r\r参考 #8");
    check(visible(LOG_MESSAGE) && commitLinks.links.empty(),__LINE__);
    std::wstring longNote=L"标题 #15\r\r";
    for(int i=1;i<=90;++i)longNote+=L"检查变更记录    "+std::to_wstring(i)+L"\r";
    show(longNote+L"最后一项 #37");
    check(height()==px(h,80) && scrollable() && commitLinks.links.size()==1 &&
          commitLinks.links.front().url.ends_with("/37"),__LINE__);
    SendMessageW(h,WM_COMMAND,MAKEWPARAM(ITEMS,LBN_DBLCLK),LPARAM(GetDlgItem(h,ITEMS)));
    check(localView.readingCommit() && commitLinks.links.size()==2 &&
          commitLinks.links.front().url.ends_with("/15"),__LINE__);
    send(h,LOG_MESSAGE,WM_KEYDOWN,VK_F8);
    send(h,LOG_MESSAGE,WM_KEYDOWN,VK_F8);
    check(send(h,LOG_MESSAGE,EM_GETFIRSTVISIBLELINE)>0 && text(h,STATUS).ends_with(L"/issues/37"),__LINE__);
    send(h,LOG_EXPAND,BM_CLICK);
    check(!localView.expanded && send(h,LOG_MESSAGE,EM_GETFIRSTVISIBLELINE)==0 &&
          commitLinks.hint.empty() && patchView.revision==revision,__LINE__);
    show(std::move(message));
    check(text(h,LOG_MESSAGE)==preview && visible(PATCH_VIEW),__LINE__);
    std::cout<<"PASS native commit preview, full-height reading, keyboard, scroll, references and diff search restoration"<<std::endl;
}
