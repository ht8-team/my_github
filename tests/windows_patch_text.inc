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
    require(settle() && rows.size()==5 && !localLog,__LINE__);
    bool filtered=localView.ignoreWhitespace();
    if(filtered){action(DIFF_SPACE);require(settle(),__LINE__);}
    action(DIFF_UNIFIED);
    CodeDriver driver{h,view};
    open("added.txt");
    require(notice() && view.changedEndings==1 && view.lines.at(driver.find(L"end",L'-')).ending==Ending::Missing &&
        view.lines.at(driver.find(L"end",L'+')).ending==Ending::LF && view.total==2,__LINE__);
    open("removed.txt");
    require(view.changedEndings==1 && view.lines.at(driver.find(L"end",L'-')).ending==Ending::CRLF &&
        view.lines.at(driver.find(L"end",L'+')).ending==Ending::Missing && snapshot(h,L"eol-removed"),__LINE__);
    open("controls.txt");
    require(notice() && view.bidi && view.changedEndings==1 &&
        text(h,DIFF_NOTICE).find(L"双向控制字符")!=std::wstring::npos,__LINE__);
    action(DIFF_FIND);set(h,DIFF_QUERY,L"ABC");
    require(view.hits.size()==1 && snapshot(h,L"eol-controls"),__LINE__);
    set(h,DIFF_QUERY,L"");action(DIFF_CLOSE);
    open("说明.txt");
    require(!notice() && !view.bidi && text(h,DIFF_NOTICE).empty() && view.total==2 &&
        view.lines.at(driver.find(L"最后一行",L' ')).ending==Ending::Missing,__LINE__);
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
    std::cout<<"PASS patch markers, bidirectional text warning, search, clipboard and exact line staging"<<std::endl;
}
