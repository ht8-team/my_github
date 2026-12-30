struct FetchHelpDriver {
    int field;
    bool seen=false;
    ULONGLONG deadline=GetTickCount64()+10000;
    static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD) {
        auto self=reinterpret_cast<FetchHelpDriver*>(GetPropW(owner,L"FetchHelpDriver"));
        if(!self || self->seen)return;
        auto check=TrackingSyncDriver::require;
        check(GetTickCount64()<self->deadline,__LINE__);
        auto h=GetWindow(owner,GW_ENABLEDPOPUP);
        if(!h || h==owner || !IsWindowVisible(h) || !GetDlgItem(h,self->field))return;
        if(self->field==ORIGIN_URL) {
            auto form=reinterpret_cast<RepositorySettings*>(GetWindowLongPtrW(h,DWLP_USER));
            if(!form || form->task.valid())return;
            check(form->active==RepositorySettings::Remote && form->originalRepo=="octo-lab/orbit",__LINE__);
        }
        self->seen=true;send(h,IDCANCEL,BM_CLICK);
    }
    void open(HWND h) {
        auto check=TrackingSyncDriver::require;
        check(SetPropW(h,L"FetchHelpDriver",this) && SetTimer(h,189,40,tick),__LINE__);
        send(h,FETCH_HELP,BM_CLICK);
        KillTimer(h,189);RemovePropW(h,L"FetchHelpDriver");
        check(seen && fetchNotice.current() && !fetching.job && selected==0,__LINE__);
    }
};
void fetchProgressWindows(HWND h,const auto& settle) {
    auto check=TrackingSyncDriver::require;
    auto before=desktop.version;
    auto command=[&](int id){SendMessageW(h,WM_COMMAND,id,0);};
    auto start=[&] {
        command(GIT_FETCH);
        check(fetching.current() && fetching.job->account.at("id")=="101" &&
            fetching.job->account.at("mode")=="socks5" && fetching.job->query.at("version")==before &&
            !IsWindowEnabled(GetDlgItem(h,RELOAD)) && IsWindowEnabled(GetDlgItem(h,SYNC_MORE)) &&
            text(h,SYNC_MORE)==L"取消抓取",__LINE__);
    };
    auto finish=[&](Json result) {
        fetching.response.set_value(std::move(result));fetching.poll(h);
        check(!fetching.job && !desktop.task.valid(),__LINE__);
    };
    fetching.simulate=true;
    start();
    check(!IsWindowEnabled(GetDlgItem(h,LOG_UNDO)),__LINE__);
    command(LOG_UNDO);
    check(!desktop.task.valid() && text(h,STATUS).find(L"抓取期间")!=std::wstring::npos,__LINE__);
    auto& progress=fetching.job->progress;
    progress.bytes=8192;fetching.poll(h);
    check(fetching.detail.find(L"8 KiB")!=std::wstring::npos,__LINE__);
    progress.objects=100;progress.received=62;fetching.poll(h);
    SetFocus(GetDlgItem(h,LOCAL_SUMMARY));
    set(h,LOCAL_SUMMARY,L"抓取时继续编辑提交摘要");
    check(fetching.percent==62 && IsWindowEnabled(GetDlgItem(h,LOCAL_SUMMARY)) &&
        text(h,RELOAD).find(L"接收对象")!=std::wstring::npos && snapshot(h,L"fetch-progress"),__LINE__);
    command(GIT_FETCH);command(GIT_PUSH);command(GIT_PULL);
    SendMessageW(h,WM_CONTEXTMENU,WPARAM(GetDlgItem(h,SYNC_MORE)),-1);
    check(!syncPanel.open() && &fetching.job->progress==&progress && !progress.cancel,__LINE__);
    send(h,LOCAL_HISTORY,BM_CLICK);
    check(settle() && localLog && fetching.current() && !rows.empty(),__LINE__);
    progress.received=100;progress.indexed=84;fetching.poll(h);
    check(fetching.percent==84 && fetching.detail.starts_with(L"索引对象"),__LINE__);
    send(h,LOCAL_CHANGES,BM_CLICK);
    check(settle() && !localLog && text(h,LOCAL_SUMMARY)==L"抓取时继续编辑提交摘要",__LINE__);
    send(h,SYNC_MORE,WM_KEYDOWN,VK_RETURN);
    check(progress.cancel && !IsWindowEnabled(GetDlgItem(h,SYNC_MORE)),__LINE__);
    finish({{"ok",false},{"error","cancelled"}});
    check(text(h,STATUS)==L"已取消抓取" && text(h,SYNC_MORE)==L"更多同步操作" && desktop.version==before,__LINE__);
    check((IsWindowEnabled(GetDlgItem(h,LOG_UNDO))!=FALSE)==
        (localView.undo.is_object() && localView.amendSha.empty()),__LINE__);
    check(!fetchNotice.visible(),__LINE__);
    start();
    SetFocus(GetDlgItem(h,LOCAL_SUMMARY));
    finish({{"ok",false},{"fetchIssue","network"},{"error","网络连接中断，请检查当前账号的代理设置"}});
    auto shown=[&](int id){return IsWindowVisible(GetDlgItem(h,id))!=FALSE;};
    auto bounds=[&](int id){RECT r{};GetWindowRect(GetDlgItem(h,id),&r);return r;};
    check(fetchNotice.current() && shown(FETCH_NOTICE) && shown(FETCH_HELP) &&
        text(h,FETCH_ACTION)==L"重试抓取" && fetchNotice.help==EDIT_ACCOUNT &&
        text(h,FETCH_NOTICE).find(L"SOCKS5")!=std::wstring::npos && IsWindowEnabled(GetDlgItem(h,RELOAD)) &&
        GetFocus()==GetDlgItem(h,LOCAL_SUMMARY) && snapshot(h,L"fetch-network"),__LINE__);
    check(bounds(RELOAD).bottom==bounds(FETCH_NOTICE).top && bounds(FETCH_NOTICE).bottom<bounds(LOCAL_HISTORY).top &&
        bounds(FETCH_NOTICE).right<bounds(FETCH_HELP).left && bounds(FETCH_ACTION).right<bounds(FETCH_DISMISS).left,__LINE__);
    send(h,LOCAL_HISTORY,BM_CLICK);
    check(settle() && localLog && fetchNotice.current() && shown(FETCH_ACTION),__LINE__);
    send(h,LOCAL_CHANGES,BM_CLICK);
    check(settle() && !localLog && fetchNotice.current(),__LINE__);
    SetFocus(GetDlgItem(h,FETCH_ACTION));
    send(h,FETCH_ACTION,WM_KEYDOWN,VK_RETURN);
    check(fetching.current() && !shown(FETCH_NOTICE) && fetching.job->query.at("op")=="fetch" &&
        fetching.job->account.at("id")=="101" && fetching.job->account.at("mode")=="socks5",__LINE__);
    finish({{"ok",false},{"fetchIssue","access"},{"error","找不到仓库或账号权限不足，请检查令牌与组织授权"}});
    check(fetchNotice.help==REPO_ACCOUNT,__LINE__);
    FetchHelpDriver{REPO_ACCOUNT_ROUTE}.open(h);
    SetFocus(GetDlgItem(h,FETCH_DISMISS));send(h,FETCH_DISMISS,WM_KEYDOWN,VK_ESCAPE);
    check(!shown(FETCH_NOTICE) && !fetching.job && GetFocus()==GetDlgItem(h,RELOAD),__LINE__);
    start();
    finish({{"ok",false},{"fetchIssue","configuration"},{"error","origin 已变化，请刷新并核对仓库"}});
    check(fetchNotice.action==RELOAD && fetchNotice.help==REPOSITORY_SETTINGS,__LINE__);
    FetchHelpDriver{ORIGIN_URL}.open(h);
    send(h,FETCH_ACTION,BM_CLICK);
    check(settle() && !fetching.job && !fetchNotice.visible() && desktop.version==before,__LINE__);
    start();
    finish({{"ok",false},{"fetchIssue","service"},{"error","远程服务暂时不可用"}});
    check(!shown(FETCH_HELP),__LINE__);
    fetchNotice.owner="old-account";send(h,FETCH_ACTION,BM_CLICK);
    check(!fetching.job && !fetchNotice.visible(),__LINE__);
    start();
    auto oldRows=rows;
    auto position=send(h,PATCH_VIEW,LB_GETTOPINDEX);
    auto status=mygh::local(desktop.path,{{"op","syncStatus"}});
    fetching.job->progress.fetchPhase=FetchProgress::Phase::Updating;
    fetching.poll(h);command(SYNC_MORE);
    check(!fetching.job->progress.cancel && !IsWindowEnabled(GetDlgItem(h,SYNC_MORE)),__LINE__);
    finish({{"ok",true},{"status",status}});
    check(rows==oldRows && send(h,PATCH_VIEW,LB_GETTOPINDEX)==position &&
        text(h,LOCAL_SUMMARY)==L"抓取时继续编辑提交摘要" && text(h,STATUS).starts_with(L"抓取完成"),__LINE__);
    check(!fetchNotice.visible(),__LINE__);
    // The cached remote tip predates the real fixture's tracking ref. The
    // comparison itself must read the actual Git history, not injected rows.
    desktop.trackingTips.erase("origin/trunk");
    start();
    finish({{"ok",true},{"status",status}});
    check(fetchNotice.current() && fetchNotice.incoming() && shown(FETCH_ACTION) && !shown(FETCH_HELP) &&
        fetchNotice.detail.starts_with(L"origin/trunk") && snapshot(h,L"fetch-incoming"),__LINE__);
    send(h,FETCH_ACTION,BM_CLICK);
    check(settle() && !fetchNotice.visible() && localView.comparing() && localView.compareRemote &&
        localView.incoming && localView.compare=="origin/trunk" && rows.size()==1 && rows.front().at("title")=="Remote",__LINE__);
    send(h,LOCAL_CHANGES,BM_CLICK);
    check(settle() && !localLog && text(h,LOCAL_SUMMARY)==L"抓取时继续编辑提交摘要" && desktop.version==before,__LINE__);
    std::cout<<"PASS fetch notices: error recovery, retry, dismissal, stale account and tracked incoming history"<<std::endl;
    start();
    fetching.owner="expired";fetching.poll(h);
    check(fetching.retired && fetching.job->progress.cancel,__LINE__);
    set(h,STATUS,L"新档案");
    finish({{"ok",false},{"error","过期结果"}});
    check(text(h,STATUS)==L"新档案" && desktop.version==before && !localView.lastFetched,__LINE__);
    start();send(h,SYNC_MORE,BM_CLICK);
    check(fetching.job->progress.cancel,__LINE__);
    fetching.response.set_value({{"ok",false}});fetching.shutdown();
    fetching.simulate=false;
    std::cout<<"PASS toolbar fetch: draft, history, progress, cancel, retry, stale account and shutdown"<<std::endl;
}
