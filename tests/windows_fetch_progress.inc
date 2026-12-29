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
    start();
    finish({{"ok",false},{"error","网络连接中断"}});
    check(text(h,STATUS)==L"网络连接中断" && IsWindowEnabled(GetDlgItem(h,RELOAD)),__LINE__);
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
