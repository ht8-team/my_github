struct ReferenceDriver {
    static constexpr auto url="https://docs.example.org/guide?view=all&tab=code#usage";
    int pass;
    bool done=false;
    ULONGLONG deadline=GetTickCount64()+12000;
    static bool clipboard(HWND h,std::wstring_view expected) {
        if(!Reader::acquireClipboard(h))return false;
        auto data=GetClipboardData(CF_UNICODETEXT);
        auto value=data?static_cast<const wchar_t*>(GlobalLock(data)):nullptr;
        bool copied=value && std::wstring_view(value)==expected;
        if(value)GlobalUnlock(data);
        CloseClipboard();
        return copied;
    }
    static void check(bool ok,int line) {
        if(ok)return;
        std::cerr<<"Commit link dialog failed at "<<line<<std::endl;
        std::exit(442);
    }
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto self=reinterpret_cast<ReferenceDriver*>(GetPropW(owner,L"ReferenceDriver"));
        if(!self || self->done)return;
        check(GetTickCount64()<self->deadline,__LINE__);
        auto h=GetWindow(owner,GW_ENABLEDPOPUP);
        if(!h || h==owner || !IsWindowVisible(h) || !GetDlgItem(h,REFERENCE_URL))return;
        self->done=true;
        check(fixtureBrowserUrl.empty() && GetFocus()==GetDlgItem(h,IDCANCEL) &&
              text(h,HEADING)==L"docs.example.org" && text(h,REFERENCE_URL)==wide(url) &&
              (GetWindowLongPtrW(GetDlgItem(h,REFERENCE_URL),GWL_STYLE)&ES_READONLY),__LINE__);
        if(!self->pass) {
            check(snapshot(h,L"commit-link-confirm"),__LINE__);
            send(h,LOG_COPY_REFERENCE,BM_CLICK);
            check(clipboard(h,wide(url)) && fixtureBrowserUrl.empty(),__LINE__);
        }
        if(self->pass==2)commitLinks.display(owner,L"另一条提交");
        send(h,self->pass?IDOK:IDCANCEL,BM_CLICK);
    }
    void run(HWND h) {
        SetFocus(GetDlgItem(h,LOG_MESSAGE));
        send(h,LOG_MESSAGE,EM_SETSEL,0,0);
        send(h,LOG_MESSAGE,WM_KEYDOWN,VK_F8);
        check(text(h,STATUS).ends_with(L"docs.example.org") && text(h,STATUS).find(L"view=")==std::wstring::npos,__LINE__);
        check(SetPropW(h,L"ReferenceDriver",this) && SetTimer(h,284,40,tick),__LINE__);
        send(h,LOG_MESSAGE,WM_KEYDOWN,VK_RETURN);
        KillTimer(h,284);RemovePropW(h,L"ReferenceDriver");
        check(done && fixtureBrowserUrl==(pass==1?url:""),__LINE__);
        fixtureBrowserUrl.clear();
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
    OptionDriver{OPT_UNDERLINE}.run(h,5);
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
    OptionDriver{OPT_UNDERLINE}.run(h,5);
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
    auto oldUrl=std::exchange(fixtureBrowserUrl,{});
    show(L"感谢 @lin-demo 处理 #42\r\r查看 "+wide(ReferenceDriver::url)+L"。\r联系 dev@example.org");
    auto& subject=commitLinks.subject;
    check(subject.links.size()==2 && commitLinks.links.size()==1 &&
          commitLinks.links.front().url==ReferenceDriver::url && snapshot(h,L"commit-references"),__LINE__);
    SetFocus(GetDlgItem(h,LOG_SUBJECT));
    send(h,LOG_SUBJECT,EM_SETSEL,0,0);
    send(h,LOG_SUBJECT,WM_KEYDOWN,VK_F8);
    entries=menuEntries(h,MENU_EDIT);
    check(subject.selectedLink(h)==0 && available(LOG_COPY_REFERENCE),__LINE__);
    auto popup=subject.referenceMenu(h,0);
    check(GetMenuState(popup,LOG_OPEN_REFERENCE,MF_BYCOMMAND)==0 &&
          GetMenuState(popup,LOG_COPY_REFERENCE,MF_BYCOMMAND)==0,__LINE__);
    DestroyMenu(popup);
    menuCommand(h,LOG_COPY_REFERENCE);
    check(ReferenceDriver::clipboard(h,L"https://github.com/lin-demo"),__LINE__);
    check(SetKeyboardState(ctrl)!=FALSE,__LINE__);
    send(h,LOG_SUBJECT,WM_KEYDOWN,'C');
    check(SetKeyboardState(old) && ReferenceDriver::clipboard(h,L"@lin-demo"),__LINE__);
    send(h,LOG_SUBJECT,WM_KEYDOWN,VK_RETURN);
    check(fixtureBrowserUrl=="https://github.com/lin-demo",__LINE__);
    fixtureBrowserUrl.clear();
    send(h,LOG_SUBJECT,EM_SETSEL,subject.links.front().start,subject.links.front().end-1);
    entries=menuEntries(h,MENU_EDIT);
    check(!available(LOG_COPY_REFERENCE) && available(LOG_COPY_MESSAGE),__LINE__);
    auto savedRevision=subject.revision;
    for(int pass:{0,1,2})ReferenceDriver{pass}.run(h);
    show(L"仅有标题 #3\r");
    subject.referenceAction(h,0,savedRevision,LOG_OPEN_REFERENCE);
    subject.referenceAction(h,0,savedRevision,LOG_COPY_REFERENCE);
    check(fixtureBrowserUrl.empty() && ReferenceDriver::clipboard(h,wide(ReferenceDriver::url)),__LINE__);
    fixtureBrowserUrl=std::move(oldUrl);
    std::cout<<"PASS commit mentions, plain copy, link copy, HTTPS confirmation, cancellation and stale references"<<std::endl;
    check(!visible(LOG_MESSAGE) && commitLinks.links.empty() && visible(PATCH_VIEW) &&
          visible(LOG_SUBJECT) && commitLinks.subject.links.size()==1 && text(h,LOG_SUBJECT)==L"仅有标题 #3" &&
          !(GetWindowLongPtrW(GetDlgItem(h,LOG_SUBJECT),GWL_STYLE)&WS_VSCROLL),__LINE__);
    show(L"\r\r标题 #6\r第二行 #9");
    check(text(h,LOG_SUBJECT)==L"标题 #6" && text(h,LOG_MESSAGE)==L"第二行 #9" &&
          commitLinks.subject.links.size()==1 && commitLinks.links.size()==1,__LINE__);
    show(L"标题 #6\r\r参考 #8\u202e");
    check(commitLinks.links.empty() && commitLinks.subject.links.empty(),__LINE__);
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
