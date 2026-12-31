// Two immutable commits exercise a real empty message, a wrapped subject and
// different author/committer dates. The browser is intercepted by the fixture.
void historySubjectWindows(HWND h,const auto& settle) {
    auto& title=commitLinks.subject;
    auto item=GetDlgItem(h,LOG_SUBJECT);
    auto visible=[&](int id){return IsWindowVisible(GetDlgItem(h,id))!=FALSE;};
    auto bounds=[&](int id){RECT r{};GetWindowRect(GetDlgItem(h,id),&r);return r;};
    auto check=[&](bool ok,int line) {
        if(ok)return;
        std::cerr<<"History subject failed at "<<line<<" links="<<title.links.size()
                 <<" lines="<<send(h,LOG_SUBJECT,EM_GETLINECOUNT)<<" extra="<<localView.subjectExtra
                 <<" cursor="<<desktop.cursor<<" focus="<<GetDlgCtrlID(GetFocus())<<std::endl;
        std::exit(472);
    };
    RECT prior{};
    GetWindowRect(h,&prior);
    auto url=std::exchange(fixtureBrowserUrl,{});
    desktop.open(h,utfPath(std::filesystem::absolute("subject-desktop")));
    check(settle() && !localLog && !visible(LOG_SUBJECT),__LINE__);
    send(h,LOCAL_HISTORY,BM_CLICK);
    check(settle() && localLog && rows.size()==2 && desktop.cursor==0 && visible(LOG_SUBJECT) &&
          !visible(HEADING) && visible(LOG_MESSAGE) && visible(PATCH_VIEW),__LINE__);
    const auto& row=rows.front();
    auto authored=Json{{"time",1700000000LL}};
    check(localView.summary.when==relativeTime(authored) && localView.summary.when!=relativeTime(row) &&
          CommitJump::Entry(row).date==commitTime(authored,false) &&
          historyTime(Json{{"time",1700000000LL},{"authoredAt",-1}})==relativeTime(authored),__LINE__);
    auto tip=ListTips::describe(ITEMS,0);
    check(tip.find(L"创作时间    "+commitTime(authored))!=tip.npos &&
          tip.find(L"提交时间    "+commitTime(row))!=tip.npos,__LINE__);
    check(text(h,LOG_SUBJECT)==wide(row.value("title","")) && (GetWindowLongPtrW(item,GWL_STYLE)&ES_READONLY) &&
          title.links.size()==3 && title.links[0].url=="https://github.com/octo-lab/desktop/issues/128" &&
          title.links[1].url=="https://github.com/octo-lab/tools/issues/9" && title.links[2].url.ends_with("/314") &&
          commitLinks.links.size()==1 && commitLinks.links.front().url.ends_with("/15") &&
          snapshot(h,L"subject-links"),__LINE__);
    auto clientBounds=[&](int id) {
        auto r=bounds(id);MapWindowPoints(nullptr,h,reinterpret_cast<POINT*>(&r),2);return r;
    };
    auto checkMeta=[&](bool wrapped) {
        auto people=clientBounds(LOG_PEOPLE),copy=clientBounds(LOG_COPY),tag=clientBounds(LOG_TAGS);
        auto stats=historyMeta.stats;
        check(visible(LOG_PEOPLE) && visible(LOG_COPY) && visible(LOG_TAGS) && !IsRectEmpty(&stats) &&
              people.right<copy.left && people.top==copy.top && stats.right<tag.left && stats.top==tag.top &&
              (wrapped?stats.top>copy.bottom:stats.top==copy.top && stats.left>copy.right),__LINE__);
        RECT client{};GetClientRect(h,&client);
        check(tag.right<client.right && tag.bottom<localView.historyBottom &&
              clientBounds(LOG_MESSAGE).bottom<copy.top,__LINE__);
    };
    checkMeta(false);
    auto help=[&](int id,std::wstring_view expected) {
        SetFocus(GetDlgItem(h,id));
        check(send(h,id,WM_GETDLGCODE,VK_F1)&DLGC_WANTMESSAGE,__LINE__);
        send(h,id,WM_KEYDOWN,VK_F1);
        check(listTips.visible && listTips.list==GetDlgItem(h,id) &&
              listTips.content.find(expected)!=std::wstring::npos,__LINE__);
        send(h,id,WM_KEYDOWN,VK_ESCAPE);
        check(!listTips.visible && IsWindow(h),__LINE__);
    };
    help(LOG_ACTIONS,L"提交操作");
    help(LOG_EXPAND,L"展开提交说明");
    help(LOG_PEOPLE,L"创作时间");
    help(LOG_TAGS,L"release/workspace/history-preview-2026.12");
    help(LOG_COPY,wide(localView.summary.sha));
    BYTE saved[256]{},ctrl[256]{};ctrl[VK_CONTROL]=0x80;
    check(GetKeyboardState(saved) && SetKeyboardState(ctrl),__LINE__);
    send(h,LOG_COPY,WM_KEYDOWN,'C');
    check(SetKeyboardState(saved) && Reader::acquireClipboard(h),__LINE__);
    auto clipboard=GetClipboardData(CF_UNICODETEXT);
    auto sha=clipboard?static_cast<const wchar_t*>(GlobalLock(clipboard)):nullptr;
    bool exact=sha && wide(localView.summary.sha)==sha;
    if(sha)GlobalUnlock(clipboard);
    CloseClipboard();
    check(exact,__LINE__);
    SetFocus(item);
    send(h,LOG_SUBJECT,EM_SETSEL,0,0);
    check(send(h,LOG_SUBJECT,WM_GETDLGCODE,VK_F8)&DLGC_WANTMESSAGE,__LINE__);
    send(h,LOG_SUBJECT,WM_KEYDOWN,VK_F8);
    CHARFORMAT2W style{};style.cbSize=sizeof style;
    send(h,LOG_SUBJECT,EM_GETCHARFORMAT,SCF_SELECTION,LPARAM(&style));
    check(title.hasSelection(h) && text(h,STATUS).ends_with(L"/issues/128") &&
          (style.dwEffects&CFE_BOLD) && style.crTextColor==accent,__LINE__);
    auto entries=menuEntries(h,MENU_EDIT);
    check(std::any_of(entries.begin(),entries.end(),[](const auto& e){
        return e.command==LOG_SELECT_MESSAGE && e.enabled && e.title==L"全选提交标题";
    }),__LINE__);
    menuCommand(h,LOG_COPY_MESSAGE);
    check(Reader::acquireClipboard(h),__LINE__);
    auto data=GetClipboardData(CF_UNICODETEXT);
    auto value=data?static_cast<const wchar_t*>(GlobalLock(data)):nullptr;
    bool copied=value && std::wstring_view(value)==L"#128";
    if(value)GlobalUnlock(data);
    CloseClipboard();
    check(copied && fixtureBrowserUrl.empty(),__LINE__);
    send(h,LOG_SUBJECT,WM_KEYDOWN,VK_RETURN);
    check(fixtureBrowserUrl==title.links.front().url,__LINE__);
    fixtureBrowserUrl.clear();
    POINTL pos{};send(h,LOG_SUBJECT,EM_POSFROMCHAR,WPARAM(&pos),title.links[1].start);
    auto point=MAKELPARAM(pos.x+1,pos.y+px(h,5));
    send(h,LOG_SUBJECT,WM_LBUTTONDOWN,MK_LBUTTON,point);
    send(h,LOG_SUBJECT,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(pos.x+px(h,24),pos.y+px(h,5)));
    send(h,LOG_SUBJECT,WM_LBUTTONUP,0,point);
    check(fixtureBrowserUrl.empty(),__LINE__);
    send(h,LOG_SUBJECT,WM_LBUTTONDOWN,MK_LBUTTON,point);
    send(h,LOG_SUBJECT,WM_LBUTTONUP,0,point);
    check(fixtureBrowserUrl==title.links[1].url,__LINE__);
    fixtureBrowserUrl.clear();
    auto oldPrefs=preferences;
    preferences.absolute=true;
    preferences.formats={"dd.MM.yyyy","h:mm:ss aaa","#,##0.0"};
    refreshDisplayFormats(h);
    auto side=panes.side;
    SetWindowPos(h,nullptr,0,0,840,560,SWP_NOMOVE|SWP_NOZORDER);
    panes.resize(h,Pane::sidebar,306);
    checkMeta(true);
    check(localView.summary.when==commitTime(authored),__LINE__);
    auto area=bounds(LOG_SUBJECT);
    auto lines=send(h,LOG_SUBJECT,EM_GETLINECOUNT);
    auto lineTop=[&](int index) {
        POINTL p{};
        send(h,LOG_SUBJECT,EM_POSFROMCHAR,WPARAM(&p),send(h,LOG_SUBJECT,EM_LINEINDEX,index));
        return p.y;
    };
    check(lines>3 && area.bottom-area.top==lineTop(3)-lineTop(0),__LINE__);
    check(localView.subjectExtra>0 && area.right<bounds(LOG_EXPAND).left && area.bottom<bounds(LOG_MESSAGE).top &&
          bounds(LOG_MESSAGE).bottom<bounds(LOG_COPY).top && bounds(PATCH_VIEW).bottom>bounds(PATCH_VIEW).top &&
          snapshot(h,L"subject-narrow"),__LINE__);
    send(h,LOG_SUBJECT,EM_SETSEL,0,0);
    BYTE old[256]{},shift[256]{};shift[VK_SHIFT]=0x80;
    check(GetKeyboardState(old) && SetKeyboardState(shift),__LINE__);
    send(h,LOG_SUBJECT,WM_KEYDOWN,VK_F8);
    check(SetKeyboardState(old) && text(h,STATUS).ends_with(L"/issues/314") &&
          send(h,LOG_SUBJECT,EM_GETFIRSTVISIBLELINE)>0,__LINE__);
    menuCommand(h,LOG_SELECT_MESSAGE);
    CHARRANGE range{};send(h,LOG_SUBJECT,EM_EXGETSEL,0,LPARAM(&range));
    check(!range.cpMin && size_t(range.cpMax)>=title.content.size() && title.hint.empty(),__LINE__);
    SetFocus(GetDlgItem(h,LOG_EXPAND));
    send(h,LOG_EXPAND,WM_KEYDOWN,VK_RETURN);
    checkMeta(true);
    auto details=text(h,LOG_MESSAGE);
    check(details.find(L"变更    新增 1 行    删除 0 行")!=details.npos &&
          details.find(L"标签    release/workspace/history-preview-2026.12")!=details.npos &&
          details.find(L"标签    v2.0.0")!=details.npos && snapshot(h,L"history-details-tags"),__LINE__);
    check(!visible(LOG_SUBJECT) && title.links.empty() && commitLinks.links.size()==4 &&
          text(h,LOG_MESSAGE).starts_with(wide(row.value("title",""))),__LINE__);
    send(h,LOG_EXPAND,BM_CLICK);
    check(visible(LOG_SUBJECT) && title.links.size()==3 && !send(h,LOG_SUBJECT,EM_GETFIRSTVISIBLELINE),__LINE__);
    preferences=oldPrefs;
    SetWindowPos(h,nullptr,0,0,prior.right-prior.left,prior.bottom-prior.top,SWP_NOMOVE|SWP_NOZORDER);
    panes.resize(h,Pane::sidebar,side);
    refreshDisplayFormats(h);
    checkMeta(false);
    send(h,LOG_TAGS,WM_MOUSEHOVER);
    check(listTips.visible && listTips.list==GetDlgItem(h,LOG_TAGS),__LINE__);
    check(historyClick(h,1,0) && title.links.empty() && !visible(LOG_SUBJECT),__LINE__);
    send(h,LOG_SUBJECT,WM_KEYDOWN,VK_RETURN);
    check(settle() && !listTips.visible && !visible(LOG_TAGS) && !historyMeta.extra && fixtureBrowserUrl.empty() && rows.back().value("title","").empty() &&
          visible(HEADING) && text(h,HEADING)==L"无提交说明" && !visible(LOG_SUBJECT) &&
          !visible(LOG_MESSAGE) && !localView.subjectExtra && ListTips::describe(ITEMS,1).starts_with(L"无提交说明") &&
          snapshot(h,L"subject-empty"),__LINE__);
    fixtureBrowserUrl=std::move(url);
    std::cout<<"PASS history metadata order, wrapping, tooltips, full ID clipboard and expanded tags"<<std::endl;
    std::cout<<"PASS history subject selection, references, narrow layout, author date and empty message"<<std::endl;
}
