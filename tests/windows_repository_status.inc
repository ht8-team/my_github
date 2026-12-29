// Real fixed-drive checkouts with an upstream whose name differs from HEAD.
// The parent dialog, active account, draft and selected files must not change.
void repositoryStatusWindows(HWND h,bool night) {
    auto check=[](bool ok,int line) {
        if(!ok){std::cerr<<"Repository status check failed at "<<line<<std::endl;std::exit(422);}
    };
    auto parent=std::filesystem::absolute(night?L"projects-dark":L"projects-light");
    auto orbit=parent/L"orbit";
    auto before=desktop.version;
    auto draft=text(h,LOCAL_SUMMARY);
    auto prior=repoLibrary;
    auto count=jobs.size();
    repoLibrary.remember(utfPath(orbit),{{"repo","octo-lab/orbit"}});
    auto show=[&](Picker& picker) {
        auto d=CreateDialogParamW(app,MAKEINTRESOURCEW(PICKER_DIALOG),h,pickerProc,(LPARAM)&picker);
        check(d!=nullptr,__LINE__);
        ShowWindow(d,SW_SHOWNOACTIVATE);
        RedrawWindow(d,nullptr,nullptr,RDW_INVALIDATE|RDW_UPDATENOW|RDW_ALLCHILDREN);
        check(picker.status.ticking,__LINE__);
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
    send(d,QUERY,WM_KEYDOWN,VK_F1);
    check(picker.repoTips.visible && picker.repoTips.content.find(L"正在读取")!=std::wstring::npos,__LINE__);
    finish(d,picker);
    const auto& state=picker.status.values;
    check(state[0].value("ok",false) && state[0].at("upstream")=="origin/trunk" && state[0].at("ahead")==2 &&
        state[0].at("behind")==1 && state[0].at("changed")==1 && state[1].is_null() &&
        picker.repoTips.visible && picker.repoTips.content.find(L"领先 2")!=std::wstring::npos &&
        picker.repoTips.content.find(L"落后 1")!=std::wstring::npos,__LINE__);
    set(d,QUERY,L"");
    pumpFixturePaint();
    check(picker.status.ticking,__LINE__);
    finish(d,picker);
    check(state[1].at("changed")==2 && state[2].at("changed")==0 && state[2].at("branch")=="workspace-2" &&
        !state[3].value("ok",true) && state[4].at("changed")==0 && picker.selectedRow(d)==2 &&
        snapshot(d,L"repositories-status") && snapshot(h,L"foldout-repository-status"),__LINE__);
    set(d,QUERY,L"orbit");
    auto extra=orbit/L"pending.txt";
    {std::ofstream out(extra);out<<"pending\n";}
    send(d,QUERY,WM_KEYDOWN,VK_F5);
    check(state[0].is_null() && state[1].is_null() && picker.status.ticking,__LINE__);
    tick(d);
    check(picker.status.pending==0,__LINE__);
    SendMessageW(d,WM_COMMAND,RELOAD,0);
    check(picker.status.pending==-1,__LINE__);
    finish(d,picker);
    check(state[0].at("changed")==2 && state[1].is_null() && picker.selectedRow(d)==0 &&
        text(d,QUERY)==L"orbit" && std::filesystem::remove(extra),__LINE__);
    set(d,QUERY,L"offline");pumpFixturePaint();finish(d,picker);
    send(d,PICKER_LIST,WM_KEYDOWN,VK_F1);
    check(picker.repoTips.visible && picker.repoTips.content.find(L"F5")!=std::wstring::npos,__LINE__);
    DestroyWindow(d);
    check(repoLibrary.contains(utfPath(orbit)) && desktop.version==before && selected==0 &&
        jobs.size()==count && text(h,LOCAL_SUMMARY)==draft && !desktop.task.valid(),__LINE__);
    repoLibrary=std::move(prior);
    std::cout<<"PASS repository status: visible rows, tracking mismatch, stale popup, refresh, missing checkout and draft"<<std::endl;
}
