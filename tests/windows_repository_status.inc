// Real fixed-drive checkouts with an upstream whose name differs from HEAD.
// The parent dialog, active account, draft and selected files must not change.
void repositoryStatusWindows(HWND h,bool night) {
    auto check=[](bool ok,int line) {
        if(!ok){std::cerr<<"Repository status check failed at "<<line<<std::endl;std::exit(422);}
    };
    // The flyout is clipped to the monitor work area. Keep the whole owner
    // inside it so printFoldout can still verify edge-to-edge alignment.
    RECT original{};GetWindowRect(h,&original);
    MONITORINFO monitor{sizeof monitor};
    check(GetMonitorInfoW(MonitorFromWindow(h,MONITOR_DEFAULTTONEAREST),&monitor)!=FALSE,__LINE__);
    auto area=monitor.rcWork;
    check(SetWindowPos(h,nullptr,area.left,area.top,std::min<int>(960,area.right-area.left),
        std::min<int>(680,area.bottom-area.top),SWP_NOZORDER)!=FALSE,__LINE__);
    auto parent=std::filesystem::absolute(night?L"projects-dark":L"projects-light");
    auto orbit=parent/L"orbit";
    auto before=desktop.version;
    auto draft=text(h,LOCAL_SUMMARY);
    auto prior=repoLibrary;
    auto count=jobs.size();
    repoLibrary.remember(utfPath(orbit),{{"repo","octo-lab/orbit"}});
    repoLibrary.aliases[utfPath(orbit)]="轨道工具";
    auto show=[&](Picker& picker) {
        auto d=CreateDialogParamW(app,MAKEINTRESOURCEW(PICKER_DIALOG),h,pickerProc,(LPARAM)&picker);
        check(d!=nullptr,__LINE__);
        ShowWindow(d,SW_SHOWNOACTIVATE);
        RedrawWindow(d,nullptr,nullptr,RDW_INVALIDATE|RDW_UPDATENOW|RDW_ALLCHILDREN);
        check(picker.status.ticking==preferences.repositoryIndicators,__LINE__);
        return d;
    };
    auto tick=[](HWND d){SendMessageW(d,WM_TIMER,RepositoryStatus::timer,0);};
    auto finish=[&](HWND d,Picker& picker) {
        for(int i=0;i<500 && picker.status.ticking;++i){pumpFixturePaint();tick(d);Sleep(10);}
        check(!picker.status.ticking && !repositoryReader.task.valid(),__LINE__);
    };
    // Leave the first request in its slot. The second popup must discard it
    // even though its first entry has the exact same numeric index.
    Picker previous{REPOSITORY,{(parent/L"offline").wstring()}};
    auto d=show(previous);
    for(int i=0;i<500 && previous.status.pending<0;++i){tick(d);Sleep(5);}
    check(previous.status.pending==0 && repositoryReader.task.valid(),__LINE__);
    DestroyWindow(d);
    Picker picker{REPOSITORY,{orbit.wstring(),(parent/L"atlas").wstring(),wide(desktop.path),
        (parent/L"offline").wstring(),(parent/L"desktop-notes").wstring()},2};
    d=show(picker);
    set(d,QUERY,L"orbit");
    check(picker.selectedRow(d)==0,__LINE__);
    auto focused=GetFocus();
    send(d,QUERY,WM_KEYDOWN,VK_F1);
    auto card=picker.repoTips.card;
    check(card && IsWindowVisible(card) && GetFocus()==focused && picker.repoTips.keyboard &&
        SendMessageW(card,WM_MOUSEACTIVATE,WPARAM(d),0)==MA_NOACTIVATE,__LINE__);
    check(picker.repoTips.visible && picker.repoTips.content.find(L"正在读取")!=std::wstring::npos,__LINE__);
    finish(d,picker);
    const auto& state=picker.status.values;
    check(state[0].value("ok",false) && state[0].at("upstream")=="origin/trunk" && state[0].at("ahead")==2 &&
        state[0].at("behind")==1 && state[0].at("changed")==1 && state[1].is_null() &&
        picker.repoTips.visible && picker.repoTips.content.find(L"领先 2")!=std::wstring::npos &&
        picker.repoTips.content.find(L"落后 1")!=std::wstring::npos,__LINE__);
    auto& tip=picker.repoTips;
    RECT cardArea{},panel{};
    GetWindowRect(card,&cardArea);GetWindowRect(d,&panel);
    check(tip.card==card && tip.title==L"octo-lab/orbit" && tip.content.find(L"轨道工具")!=std::wstring::npos &&
        tip.content.find(L"origin/trunk")!=std::wstring::npos && tip.content.find(orbit.wstring())!=std::wstring::npos &&
        cardArea.left>=panel.right && cardArea.right<=area.right && cardArea.top>=area.top && cardArea.bottom<=area.bottom &&
        snapshot(card,L"repository-details") && snapshot(h,L"foldout-repository-details"),__LINE__);
    set(d,QUERY,L"");
    check(!tip.visible && !tip.keyboard && !IsWindowVisible(card),__LINE__);
    pumpFixturePaint();
    check(picker.status.ticking,__LINE__);
    finish(d,picker);
    check(state[1].at("changed")==2 && state[2].at("changed")==0 && state[2].at("branch")=="workspace-2" &&
        !state[3].value("ok",true) && state[4].at("changed")==0 && picker.selectedRow(d)==2,__LINE__);
    check(snapshot(d,L"repositories-status"),__LINE__);
    check(snapshot(h,L"foldout-repository-status"),__LINE__);
    // Hover a non-selected row, then pin the selected one without switching repositories.
    RECT first{};
    check(send(d,PICKER_LIST,LB_GETITEMRECT,0,LPARAM(&first))!=LB_ERR,__LINE__);
    auto mouse=MAKELPARAM(px(d,23),first.bottom-px(d,10));
    send(d,PICKER_LIST,WM_MOUSEMOVE,0,mouse);
    send(d,PICKER_LIST,WM_MOUSEHOVER,0,mouse);
    check(tip.visible && !tip.keyboard && tip.index==0 && picker.selectedRow(d)==2,__LINE__);
    send(d,PICKER_LIST,WM_MOUSELEAVE);
    check(!tip.visible && !IsWindowVisible(card),__LINE__);
    send(d,QUERY,WM_KEYDOWN,VK_F1);
    check(tip.current && tip.content.find(L"workspace-2")!=std::wstring::npos &&
        tip.content.find(L"工作区干净")!=std::wstring::npos && snapshot(card,L"repository-details-current"),__LINE__);
    send(d,QUERY,WM_KEYDOWN,VK_DOWN);
    check(tip.keyboard && tip.index==0 && tip.title==L"octo-lab/orbit",__LINE__);
    send(d,PICKER_LIST,WM_KEYDOWN,VK_DOWN);
    check(tip.index==1 && tip.content.find(L"2 个文件有改动")!=std::wstring::npos,__LINE__);
    send(d,PICKER_LIST,WM_KEYDOWN,VK_ESCAPE);
    check(!tip.visible && !IsWindowVisible(card) && IsWindowVisible(d),__LINE__);
    set(d,QUERY,L"orbit");
    auto extra=orbit/L"pending.txt";
    send(d,QUERY,WM_KEYDOWN,VK_F5);
    check(state[0].is_null() && state[1].is_null() && picker.status.ticking,__LINE__);
    tick(d);
    check(picker.status.pending==0 && repositoryReader.task.wait_for(5s)==std::future_status::ready,__LINE__);
    // Finish the read, then change the checkout before its result is consumed.
    {std::ofstream out(extra);out<<"pending\n";}
    SendMessageW(d,WM_COMMAND,RELOAD,0);
    check(picker.status.pending==-1,__LINE__);
    finish(d,picker);
    check(state[0].at("changed")==2 && state[1].is_null() && picker.selectedRow(d)==0 &&
        text(d,QUERY)==L"orbit" && std::filesystem::remove(extra),__LINE__);
    set(d,QUERY,L"offline");pumpFixturePaint();finish(d,picker);
    send(d,PICKER_LIST,WM_KEYDOWN,VK_F1);
    check(picker.repoTips.visible && picker.repoTips.content.find(L"F5")!=std::wstring::npos,__LINE__);
    check(snapshot(card,L"repository-details-missing"),__LINE__);
    check(picker.status.unavailable(3) && !picker.status.unavailable(0) && !picker.status.unavailable(-1),__LINE__);
    auto offline=RepositoryMenu{toUtf8(picker.entries.at(3))}.build(false,picker.status.unavailable(3));
    for(int id:{REPOSITORY_SETTINGS,REPO_ACCOUNT,WORKTREE_PICK,TREE_NEW,TOOL_EDITOR,TOOL_SHELL,LIB_REVEAL})
        check(GetMenuState(offline,id,MF_BYCOMMAND)!=UINT(-1) && (GetMenuState(offline,id,MF_BYCOMMAND)&MF_GRAYED),__LINE__);
    for(int id:{RELOAD,LIB_COPY_PATH,LIB_REMOVE})check(GetMenuState(offline,id,MF_BYCOMMAND)==MF_ENABLED,__LINE__);
    DestroyMenu(offline);
    SendMessageW(d,WM_COMMAND,REPO_ACCOUNT,0);
    check(IsWindowVisible(d) && picker.choice==-1 && picker.repoTips.visible,__LINE__);
    DestroyWindow(d);
    check(!picker.repoTips.card && !IsWindow(card),__LINE__);
    preferences.repositoryIndicators=false;
    auto serial=repositoryReader.serial;
    Picker manual{REPOSITORY,picker.entries,2};
    d=show(manual);
    set(d,QUERY,L"atlas");
    pumpFixturePaint();tick(d);
    send(d,QUERY,WM_KEYDOWN,VK_F1);
    check(manual.selectedRow(d)==1 && manual.repoTips.visible &&
        manual.repoTips.content.find(L"按 F5")!=std::wstring::npos && !manual.status.ticking &&
        !repositoryReader.task.valid() && repositoryReader.serial==serial,__LINE__);
    check(snapshot(manual.repoTips.card,L"repository-details-manual"),__LINE__);
    send(d,QUERY,WM_KEYDOWN,VK_F5);
    check(manual.repoTips.keyboard && manual.repoTips.content.find(L"正在读取")!=std::wstring::npos,__LINE__);
    send(d,PICKER_LIST,WM_KEYDOWN,VK_F5);
    check(manual.status.ticking && manual.status.requests.size()==1,__LINE__);
    set(d,QUERY,L"orbit");finish(d,manual);
    const auto& results=manual.status.values;
    check(results[1].at("changed")==2 && results[0].is_null() && results[2].is_null() &&
        repositoryReader.serial==serial+1 && manual.selectedRow(d)==0,__LINE__);
    SendMessageW(d,WM_COMMAND,RELOAD,0);tick(d);
    check(manual.status.pending==0,__LINE__);
    set(d,QUERY,L"offline");
    send(d,PICKER_LIST,WM_KEYDOWN,VK_F5);
    set(d,QUERY,L"");finish(d,manual);
    check(results[0].at("ahead")==2 && results[1].at("changed")==2 && results[2].is_null() &&
        !results[3].value("ok",true) && results[4].is_null() && repositoryReader.serial==serial+3 &&
        snapshot(d,L"repositories-manual"),__LINE__);
    send(d,QUERY,WM_KEYDOWN,VK_F1);
    send(d,QUERY,WM_KEYDOWN,VK_F5);
    finish(d,manual);
    check(manual.repoTips.visible && manual.repoTips.keyboard && manual.repoTips.current &&
        manual.repoTips.content.find(L"工作区干净")!=std::wstring::npos && repositoryReader.serial==serial+4,__LINE__);
    send(d,QUERY,WM_KEYDOWN,VK_F1);
    check(!manual.repoTips.visible,__LINE__);
    DestroyWindow(d);
    Picker reopened{REPOSITORY,picker.entries,2};
    d=show(reopened);
    set(d,QUERY,L"nothing-matches-this");
    send(d,QUERY,WM_KEYDOWN,VK_F5);tick(d);
    check(!reopened.status.ticking && reopened.status.values.at(1).is_null() &&
        repositoryReader.serial==serial+4 && !repositoryReader.task.valid(),__LINE__);
    DestroyWindow(d);
    // No filesystem access for long synthetic names. Verify all wrapped text
    // survives, including a supplementary character near a line boundary.
    std::wstring path=L"D:\\开发目录\\多账号工作区\\";
    for(int i=0;i<6;++i)path+=L"experimental-🚀-desktop-";
    path+=L"\\orbit";
    Picker longPath{REPOSITORY,{path},0};
    d=show(longPath);
    send(d,QUERY,WM_KEYDOWN,VK_F1);
    auto& info=longPath.repoTips;
    std::wstring joined;
    for(auto& line:info.lines)if(line.field==0) {
        check(!line.value.empty() && !IS_HIGH_SURROGATE(line.value.back()) && !IS_LOW_SURROGATE(line.value.front()),__LINE__);
        joined+=line.value;
    }
    check(joined==path && info.lines.size()>3 && info.content.find(path)!=std::wstring::npos &&
        snapshot(info.card,L"repository-details-path") && repositoryReader.serial==serial+4,__LINE__);
    // Force the fallback by putting the picker against both work-area edges.
    SetWindowPos(d,nullptr,area.left,area.top,area.right-area.left,area.bottom-area.top,SWP_NOZORDER|SWP_NOACTIVATE);
    longPath.describeRepository(d,0,true);
    check(info.visible && info.keyboard && !IsWindowVisible(info.card) && info.content.find(path)!=std::wstring::npos,__LINE__);
    DestroyWindow(d);
    preferences.repositoryIndicators=true;
    check(repoLibrary.contains(utfPath(orbit)) && desktop.version==before && selected==0 &&
        jobs.size()==count && text(h,LOCAL_SUMMARY)==draft && !desktop.task.valid(),__LINE__);
    repoLibrary=std::move(prior);
    SetWindowPos(h,nullptr,original.left,original.top,original.right-original.left,original.bottom-original.top,SWP_NOZORDER);
    std::cout<<"PASS repository status: visible rows, manual queue, keyboard and hover details, Unicode wrap, native fallback, tracking mismatch, stale popup, refresh, missing checkout and draft"<<std::endl;
}
