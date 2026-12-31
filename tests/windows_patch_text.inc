struct CheckoutDetailsDriver {
    bool done=false;
    ULONGLONG deadline=GetTickCount64()+8000;
    static void require(bool ok,int line) {
        if(!ok){std::cerr<<"Checkout details failed at "<<line<<std::endl;std::exit(432);}
    }
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto self=reinterpret_cast<CheckoutDetailsDriver*>(GetPropW(owner,L"CheckoutDetails"));
        if(!self || self->done)return;
        require(GetTickCount64()<self->deadline,__LINE__);
        auto h=GetWindow(owner,GW_ENABLEDPOPUP);
        if(!h || h==owner || !IsWindowVisible(h) || !GetDlgItem(h,EOL_TABLE))return;
        self->done=true;
        require(LOWORD(SendMessageW(h,DM_GETDEFID,0,0))==IDCANCEL &&
                GetNextDlgTabItem(h,nullptr,FALSE)==GetDlgItem(h,IDCANCEL),__LINE__);
        auto table=text(h,EOL_TABLE);
        require(text(h,EOL_PATH)==L"build.cmd" && text(h,EOL_RULES).ends_with(L"text eol=crlf") &&
            text(h,EOL_CONFIG).find(L"core.safecrlf=warn")!=std::wstring::npos &&
            table.find(L"LF 2   CRLF 1")!=table.npos && table.find(L"LF 3   CRLF 0")!=table.npos &&
            table.find(L"LF 0   CRLF 3")!=table.npos && snapshot(h,L"checkout-details"),__LINE__);
        send(h,IDCANCEL,BM_CLICK);
    }
    void run(HWND owner) {
        auto version=desktop.version;
        auto checked=patchView.picked();
        auto raw=patchView.preview;
        require(SetPropW(owner,L"CheckoutDetails",this) && SetTimer(owner,204,40,tick),__LINE__);
        send(owner,DIFF_CHECKOUT,BM_CLICK);
        KillTimer(owner,204);RemovePropW(owner,L"CheckoutDetails");
        require(done && desktop.version==version && !desktop.task.valid() && patchView.picked()==checked &&
            raw==patchView.preview,__LINE__);
    }
};
// The workflow reads the resulting index and worktree independently with Git.
void patchTextWindows(HWND h,bool night,const auto& settle) {
    using Ending=PatchView::Ending;
    auto& view=patchView;
    auto require=[&](bool ok,int line) {
        if(!ok) {
            std::cerr<<"Patch text failed at "<<line<<" rows="<<rows.size()<<" selected="<<desktop.cursor
                     <<" lines="<<view.lines.size()<<" checked="<<view.checked<<" total="<<view.total
                     <<" eol="<<view.changedEndings<<" bidi="<<view.bidi<<std::endl;
            std::exit(431);
        }
    };
    auto action=[&](int id){SendMessageW(h,WM_COMMAND,id,0);};
    auto notice=[&]{return IsWindowVisible(GetDlgItem(h,DIFF_NOTICE))!=FALSE;};
    auto open=[&](const char* path) {
        int i=0;
        for(int index:changeList.indices) {
            if(rows.at(index).at("path")==path) {
                send(h,ITEMS,LB_SETCURSEL,i);
                SendMessageW(h,WM_COMMAND,MAKEWPARAM(ITEMS,LBN_SELCHANGE),0);
                require(settle() && desktop.cursor==index && IsWindowVisible(GetDlgItem(h,PATCH_VIEW)),__LINE__);
                return;
            }
            ++i;
        }
        require(false,__LINE__);
    };
    bool split=localView.splitDiff;
    desktop.open(h,night?"endings-dark":"endings-light");
    require(settle() && rows.size()==7 && !localLog,__LINE__);
    bool filtered=localView.ignoreWhitespace();
    if(filtered){action(DIFF_SPACE);require(settle(),__LINE__);}
    action(DIFF_UNIFIED);
    CodeDriver driver{h,view};
    auto forecast=[&]{return IsWindowVisible(GetDlgItem(h,DIFF_CHECKOUT))!=FALSE;};
    open("build.cmd");
    require(forecast() && view.checkout.value("count",0)==2 && view.checkout.at("to")=="CRLF" &&
            text(h,DIFF_CHECKOUT).find(L"LF → CRLF")!=std::wstring::npos && snapshot(h,L"checkout-crlf"),__LINE__);
    CheckoutDetailsDriver{}.run(h);
    action(DIFF_SPACE);
    require(settle() && forecast() && view.total==0 && view.checkout.at("before").at("lf")==2,__LINE__);
    action(DIFF_SPACE);require(settle(),__LINE__);
    open("setup.sh");
    require(forecast() && view.checkout.value("count",0)==2 && view.checkout.at("to")=="LF" &&
            text(h,DIFF_CHECKOUT).find(L"CRLF → LF")!=std::wstring::npos && snapshot(h,L"checkout-lf"),__LINE__);
    open("added.txt");
    require(!forecast() && view.checkout.is_null() && text(h,DIFF_CHECKOUT).empty(),__LINE__);
    require(!IsWindowEnabled(GetDlgItem(h,DIFF_NOTICE)),__LINE__);
    require(notice() && view.changedEndings==1 && view.lines.at(driver.find(L"end",L'-')).ending==Ending::Missing &&
        view.lines.at(driver.find(L"end",L'+')).ending==Ending::LF && view.total==2,__LINE__);
    open("removed.txt");
    require(view.changedEndings==1 && view.lines.at(driver.find(L"end",L'-')).ending==Ending::CRLF &&
        view.lines.at(driver.find(L"end",L'+')).ending==Ending::Missing && snapshot(h,L"eol-removed"),__LINE__);
    open("controls.txt");
    require(notice() && view.bidi && view.changedEndings==1 &&
        text(h,DIFF_NOTICE).find(L"双向控制字符")!=std::wstring::npos,__LINE__);
    action(DIFF_FIND);set(h,DIFF_QUERY,L"ABC");
    require(view.hits.size()==1 && view.hits.front().offset==7 && view.bidi==3 &&
        view.currentDirection==-1 && view.gaps.size()==1 && snapshot(h,L"eol-controls"),__LINE__);
    auto source=view.preview;
    auto keys=view.picked();
    auto code=driver.find(L"ABC",L'+');
    auto& line=view.lines.at(code);
    require(view.visibleText(line)==L"label [LRI]ABC[PDI]" && view.visibleColumn(line,7)==11 &&
        view.visibleColumn(line,10)==14 && !keys.empty(),__LINE__);
    driver.drag(driver.point(code,7),driver.point(code,10));
    driver.key(VK_CONTROL,'C');driver.clipboard(L"ABC");
    driver.drag(driver.point(code,6),driver.point(code,11));
    driver.key(VK_CONTROL,'C');driver.clipboard(L"\u2066ABC\u2069");
    require(!view.selectedQuery(),__LINE__);
    driver.key(VK_CONTROL,'F');
    require(text(h,DIFF_QUERY)==L"ABC" && view.hits.size()==1 && GetFocus()==GetDlgItem(h,DIFF_QUERY),__LINE__);
    set(h,DIFF_QUERY,L"[LRI]");
    require(view.hits.empty(),__LINE__);
    set(h,DIFF_QUERY,L"ABC");
    action(DIFF_SPLIT);
    auto jump=[&]{send(h,DIFF_NOTICE,BM_CLICK);};
    jump();
    require(view.currentDirection==0 && view.rightSide && text(h,DIFF_NOTICE).find(L"U+2066")!=std::wstring::npos &&
        send(h,PATCH_VIEW,LB_GETCURSEL)==view.rowOf[code] && snapshot(h,L"bidi-split"),__LINE__);
    SetFocus(GetDlgItem(h,DIFF_NOTICE));
    require((send(h,DIFF_NOTICE,WM_GETDLGCODE,VK_RETURN)&DLGC_WANTMESSAGE)!=0,__LINE__);
    send(h,DIFF_NOTICE,WM_KEYDOWN,VK_RETURN);
    require(view.currentDirection==1 && text(h,DIFF_NOTICE).find(L"U+2069")!=std::wstring::npos,__LINE__);
    auto folded=driver.find(L"note",L' ');
    require(!view.shown(view.lines.at(folded)),__LINE__);
    jump();
    require(view.currentDirection==2 && view.shown(view.lines.at(folded)) && view.gaps.front().hidden()>0 &&
        text(h,DIFF_NOTICE).find(L"U+200F")!=std::wstring::npos && view.lines[folded].newLine==23 &&
        send(h,PATCH_VIEW,LB_GETCURSEL)==view.rowOf[folded] && snapshot(h,L"bidi-context"),__LINE__);
    jump();
    require(view.currentDirection==0 && view.hits.size()==1 && view.currentHit==0 &&
        text(h,DIFF_QUERY)==L"ABC" && !desktop.task.valid() && view.picked()==keys && view.preview==source,__LINE__);
    BYTE saved[256]{},shift[256]{};shift[VK_SHIFT]=0x80;
    require(GetKeyboardState(saved) && SetKeyboardState(shift),__LINE__);
    jump();
    require(SetKeyboardState(saved) && view.currentDirection==2,__LINE__);
    action(DIFF_UNIFIED);
    std::cout<<"PASS direction markers, original clipboard, search offsets and folded navigation"<<std::endl;
    set(h,DIFF_QUERY,L"");action(DIFF_CLOSE);
    open("说明.txt");
    require(!notice() && !view.bidi && view.projections.size()==1 && view.projections.front().text.markers.empty() && view.currentDirection==-1 && text(h,DIFF_NOTICE).empty() && view.total==5 &&
        view.lines.at(driver.find(L"最后一行",L' ')).ending==Ending::Missing,__LINE__);
    driver.codeSelection();
    action(DIFF_FIND);set(h,DIFF_QUERY,L"No newline");
    require(view.hits.size()==1 && view.lines.at(view.hits.front().line).value==L"\\ No newline at end of file",__LINE__);
    open("settings.ini");
    require(view.hits.empty() && !view.bidi && view.changedEndings==1 && notice() &&
        view.picked()==std::vector<int>{-1,1,-3,3},__LINE__);
    set(h,DIFF_QUERY,L"末尾无换行");
    require(view.hits.empty(),__LINE__);
    set(h,DIFF_QUERY,L"");action(DIFF_CLOSE);
    auto raw=view.preview;
    int old=driver.find(L"layout",L'-'),now=driver.find(L"layout",L'+');
    require(raw.find("\\ No newline at end of file")!=raw.npos && view.lines.at(old).ending==Ending::Missing &&
        view.lines.at(now).ending==Ending::Missing && view.lines.at(old).markCount && view.lines.at(now).markCount &&
        view.lines.at(driver.find(L"theme",L'-')).endingChanged &&
        view.lines.at(driver.find(L"theme",L'+')).ending==Ending::CRLF && snapshot(h,L"eol-unified"),__LINE__);
    action(DIFF_SPLIT);
    require(view.rowOf.at(old)==view.rowOf.at(now) && view.preview==raw && snapshot(h,L"eol-split"),__LINE__);
    driver.drag(driver.point(now,0,true),driver.point(now,17,true));
    driver.key(VK_CONTROL,'C');driver.clipboard(L"layout = expanded");
    send(h,PATCH_VIEW,WM_KEYDOWN,VK_ESCAPE);
    action(DIFF_UNIFIED);
    SetFocus(GetDlgItem(h,PATCH_VIEW));
    for(auto kind:{L'-',L'+'}) {
        int index=driver.find(L"theme",kind);
        send(h,PATCH_VIEW,LB_SETCURSEL,view.rowOf.at(index));
        send(h,PATCH_VIEW,WM_KEYDOWN,VK_SPACE);
    }
    require(view.picked()==std::vector<int>{-3,3} && view.preview==raw && text(h,LOCAL_HUNK)==L"暂存 2 行",__LINE__);
    send(h,LOCAL_HUNK,BM_CLICK);
    require(settle() && desktop.staged==1,__LINE__);
    if(split)action(DIFF_SPLIT);
    if(filtered){action(DIFF_SPACE);require(settle(),__LINE__);}
    std::cout<<"PASS checkout conversion details, filtered preview and file switching"<<std::endl;
    std::cout<<"PASS patch markers, bidirectional text warning, search, clipboard and exact line staging"<<std::endl;
}
